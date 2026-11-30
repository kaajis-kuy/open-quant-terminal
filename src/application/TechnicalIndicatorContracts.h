#pragma once

#include "core/data/MarketData.h"

#include <QDateTime>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVariant>
#include <QVector>

#include <cmath>
#include <optional>

namespace oqt::application {

enum class IndicatorCategory {
    Trend,
    Momentum,
    Volatility,
    Volume,
    PriceChannel
};

enum class IndicatorPaneKind {
    Price,
    Oscillator,
    Volatility,
    Volume
};

enum class IndicatorScaleKind {
    Price,
    Independent,
    Volume,
    Percent,
    FixedRange
};

enum class IndicatorSeriesStyle {
    Line,
    Histogram,
    Area,
    StepLine,
    Points
};

enum class IndicatorParameterType {
    Integer,
    Number,
    Boolean,
    Choice
};

struct IndicatorParameterDefinition {
    QString id;
    QString label;
    IndicatorParameterType type = IndicatorParameterType::Integer;
    QVariant defaultValue;
    std::optional<double> minimum;
    std::optional<double> maximum;
    QStringList choices;
};

struct IndicatorOutputDefinition {
    QString id;
    QString label;
    QString unit;
    IndicatorSeriesStyle style = IndicatorSeriesStyle::Line;
};

struct IndicatorDefinition {
    QString id;
    QString name;
    IndicatorCategory category = IndicatorCategory::Trend;
    IndicatorPaneKind defaultPane = IndicatorPaneKind::Price;
    IndicatorScaleKind scale = IndicatorScaleKind::Price;
    QVector<IndicatorParameterDefinition> parameters;
    QVector<IndicatorOutputDefinition> outputs;
    QString formulaVersion;
};

struct IndicatorInstanceConfig {
    QString instanceId;
    QString indicatorId;
    bool enabled = true;
    QMap<QString, QVariant> parameters;
};

struct IndicatorPoint {
    QDateTime timestamp;
    std::optional<double> value;
};

struct IndicatorOutputSeries {
    QString outputId;
    QString label;
    QString unit;
    IndicatorSeriesStyle style = IndicatorSeriesStyle::Line;
    QVector<IndicatorPoint> points;
};

enum class IndicatorResultStatus {
    Ready,
    InsufficientHistory,
    PartialData,
    InvalidParameters,
    InvalidInput,
    CalculationFailed
};

struct IndicatorResult {
    QString instanceId;
    QString indicatorId;
    QMap<QString, QVariant> parameters;
    IndicatorResultStatus status = IndicatorResultStatus::Ready;
    QString message;
    QVector<IndicatorOutputSeries> outputs;
};

struct ChartPane {
    QString id;
    QString title;
    IndicatorPaneKind kind = IndicatorPaneKind::Price;
    IndicatorScaleKind scale = IndicatorScaleKind::Independent;
    bool visible = true;
    QVector<IndicatorOutputSeries> series;
};

struct ChartModel {
    QVector<oqt::data::CanonicalMarketBar> bars;
    ChartPane pricePane{QStringLiteral("price"), QStringLiteral("Price"),
                        IndicatorPaneKind::Price, IndicatorScaleKind::Price};
    QVector<ChartPane> indicatorPanes;
    ChartPane volumePane{QStringLiteral("volume"), QStringLiteral("Volume"),
                         IndicatorPaneKind::Volume, IndicatorScaleKind::Volume};
};

class TechnicalIndicatorContracts final {
public:
    [[nodiscard]] static QStringList validateDefinition(const IndicatorDefinition& definition) {
        QStringList errors;
        if (definition.id.trimmed().isEmpty()) errors << QStringLiteral("Indicator id is required");
        if (definition.name.trimmed().isEmpty()) errors << QStringLiteral("Indicator name is required");
        if (definition.formulaVersion.trimmed().isEmpty())
            errors << QStringLiteral("Formula version is required");
        if (definition.outputs.isEmpty()) errors << QStringLiteral("At least one output is required");

        QMap<QString, bool> parameterIds;
        for (const auto& parameter : definition.parameters) {
            if (parameter.id.trimmed().isEmpty()) {
                errors << QStringLiteral("Parameter id is required");
                continue;
            }
            if (parameterIds.contains(parameter.id))
                errors << QStringLiteral("Duplicate parameter id: %1").arg(parameter.id);
            parameterIds.insert(parameter.id, true);
            if (parameter.minimum && parameter.maximum && *parameter.minimum > *parameter.maximum)
                errors << QStringLiteral("Invalid parameter bounds: %1").arg(parameter.id);
            if (parameter.type == IndicatorParameterType::Choice && parameter.choices.isEmpty())
                errors << QStringLiteral("Choice parameter has no choices: %1").arg(parameter.id);
            if (!parameter.defaultValue.isValid())
                errors << QStringLiteral("Parameter default is missing: %1").arg(parameter.id);
        }

        QMap<QString, bool> outputIds;
        for (const auto& output : definition.outputs) {
            if (output.id.trimmed().isEmpty()) {
                errors << QStringLiteral("Output id is required");
                continue;
            }
            if (outputIds.contains(output.id))
                errors << QStringLiteral("Duplicate output id: %1").arg(output.id);
            outputIds.insert(output.id, true);
        }
        return errors;
    }

