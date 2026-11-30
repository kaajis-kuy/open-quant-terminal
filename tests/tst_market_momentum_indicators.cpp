#include <QtTest>

#include "application/MarketMomentumIndicators.h"

using namespace oqt::application;

class MarketMomentumIndicatorsTest final : public QObject {
    Q_OBJECT
private:
    static QVector<oqt::data::CanonicalMarketBar> bars(const QVector<double>& closes) {
        QVector<oqt::data::CanonicalMarketBar> result;
        for (qsizetype i = 0; i < closes.size(); ++i) {
            oqt::data::CanonicalMarketBar bar;
            bar.timestamp = QDateTime::fromSecsSinceEpoch(1700000000 + i * 60, Qt::UTC);
            bar.open = bar.high = bar.low = bar.close = closes.at(i);
            result.append(bar);
        }
        return result;
    }
private slots:
    void rsiKnownAnswerAndWarmup() {
        const auto input = bars({1,2,3,4,5,6,7,8});
        IndicatorInstanceConfig config{QStringLiteral("rsi-3"), QStringLiteral("rsi"), true,
                                        {{QStringLiteral("period"), 3}}};
        const auto result = MarketMomentumIndicators::calculate(input, config);
        QVERIFY(result.status == IndicatorResultStatus::Ready);
        QCOMPARE(result.outputs.size(), 1);
        QVERIFY(!result.outputs.first().points.at(2).value);
        QVERIFY(result.outputs.first().points.at(3).value);
        QCOMPARE(*result.outputs.first().points.at(3).value, 100.0);
    }
    void macdHasThreeAlignedOutputs() {
        QVector<double> closes;
        for (int i = 0; i < 80; ++i) closes.append(100.0 + i * 0.7 + (i % 5) * 0.2);
        const auto input = bars(closes);
        IndicatorInstanceConfig config{QStringLiteral("macd-default"), QStringLiteral("macd"), true, {}};
        const auto result = MarketMomentumIndicators::calculate(input, config);
        QCOMPARE(result.status, IndicatorResultStatus::Ready);
        QCOMPARE(result.outputs.size(), 3);
        for (const auto& output : result.outputs) {
            QCOMPARE(output.points.size(), input.size());
            for (qsizetype i = 0; i < input.size(); ++i)
                QCOMPARE(output.points.at(i).timestamp, input.at(i).timestamp);
        }
    }
    void rejectsInvalidMacdPeriods() {
        const auto input = bars({1,2,3,4,5,6,7,8,9,10});
        IndicatorInstanceConfig config{QStringLiteral("macd-invalid"), QStringLiteral("macd"), true,
            {{QStringLiteral("fast_period"), 26}, {QStringLiteral("slow_period"), 12}}};
        const auto result = MarketMomentumIndicators::calculate(input, config);
        QVERIFY(result.status == IndicatorResultStatus::InvalidParameters);
    }
};
QTEST_APPLESS_MAIN(MarketMomentumIndicatorsTest)
#include "tst_market_momentum_indicators.moc"
