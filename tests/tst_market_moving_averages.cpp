#include "application/MarketMovingAverages.h"

#include <QtTest>
#include <limits>

class MarketMovingAveragesTest final : public QObject {
    Q_OBJECT

private:
    static QVector<oqt::data::CanonicalMarketBar> bars(
        const QVector<double>& closes) {
        QVector<oqt::data::CanonicalMarketBar> result;
        for (qsizetype i = 0; i < closes.size(); ++i) {
            oqt::data::CanonicalMarketBar bar;
            bar.timestamp = QDateTime::fromSecsSinceEpoch(i + 100, QTimeZone::UTC);
            bar.close = closes.at(i);
            result.append(bar);
        }
        return result;
    }

private slots:
    void smaUsesKnownAnswerAndWarmup() {
        const auto input = bars({1.0, 2.0, 3.0, 4.0, 5.0});
        const auto result = oqt::application::MarketMovingAverages::sma(input, 3);
        QVERIFY(result);
        QCOMPARE(result->name, QStringLiteral("SMA(3)"));
        QCOMPARE(result->points.size(), input.size());
        QVERIFY(!result->points.at(0).value);
        QVERIFY(!result->points.at(1).value);
        QCOMPARE(*result->points.at(2).value, 2.0);
        QCOMPARE(*result->points.at(3).value, 3.0);
        QCOMPARE(*result->points.at(4).value, 4.0);
        QCOMPARE(result->points.at(4).timestamp, input.at(4).timestamp);
    }

    void emaUsesSmaSeedAndKnownRecurrence() {
        const auto input = bars({10.0, 11.0, 12.0, 13.0});
        const auto result = oqt::application::MarketMovingAverages::ema(input, 3);
        QVERIFY(result);
        QVERIFY(!result->points.at(0).value);
        QVERIFY(!result->points.at(1).value);
        QCOMPARE(*result->points.at(2).value, 11.0);
        QCOMPARE(*result->points.at(3).value, 12.0);
    }

    void missingAndNonFiniteValuesRestartWarmup() {
        const auto input = bars({1.0, 2.0, std::numeric_limits<double>::quiet_NaN(),
                                 4.0, 5.0, 6.0});
        const auto sma = oqt::application::MarketMovingAverages::sma(input, 2);
        const auto ema = oqt::application::MarketMovingAverages::ema(input, 2);
        QVERIFY(sma);
        QVERIFY(ema);
        QCOMPARE(*sma->points.at(1).value, 1.5);
        QVERIFY(!sma->points.at(2).value);
        QVERIFY(!sma->points.at(3).value);
        QCOMPARE(*sma->points.at(4).value, 4.5);
        QVERIFY(!ema->points.at(2).value);
        QVERIFY(!ema->points.at(3).value);
        QCOMPARE(*ema->points.at(4).value, 4.5);
    }

    void invalidPeriodsAreRejected() {
        QString error;
        QVERIFY(!oqt::application::MarketMovingAverages::sma(bars({1.0}), 0, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!oqt::application::MarketMovingAverages::ema(
            bars({1.0}), oqt::application::MarketMovingAverages::kMaximumPeriod + 1, &error));
        QVERIFY(!error.isEmpty());
    }

    void periodOneTracksEachValidClose() {
        const auto input = bars({3.0, 4.0, 5.0});
        const auto sma = oqt::application::MarketMovingAverages::sma(input, 1);
        const auto ema = oqt::application::MarketMovingAverages::ema(input, 1);
        QVERIFY(sma);
        QVERIFY(ema);
        for (qsizetype i = 0; i < input.size(); ++i) {
            QCOMPARE(*sma->points.at(i).value, input.at(i).close);
            QCOMPARE(*ema->points.at(i).value, input.at(i).close);
        }
    }
};

QTEST_APPLESS_MAIN(MarketMovingAveragesTest)

#include "tst_market_moving_averages.moc"
