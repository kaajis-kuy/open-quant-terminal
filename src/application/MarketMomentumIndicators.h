#pragma once

#include "application/TechnicalIndicatorRegistry.h"

#include <QVector>

#include <cmath>
#include <optional>
#include <utility>

namespace oqt::application {

class MarketMomentumIndicators final {
public:
    [[nodiscard]] static IndicatorResult calculate(
        const QVector<oqt::data::CanonicalMarketBar>& bars,
        const IndicatorInstanceConfig& config) {
        IndicatorResult result;
        result.instanceId = config.instanceId;
        result.indicatorId = config.indicatorId;
        result.parameters = config.parameters;
        const auto definition = TechnicalIndicatorRegistry::find(config.indicatorId);
        if (!definition || (config.indicatorId != QStringLiteral("rsi") &&
                            config.indicatorId != QStringLiteral("macd"))) {
            result.status = IndicatorResultStatus::InvalidInput;
            result.message = QStringLiteral("Unknown momentum indicator id");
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

        QVector<std::optional<double>> closes;
        closes.reserve(bars.size());
        for (const auto& bar : bars)
            closes.append(std::isfinite(bar.close) ? std::optional<double>(bar.close) : std::nullopt);

        QVector<QVector<std::optional<double>>> values;
        if (config.indicatorId == QStringLiteral("rsi")) {
            values.append(relativeStrengthIndex(closes, result.parameters.value(QStringLiteral("period")).toInt()));
        } else {
            const int fast = result.parameters.value(QStringLiteral("fast_period")).toInt();
            const int slow = result.parameters.value(QStringLiteral("slow_period")).toInt();
            const int signal = result.parameters.value(QStringLiteral("signal_period")).toInt();
            if (fast >= slow) {
                result.status = IndicatorResultStatus::InvalidParameters;
                result.message = QStringLiteral("MACD fast_period must be less than slow_period");
                return result;
            }
            const auto fastEma = ema(closes, fast);
            const auto slowEma = ema(closes, slow);
            QVector<std::optional<double>> macd(bars.size());
            for (qsizetype i = 0; i < bars.size(); ++i)
                if (fastEma.at(i) && slowEma.at(i))
                    macd[i] = *fastEma.at(i) - *slowEma.at(i);
            const auto signalLine = ema(macd, signal);
            QVector<std::optional<double>> histogram(bars.size());
            for (qsizetype i = 0; i < bars.size(); ++i)
                if (macd.at(i) && signalLine.at(i))
                    histogram[i] = *macd.at(i) - *signalLine.at(i);
            values = {macd, signalLine, histogram};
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
                if (value && std::isfinite(*value)) ++validCount;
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
    [[nodiscard]] static QVector<std::optional<double>> ema(
        const QVector<std::optional<double>>& input, int period) {
        QVector<std::optional<double>> output(input.size());
        for (qsizetype i = 0; i < input.size();) {
            while (i < input.size() && !input.at(i)) ++i;
            const qsizetype start = i;
            while (i < input.size() && input.at(i)) ++i;
            if (i - start < period) continue;
            long double seed = 0.0L;
            for (qsizetype j = start; j < start + period; ++j) seed += *input.at(j);
            double previous = static_cast<double>(seed / period);
            output[start + period - 1] = previous;
            const double alpha = 2.0 / (period + 1.0);
            for (qsizetype j = start + period; j < i; ++j) {
                previous = alpha * *input.at(j) + (1.0 - alpha) * previous;
                output[j] = previous;
            }
        }
        return output;
    }

    [[nodiscard]] static QVector<std::optional<double>> relativeStrengthIndex(
        const QVector<std::optional<double>>& closes, int period) {
        QVector<std::optional<double>> output(closes.size());
        for (qsizetype i = 1; i < closes.size();) {
            while (i < closes.size() && (!closes.at(i) || !closes.at(i - 1))) ++i;
            const qsizetype start = i - 1;
            while (i < closes.size() && closes.at(i) && closes.at(i - 1)) ++i;
            const qsizetype end = i;
            if (end - start <= period) continue;
            long double gainSum = 0.0L, lossSum = 0.0L;
            for (qsizetype j = start + 1; j <= start + period; ++j) {
                const double change = *closes.at(j) - *closes.at(j - 1);
                if (change > 0) gainSum += change;
                else lossSum -= change;
            }
            double averageGain = static_cast<double>(gainSum / period);
            double averageLoss = static_cast<double>(lossSum / period);
            const auto rsi = [](double gain, double loss) {
                if (loss == 0.0) return gain == 0.0 ? 50.0 : 100.0;
                if (gain == 0.0) return 0.0;
                const double relativeStrength = gain / loss;
                return 100.0 - 100.0 / (1.0 + relativeStrength);
            };
            output[start + period] = rsi(averageGain, averageLoss);
            for (qsizetype j = start + period + 1; j < end; ++j) {
                const double change = *closes.at(j) - *closes.at(j - 1);
                averageGain = (averageGain * (period - 1) + qMax(0.0, change)) / period;
                averageLoss = (averageLoss * (period - 1) + qMax(0.0, -change)) / period;
                output[j] = rsi(averageGain, averageLoss);
            }
        }
        return output;
    }
};

} // namespace oqt::application
