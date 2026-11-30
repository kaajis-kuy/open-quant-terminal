#pragma once

#include "application/MarketVolatilityIndicators.h"
#include "application/TechnicalIndicatorRegistry.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>

namespace oqt::application {

class MarketPriceChannelIndicators final {
public:
    [[nodiscard]] static IndicatorResult calculate(
        const QVector<oqt::data::CanonicalMarketBar>& bars,
        const IndicatorInstanceConfig& config) {
        IndicatorResult result;
        result.instanceId = config.instanceId;
        result.indicatorId = config.indicatorId;
        result.parameters = config.parameters;
        const auto definition = TechnicalIndicatorRegistry::find(config.indicatorId);
        if (!definition || definition->category != IndicatorCategory::PriceChannel) {
            result.status = IndicatorResultStatus::InvalidInput;
            result.message = QStringLiteral("Unknown price-channel indicator id");
            return result;
        }
        for (const auto& parameter : definition->parameters)
            if (!result.parameters.contains(parameter.id))
                result.parameters.insert(parameter.id, parameter.defaultValue);
        const auto errors = TechnicalIndicatorContracts::validateConfig(*definition, config);
        if (!errors.isEmpty()) {
            result.status = IndicatorResultStatus::InvalidParameters;
            result.message = errors.join(QStringLiteral("; "));
            return result;
        }
        if (!config.enabled) {
            result.status = IndicatorResultStatus::InvalidInput;
            result.message = QStringLiteral("Indicator instance is disabled");
            return result;
        }
        for (qsizetype i = 0; i < bars.size(); ++i) {
            if (!bars.at(i).timestamp.isValid() ||
                (i > 0 && bars.at(i).timestamp <= bars.at(i - 1).timestamp)) {
                result.status = IndicatorResultStatus::InvalidInput;
                result.message = QStringLiteral("Market bars must have valid strictly chronological timestamps");
                return result;
            }
        }

        const int period = result.parameters.value(QStringLiteral("period")).toInt();
        const double multiplier = result.parameters.value(QStringLiteral("multiplier")).toDouble();
        QVector<std::optional<double>> upper(bars.size()), middle(bars.size()), lower(bars.size());
        if (config.indicatorId == QStringLiteral("donchian_channel")) {
            for (qsizetype i = 0; i < bars.size();) {
                while (i < bars.size() && !validOhlc(bars.at(i))) ++i;
                const qsizetype start = i;
                while (i < bars.size() && validOhlc(bars.at(i))) ++i;
                for (qsizetype end = start + period - 1; end < i; ++end) {
                    double highest = -std::numeric_limits<double>::infinity();
                    double lowest = std::numeric_limits<double>::infinity();
                    for (qsizetype j = end - period + 1; j <= end; ++j) {
                        highest = qMax(highest, bars.at(j).high);
                        lowest = qMin(lowest, bars.at(j).low);
                    }
                    const double midpoint = lowest + (highest - lowest) / 2.0;
                    if (std::isfinite(highest) && std::isfinite(lowest) && std::isfinite(midpoint)) {
                        upper[end] = highest;
                        middle[end] = midpoint;
                        lower[end] = lowest;
                    }
                }
            }
        } else {
            QVector<std::optional<double>> closes;
            closes.reserve(bars.size());
            for (const auto& bar : bars)
                closes.append(validOhlc(bar) ? std::optional<double>(bar.close) : std::nullopt);
            const auto ema = exponentialAverage(closes, period);
            const auto ranges = trueRanges(bars);
            const auto atr = wilderAverage(ranges, period);
            for (qsizetype i = 0; i < bars.size(); ++i) {
                if (!ema.at(i) || !atr.at(i)) continue;
                const double width = multiplier * *atr.at(i);
                const double up = *ema.at(i) + width;
                const double down = *ema.at(i) - width;
                if (std::isfinite(width) && std::isfinite(up) && std::isfinite(down)) {
                    middle[i] = *ema.at(i);
                    upper[i] = up;
                    lower[i] = down;
                }
            }
        }

        const QVector<QVector<std::optional<double>>> values{upper, middle, lower};
        qsizetype validCount = 0;
        for (qsizetype outputIndex = 0; outputIndex < values.size(); ++outputIndex) {
            const auto& outputDefinition = definition->outputs.at(outputIndex);
            IndicatorOutputSeries output;
            output.outputId = outputDefinition.id;
            output.label = outputDefinition.label;
            output.unit = outputDefinition.unit;
            output.style = outputDefinition.style;
            output.points.reserve(bars.size());
            for (qsizetype i = 0; i < bars.size(); ++i) {
                const auto value = values.at(outputIndex).at(i);
                output.points.append({bars.at(i).timestamp, value});
                if (value) ++validCount;
            }
            result.outputs.append(std::move(output));
        }
        result.status = validCount == 0 ? IndicatorResultStatus::InsufficientHistory
                                        : IndicatorResultStatus::Ready;
        if (validCount == 0)
            result.message = QStringLiteral("Insufficient valid history for this indicator");
        return result;
    }

private:
    static bool validOhlc(const oqt::data::CanonicalMarketBar& bar) {
        return std::isfinite(bar.open) && std::isfinite(bar.high) &&
               std::isfinite(bar.low) && std::isfinite(bar.close) &&
               bar.high >= bar.low && bar.high >= qMax(bar.open, bar.close) &&
               bar.low <= qMin(bar.open, bar.close);
    }

