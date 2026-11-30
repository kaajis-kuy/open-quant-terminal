#include "application/MarketTechnicalIndicators.h"

#include <QtTest>
#include <QTimeZone>

class MarketTechnicalIndicatorsTest final : public QObject {
    Q_OBJECT
private:
    static QVector<oqt::data::CanonicalMarketBar> bars() {
        QVector<oqt::data::CanonicalMarketBar> result;
        for (int i = 0; i < 80; ++i) {
            oqt::data::CanonicalMarketBar bar;
            bar.timestamp = QDateTime::fromSecsSinceEpoch(1700000000 + i * 60, QTimeZone::UTC);
            bar.open = bar.high = bar.low = bar.close = 100.0 + i * 0.5 + (i % 4) * 0.2;
            bar.volume = 1000.0 + i * 10.0;
            result.append(bar);
        }
        return result;
    }
private slots:
    void dispatchesTrendAndMomentumDefinitions() {
        const auto input = bars();
        oqt::application::IndicatorInstanceConfig sma;
        sma.instanceId = QStringLiteral("sma-1");
        sma.indicatorId = QStringLiteral("sma");
        sma.parameters.insert(QStringLiteral("period"), 5);
        oqt::application::IndicatorInstanceConfig rsi;
        rsi.instanceId = QStringLiteral("rsi-1");
        rsi.indicatorId = QStringLiteral("rsi");
        rsi.parameters.insert(QStringLiteral("period"), 14);
        oqt::application::IndicatorInstanceConfig macd;
        macd.instanceId = QStringLiteral("macd-1");
        macd.indicatorId = QStringLiteral("macd");

        const auto results = oqt::application::MarketTechnicalIndicators::calculateMany(
            input, {sma, rsi, macd});
        QCOMPARE(results.size(), 3);
        QVERIFY(results.at(0).status == oqt::application::IndicatorResultStatus::Ready);
        QCOMPARE(results.at(0).outputs.size(), 1);
        QVERIFY(results.at(1).status == oqt::application::IndicatorResultStatus::Ready);
        QCOMPARE(results.at(1).outputs.size(), 1);
        QVERIFY(results.at(2).status == oqt::application::IndicatorResultStatus::Ready);
        QCOMPARE(results.at(2).outputs.size(), 3);
    }


    void dispatchesVolumeIndicators() {
        const auto input = bars();
        QVector<oqt::application::IndicatorInstanceConfig> configs;
        for (const QString& id : {QStringLiteral("obv"), QStringLiteral("volume_sma"), QStringLiteral("mfi")}) {
            oqt::application::IndicatorInstanceConfig config;
            config.instanceId = id + QStringLiteral("-instance");
            config.indicatorId = id;
            if (id != QStringLiteral("obv"))
                config.parameters.insert(QStringLiteral("period"), 5);
            configs.append(config);
        }
        const auto results = oqt::application::MarketTechnicalIndicators::calculateMany(input, configs);
        QCOMPARE(results.size(), 3);
        for (const auto& result : results) {
            QCOMPARE(result.status, oqt::application::IndicatorResultStatus::Ready);
            QCOMPARE(result.outputs.size(), 1);
            QCOMPARE(result.outputs.first().points.size(), input.size());
        }
    }

    void disabledInstancesAreNotCalculated() {
        auto config = oqt::application::IndicatorInstanceConfig{
            QStringLiteral("disabled"), QStringLiteral("rsi"), false, {}};
        const auto results = oqt::application::MarketTechnicalIndicators::calculateMany(
            bars(), {config});
        QVERIFY(results.isEmpty());
    }

    void unknownIndicatorReturnsExplicitStatus() {
        oqt::application::IndicatorInstanceConfig config;
        config.instanceId = QStringLiteral("unknown");
        config.indicatorId = QStringLiteral("not-registered");
        const auto result = oqt::application::MarketTechnicalIndicators::calculate(bars(), config);
        QVERIFY(result.status == oqt::application::IndicatorResultStatus::InvalidInput);
        QVERIFY(!result.message.isEmpty());
    }
};
QTEST_APPLESS_MAIN(MarketTechnicalIndicatorsTest)
#include "tst_market_technical_indicators.moc"
