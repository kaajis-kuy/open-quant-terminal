#pragma once

#include "application/MarketMovingAverages.h"
#include "application/TechnicalIndicatorRegistry.h"

#include <QVector>

#include <algorithm>
#include <cmath>
#include <deque>
#include <limits>
#include <utility>

namespace oqt::application {

class MarketTrendIndicators final {
public:
    [[nodiscard]] static IndicatorResult calculate(
        const QVector<oqt::data::CanonicalMarketBar>& bars,
        const IndicatorInstanceConfig& config) {
        IndicatorResult result;
        result.instanceId = config.instanceId;
        result.indicatorId = config.indicatorId;
        result.parameters = config.parameters;
        if (const auto definition = TechnicalIndicatorRegistry::find(config.indicatorId)) {
            for (const auto& parameter : definition->parameters) {
                if (!result.parameters.contains(parameter.id))
                    result.parameters.insert(parameter.id, parameter.defaultValue);
            }
        }
        const auto definition = TechnicalIndicatorRegistry::find(config.indicatorId);
        if (!definition) {
            result.status = IndicatorResultStatus::InvalidInput;
            result.message = QStringLiteral("Unknown indicator id");
            return result;
        }
        const auto configErrors = TechnicalIndicatorContracts::validateConfig(*definition, config);
        if (!configErrors.isEmpty()) {
            result.status = IndicatorResultStatus::InvalidParameters;
            result.message = configErrors.join(QStringLiteral("; "));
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

        const int period = config.parameters.value(
            QStringLiteral("period"), definition->parameters.first().defaultValue).toInt();
        QVector<std::optional<double>> values;
        if (config.indicatorId == QStringLiteral("sma") ||
            config.indicatorId == QStringLiteral("ema")) {
            const auto movingAverage = config.indicatorId == QStringLiteral("sma")
                ? MarketMovingAverages::sma(bars, period)
                : MarketMovingAverages::ema(bars, period);
            if (movingAverage) {
                values.reserve(movingAverage->points.size());
                for (const auto& point : movingAverage->points) values.append(point.value);
            }
        } else if (config.indicatorId == QStringLiteral("wma")) {
            values = weightedAverage(closeValues(bars), period);
        } else if (config.indicatorId == QStringLiteral("hma")) {
            values = hullAverage(closeValues(bars), period);
        } else if (config.indicatorId == QStringLiteral("vwma")) {
            values = volumeWeightedAverage(bars, period);
        }

        IndicatorOutputSeries output;
        output.outputId = definition->outputs.first().id;
        output.label = definition->outputs.first().label;
        output.unit = definition->outputs.first().unit;
        output.style = definition->outputs.first().style;
        output.points.reserve(bars.size());
        qsizetype validCount = 0;
        qsizetype firstValid = -1;
        qsizetype lastValid = -1;
        for (qsizetype i = 0; i < bars.size(); ++i) {
            const std::optional<double> value = i < values.size() ? values.at(i) : std::nullopt;
            output.points.append({bars.at(i).timestamp, value});
            if (value && std::isfinite(*value)) {
                ++validCount;
                if (firstValid < 0) firstValid = i;
                lastValid = i;
            }
        }
        result.outputs.append(std::move(output));
        if (validCount == 0) {
            result.status = IndicatorResultStatus::InsufficientHistory;
            result.message = QStringLiteral("Insufficient valid history for this indicator");
        } else {
            bool hasInternalGap = false;
            for (qsizetype i = firstValid; i <= lastValid; ++i) {
                if (!result.outputs.first().points.at(i).value) {
                    hasInternalGap = true;
                    break;
                }
            }
            result.status = hasInternalGap ? IndicatorResultStatus::PartialData
                                           : IndicatorResultStatus::Ready;
            if (hasInternalGap)
                result.message = QStringLiteral("Some values are unavailable because input data contains gaps");
        }
        return result;
    }

private:
    [[nodiscard]] static QVector<std::optional<double>> closeValues(
        const QVector<oqt::data::CanonicalMarketBar>& bars) {
        QVector<std::optional<double>> values;
        values.reserve(bars.size());
        for (const auto& bar : bars) {
            if (std::isfinite(bar.close)) values.append(bar.close);
            else values.append(std::nullopt);
        }
        return values;
    }

    [[nodiscard]] static QVector<std::optional<double>> weightedAverage(
        const QVector<std::optional<double>>& input, int period) {
        QVector<std::optional<double>> output(input.size());
        const long double denominator = static_cast<long double>(period) * (period + 1) / 2.0L;
        for (qsizetype end = period - 1; end < input.size(); ++end) {
            long double weightedSum = 0.0L;
            bool complete = true;
            for (int offset = 0; offset < period; ++offset) {
                const auto& value = input.at(end - period + 1 + offset);
                if (!value || !std::isfinite(*value)) {
                    complete = false;
                    break;
                }
                weightedSum += static_cast<long double>(*value) * (offset + 1);
            }
            if (complete) {
                const double value = static_cast<double>(weightedSum / denominator);
                if (std::isfinite(value)) output[end] = value;
            }
        }
        return output;
    }

    [[nodiscard]] static QVector<std::optional<double>> hullAverage(
        const QVector<std::optional<double>>& input, int period) {
        const int halfPeriod = qMax(1, period / 2);
        const int smoothingPeriod = qMax(1, static_cast<int>(std::sqrt(period)));
        const auto half = weightedAverage(input, halfPeriod);
        const auto full = weightedAverage(input, period);
        QVector<std::optional<double>> difference(input.size());
        for (qsizetype i = 0; i < input.size(); ++i) {
            if (half.at(i) && full.at(i)) {
                const double value = 2.0 * *half.at(i) - *full.at(i);
                if (std::isfinite(value)) difference[i] = value;
            }
        }
        return weightedAverage(difference, smoothingPeriod);
    }

    [[nodiscard]] static QVector<std::optional<double>> volumeWeightedAverage(
        const QVector<oqt::data::CanonicalMarketBar>& bars, int period) {
        QVector<std::optional<double>> output(bars.size());
        std::deque<double> weightedValues;
        std::deque<double> volumes;
        long double weightedSum = 0.0L;
        long double volumeSum = 0.0L;
        for (qsizetype i = 0; i < bars.size(); ++i) {
            const auto& bar = bars.at(i);
            if (!std::isfinite(bar.close) || !bar.volume ||
                !std::isfinite(*bar.volume) || *bar.volume < 0.0) {
                weightedValues.clear();
                volumes.clear();
                weightedSum = 0.0L;
                volumeSum = 0.0L;
                continue;
            }
            const long double weighted = static_cast<long double>(bar.close) * *bar.volume;
            if (!std::isfinite(static_cast<double>(weighted))) {
                weightedValues.clear();
                volumes.clear();
                weightedSum = 0.0L;
                volumeSum = 0.0L;
                continue;
            }
            weightedValues.push_back(static_cast<double>(weighted));
            volumes.push_back(*bar.volume);
            weightedSum += weighted;
            volumeSum += *bar.volume;
            if (weightedValues.size() > static_cast<size_t>(period)) {
                weightedSum -= weightedValues.front();
                volumeSum -= volumes.front();
                weightedValues.pop_front();
                volumes.pop_front();
            }
            if (weightedValues.size() == static_cast<size_t>(period) && volumeSum > 0.0L) {
                const double value = static_cast<double>(weightedSum / volumeSum);
                if (std::isfinite(value)) output[i] = value;
            }
        }
        return output;
    }
};

} // namespace oqt::application