    static QVector<std::optional<double>> trueRanges(
        const QVector<oqt::data::CanonicalMarketBar>& bars) {
        QVector<std::optional<double>> output(bars.size());
        std::optional<double> previousClose;
        for (qsizetype i = 0; i < bars.size(); ++i) {
            const auto& bar = bars.at(i);
            if (!validOhlc(bar)) { previousClose.reset(); continue; }
            const double intrabar = bar.high - bar.low;
            const double range = previousClose
                ? qMax(intrabar, qMax(std::abs(bar.high - *previousClose),
                                      std::abs(bar.low - *previousClose)))
                : intrabar;
            if (std::isfinite(range) && range >= 0.0) {
                output[i] = range;
                previousClose = bar.close;
            } else previousClose.reset();
        }
        return output;
    }

    static QVector<std::optional<double>> wilderAverage(
        const QVector<std::optional<double>>& input, int period) {
        QVector<std::optional<double>> output(input.size());
        for (qsizetype i = 0; i < input.size();) {
            while (i < input.size() && !input.at(i)) ++i;
            const qsizetype start = i;
            while (i < input.size() && input.at(i)) ++i;
            if (i - start < period) continue;
            long double sum = 0.0L;
            for (qsizetype j = start; j < start + period; ++j) sum += *input.at(j);
            double previous = static_cast<double>(sum / period);
            if (!std::isfinite(previous)) continue;
            output[start + period - 1] = previous;
            for (qsizetype j = start + period; j < i; ++j) {
                previous = (previous * (period - 1) + *input.at(j)) / period;
                if (!std::isfinite(previous)) break;
                output[j] = previous;
            }
        }
        return output;
    }

    static QVector<std::optional<double>> exponentialAverage(
        const QVector<std::optional<double>>& input, int period) {
        QVector<std::optional<double>> output(input.size());
        const double alpha = 2.0 / (period + 1.0);
        for (qsizetype i = 0; i < input.size();) {
            while (i < input.size() && !input.at(i)) ++i;
            const qsizetype start = i;
            while (i < input.size() && input.at(i)) ++i;
            if (i - start < period) continue;
            long double sum = 0.0L;
            for (qsizetype j = start; j < start + period; ++j) sum += *input.at(j);
            double previous = static_cast<double>(sum / period);
            if (!std::isfinite(previous)) continue;
            output[start + period - 1] = previous;
            for (qsizetype j = start + period; j < i; ++j) {
                previous = alpha * *input.at(j) + (1.0 - alpha) * previous;
                if (!std::isfinite(previous)) break;
                output[j] = previous;
            }
        }
        return output;
    }
};

} // namespace oqt::application
