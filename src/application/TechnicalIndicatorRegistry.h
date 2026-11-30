#pragma once

#include "application/TechnicalIndicatorContracts.h"

#include <QVector>

#include <utility>

namespace oqt::application {

class TechnicalIndicatorRegistry final {
public:
    [[nodiscard]] static QVector<IndicatorDefinition> definitions() {
        return {
            movingAverage(QStringLiteral("sma"), QStringLiteral("Simple Moving Average"), 20, 1),
            movingAverage(QStringLiteral("ema"), QStringLiteral("Exponential Moving Average"), 50, 1),
            movingAverage(QStringLiteral("wma"), QStringLiteral("Weighted Moving Average"), 20, 1),
            movingAverage(QStringLiteral("hma"), QStringLiteral("Hull Moving Average"), 20, 2),
            movingAverage(QStringLiteral("vwma"), QStringLiteral("Volume Weighted Moving Average"), 20, 1),
            rsiDefinition(),
            macdDefinition()
        };
    }

    [[nodiscard]] static std::optional<IndicatorDefinition> find(const QString& id) {
        const auto catalog = definitions();
        for (const auto& definition : catalog) {
            if (definition.id == id) return definition;
        }
        return std::nullopt;
    }

private:
    [[nodiscard]] static IndicatorDefinition rsiDefinition() {
        IndicatorDefinition definition;
        definition.id = QStringLiteral("rsi");
        definition.name = QStringLiteral("Relative Strength Index");
        definition.category = IndicatorCategory::Momentum;
        definition.defaultPane = IndicatorPaneKind::Oscillator;
        definition.scale = IndicatorScaleKind::FixedRange;
        definition.formulaVersion = QStringLiteral("wilder-1");
        definition.parameters.append({QStringLiteral("period"), QStringLiteral("Period"),
            IndicatorParameterType::Integer, 14, 2.0, 500.0, {}});
        definition.outputs.append({QStringLiteral("rsi"), QStringLiteral("RSI"),
            QStringLiteral("0-100"), IndicatorSeriesStyle::Line});
        return definition;
    }

    [[nodiscard]] static IndicatorDefinition macdDefinition() {
        IndicatorDefinition definition;
        definition.id = QStringLiteral("macd");
        definition.name = QStringLiteral("Moving Average Convergence Divergence");
        definition.category = IndicatorCategory::Momentum;
        definition.defaultPane = IndicatorPaneKind::Oscillator;
        definition.scale = IndicatorScaleKind::Independent;
        definition.formulaVersion = QStringLiteral("ema-sma-seed-1");
        definition.parameters = {
            {QStringLiteral("fast_period"), QStringLiteral("Fast period"),
             IndicatorParameterType::Integer, 12, 2.0, 500.0, {}},
            {QStringLiteral("slow_period"), QStringLiteral("Slow period"),
             IndicatorParameterType::Integer, 26, 2.0, 500.0, {}},
            {QStringLiteral("signal_period"), QStringLiteral("Signal period"),
             IndicatorParameterType::Integer, 9, 1.0, 500.0, {}}
        };
        definition.outputs = {
            {QStringLiteral("macd"), QStringLiteral("MACD"), QStringLiteral("price delta"),
             IndicatorSeriesStyle::Line},
            {QStringLiteral("signal"), QStringLiteral("Signal"), QStringLiteral("price delta"),
             IndicatorSeriesStyle::Line},
            {QStringLiteral("histogram"), QStringLiteral("Histogram"), QStringLiteral("price delta"),
             IndicatorSeriesStyle::Histogram}
        };
        return definition;
    }

    [[nodiscard]] static IndicatorDefinition movingAverage(
        QString id, QString name, int defaultPeriod, int minimumPeriod) {
        IndicatorDefinition definition;
        definition.id = std::move(id);
        definition.name = std::move(name);
        definition.category = IndicatorCategory::Trend;
        definition.defaultPane = IndicatorPaneKind::Price;
        definition.scale = IndicatorScaleKind::Price;
        definition.formulaVersion = QStringLiteral("1");
        definition.parameters.append({
            QStringLiteral("period"), QStringLiteral("Period"),
            IndicatorParameterType::Integer, defaultPeriod,
            double(minimumPeriod), 5000.0, {}
        });
        definition.outputs.append({
            QStringLiteral("value"), definition.name, QStringLiteral("price"),
            IndicatorSeriesStyle::Line
        });
        return definition;
    }
};

} // namespace oqt::application
