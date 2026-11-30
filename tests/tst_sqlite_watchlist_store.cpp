#include "core/storage/SqliteMarketDataStore.h"
#include "core/storage/SqliteWatchlistStore.h"
#include "core/data/CanonicalInstrument.h"

#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

#include <cmath>
#include <limits>

class SqliteWatchlistStoreTest final : public QObject {
    Q_OBJECT
private:
    static oqt::data::CanonicalInstrument instrument() {
        oqt::data::CanonicalInstrument value;
        value.instrumentId = QStringLiteral("instrument-1");
        value.assetClass = QStringLiteral("equity");
        value.symbol = QStringLiteral("ABC");
        value.name = QStringLiteral("Example Corp");
        return value;
    }

private slots:
    void schemaV3CreatesLocalTablesAndPreservesCanonicalInstrument() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("market.sqlite"));
        {
            oqt::storage::SqliteMarketDataStore market(path);
            QString error;
            QVERIFY2(market.open(&error), qPrintable(error));
            QVERIFY2(market.saveInstrument(instrument(), &error), qPrintable(error));
        }
        oqt::storage::SqliteMarketDataStore market(path);
        QString error;
        QVERIFY2(market.open(&error), qPrintable(error));
        oqt::storage::SqliteWatchlistStore store(path);
        QVERIFY2(store.open(&error), qPrintable(error));
        const auto watchlist = oqt::data::Watchlist{
            QStringLiteral("wl-1"), QStringLiteral("Core"), {}, {}};
        QVERIFY2(store.createWatchlist(watchlist, &error), qPrintable(error));
        QVERIFY2(store.addInstrument(watchlist.id, QStringLiteral("instrument-1"), &error), qPrintable(error));
        QVERIFY2(store.addInstrument(watchlist.id, QStringLiteral("instrument-1"), &error), qPrintable(error));
        QCOMPARE(store.loadWatchlists(&error).size(), qsizetype(1));
        QCOMPARE(store.loadWatchlistItems(watchlist.id, &error).size(), qsizetype(1));
        QVERIFY2(store.renameWatchlist(watchlist.id, QStringLiteral("Core renamed"), &error), qPrintable(error));
        QCOMPARE(store.loadWatchlists(&error).first().name, QStringLiteral("Core renamed"));
        QVERIFY2(store.removeInstrument(watchlist.id, QStringLiteral("instrument-1"), &error), qPrintable(error));
        QVERIFY(store.loadWatchlistItems(watchlist.id, &error).isEmpty());
        QVERIFY2(store.deleteWatchlist(watchlist.id, &error), qPrintable(error));
        QVERIFY(store.loadWatchlists(&error).isEmpty());
    }

    void alertEventsAreIdempotentAndRulesRoundTrip() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("market.sqlite"));
        oqt::storage::SqliteMarketDataStore market(path);
        QString error;
        QVERIFY2(market.open(&error), qPrintable(error));
        QVERIFY2(market.saveInstrument(instrument(), &error), qPrintable(error));
        oqt::storage::SqliteWatchlistStore store(path);
        QVERIFY2(store.open(&error), qPrintable(error));
        oqt::data::LocalAlertRule rule;
        rule.id = QStringLiteral("rule-1");
        rule.instrumentId = QStringLiteral("instrument-1");
        rule.providerId = QStringLiteral("provider");
        rule.interval = QStringLiteral("1d");
        rule.threshold = 123.45;
        QVERIFY2(store.saveAlertRule(rule, &error), qPrintable(error));
        const auto loaded = store.loadAlertRules(&error);
        QCOMPARE(loaded.size(), qsizetype(1));
        QCOMPARE(loaded.first().threshold, 123.45);
        QCOMPARE(loaded.first().direction, oqt::data::AlertDirection::CrossesAbove);

        const auto candleTime = QDateTime(QDate(2026, 1, 2), QTime(0, 0), Qt::UTC);
        oqt::data::LocalAlertEvent event{rule.id, candleTime, 124.0, QDateTime::currentDateTimeUtc()};
        event.instrumentId = rule.instrumentId;
        event.direction = rule.direction;
        event.threshold = rule.threshold;
        QVERIFY2(store.insertAlertEvents({event, event}, &error), qPrintable(error));
        const auto events = store.loadAlertEvents(10, &error);
        QCOMPARE(events.size(), qsizetype(1));
        QCOMPARE(events.first().instrumentId, rule.instrumentId);
        QCOMPARE(events.first().direction, rule.direction);
        QCOMPARE(events.first().threshold, rule.threshold);
        QVERIFY2(store.setAlertRuleEnabled(rule.id, false, &error), qPrintable(error));
        QVERIFY(!store.loadAlertRules(&error).first().enabled);
        QVERIFY2(store.deleteAlertRule(rule.id, &error), qPrintable(error));
        QVERIFY(store.loadAlertEvents(10, &error).isEmpty());
    }

    void v2ToV3MigrationPreservesExistingInstrumentRows() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("legacy.sqlite"));
        const QString connection = QStringLiteral("legacy-fixture");
        {
            auto db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
            db.setDatabaseName(path);
            QVERIFY(db.open());
            {
                QSqlQuery query(db);
                QVERIFY(query.exec(QStringLiteral("CREATE TABLE instruments (instrument_id TEXT PRIMARY KEY, asset_class TEXT NOT NULL, symbol TEXT NOT NULL, name TEXT NOT NULL, exchange_mic TEXT NULL, currency TEXT NULL, country TEXT NULL, is_active INTEGER NOT NULL DEFAULT 1, metadata_json TEXT NOT NULL DEFAULT '{}')")));
                QVERIFY(query.exec(QStringLiteral("INSERT INTO instruments(instrument_id,asset_class,symbol,name) VALUES('keep-me','equity','KEEP','Keep Me')")));
                QVERIFY(query.exec(QStringLiteral("PRAGMA user_version=2")));
            }
            db.close();
            db = QSqlDatabase();
            QSqlDatabase::removeDatabase(connection);
        }
        oqt::storage::SqliteMarketDataStore market(path);
        QString error;
        QVERIFY2(market.open(&error), qPrintable(error));
        QVERIFY2(market.verifyIntegrity(&error), qPrintable(error));
        oqt::storage::SqliteWatchlistStore store(path);
        QVERIFY2(store.open(&error), qPrintable(error));
        oqt::data::Watchlist watchlist{QStringLiteral("wl"), QStringLiteral("Preserve"), {}, {}};
        QVERIFY2(store.createWatchlist(watchlist, &error), qPrintable(error));
        QVERIFY2(store.addInstrument(watchlist.id, QStringLiteral("keep-me"), &error), qPrintable(error));
        QCOMPARE(store.loadWatchlistItems(watchlist.id, &error).size(), qsizetype(1));
    }

    void rejectsInvalidRulesAndMissingCanonicalInstruments() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("market.sqlite"));
        oqt::storage::SqliteMarketDataStore market(path);
        QString error;
        QVERIFY2(market.open(&error), qPrintable(error));
        oqt::storage::SqliteWatchlistStore store(path);
        QVERIFY2(store.open(&error), qPrintable(error));
        oqt::data::LocalAlertRule invalid;
        invalid.id = QStringLiteral("r"); invalid.instrumentId = QStringLiteral("missing");
        invalid.providerId = QStringLiteral("p"); invalid.interval = QStringLiteral("1d");
        invalid.threshold = std::numeric_limits<double>::quiet_NaN();
        QVERIFY(!store.saveAlertRule(invalid, &error));
        invalid.threshold = 1.0;
        QVERIFY(!store.saveAlertRule(invalid, &error));
        oqt::data::Watchlist watchlist{QStringLiteral("wl"), QStringLiteral("Core"), {}, {}};
        QVERIFY2(store.createWatchlist(watchlist, &error), qPrintable(error));
        QVERIFY(!store.addInstrument(watchlist.id, QStringLiteral("missing"), &error));
    }
};

QTEST_GUILESS_MAIN(SqliteWatchlistStoreTest)
#include "tst_sqlite_watchlist_store.moc"
