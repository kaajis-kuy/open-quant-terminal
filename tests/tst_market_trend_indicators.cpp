#include "application/MarketTrendIndicators.h"

#include <QtTest>
#include <QTimeZone>

#include <cmath>
#include <limits>

using namespace oqt::application;

class MarketTrendIndicatorsTest final : public QObject {
    Q_OBJECT

private:
    static QVector<oqt::data::CanonicalMarketBar> bars(
        const QVector<double>& closes, const QVector<double>& volumes = {}) {
        QVector<oqt::data::CanonicalMarketBar> result;
        for (qsizetype i = 0; i < closes.size(); ++i) {
            oqt::data::CanonicalMarketBar bar;
            bar.timestamp = QDateTime::fromSecsSinceEpoch(i + 100, QTimeZone::UTC);
            bar.open = closes.at(i);
            bar.high = closes.at(i);
            bar.low = closes.at(i);
            bar.close = closes.at(i);
            if (i < volumes.size()) bar.volume = volumes.at(i);
            result.append(bar);
        }
        return result;
    }

    static IndicatorResult calculate(const QString& id, int period,
        const QVector<oqt::data::CanonicalMarketBar>& input) {
        IndicatorInstanceConfig config;
        config.instanceId = id + QStringLiteral("-test");
        config.indicatorId = id;
        config.parameters.insert(QStringLiteral("period"), period);
        return MarketTrendIndicators::calculate(input, config);
    }

private slots:
    void registryExposesCurrentIndicatorFamily() {
        const auto definitions = TechnicalIndicatorRegistry::definitions();
        QCOMPARE(definitions.size(), 14);
        QVERIFY(TechnicalIndicatorRegistry::find(QStringLiteral("obv")));
        QVERIFY(TechnicalIndicatorRegistry::find(QStringLiteral("volume_sma")));
        QVERIFY(TechnicalIndicatorRegistry::find(QStringLiteral("mfi")));
        QVERIFY(TechnicalIndicatorRegistry::find(QStringLiteral("sma")));
        QVERIFY(TechnicalIndicatorRegistry::find(QStringLiteral("ema")));
        QVERIFY(TechnicalIndicatorRegistry::find(QStringLiteral("wma")));
        QVERIFY(TechnicalIndicatorRegistry::find(QStringLiteral("hma")));
        QVERIFY(TechnicalIndicatorRegistry::find(QStringLiteral("vwma")));
        QVERIFY(TechnicalIndicatorRegistry::find(QStringLiteral("rsi")));
        QVERIFY(TechnicalIndicatorRegistry::find(QStringLiteral("macd")));
        QVERIFY(TechnicalIndicatorRegistry::find(QStringLiteral("true_range")));
        QVERIFY(TechnicalIndicatorRegistry::find(QStringLiteral("atr")));
        QVERIFY(TechnicalIndicatorRegistry::find(QStringLiteral("stddev")));
        QVERIFY(TechnicalIndicatorRegistry::find(QStringLiteral("bollinger_bands")));
    }

    void wmaUsesLinearWeightsAndWarmup() {
        const auto result = calculate(QStringLiteral("wma"), 2, bars({1, 2, 3, 4}));
        QVERIFY(result.status == IndicatorResultStatus::Ready);
        QCOMPARE(result.outputs.size(), 1);
        QVERIFY(!result.outputs[0].points[0].value);
        QVERIFY(qAbs(*result.outputs[0].points[1].value - (5.0 / 3.0)) < 1e-12);
        QVERIFY(qAbs(*result.outputs[0].points[3].value - (11.0 / 3.0)) < 1e-12);
    }

    void hmaUsesNestedWeightedAverages() {
        const auto result = calculate(QStringLiteral("hma"), 4, bars({1, 2, 3, 4, 5, 6}));
        QVERIFY(result.status == IndicatorResultStatus::Ready);
        QVERIFY(!result.outputs[0].points[3].value);
        QVERIFY(qAbs(*result.outputs[0].points[4].value - 5.0) < 1e-12);
        QVERIFY(qAbs(*result.outputs[0].points[5].value - 6.0) < 1e-12);
    }

    void vwmaUsesVolumeWeights() {
        const auto result = calculate(QStringLiteral("vwma"), 2, bars({10, 20, 30}, {1, 2, 3}));
        QVERIFY(result.status == IndicatorResultStatus::Ready);
        QVERIFY(!result.outputs[0].points[0].value);
        QVERIFY(qAbs(*result.outputs[0].points[1].value - (50.0 / 3.0)) < 1e-12);
        QCOMPARE(*result.outputs[0].points[2].value, 26.0);
    }

    void volumeGapRestartsVwmaWarmup() {
        auto input = bars({10, 20, 30, 40, 50}, {1, 2, 0, 4, 5});
        input[2].volume.reset();
        const auto result = calculate(QStringLiteral("vwma"), 2, input);
        QVERIFY(!result.outputs[0].points[2].value);
        QVERIFY(!result.outputs[0].points[3].value);
        QVERIFY(result.outputs[0].points[4].value);
        QCOMPARE(*result.outputs[0].points[4].value, (40.0 * 4.0 + 50.0 * 5.0) / 9.0);
    }

    void invalidPeriodsAreRejected() {
        const auto result = calculate(QStringLiteral("hma"), 1, bars({1, 2, 3}));
        QVERIFY(result.status == IndicatorResultStatus::InvalidParameters);
        QVERIFY(!result.message.isEmpty());
    }

    void movingAverageResultsAreTimestampAligned() {
        const auto input = bars({1, 2, 3, 4});
        const auto result = calculate(QStringLiteral("sma"), 2, input);
        QCOMPARE(result.outputs[0].points.size(), input.size());
        for (qsizetype i = 0; i < input.size(); ++i)
            QCOMPARE(result.outputs[0].points[i].timestamp, input[i].timestamp);
    }
};

QTEST_APPLESS_MAIN(MarketTrendIndicatorsTest)

#include "tst_market_trend_indicators.moc"
