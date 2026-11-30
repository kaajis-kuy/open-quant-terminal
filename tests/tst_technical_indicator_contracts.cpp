#include "application/TechnicalIndicatorContracts.h"

#include <QtTest>
#include <QTimeZone>
#include <limits>

using namespace oqt::application;

class TechnicalIndicatorContractsTest final : public QObject {
    Q_OBJECT

private:
    static IndicatorDefinition macdDefinition() {
        IndicatorDefinition definition;
        definition.id = QStringLiteral("macd");
        definition.name = QStringLiteral("Moving Average Convergence Divergence");
        definition.category = IndicatorCategory::Momentum;
        definition.defaultPane = IndicatorPaneKind::Oscillator;
        definition.scale = IndicatorScaleKind::Independent;
        definition.formulaVersion = QStringLiteral("1");
        definition.parameters.append({
            QStringLiteral("fast"), QStringLiteral("Fast period"),
            IndicatorParameterType::Integer, 12, 1.0, 5000.0, {}
        });
        definition.parameters.append({
            QStringLiteral("slow"), QStringLiteral("Slow period"),
            IndicatorParameterType::Integer, 26, 1.0, 5000.0, {}
        });
        definition.parameters.append({
            QStringLiteral("signal"), QStringLiteral("Signal period"),
            IndicatorParameterType::Integer, 9, 1.0, 5000.0, {}
        });
        definition.outputs = {
            {QStringLiteral("macd"), QStringLiteral("MACD"), QStringLiteral("value"), IndicatorSeriesStyle::Line},
            {QStringLiteral("signal"), QStringLiteral("Signal"), QStringLiteral("value"), IndicatorSeriesStyle::Line},
            {QStringLiteral("histogram"), QStringLiteral("Histogram"), QStringLiteral("value"), IndicatorSeriesStyle::Histogram}
        };
        return definition;
    }

    static QVector<QDateTime> axis() {
        return {
            QDateTime::fromSecsSinceEpoch(100, QTimeZone::UTC),
            QDateTime::fromSecsSinceEpoch(200, QTimeZone::UTC),
            QDateTime::fromSecsSinceEpoch(300, QTimeZone::UTC)
        };
    }

    static IndicatorOutputSeries series(const QString& id, const QVector<QDateTime>& timestamps) {
        IndicatorOutputSeries result;
        result.outputId = id;
        result.label = id;
        for (qsizetype i = 0; i < timestamps.size(); ++i)
            result.points.append({timestamps.at(i), double(i + 1)});
        return result;
    }

private slots:
    void acceptsValidMultiOutputDefinition() {
        const auto definition = macdDefinition();
        QVERIFY(TechnicalIndicatorContracts::validateDefinition(definition).isEmpty());
        QCOMPARE(definition.outputs.size(), 3);
    }

    void rejectsDuplicateOutputIds() {
        auto definition = macdDefinition();
        definition.outputs[1].id = definition.outputs[0].id;
        const auto errors = TechnicalIndicatorContracts::validateDefinition(definition);
        QVERIFY(!errors.isEmpty());
        QVERIFY(errors.join(QLatin1Char(' ')).contains(QStringLiteral("Duplicate output id")));
    }

    void appliesDefaultsAndValidatesNumericParameters() {
        const auto definition = macdDefinition();
        IndicatorInstanceConfig config;
        config.instanceId = QStringLiteral("macd-main");
        config.indicatorId = definition.id;
        QVERIFY(TechnicalIndicatorContracts::validateConfig(definition, config).isEmpty());

        config.parameters.insert(QStringLiteral("fast"), 0);
        QVERIFY(!TechnicalIndicatorContracts::validateConfig(definition, config).isEmpty());
    }

    void rejectsFractionalIntegerAndUnknownParameters() {
        const auto definition = macdDefinition();
        IndicatorInstanceConfig config;
        config.instanceId = QStringLiteral("macd-main");
        config.indicatorId = definition.id;
        config.parameters.insert(QStringLiteral("fast"), 12.5);
        config.parameters.insert(QStringLiteral("mystery"), 1);
        const auto errors = TechnicalIndicatorContracts::validateConfig(definition, config);
        QVERIFY(errors.join(QLatin1Char(' ')).contains(QStringLiteral("integer")));
        QVERIFY(errors.join(QLatin1Char(' ')).contains(QStringLiteral("Unknown parameter")));
    }

    void validatesTimestampAlignedOutputSeries() {
        const auto timestamps = axis();
        const auto output = series(QStringLiteral("macd"), timestamps);
        QVERIFY(TechnicalIndicatorContracts::validateOutputSeries(output, timestamps).isEmpty());

        auto misaligned = output;
        misaligned.points[1].timestamp = timestamps[0];
        QVERIFY(!TechnicalIndicatorContracts::validateOutputSeries(misaligned, timestamps).isEmpty());
    }

    void rejectsNonFiniteValuesUnlessMarkedUnavailable() {
        const auto timestamps = axis();
        auto output = series(QStringLiteral("macd"), timestamps);
        output.points[1].value = std::numeric_limits<double>::infinity();
        QVERIFY(!TechnicalIndicatorContracts::validateOutputSeries(output, timestamps).isEmpty());
        output.points[1].value.reset();
        QVERIFY(TechnicalIndicatorContracts::validateOutputSeries(output, timestamps).isEmpty());
    }

    void validatesMultiOutputResultAsOneIndicator() {
        const auto definition = macdDefinition();
        const auto timestamps = axis();
        IndicatorResult result;
        result.instanceId = QStringLiteral("macd-main");
        result.indicatorId = definition.id;
        result.outputs = {
            series(QStringLiteral("macd"), timestamps),
            series(QStringLiteral("signal"), timestamps),
            series(QStringLiteral("histogram"), timestamps)
        };
        QVERIFY(TechnicalIndicatorContracts::validateResult(definition, result, timestamps).isEmpty());
        result.outputs.removeLast();
        QVERIFY(!TechnicalIndicatorContracts::validateResult(definition, result, timestamps).isEmpty());
    }

    void chartModelStartsWithDistinctPriceAndVolumePanes() {
        ChartModel model;
        QVERIFY(model.pricePane.kind == IndicatorPaneKind::Price);
        QVERIFY(model.pricePane.scale == IndicatorScaleKind::Price);
        QVERIFY(model.volumePane.kind == IndicatorPaneKind::Volume);
        QVERIFY(model.volumePane.scale == IndicatorScaleKind::Volume);
        QVERIFY(model.indicatorPanes.isEmpty());
    }
};

QTEST_APPLESS_MAIN(TechnicalIndicatorContractsTest)

#include "tst_technical_indicator_contracts.moc"
