#pragma once

#include "application/TechnicalIndicatorRegistry.h"

#include <cmath>
#include <limits>
#include <optional>
#include <utility>

namespace oqt::application {

class MarketVolumeIndicators final {
public:
    [[nodiscard]] static IndicatorResult calculate(
        const QVector<oqt::data::CanonicalMarketBar>& bars,
        const IndicatorInstanceConfig& config) {
        IndicatorResult result;
        result.instanceId = config.instanceId;
        result.indicatorId = config.indicatorId;
        result.parameters = config.parameters;
        const auto definition = TechnicalIndicatorRegistry::find(config.indicatorId);
        if (!definition || definition->category != IndicatorCategory::Volume) {
            result.status = IndicatorResultStatus::InvalidInput;
            result.message = QStringLiteral("Unknown volume indicator id");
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
        QVector<std::optional<double>> values;
        if (config.indicatorId == QStringLiteral("obv"))
            values = onBalanceVolume(bars);
        else if (config.indicatorId == QStringLiteral("volume_sma"))
            values = volumeSma(bars, period);
        else
            values = moneyFlowIndex(bars, period);

        const auto& outputDefinition = definition->outputs.first();
        IndicatorOutputSeries output;
        output.outputId = outputDefinition.id;
        output.label = outputDefinition.label;
        output.unit = outputDefinition.unit;
        output.style = outputDefinition.style;
        output.points.reserve(bars.size());
        qsizetype validCount = 0;
        for (qsizetype i = 0; i < bars.size(); ++i) {
            output.points.append({bars.at(i).timestamp, values.at(i)});
            if (values.at(i)) ++validCount;
        }
        result.outputs.append(std::move(output));
        result.status = validCount == 0 ? IndicatorResultStatus::InsufficientHistory
                                        : IndicatorResultStatus::Ready;
        if (validCount == 0)
            result.message = QStringLiteral("Insufficient valid history for this indicator");
        return result;
    }

private:
    static bool validVolume(const oqt::data::CanonicalMarketBar& bar) {
        return bar.volume && std::isfinite(*bar.volume) && *bar.volume >= 0.0;
    }

    static bool validOhlcv(const oqt::data::CanonicalMarketBar& bar) {
        return std::isfinite(bar.open) && std::isfinite(bar.high) &&
               std::isfinite(bar.low) && std::isfinite(bar.close) &&
               bar.high >= bar.low && bar.high >= qMax(bar.open, bar.close) &&
               bar.low <= qMin(bar.open, bar.close) && validVolume(bar);
    }

    static QVector<std::optional<double>> onBalanceVolume(
        const QVector<oqt::data::CanonicalMarketBar>& bars) {
        QVector<std::optional<double>> output(bars.size());
        std::optional<double> previousClose;
        long double cumulative = 0.0L;
        for (qsizetype i = 0; i < bars.size(); ++i) {
            const auto& bar = bars.at(i);
            if (!validVolume(bar) || !std::isfinite(bar.close)) {
                previousClose.reset();
                cumulative = 0.0L;
                continue;
            }
            if (!previousClose) {
                cumulative = 0.0L;
            } else if (bar.close > *previousClose) {
                cumulative += *bar.volume;
            } else if (bar.close < *previousClose) {
                cumulative -= *bar.volume;
            }
            const double value = static_cast<double>(cumulative);
            if (!std::isfinite(value)) {
                previousClose.reset();
                cumulative = 0.0L;
                continue;
            }
            output[i] = value;
            previousClose = bar.close;
        }
        return output;
    }

    static QVector<std::optional<double>> volumeSma(
        const QVector<oqt::data::CanonicalMarketBar>& bars, int period) {
        QVector<std::optional<double>> output(bars.size());
        for (qsizetype i = 0; i < bars.size();) {
            while (i < bars.size() && !validVolume(bars.at(i))) ++i;
            const qsizetype start = i;
            while (i < bars.size() && validVolume(bars.at(i))) ++i;
            for (qsizetype end = start + period - 1; end < i; ++end) {
                long double sum = 0.0L;
                for (qsizetype j = end - period + 1; j <= end; ++j)
                    sum += *bars.at(j).volume;
                const double mean = static_cast<double>(sum / period);
                if (std::isfinite(mean)) output[end] = mean;
            }
        }
        return output;
    }

    static QVector<std::optional<double>> moneyFlowIndex(
        const QVector<oqt::data::CanonicalMarketBar>& bars, int period) {
        QVector<std::optional<double>> output(bars.size());
        for (qsizetype i = 0; i < bars.size();) {
            while (i < bars.size() && !validOhlcv(bars.at(i))) ++i;
            const qsizetype start = i;
            while (i < bars.size() && validOhlcv(bars.at(i))) ++i;
            if (i - start <= period) continue;

            QVector<long double> positive(i - start, 0.0L);
            QVector<long double> negative(i - start, 0.0L);
            QVector<double> typical(i - start, 0.0);
            bool segmentValid = true;
            for (qsizetype j = start; j < i; ++j) {
                const auto& bar = bars.at(j);
                const long double tp = (static_cast<long double>(bar.high) +
                                        bar.low + bar.close) / 3.0L;
                typical[j - start] = static_cast<double>(tp);
                if (!std::isfinite(typical.at(j - start))) {
                    segmentValid = false;
                    break;
                }
                if (j == start) continue;
                const long double flow = tp * *bar.volume;
                if (!std::isfinite(flow)) {
                    segmentValid = false;
                    break;
                }
                if (tp > typical.at(j - start - 1)) positive[j - start] = flow;
                else if (tp < typical.at(j - start - 1)) negative[j - start] = flow;
            }
            if (!segmentValid) continue;

            for (qsizetype end = start + period; end < i; ++end) {
                long double positiveSum = 0.0L, negativeSum = 0.0L;
                for (qsizetype j = end - period + 1; j <= end; ++j) {
                    positiveSum += positive.at(j - start);
                    negativeSum += negative.at(j - start);
                }
                double value = 50.0;
                if (negativeSum == 0.0L && positiveSum > 0.0L) value = 100.0;
                else if (positiveSum == 0.0L && negativeSum > 0.0L) value = 0.0;
                else if (positiveSum > 0.0L && negativeSum > 0.0L) {
                    const long double ratio = positiveSum / negativeSum;
                    value = static_cast<double>(100.0L - 100.0L / (1.0L + ratio));
                }
                if (std::isfinite(value)) output[end] = qBound(0.0, value, 100.0);
            }
        }
        return output;
    }
};

} // namespace oqt::application
