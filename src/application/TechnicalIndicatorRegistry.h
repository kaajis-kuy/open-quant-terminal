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
            macdDefinition(),
            volatilityDefinition(QStringLiteral("true_range"), QStringLiteral("True Range"), 1, 1, IndicatorPaneKind::Volatility),
            volatilityDefinition(QStringLiteral("atr"), QStringLiteral("Average True Range"), 14, 1, IndicatorPaneKind::Volatility),
            volatilityDefinition(QStringLiteral("stddev"), QStringLiteral("Rolling Standard Deviation"), 20, 1, IndicatorPaneKind::Volatility),
            bollingerDefinition(),
            obvDefinition(),
            volumeSmaDefinition(),
            mfiDefinition(),
            donchianDefinition(),
            keltnerDefinition()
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


    [[nodiscard]] static IndicatorDefinition volatilityDefinition(
        QString id, QString name, int defaultPeriod, int minimumPeriod,
        IndicatorPaneKind pane) {
        IndicatorDefinition definition;
        definition.id = std::move(id);
        definition.name = std::move(name);
        definition.category = IndicatorCategory::Volatility;
        definition.defaultPane = pane;
        definition.scale = pane == IndicatorPaneKind::Price
            ? IndicatorScaleKind::Price : IndicatorScaleKind::Independent;
        definition.formulaVersion = definition.id == QStringLiteral("atr")
            ? QStringLiteral("wilder-tr-1")
            : definition.id == QStringLiteral("stddev")
                ? QStringLiteral("population-ddof0-1") : QStringLiteral("ohlc-tr-1");
        if (definition.id != QStringLiteral("true_range"))
            definition.parameters.append({QStringLiteral("period"), QStringLiteral("Period"),
                IndicatorParameterType::Integer, defaultPeriod,
                double(minimumPeriod), 5000.0, {}});
        definition.outputs.append({QStringLiteral("value"), definition.name,
            definition.id == QStringLiteral("true_range") || definition.id == QStringLiteral("atr")
                ? QStringLiteral("price range") : QStringLiteral("price"),
            IndicatorSeriesStyle::Line});
        return definition;
    }

    [[nodiscard]] static IndicatorDefinition bollingerDefinition() {
        IndicatorDefinition definition;
        definition.id = QStringLiteral("bollinger_bands");
        definition.name = QStringLiteral("Bollinger Bands");
        definition.category = IndicatorCategory::Volatility;
        definition.defaultPane = IndicatorPaneKind::Price;
        definition.scale = IndicatorScaleKind::Price;
        definition.formulaVersion = QStringLiteral("sma-population-ddof0-1");
        definition.parameters = {
            {QStringLiteral("period"), QStringLiteral("Period"),
             IndicatorParameterType::Integer, 20, 2.0, 5000.0, {}},
            {QStringLiteral("multiplier"), QStringLiteral("Standard deviation multiplier"),
             IndicatorParameterType::Number, 2.0, 0.1, 10.0, {}}
        };
        definition.outputs = {
            {QStringLiteral("upper"), QStringLiteral("Upper Band"), QStringLiteral("price"), IndicatorSeriesStyle::Line},
            {QStringLiteral("middle"), QStringLiteral("Middle Band"), QStringLiteral("price"), IndicatorSeriesStyle::Line},
            {QStringLiteral("lower"), QStringLiteral("Lower Band"), QStringLiteral("price"), IndicatorSeriesStyle::Line}
        };
        return definition;
    }


    [[nodiscard]] static IndicatorDefinition obvDefinition() {
        IndicatorDefinition definition;
        definition.id = QStringLiteral("obv");
        definition.name = QStringLiteral("On-Balance Volume");
        definition.category = IndicatorCategory::Volume;
        definition.defaultPane = IndicatorPaneKind::Volume;
        definition.scale = IndicatorScaleKind::Volume;
        definition.formulaVersion = QStringLiteral("close-direction-cumulative-volume-1");
        definition.outputs.append({QStringLiteral("obv"), QStringLiteral("OBV"),
            QStringLiteral("volume"), IndicatorSeriesStyle::Line});
        return definition;
    }

    [[nodiscard]] static IndicatorDefinition volumeSmaDefinition() {
        IndicatorDefinition definition;
        definition.id = QStringLiteral("volume_sma");
        definition.name = QStringLiteral("Volume Simple Moving Average");
        definition.category = IndicatorCategory::Volume;
        definition.defaultPane = IndicatorPaneKind::Volume;
        definition.scale = IndicatorScaleKind::Volume;
        definition.formulaVersion = QStringLiteral("rolling-volume-mean-1");
        definition.parameters.append({QStringLiteral("period"), QStringLiteral("Period"),
            IndicatorParameterType::Integer, 20, 1.0, 5000.0, {}});
        definition.outputs.append({QStringLiteral("value"), QStringLiteral("Volume SMA"),
            QStringLiteral("volume"), IndicatorSeriesStyle::Line});
        return definition;
    }

    [[nodiscard]] static IndicatorDefinition mfiDefinition() {
        IndicatorDefinition definition;
        definition.id = QStringLiteral("mfi");
        definition.name = QStringLiteral("Money Flow Index");
        definition.category = IndicatorCategory::Volume;
        definition.defaultPane = IndicatorPaneKind::Oscillator;
        definition.scale = IndicatorScaleKind::FixedRange;
        definition.formulaVersion = QStringLiteral("typical-price-rolling-flow-ratio-1");
        definition.parameters.append({QStringLiteral("period"), QStringLiteral("Period"),
            IndicatorParameterType::Integer, 14, 1.0, 5000.0, {}});
        definition.outputs.append({QStringLiteral("mfi"), QStringLiteral("MFI"),
            QStringLiteral("0-100"), IndicatorSeriesStyle::Line});
        return definition;
    }

    [[nodiscard]] static IndicatorDefinition donchianDefinition() {
        IndicatorDefinition definition;
        definition.id = QStringLiteral("donchian_channel");
        definition.name = QStringLiteral("Donchian Channels");
        definition.category = IndicatorCategory::PriceChannel;
        definition.defaultPane = IndicatorPaneKind::Price;
        definition.scale = IndicatorScaleKind::Price;
        definition.formulaVersion = QStringLiteral("rolling-high-low-midpoint-1");
        definition.parameters.append({QStringLiteral("period"), QStringLiteral("Period"),
            IndicatorParameterType::Integer, 20, 2.0, 5000.0, {}});
        definition.outputs = {
            {QStringLiteral("upper"), QStringLiteral("Donchian Upper"), QStringLiteral("price"), IndicatorSeriesStyle::Line},
            {QStringLiteral("middle"), QStringLiteral("Donchian Middle"), QStringLiteral("price"), IndicatorSeriesStyle::Line},
            {QStringLiteral("lower"), QStringLiteral("Donchian Lower"), QStringLiteral("price"), IndicatorSeriesStyle::Line}
        };
        return definition;
    }

    [[nodiscard]] static IndicatorDefinition keltnerDefinition() {
        IndicatorDefinition definition;
        definition.id = QStringLiteral("keltner_channel");
        definition.name = QStringLiteral("Keltner Channels");
        definition.category = IndicatorCategory::PriceChannel;
        definition.defaultPane = IndicatorPaneKind::Price;
        definition.scale = IndicatorScaleKind::Price;
        definition.formulaVersion = QStringLiteral("ema-sma-seed-wilder-atr-1");
        definition.parameters = {
            {QStringLiteral("period"), QStringLiteral("Period"),
             IndicatorParameterType::Integer, 20, 2.0, 5000.0, {}},
            {QStringLiteral("multiplier"), QStringLiteral("ATR multiplier"),
             IndicatorParameterType::Number, 2.0, 0.1, 10.0, {}}
        };
        definition.outputs = {
            {QStringLiteral("upper"), QStringLiteral("Keltner Upper"), QStringLiteral("price"), IndicatorSeriesStyle::Line},
            {QStringLiteral("middle"), QStringLiteral("Keltner Middle"), QStringLiteral("price"), IndicatorSeriesStyle::Line},
            {QStringLiteral("lower"), QStringLiteral("Keltner Lower"), QStringLiteral("price"), IndicatorSeriesStyle::Line}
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
