#pragma once

#include "application/TechnicalIndicatorRegistry.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>

namespace oqt::application {

class MarketVolatilityIndicators final {
public:
    [[nodiscard]] static IndicatorResult calculate(
        const QVector<oqt::data::CanonicalMarketBar>& bars,
        const IndicatorInstanceConfig& config) {
        IndicatorResult result;
        result.instanceId = config.instanceId;
        result.indicatorId = config.indicatorId;
        result.parameters = config.parameters;
        const auto definition = TechnicalIndicatorRegistry::find(config.indicatorId);
        if (!definition || definition->category != IndicatorCategory::Volatility) {
            result.status = IndicatorResultStatus::InvalidInput;
            result.message = QStringLiteral("Unknown volatility indicator id");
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

        const auto ranges = trueRanges(bars);
        QVector<QVector<std::optional<double>>> values;
        if (config.indicatorId == QStringLiteral("true_range")) {
            values = {ranges};
        } else if (config.indicatorId == QStringLiteral("atr")) {
            values = {wilderAverage(ranges, result.parameters.value(QStringLiteral("period")).toInt())};
        } else if (config.indicatorId == QStringLiteral("stddev")) {
            QVector<std::optional<double>> closes;
            closes.reserve(bars.size());
            for (const auto& bar : bars)
                closes.append(std::isfinite(bar.close) ? std::optional<double>(bar.close) : std::nullopt);
            values = {rollingStdDev(closes, result.parameters.value(QStringLiteral("period")).toInt())};
        } else {
            const int period = result.parameters.value(QStringLiteral("period")).toInt();
            const double multiplier = result.parameters.value(QStringLiteral("multiplier")).toDouble();
            QVector<std::optional<double>> closes;
            closes.reserve(bars.size());
            for (const auto& bar : bars)
                closes.append(std::isfinite(bar.close) ? std::optional<double>(bar.close) : std::nullopt);
            const auto middle = rollingMean(closes, period);
            const auto deviation = rollingStdDev(closes, period);
            QVector<std::optional<double>> upper(bars.size()), lower(bars.size());
            for (qsizetype i = 0; i < bars.size(); ++i) {
                if (!middle.at(i) || !deviation.at(i)) continue;
                const double up = *middle.at(i) + multiplier * *deviation.at(i);
                const double down = *middle.at(i) - multiplier * *deviation.at(i);
                if (std::isfinite(up) && std::isfinite(down)) {
                    upper[i] = up;
                    lower[i] = down;
                }
            }
            values = {upper, middle, lower};
        }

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
            if (!validOhlc(bar)) {
                previousClose.reset();
                continue;
            }
            const double intrabar = bar.high - bar.low;
            const double range = previousClose
                ? qMax(intrabar, qMax(std::abs(bar.high - *previousClose),
                                      std::abs(bar.low - *previousClose)))
                : intrabar;
            if (std::isfinite(range) && range >= 0.0) {
                output[i] = range;
                previousClose = bar.close;
            } else {
                previousClose.reset();
            }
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
                if (std::isfinite(previous)) output[j] = previous;
                else break;
            }
        }
        return output;
    }

    static QVector<std::optional<double>> rollingMean(
        const QVector<std::optional<double>>& input, int period) {
        QVector<std::optional<double>> output(input.size());
        for (qsizetype i = 0; i < input.size();) {
            while (i < input.size() && !input.at(i)) ++i;
            const qsizetype start = i;
            while (i < input.size() && input.at(i)) ++i;
            for (qsizetype end = start + period - 1; end < i; ++end) {
                long double sum = 0.0L;
                for (qsizetype j = end - period + 1; j <= end; ++j) sum += *input.at(j);
                const double mean = static_cast<double>(sum / period);
                if (std::isfinite(mean)) output[end] = mean;
            }
        }
        return output;
    }

    // Population standard deviation (ddof=0), computed in long double.
    static QVector<std::optional<double>> rollingStdDev(
        const QVector<std::optional<double>>& input, int period) {
        QVector<std::optional<double>> output(input.size());
        for (qsizetype i = 0; i < input.size();) {
            while (i < input.size() && !input.at(i)) ++i;
            const qsizetype start = i;
            while (i < input.size() && input.at(i)) ++i;
            for (qsizetype end = start + period - 1; end < i; ++end) {
                long double mean = 0.0L, m2 = 0.0L;
                qsizetype count = 0;
                for (qsizetype j = end - period + 1; j <= end; ++j) {
                    ++count;
                    const long double value = *input.at(j);
                    const long double delta = value - mean;
                    mean += delta / count;
                    m2 += delta * (value - mean);
                }
                const long double variance = qMax(0.0L, m2 / period);
                const double deviation = static_cast<double>(std::sqrt(variance));
                if (std::isfinite(deviation)) output[end] = deviation;
            }
        }
        return output;
    }
};

} // namespace oqt::application
