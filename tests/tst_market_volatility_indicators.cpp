#include <QtTest>
#include <utility>
#include "application/MarketVolatilityIndicators.h"
#include "application/MarketTechnicalIndicators.h"

using namespace oqt::application;

class MarketVolatilityIndicatorsTest final : public QObject {
    Q_OBJECT
private:
    static QVector<oqt::data::CanonicalMarketBar> bars(
        const QVector<double>& highs, const QVector<double>& lows,
        const QVector<double>& closes) {
        QVector<oqt::data::CanonicalMarketBar> result;
        for (qsizetype i = 0; i < closes.size(); ++i) {
            oqt::data::CanonicalMarketBar bar;
            bar.timestamp = QDateTime::fromSecsSinceEpoch(1700000000 + i * 60, Qt::UTC);
            bar.open = closes.at(i);
            bar.high = highs.at(i);
            bar.low = lows.at(i);
            bar.close = closes.at(i);
            result.append(bar);
        }
        return result;
    }
    static IndicatorResult calculate(const QVector<oqt::data::CanonicalMarketBar>& input,
                                      const QString& id, QMap<QString, QVariant> params = {}) {
        IndicatorInstanceConfig config;
        config.instanceId = id + QStringLiteral("-test");
        config.indicatorId = id;
        config.parameters = std::move(params);
        return MarketTechnicalIndicators::calculate(input, config);
    }
private slots:
    void registryContainsFourVolatilityIndicators() {
        for (const auto& id : {QStringLiteral("true_range"), QStringLiteral("atr"),
                               QStringLiteral("stddev"), QStringLiteral("bollinger_bands")}) {
            const auto definition = TechnicalIndicatorRegistry::find(id);
            QVERIFY(definition.has_value());
            QCOMPARE(definition->category, IndicatorCategory::Volatility);
        }
    }
    void trueRangeUsesPreviousCloseForGaps() {
        const auto input = bars({10, 15, 13}, {8, 11, 9}, {9, 13, 10});
        const auto result = calculate(input, QStringLiteral("true_range"));
        QCOMPARE(result.status, IndicatorResultStatus::Ready);
        const auto& points = result.outputs.first().points;
        QCOMPARE(*points.at(0).value, 2.0);
        QCOMPARE(*points.at(1).value, 6.0);
        QCOMPARE(*points.at(2).value, 4.0);
    }
    void atrUsesWilderSeedAndRecurrence() {
        const auto input = bars({10, 12, 14, 13}, {8, 10, 12, 11}, {9, 11, 13, 12});
        const auto result = calculate(input, QStringLiteral("atr"),
                                      {{QStringLiteral("period"), 2}});
        QCOMPARE(result.status, IndicatorResultStatus::Ready);
        const auto& points = result.outputs.first().points;
        QVERIFY(!points.at(0).value);
        QCOMPARE(*points.at(1).value, 2.5);
        QVERIFY(qAbs(*points.at(2).value - 2.75) < 1e-12);
        QVERIFY(qAbs(*points.at(3).value - 2.375) < 1e-12);
    }
    void standardDeviationUsesPopulationConvention() {
        const auto input = bars({1, 2, 3}, {1, 2, 3}, {1, 2, 3});
        const auto result = calculate(input, QStringLiteral("stddev"),
                                      {{QStringLiteral("period"), 2}});
        QCOMPARE(result.status, IndicatorResultStatus::Ready);
        const auto& points = result.outputs.first().points;
        QVERIFY(!points.at(0).value);
        QVERIFY(points.at(1).value);
        QVERIFY(qAbs(*points.at(1).value - 0.5) < 1e-12);
        QVERIFY(qAbs(*points.at(2).value - 0.5) < 1e-12);
    }
    void bollingerBandsAreThreeAlignedOutputs() {
        const auto input = bars({10, 11, 12, 13}, {10, 11, 12, 13}, {10, 11, 12, 13});
        const auto result = calculate(input, QStringLiteral("bollinger_bands"),
            {{QStringLiteral("period"), 2}, {QStringLiteral("multiplier"), 2.0}});
        QCOMPARE(result.status, IndicatorResultStatus::Ready);
        QCOMPARE(result.outputs.size(), 3);
        for (const auto& output : result.outputs)
            QCOMPARE(output.points.size(), input.size());
        QCOMPARE(*result.outputs.at(1).points.at(1).value, 10.5);
        QVERIFY(*result.outputs.at(0).points.at(1).value > 10.5);
        QVERIFY(*result.outputs.at(2).points.at(1).value < 10.5);
    }
    void malformedOhlcBreaksTrueRangeAndAtrRuns() {
        auto input = bars({10, 12, 14, 13}, {8, 10, 12, 11}, {9, 11, 13, 12});
        input[2].high = 1.0; // high below low/open/close
        const auto tr = calculate(input, QStringLiteral("true_range"));
        QVERIFY(!tr.outputs.first().points.at(2).value);
        const auto atr = calculate(input, QStringLiteral("atr"),
                                   {{QStringLiteral("period"), 2}});
        QVERIFY(!atr.outputs.first().points.at(3).value);
    }
    void invalidParametersAreRejected() {
        const auto input = bars({10, 11}, {9, 10}, {9.5, 10.5});
        const auto result = calculate(input, QStringLiteral("bollinger_bands"),
            {{QStringLiteral("period"), 1}, {QStringLiteral("multiplier"), 2.0}});
        QCOMPARE(result.status, IndicatorResultStatus::InvalidParameters);
    }
};
QTEST_APPLESS_MAIN(MarketVolatilityIndicatorsTest)
#include "tst_market_volatility_indicators.moc"
