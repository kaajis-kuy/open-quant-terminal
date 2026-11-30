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
            movingAverage(QStringLiteral("vwma"), QStringLiteral("Volume Weighted Moving Average"), 20, 1)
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
