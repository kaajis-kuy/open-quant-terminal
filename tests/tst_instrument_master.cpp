#include "core/storage/SqliteMarketDataStore.h"

#include <QtTest>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QTemporaryDir>

using namespace oqt::data;
using oqt::storage::SqliteMarketDataStore;

class InstrumentMasterTest final : public QObject {
    Q_OBJECT
private slots:
    void persistsAndResolvesProviderIdentifier() {
        SqliteMarketDataStore store(QStringLiteral(":memory:"));
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        CanonicalInstrument instrument;
        instrument.instrumentId = QStringLiteral("equity.us.aapl");
        instrument.assetClass = QStringLiteral("equity");
        instrument.symbol = QStringLiteral("AAPL");
        instrument.name = QStringLiteral("Apple Inc.");
        instrument.exchangeMic = QStringLiteral("XNAS");
        instrument.currency = QStringLiteral("USD");
        instrument.providerIdentifiers.append({
            QStringLiteral("yahoo_finance"), QStringLiteral("symbol"),
            QStringLiteral("AAPL"), QStringLiteral("NASDAQ"), QStringLiteral("equity")
        });
        QVERIFY2(store.saveInstrument(instrument, &error), qPrintable(error));
        const auto loaded = store.loadInstrument(instrument.instrumentId, &error);
        QVERIFY2(loaded.has_value(), qPrintable(error));
        QCOMPARE(loaded->name, instrument.name);
        QCOMPARE(loaded->providerIdentifiers.size(), 1);
        const auto resolved = store.resolveProviderIdentifier(instrument.providerIdentifiers.first(), &error);
        QVERIFY2(resolved.has_value(), qPrintable(error));
        QCOMPARE(resolved->instrumentId, instrument.instrumentId);
    }

    void rejectsIdentifierCollisionAcrossInstruments() {
        SqliteMarketDataStore store(QStringLiteral(":memory:"));
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        CanonicalInstrument first;
        first.instrumentId = QStringLiteral("equity.us.class-a");
        first.assetClass = QStringLiteral("equity");
        first.symbol = QStringLiteral("ABC");
        first.name = QStringLiteral("ABC Class A");
        first.providerIdentifiers.append({
            QStringLiteral("provider"), QStringLiteral("symbol"),
            QStringLiteral("ABC"), QStringLiteral("XNYS"), QStringLiteral("equity")
        });
        QVERIFY2(store.saveInstrument(first, &error), qPrintable(error));
        CanonicalInstrument second = first;
        second.instrumentId = QStringLiteral("equity.us.class-b");
        second.name = QStringLiteral("ABC Class B");
        QVERIFY(!store.saveInstrument(second, &error));
        QVERIFY(error.contains(QStringLiteral("different canonical instrument")));
    }

    void sameTickerCanExistOnDifferentExchanges() {
        SqliteMarketDataStore store(QStringLiteral(":memory:"));
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        CanonicalInstrument first;
        first.instrumentId = QStringLiteral("equity.us.abc");
        first.assetClass = QStringLiteral("equity");
        first.symbol = QStringLiteral("ABC");
        first.name = QStringLiteral("ABC US");
        first.providerIdentifiers.append({
            QStringLiteral("provider"), QStringLiteral("symbol"),
            QStringLiteral("ABC"), QStringLiteral("XNYS"), QStringLiteral("equity")
        });
        QVERIFY2(store.saveInstrument(first, &error), qPrintable(error));
        CanonicalInstrument second = first;
        second.instrumentId = QStringLiteral("equity.ca.abc");
        second.name = QStringLiteral("ABC Canada");
        second.providerIdentifiers[0].exchangeCode = QStringLiteral("XTSE");
        QVERIFY2(store.saveInstrument(second, &error), qPrintable(error));
    }

    void migratesV1AndPreservesExistingSeriesAndBars() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("v1.sqlite"));
        const QString connection = QStringLiteral("seed-v1-instrument-master");
        {
            QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connection);
            db.setDatabaseName(path);
            QVERIFY(db.open());
            QSqlQuery q(db);
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE market_series ("
                "provider_id TEXT NOT NULL,instrument_id TEXT NOT NULL,interval TEXT NOT NULL,"
                "provider_symbol TEXT NOT NULL,currency TEXT NULL,source_url TEXT NULL,"
                "attribution_id TEXT NULL,retrieved_at TEXT NULL,quality_status INTEGER NOT NULL,"
                "is_partial INTEGER NOT NULL,is_truncated INTEGER NOT NULL,missing_value_counts TEXT NOT NULL,"
                "warnings TEXT NOT NULL,next_page_cursor TEXT NULL,"
                "PRIMARY KEY(provider_id,instrument_id,interval))")));
            QVERIFY(q.exec(QStringLiteral("CREATE TABLE market_bars ("
                "provider_id TEXT NOT NULL,instrument_id TEXT NOT NULL,interval TEXT NOT NULL,"
                "timestamp_ms INTEGER NOT NULL,open REAL NOT NULL,high REAL NOT NULL,low REAL NOT NULL,"
                "close REAL NOT NULL,adjusted_close REAL NULL,volume REAL NULL,"
                "PRIMARY KEY(provider_id,instrument_id,interval,timestamp_ms),"
                "FOREIGN KEY(provider_id,instrument_id,interval) REFERENCES market_series"
                "(provider_id,instrument_id,interval) ON DELETE CASCADE)")));
            QVERIFY(q.exec(QStringLiteral("INSERT INTO market_series VALUES "
                "('legacy','equity.legacy','1d','OLD','USD',NULL,NULL,NULL,0,0,0,'{}','[]',NULL)")));
            QVERIFY(q.exec(QStringLiteral("INSERT INTO market_bars VALUES "
                "('legacy','equity.legacy','1d',1795737600000,10,12,9,11,NULL,100)")));
            QVERIFY(q.exec(QStringLiteral("PRAGMA user_version=1")));
            db.close();
        }
        QSqlDatabase::removeDatabase(connection);
        SqliteMarketDataStore store(path);
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        const auto series = store.loadSeries(QStringLiteral("legacy"),
            QStringLiteral("equity.legacy"), QStringLiteral("1d"), &error);
        QVERIFY2(series.has_value(), qPrintable(error));
        QCOMPARE(series->bars.size(), 1);
        QCOMPARE(series->bars.first().close, 11.0);
        const auto instrument = store.loadInstrument(QStringLiteral("equity.legacy"), &error);
        QVERIFY2(instrument.has_value(), qPrintable(error));
        QCOMPARE(instrument->symbol, QStringLiteral("OLD"));
        QVERIFY2(store.verifyIntegrity(&error), qPrintable(error));
    }

    void rejectsInvalidInstrument() {
        SqliteMarketDataStore store(QStringLiteral(":memory:"));
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        QVERIFY(!store.saveInstrument({}, &error));
        QVERIFY(error.contains(QStringLiteral("instrumentId is required")));
    }
};
QTEST_GUILESS_MAIN(InstrumentMasterTest)
#include "tst_instrument_master.moc"
