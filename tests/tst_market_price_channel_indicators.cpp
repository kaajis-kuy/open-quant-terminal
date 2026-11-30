#include <QtTest>
#include <QTimeZone>

#include "application/MarketTechnicalIndicators.h"

using namespace oqt::application;

class MarketPriceChannelIndicatorsTest final : public QObject {
    Q_OBJECT
private:
    static QVector<oqt::data::CanonicalMarketBar> bars() {
        QVector<oqt::data::CanonicalMarketBar> result;
        const QVector<double> closes{10, 11, 12, 11, 13, 14, 15, 14};
        for (qsizetype i = 0; i < closes.size(); ++i) {
            oqt::data::CanonicalMarketBar bar;
            bar.timestamp = QDateTime::fromSecsSinceEpoch(1700000000 + i * 60, QTimeZone::UTC);
            bar.open = closes.at(i);
            bar.high = closes.at(i) + 1.0;
            bar.low = closes.at(i) - 1.0;
            bar.close = closes.at(i);
            result.append(bar);
        }
        return result;
    }
    static IndicatorResult calculate(const QString& id, int period,
                                     double multiplier = 2.0,
                                     QVector<oqt::data::CanonicalMarketBar> input = bars()) {
        IndicatorInstanceConfig config;
        config.instanceId = id + QStringLiteral("-test");
        config.indicatorId = id;
        config.parameters.insert(QStringLiteral("period"), period);
        if (id == QStringLiteral("keltner_channel"))
            config.parameters.insert(QStringLiteral("multiplier"), multiplier);
        return MarketTechnicalIndicators::calculate(input, config);
    }
private slots:
    void registryContainsBothPriceChannels() {
        for (const auto& id : {QStringLiteral("donchian_channel"), QStringLiteral("keltner_channel")}) {
            const auto definition = TechnicalIndicatorRegistry::find(id);
            QVERIFY(definition.has_value());
            QCOMPARE(definition->category, IndicatorCategory::PriceChannel);
            QCOMPARE(definition->defaultPane, IndicatorPaneKind::Price);
            QCOMPARE(definition->outputs.size(), 3);
        }
    }
    void donchianUsesRollingHighLowAndMidpoint() {
        const auto result = calculate(QStringLiteral("donchian_channel"), 3);
        QCOMPARE(result.status, IndicatorResultStatus::Ready);
        QCOMPARE(result.outputs.size(), 3);
        for (const auto& output : result.outputs) QCOMPARE(output.points.size(), 8);
        QVERIFY(!result.outputs.at(0).points.at(1).value);
        QCOMPARE(*result.outputs.at(0).points.at(2).value, 13.0);
        QCOMPARE(*result.outputs.at(2).points.at(2).value, 9.0);
        QCOMPARE(*result.outputs.at(1).points.at(2).value, 11.0);
    }
    void donchianResetsAfterMalformedOhlc() {
        auto input = bars();
        input[3].high = input[3].low - 1.0;
        const auto result = calculate(QStringLiteral("donchian_channel"), 2, 2.0, input);
        QVERIFY(!result.outputs.at(0).points.at(3).value);
        QVERIFY(!result.outputs.at(0).points.at(4).value);
        QVERIFY(result.outputs.at(0).points.at(5).value);
    }
    void keltnerUsesEmaSmaSeedAndWilderAtr() {
        const auto result = calculate(QStringLiteral("keltner_channel"), 2, 1.5);
        QCOMPARE(result.status, IndicatorResultStatus::Ready);
        QCOMPARE(result.outputs.size(), 3);
        for (const auto& output : result.outputs) QCOMPARE(output.points.size(), 8);
        QVERIFY(!result.outputs.at(1).points.at(0).value);
        QVERIFY(result.outputs.at(1).points.at(1).value);
        QVERIFY(*result.outputs.at(0).points.at(1).value > *result.outputs.at(1).points.at(1).value);
        QVERIFY(*result.outputs.at(2).points.at(1).value < *result.outputs.at(1).points.at(1).value);
    }
    void keltnerGapBreaksBothEmaAndAtrRuns() {
        auto input = bars();
        input[3].low = input[3].high + 1.0;
        const auto result = calculate(QStringLiteral("keltner_channel"), 2, 2.0, input);
        QVERIFY(!result.outputs.at(1).points.at(3).value);
        QVERIFY(!result.outputs.at(1).points.at(4).value);
        QVERIFY(result.outputs.at(1).points.at(5).value);
    }
    void invalidParametersAreRejected() {
        const auto result = calculate(QStringLiteral("donchian_channel"), 1);
        QCOMPARE(result.status, IndicatorResultStatus::InvalidParameters);
    }
};

QTEST_APPLESS_MAIN(MarketPriceChannelIndicatorsTest)
#include "tst_market_price_channel_indicators.moc"