    [[nodiscard]] static QStringList validateConfig(
        const IndicatorDefinition& definition, const IndicatorInstanceConfig& config) {
        QStringList errors = validateDefinition(definition);
        if (config.indicatorId != definition.id)
            errors << QStringLiteral("Config indicator id does not match definition");

        QMap<QString, bool> known;
        for (const auto& parameter : definition.parameters) {
            known.insert(parameter.id, true);
            const QVariant value = config.parameters.value(parameter.id, parameter.defaultValue);
            if (!value.isValid()) {
                errors << QStringLiteral("Missing parameter: %1").arg(parameter.id);
                continue;
            }
            bool ok = false;
            double numeric = 0.0;
            if (parameter.type == IndicatorParameterType::Integer ||
                parameter.type == IndicatorParameterType::Number) {
                numeric = value.toDouble(&ok);
                if (!ok || !std::isfinite(numeric)) {
                    errors << QStringLiteral("Parameter must be finite numeric: %1").arg(parameter.id);
                    continue;
                }
                if (parameter.type == IndicatorParameterType::Integer &&
                    std::floor(numeric) != numeric)
                    errors << QStringLiteral("Parameter must be an integer: %1").arg(parameter.id);
                if (parameter.minimum && numeric < *parameter.minimum)
                    errors << QStringLiteral("Parameter below minimum: %1").arg(parameter.id);
                if (parameter.maximum && numeric > *parameter.maximum)
                    errors << QStringLiteral("Parameter above maximum: %1").arg(parameter.id);
            } else if (parameter.type == IndicatorParameterType::Boolean) {
                if (value.metaType().id() != QMetaType::Bool)
                    errors << QStringLiteral("Parameter must be boolean: %1").arg(parameter.id);
            } else if (parameter.type == IndicatorParameterType::Choice) {
                if (!parameter.choices.contains(value.toString()))
                    errors << QStringLiteral("Unsupported choice for parameter: %1").arg(parameter.id);
            }
        }
        for (auto it = config.parameters.cbegin(); it != config.parameters.cend(); ++it) {
            if (!known.contains(it.key()))
                errors << QStringLiteral("Unknown parameter: %1").arg(it.key());
        }
        if (config.instanceId.trimmed().isEmpty())
            errors << QStringLiteral("Indicator instance id is required");
        return errors;
    }

    [[nodiscard]] static QStringList validateOutputSeries(
        const IndicatorOutputSeries& series, const QVector<QDateTime>& timeAxis) {
        QStringList errors;
        if (series.outputId.trimmed().isEmpty())
            errors << QStringLiteral("Output series id is required");
        if (series.points.size() != timeAxis.size()) {
            errors << QStringLiteral("Output length does not match chart time axis");
            return errors;
        }
        for (qsizetype i = 1; i < timeAxis.size(); ++i) {
            if (!timeAxis.at(i - 1).isValid() || !timeAxis.at(i).isValid() ||
                timeAxis.at(i) <= timeAxis.at(i - 1))
                errors << QStringLiteral("Chart time axis must be strictly chronological");
        }
        for (qsizetype i = 0; i < series.points.size(); ++i) {
            const auto& point = series.points.at(i);
            if (!point.timestamp.isValid() || point.timestamp != timeAxis.at(i))
                errors << QStringLiteral("Output timestamp mismatch at index %1").arg(i);
            if (point.value && !std::isfinite(*point.value))
                errors << QStringLiteral("Non-finite output must be represented as unavailable at index %1").arg(i);
        }
        return errors;
    }

    [[nodiscard]] static QStringList validateResult(
        const IndicatorDefinition& definition, const IndicatorResult& result,
        const QVector<QDateTime>& timeAxis) {
        QStringList errors;
        if (result.indicatorId != definition.id)
            errors << QStringLiteral("Result indicator id does not match definition");
        if (result.instanceId.trimmed().isEmpty())
            errors << QStringLiteral("Result instance id is required");
        if (result.outputs.size() != definition.outputs.size())
            errors << QStringLiteral("Result output count does not match definition");
        QMap<QString, bool> seen;
        for (const auto& output : result.outputs) {
            bool declared = false;
            for (const auto& expected : definition.outputs) {
                if (expected.id == output.outputId) { declared = true; break; }
            }
            if (!declared)
                errors << QStringLiteral("Undeclared output id: %1").arg(output.outputId);
            if (seen.contains(output.outputId))
                errors << QStringLiteral("Duplicate result output id: %1").arg(output.outputId);
            seen.insert(output.outputId, true);
            errors.append(validateOutputSeries(output, timeAxis));
        }
        for (const auto& expected : definition.outputs) {
            if (!seen.contains(expected.id))
                errors << QStringLiteral("Missing result output id: %1").arg(expected.id);
        }
        if (result.status == IndicatorResultStatus::Ready && !result.message.isEmpty())
            errors << QStringLiteral("Ready result should not carry an error message");
        return errors;
    }
};

} // namespace oqt::application
