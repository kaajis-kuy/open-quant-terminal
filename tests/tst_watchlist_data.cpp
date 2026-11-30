#include "core/data/WatchlistData.h"

#include <QtTest>

#include <limits>

class WatchlistDataTest final : public QObject {
    Q_OBJECT
private slots:
    void watchlistValidation() {
        oqt::data::Watchlist watchlist;
        QVERIFY(!watchlist.validate().isEmpty());
        watchlist.id = QStringLiteral("wl-1");
        watchlist.name = QStringLiteral("Core");
        QVERIFY(watchlist.validate().isEmpty());
        watchlist.name = QString(101, QLatin1Char('x'));
        QVERIFY(!watchlist.validate().isEmpty());
    }

    void alertRuleValidationRejectsInvalidThresholdAndIdentifiers() {
        oqt::data::LocalAlertRule rule;
        QVERIFY(!rule.validate().isEmpty());
        rule.id = QStringLiteral("rule-1");
        rule.instrumentId = QStringLiteral("instrument-1");
        rule.providerId = QStringLiteral("provider");
        rule.interval = QStringLiteral("1d");
        rule.threshold = 10.0;
        QVERIFY(rule.validate().isEmpty());
        rule.threshold = std::numeric_limits<double>::infinity();
        QVERIFY(!rule.validate().isEmpty());
        rule.threshold = 0.0;
        QVERIFY(!rule.validate().isEmpty());
        rule.threshold = 10.0;
        rule.direction = static_cast<oqt::data::AlertDirection>(99);
        QVERIFY(!rule.validate().isEmpty());
    }

    void evaluatesCrossAboveAndCrossBelowDeterministically() {
        const auto time = [](int day) {
            return QDateTime(QDate(2026, 1, day), QTime(0, 0), Qt::UTC);
        };
        QVector<oqt::data::CanonicalMarketBar> bars{
            {time(3), 0, 0, 0, 12.0, std::nullopt, std::nullopt},
            {time(1), 0, 0, 0, 9.0, std::nullopt, std::nullopt},
            {time(2), 0, 0, 0, 10.0, std::nullopt, std::nullopt}
        };
        oqt::data::LocalAlertRule rule;
        rule.id = QStringLiteral("r");
        rule.instrumentId = QStringLiteral("i");
        rule.providerId = QStringLiteral("p");
        rule.interval = QStringLiteral("1d");
        rule.threshold = 10.0;
        const auto evaluatedAt = time(4);
        auto above = oqt::data::evaluateLocalAlert(rule, bars, evaluatedAt);
        QCOMPARE(above.size(), qsizetype(1));
        QCOMPARE(above.first().candleTimestampUtc, time(3));
        QCOMPARE(above.first().observedClose, 12.0);

        rule.direction = oqt::data::AlertDirection::CrossesBelow;
        bars[0].close = 8.0;
        bars[1].close = 11.0;
        bars[2].close = 10.0;
        auto below = oqt::data::evaluateLocalAlert(rule, bars, evaluatedAt);
        QCOMPARE(below.size(), qsizetype(1));
        QCOMPARE(below.first().candleTimestampUtc, time(3));
    }

    void disabledRulesAndNonCrossingsProduceNoEvents() {
        QVector<oqt::data::CanonicalMarketBar> bars;
        const auto t1 = QDateTime(QDate(2026, 1, 1), QTime(0, 0), Qt::UTC);
        const auto t2 = QDateTime(QDate(2026, 1, 2), QTime(0, 0), Qt::UTC);
        bars.append({t1, 0, 0, 0, 9.0, std::nullopt, std::nullopt});
        bars.append({t2, 0, 0, 0, 9.5, std::nullopt, std::nullopt});
        oqt::data::LocalAlertRule rule;
        rule.id = QStringLiteral("r"); rule.instrumentId = QStringLiteral("i");
        rule.providerId = QStringLiteral("p"); rule.interval = QStringLiteral("1d");
        rule.threshold = 10.0;
        const auto evaluatedAt = QDateTime::currentDateTimeUtc();
        QVERIFY(oqt::data::evaluateLocalAlert(rule, bars, evaluatedAt).isEmpty());
        rule.enabled = false;
        bars[1].close = 11.0;
        QVERIFY(oqt::data::evaluateLocalAlert(rule, bars, evaluatedAt).isEmpty());
    }
};

QTEST_GUILESS_MAIN(WatchlistDataTest)
#include "tst_watchlist_data.moc"
