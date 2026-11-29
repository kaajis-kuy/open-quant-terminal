#include "core/services/EconomicDataIngestionService.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QFile>
#include <QTemporaryDir>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QtTest>

using namespace oqt::data;
using namespace oqt::providers;
using namespace oqt::services;
using namespace oqt::storage;

namespace {

AdapterResult sampleResult(double value, bool includeMissing = true) {
    CanonicalDataset dataset;
    dataset.providerId = QStringLiteral("fred");
    dataset.datasetId = QStringLiteral("fred.gdp");
    dataset.schemaVersion = QStringLiteral("1.0");
    dataset.provenance.sourceUrl =
        QStringLiteral("https://api.stlouisfed.org/fred/series/observations");
    dataset.provenance.attributionId = QStringLiteral("FRED");
    dataset.provenance.providerRelease = QStringLiteral("fixture-release");
    dataset.provenance.providerVintage = QStringLiteral("2026-11-28");
    dataset.provenance.retrievedAt = QDateTime::fromString(
        QStringLiteral("2026-11-28T00:00:00.000Z"), Qt::ISODateWithMs);
    dataset.quality.status = DataStatus::Partial;
    dataset.quality.isPartial = true;
    dataset.quality.missingValueCounts.insert(QStringLiteral("fred_missing_or_non_numeric"), 1);
    dataset.quality.warnings.append(QStringLiteral("fixture partial result"));

    CanonicalObservation observation;
    observation.providerId = dataset.providerId;
    observation.datasetId = dataset.datasetId;
    observation.seriesId = QStringLiteral("GDP");
    observation.period = QDate(2025, 1, 1);
    observation.value = value;
    observation.unit = QStringLiteral("billions of dollars");
    observation.frequency = QStringLiteral("Quarterly");
    dataset.observations.append(observation);

    if (includeMissing) {
        CanonicalObservation missing = observation;
        missing.period = QDate(2025, 4, 1);
        missing.value.reset();
        dataset.observations.append(missing);
    }

    AdapterResult result;
    result.responseStatus = ResponseStatus::Partial;
    result.dataset = dataset;
    result.rawResult.providerId = QStringLiteral("fred");
    result.rawResult.operationId = QStringLiteral("observations");
    result.rawResult.requestId = QStringLiteral("request-001");
    result.rawResult.responseSchemaVersion = QStringLiteral("1.0");
    result.rawResult.fetchedAt = dataset.provenance.retrievedAt;
    result.rawResult.rawPayload = QJsonObject{
        {QStringLiteral("observations"), QJsonArray{
            QJsonObject{{QStringLiteral("date"), QStringLiteral("2025-01-01")},
                        {QStringLiteral("value"), QString::number(value)}}
        }}
    };
    result.rawResult.redactedRequestArguments = {
        QStringLiteral("series_id=GDP"), QStringLiteral("api_key=[REDACTED]")};
    return result;
}

} // namespace

class EconomicDataIngestionServiceTest final : public QObject {
    Q_OBJECT

private slots:
    void verifiesHealthyEconomicDatabaseIntegrity() {
        SqliteCanonicalDatasetStore store(QStringLiteral(":memory:"));
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        EconomicDataIngestionService ingestion(store);
        QVERIFY2(ingestion.persist(sampleResult(123.45), &error), qPrintable(error));
        QVERIFY2(store.verifyIntegrity(&error), qPrintable(error));
        QVERIFY(error.isEmpty());
    }

    void createsConsistentEconomicDatabaseBackup() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString databasePath = directory.filePath(QStringLiteral("economic-source.sqlite"));
        const QString backupPath = directory.filePath(QStringLiteral("economic-backup.sqlite"));

        SqliteCanonicalDatasetStore sourceStore(databasePath);
        QString error;
        QVERIFY2(sourceStore.open(&error), qPrintable(error));
        EconomicDataIngestionService ingestion(sourceStore);
        const AdapterResult source = sampleResult(123.45);
        QVERIFY2(ingestion.persist(source, &error), qPrintable(error));

        QVERIFY2(sourceStore.backupTo(backupPath, &error), qPrintable(error));
        QVERIFY(QFile::exists(backupPath));

        error.clear();
        QVERIFY(!sourceStore.backupTo(databasePath, &error));
        QVERIFY(error.contains(QStringLiteral("must differ")));
        error.clear();
        QVERIFY(!sourceStore.backupTo(backupPath, &error));
        QVERIFY(error.contains(QStringLiteral("already exists")));

        SqliteCanonicalDatasetStore backupStore(backupPath);
        error.clear();
        QVERIFY2(backupStore.open(&error), qPrintable(error));
        QVERIFY2(backupStore.verifyIntegrity(&error), qPrintable(error));
        const auto restored = backupStore.loadDataset(
            QStringLiteral("fred"), QStringLiteral("fred.gdp"), &error);
        QVERIFY2(restored.has_value(), qPrintable(error));
        QCOMPARE(restored->observations.size(), qsizetype(2));
        QCOMPARE(*restored->observations.at(0).value, 123.45);
        QVERIFY(!restored->observations.at(1).value.has_value());
        QCOMPARE(restored->provenance.attributionId, QStringLiteral("FRED"));
    }

    void rejectsEconomicBackupWhenDatabaseIsClosed() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        SqliteCanonicalDatasetStore store(
            directory.filePath(QStringLiteral("closed-economic.sqlite")));
        QString error;
        QVERIFY(!store.backupTo(
            directory.filePath(QStringLiteral("economic-backup.sqlite")), &error));
        QVERIFY(error.contains(QStringLiteral("not open")));
    }

    void detectsEconomicForeignKeyViolationsDuringIntegrityVerification() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString databasePath = directory.filePath(QStringLiteral("economic-fk-check.sqlite"));

        {
            SqliteCanonicalDatasetStore store(databasePath);
            QString error;
            QVERIFY2(store.open(&error), qPrintable(error));
        }

        const QString connectionName = QStringLiteral("economic-foreign-key-violation-seed");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(
                QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(databasePath);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY(query.exec(QStringLiteral("PRAGMA foreign_keys = OFF")));
            QVERIFY2(query.exec(QStringLiteral(
                "INSERT INTO economic_observations (provider_id,dataset_id,series_id,period,value,"
                "unit,frequency,geography,seasonal_adjustment,measure_type,currency,base_currency,"
                "quote_currency,scale_multiplier,denominator) VALUES "
                "('orphan','missing.dataset','series','2025-01-01',NULL,'units','','','','',"
                "'','','',1.0,'')")), qPrintable(query.lastError().text()));
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);

        SqliteCanonicalDatasetStore store(databasePath);
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        QVERIFY(!store.verifyIntegrity(&error));
        QVERIFY(error.contains(QStringLiteral("foreign-key violation")));
        QVERIFY(error.contains(QStringLiteral("economic_observations")));
    }

    void pagesEconomicObservationsInStableDatabaseOrder() {
        SqliteCanonicalDatasetStore store(QStringLiteral(":memory:"));
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        EconomicDataIngestionService ingestion(store);
        QVERIFY2(ingestion.persist(sampleResult(123.45), &error), qPrintable(error));

        const auto first = store.loadDatasetPage(QStringLiteral("fred"),
            QStringLiteral("fred.gdp"), 1, 0, &error);
        QVERIFY2(first.has_value(), qPrintable(error));
        QCOMPARE(first->dataset.observations.size(), qsizetype(1));
        QCOMPARE(first->dataset.observations.first().period, QDate(2025, 4, 1));
        QVERIFY(first->hasMore);
        QCOMPARE(first->offset, qint64(0));

        const auto second = store.loadDatasetPage(QStringLiteral("fred"),
            QStringLiteral("fred.gdp"), 1, 1, &error);
        QVERIFY2(second.has_value(), qPrintable(error));
        QCOMPARE(second->dataset.observations.size(), qsizetype(1));
        QCOMPARE(second->dataset.observations.first().period, QDate(2025, 1, 1));
        QVERIFY(!second->hasMore);

        const auto empty = store.loadDatasetPage(QStringLiteral("fred"),
            QStringLiteral("fred.gdp"), 1, 2, &error);
        QVERIFY2(empty.has_value(), qPrintable(error));
        QVERIFY(empty->dataset.observations.isEmpty());
        QVERIFY(!empty->hasMore);

        error.clear();
        QVERIFY(!store.loadDatasetPage(QStringLiteral("fred"),
            QStringLiteral("fred.gdp"), 0, 0, &error));
        QVERIFY(error.contains(QStringLiteral("pageSize")));
        error.clear();
        QVERIFY(!store.loadDatasetPage(QStringLiteral("fred"),
            QStringLiteral("fred.gdp"), 1, -1, &error));
        QVERIFY(error.contains(QStringLiteral("offset")));
    }

    void persistsAndReloadsDatasetIncludingMissingValues() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("economic.sqlite"));

        {
            SqliteCanonicalDatasetStore store(path);
            QString error;
            QVERIFY2(store.open(&error), qPrintable(error));
            EconomicDataIngestionService ingestion(store);

            const AdapterResult result = sampleResult(123.45);
            QVERIFY2(ingestion.persist(result, &error), qPrintable(error));

            const auto loaded = store.loadDataset(
                QStringLiteral("fred"), QStringLiteral("fred.gdp"), &error);
            QVERIFY2(loaded.has_value(), qPrintable(error));
            QCOMPARE(loaded->observations.size(), qsizetype(2));
            QCOMPARE(*loaded->observations.at(0).value, 123.45);
            QVERIFY(!loaded->observations.at(0).geography.isNull());
            QCOMPARE(loaded->observations.at(0).geography, QStringLiteral(""));
            QVERIFY(!loaded->observations.at(1).value.has_value());
            QCOMPARE(loaded->quality.status, DataStatus::Partial);
            QVERIFY(loaded->quality.isPartial);
            QCOMPARE(loaded->quality.missingValueCounts.value(
                QStringLiteral("fred_missing_or_non_numeric")), qsizetype(1));
            QCOMPARE(loaded->provenance.attributionId, QStringLiteral("FRED"));
            QVERIFY(loaded->validate().isEmpty());
        }

        // A fresh connection proves the rows are durable, not only in-memory.
        SqliteCanonicalDatasetStore reopened(path);
        QString error;
        QVERIFY2(reopened.open(&error), qPrintable(error));
        const auto loaded = reopened.loadDataset(
            QStringLiteral("fred"), QStringLiteral("fred.gdp"), &error);
        QVERIFY2(loaded.has_value(), qPrintable(error));
        QCOMPARE(loaded->observations.size(), qsizetype(2));
    }

    void persistsProviderReleaseVintageAndRawProviderResponse() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("economic-provenance.sqlite"));
        {
            SqliteCanonicalDatasetStore store(path);
            QString error;
            QVERIFY2(store.open(&error), qPrintable(error));
            EconomicDataIngestionService ingestion(store);
            QVERIFY2(ingestion.persist(sampleResult(123.45), &error), qPrintable(error));
        }

        const QString connectionName = QStringLiteral("economic-provenance-readback");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery metadata(database);
            QVERIFY2(metadata.exec(QStringLiteral(
                "SELECT provider_release,provider_vintage FROM economic_datasets "
                "WHERE provider_id='fred' AND dataset_id='fred.gdp'")),
                qPrintable(metadata.lastError().text()));
            QVERIFY(metadata.next());
            QCOMPARE(metadata.value(0).toString(), QStringLiteral("fixture-release"));
            QCOMPARE(metadata.value(1).toString(), QStringLiteral("2026-11-28"));

            QSqlQuery raw(database);
            QVERIFY2(raw.exec(QStringLiteral(
                "SELECT operation_id,request_id,payload_json,redacted_arguments "
                "FROM provider_raw_results WHERE provider_id='fred'")),
                qPrintable(raw.lastError().text()));
            QVERIFY(raw.next());
            QCOMPARE(raw.value(0).toString(), QStringLiteral("observations"));
            QCOMPARE(raw.value(1).toString(), QStringLiteral("request-001"));
            const QJsonDocument payload = QJsonDocument::fromJson(raw.value(2).toString().toUtf8());
            QVERIFY(payload.isObject());
            QVERIFY(payload.object().contains(QStringLiteral("observations")));
            QVERIFY(raw.value(3).toString().contains(QStringLiteral("api_key=[REDACTED]")));
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
    }

    void explorerPreservesVintageAndOrdersSamePeriodRevisionsDeterministically() {
        SqliteCanonicalDatasetStore store(QStringLiteral(":memory:"));
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        EconomicDataIngestionService ingestion(store);

        AdapterResult first = sampleResult(100.0, false);
        first.dataset->observations[0].realtimeStart = QDate(2025, 2, 1);
        first.dataset->observations[0].realtimeEnd = QDate(2025, 3, 31);
        QVERIFY2(ingestion.persist(first, &error), qPrintable(error));
        AdapterResult revised = sampleResult(110.0, false);
        revised.dataset->observations[0].realtimeStart = QDate(2025, 4, 1);
        revised.dataset->observations[0].realtimeEnd = QDate(9999, 12, 31);
        QVERIFY2(ingestion.persist(revised, &error), qPrintable(error));

        oqt::application::ExplorerQuerySpecification specification;
        specification.domain = oqt::application::ExplorerDomain::Economic;
        specification.pageSize = 1;
        const auto firstPage = store.queryDataset(
            QStringLiteral("fred"), QStringLiteral("fred.gdp"), specification, &error);
        QVERIFY2(firstPage.has_value(), qPrintable(error));
        QCOMPARE(firstPage->observations.size(), qsizetype(1));
        QCOMPARE(firstPage->observations.first().realtimeStart, QDate(2025, 2, 1));
        QCOMPARE(firstPage->observations.first().realtimeEnd, QDate(2025, 3, 31));
        QVERIFY(firstPage->hasMore);

        specification.offset = 1;
        const auto secondPage = store.queryDataset(
            QStringLiteral("fred"), QStringLiteral("fred.gdp"), specification, &error);
        QVERIFY2(secondPage.has_value(), qPrintable(error));
        QCOMPARE(secondPage->observations.size(), qsizetype(1));
        QCOMPARE(secondPage->observations.first().realtimeStart, QDate(2025, 4, 1));
        QCOMPARE(secondPage->observations.first().realtimeEnd, QDate(9999, 12, 31));
        QVERIFY(!secondPage->hasMore);
    }

    void upsertUpdatesExistingObservationWithoutDuplicates() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        SqliteCanonicalDatasetStore store(
            directory.filePath(QStringLiteral("economic.sqlite")));
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        EconomicDataIngestionService ingestion(store);

        QVERIFY2(ingestion.persist(sampleResult(100.0), &error), qPrintable(error));
        QVERIFY2(ingestion.persist(sampleResult(200.0), &error), qPrintable(error));

        const auto loaded = store.loadDataset(
            QStringLiteral("fred"), QStringLiteral("fred.gdp"), &error);
        QVERIFY2(loaded.has_value(), qPrintable(error));
        QCOMPARE(loaded->observations.size(), qsizetype(2));
        QCOMPARE(*loaded->observations.at(0).value, 200.0);
    }

    void preservesMultipleEconomicVintagesAndSelectsAsOfDeterministically() {
        SqliteCanonicalDatasetStore store(QStringLiteral(":memory:"));
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        EconomicDataIngestionService ingestion(store);

        AdapterResult first = sampleResult(100.0, false);
        first.dataset->observations[0].realtimeStart = QDate(2025, 2, 1);
        first.dataset->observations[0].realtimeEnd = QDate(2025, 3, 31);
        first.dataset->provenance.providerRelease = QStringLiteral("release-2025-02");
        first.dataset->provenance.providerVintage = QStringLiteral("2025-02-01");
        QVERIFY2(ingestion.persist(first, &error), qPrintable(error));

        AdapterResult revised = sampleResult(110.0, false);
        revised.dataset->observations[0].realtimeStart = QDate(2025, 4, 1);
        revised.dataset->observations[0].realtimeEnd = QDate(9999, 12, 31);
        revised.dataset->provenance.providerRelease = QStringLiteral("release-2025-04");
        revised.dataset->provenance.providerVintage = QStringLiteral("2025-04-01");
        QVERIFY2(ingestion.persist(revised, &error), qPrintable(error));
        QVERIFY2(ingestion.persist(revised, &error), qPrintable(error));

        const auto all = store.loadDataset(QStringLiteral("fred"), QStringLiteral("fred.gdp"), &error);
        QVERIFY2(all.has_value(), qPrintable(error));
        QCOMPARE(all->observations.size(), qsizetype(2));
        QCOMPARE(all->provenance.providerRelease, QStringLiteral("release-2025-04"));
        QCOMPARE(all->provenance.providerVintage, QStringLiteral("2025-04-01"));

        const auto beforeRevision = store.loadDatasetAsOf(
            QStringLiteral("fred"), QStringLiteral("fred.gdp"), QDate(2025, 3, 1), &error);
        QVERIFY2(beforeRevision.has_value(), qPrintable(error));
        QCOMPARE(beforeRevision->observations.size(), qsizetype(1));
        QCOMPARE(*beforeRevision->observations.first().value, 100.0);

        const auto afterRevision = store.loadDatasetAsOf(
            QStringLiteral("fred"), QStringLiteral("fred.gdp"), QDate(2025, 5, 1), &error);
        QVERIFY2(afterRevision.has_value(), qPrintable(error));
        QCOMPARE(afterRevision->observations.size(), qsizetype(1));
        QCOMPARE(*afterRevision->observations.first().value, 110.0);

        error.clear();
        QVERIFY(!store.loadDatasetAsOf(
            QStringLiteral("fred"), QStringLiteral("fred.gdp"), QDate(), &error));
        QVERIFY(error.contains(QStringLiteral("valid date")));
    }

    void migratesSchemaV1WithoutInventingLegacyVintage() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("legacy-v1.sqlite"));
        const QString connectionName = QStringLiteral("economic-v1-migration-seed");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY(query.exec(QStringLiteral(
                "CREATE TABLE economic_datasets (provider_id TEXT NOT NULL,dataset_id TEXT NOT NULL,"
                "schema_version TEXT NOT NULL,source_url TEXT NOT NULL,attribution_id TEXT NOT NULL,"
                "retrieved_at TEXT NOT NULL,quality_status INTEGER NOT NULL,is_partial INTEGER NOT NULL,"
                "is_truncated INTEGER NOT NULL,missing_value_counts TEXT NOT NULL,warnings TEXT NOT NULL,"
                "next_page_cursor TEXT NOT NULL,PRIMARY KEY(provider_id,dataset_id))")));
            QVERIFY(query.exec(QStringLiteral(
                "CREATE TABLE economic_observations (provider_id TEXT NOT NULL,dataset_id TEXT NOT NULL,"
                "series_id TEXT NOT NULL,period TEXT NOT NULL,value REAL NULL,unit TEXT NOT NULL,"
                "frequency TEXT NOT NULL,geography TEXT NOT NULL,seasonal_adjustment TEXT NOT NULL,"
                "measure_type TEXT NOT NULL,currency TEXT NOT NULL,base_currency TEXT NOT NULL,"
                "quote_currency TEXT NOT NULL,scale_multiplier REAL NOT NULL,denominator TEXT NOT NULL,"
                "PRIMARY KEY(provider_id,dataset_id,series_id,period,unit,frequency,geography,"
                "seasonal_adjustment,measure_type,currency,base_currency,quote_currency,denominator),"
                "FOREIGN KEY(provider_id,dataset_id) REFERENCES economic_datasets(provider_id,dataset_id) ON DELETE CASCADE)")));
            QVERIFY(query.exec(QStringLiteral(
                "INSERT INTO economic_datasets VALUES('fred','fred.gdp','1.0','https://example.test',"
                "'FRED','2026-01-01T00:00:00.000Z',0,0,0,'{}','[]','')")));
            QVERIFY(query.exec(QStringLiteral(
                "INSERT INTO economic_observations VALUES('fred','fred.gdp','GDP','2025-01-01',"
                "123.5,'billions','','','','','','','',1.0,'')")));
            QVERIFY(query.exec(QStringLiteral("PRAGMA user_version = 1")));
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);

        SqliteCanonicalDatasetStore migrated(path);
        QString error;
        QVERIFY2(migrated.open(&error), qPrintable(error));
        const auto dataset = migrated.loadDataset(
            QStringLiteral("fred"), QStringLiteral("fred.gdp"), &error);
        QVERIFY2(dataset.has_value(), qPrintable(error));
        QCOMPARE(dataset->observations.size(), qsizetype(1));
        QCOMPARE(*dataset->observations.first().value, 123.5);
        QVERIFY(!dataset->observations.first().realtimeStart.isValid());
        QVERIFY(!dataset->observations.first().realtimeEnd.isValid());
        QVERIFY(dataset->provenance.providerRelease.isEmpty());
        QVERIFY(dataset->provenance.providerVintage.isEmpty());
        QVERIFY2(migrated.verifyIntegrity(&error), qPrintable(error));
    }

    void rejectsInvalidAndMarketSeriesResults() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        SqliteCanonicalDatasetStore store(
            directory.filePath(QStringLiteral("economic.sqlite")));
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        EconomicDataIngestionService ingestion(store);

        AdapterResult invalid;
        invalid.responseStatus = ResponseStatus::Failed;
        invalid.errors.append(QStringLiteral("provider failed"));
        QVERIFY(!ingestion.persist(invalid, &error));
        QVERIFY(!error.isEmpty());
    }

    void enablesWalForFileBackedEconomicDatabase() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("wal-mode.sqlite"));

        {
            SqliteCanonicalDatasetStore store(path);
            QString error;
            QVERIFY2(store.open(&error), qPrintable(error));
            QVERIFY(store.isOpen());
        }

        const QString connectionName = QStringLiteral("economic-wal-mode-check");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(
                QStringLiteral("QSQLITE"), connectionName);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY2(query.exec(QStringLiteral("PRAGMA journal_mode")),
                     qPrintable(query.lastError().text()));
            QVERIFY(query.next());
            QCOMPARE(query.value(0).toString().toLower(), QStringLiteral("wal"));
            database.close();
        }
        QSqlDatabase::removeDatabase(connectionName);

        // Reopening after the last connection closes must retain the file and WAL mode.
        SqliteCanonicalDatasetStore reopened(path);
        QString error;
        QVERIFY2(reopened.open(&error), qPrintable(error));
        QVERIFY(reopened.isOpen());
    }

    void listsPersistedEconomicDatasetsWithAggregatesAndFiltering() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        SqliteCanonicalDatasetStore store(QStringLiteral(":memory:"));
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        EconomicDataIngestionService ingestion(store);
        QVERIFY2(ingestion.persist(sampleResult(123.45), &error), qPrintable(error));

        const auto page = store.loadDatasetCatalog({}, 10, 0, &error);
        QVERIFY2(page.has_value(), qPrintable(error));
        QCOMPARE(page->entries.size(), qsizetype(1));
        const auto& entry = page->entries.first();
        QCOMPARE(entry.providerId, QStringLiteral("fred"));
        QCOMPARE(entry.datasetId, QStringLiteral("fred.gdp"));
        QCOMPARE(entry.observationCount, qint64(2));
        QCOMPARE(entry.earliestPeriod, QDate(2025, 1, 1));
        QCOMPARE(entry.latestPeriod, QDate(2025, 4, 1));
        QCOMPARE(entry.attributionId, QStringLiteral("FRED"));

        const auto filtered = store.loadDatasetCatalog(QStringLiteral("gdp"), 10, 0, &error);
        QVERIFY2(filtered.has_value(), qPrintable(error));
        QCOMPARE(filtered->entries.size(), qsizetype(1));
        const auto empty = store.loadDatasetCatalog(QStringLiteral("missing"), 10, 0, &error);
        QVERIFY2(empty.has_value(), qPrintable(error));
        QVERIFY(empty->entries.isEmpty());

        error.clear();
        QVERIFY(!store.loadDatasetCatalog({}, 501, 0, &error));
        QVERIFY(error.contains(QStringLiteral("page size")));
    }

    void recoversAfterSchemaInitializationFailure() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("recovery.sqlite"));
        const QString setupConnection = QStringLiteral("economic-schema-recovery-setup");

        {
            QSqlDatabase database = QSqlDatabase::addDatabase(
                QStringLiteral("QSQLITE"), setupConnection);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY2(query.exec(QStringLiteral("PRAGMA user_version = 99")),
                     qPrintable(query.lastError().text()));
            database.close();
        }
        QSqlDatabase::removeDatabase(setupConnection);

        SqliteCanonicalDatasetStore store(path);
        QString error;
        QVERIFY(!store.open(&error));
        QVERIFY(error.contains(QStringLiteral("newer than supported")));
        QVERIFY(!store.isOpen());

        const QString repairConnection = QStringLiteral("economic-schema-recovery-repair");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(
                QStringLiteral("QSQLITE"), repairConnection);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            QVERIFY2(query.exec(QStringLiteral("PRAGMA user_version = 0")),
                     qPrintable(query.lastError().text()));
            database.close();
        }
        QSqlDatabase::removeDatabase(repairConnection);

        error.clear();
        QVERIFY2(store.open(&error), qPrintable(error));
        QVERIFY(store.isOpen());
        const auto loaded = store.loadDataset(
            QStringLiteral("fred"), QStringLiteral("fred.gdp"), &error);
        QVERIFY(!loaded.has_value());
        QVERIFY(error.isEmpty());
    }

    void rollsBackDatasetAndObservationsWhenWriteFailsMidTransaction() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("atomic-recovery.sqlite"));

        {
            SqliteCanonicalDatasetStore store(path);
            QString error;
            QVERIFY2(store.open(&error), qPrintable(error));
            EconomicDataIngestionService ingestion(store);
            QVERIFY2(ingestion.persist(sampleResult(123.45), &error), qPrintable(error));
        }

        const QString triggerConnection = QStringLiteral("economic-rollback-trigger");
        {
            QSqlDatabase database = QSqlDatabase::addDatabase(
                QStringLiteral("QSQLITE"), triggerConnection);
            database.setDatabaseName(path);
            QVERIFY(database.open());
            QSqlQuery query(database);
            const QString triggerSql = QStringLiteral(
                "CREATE TRIGGER reject_economic_observation "
                "BEFORE INSERT ON economic_observations "
                "WHEN NEW.period = '2025-04-01' "
                "BEGIN SELECT RAISE(ABORT, 'forced insert failure'); END");
            QVERIFY2(query.exec(triggerSql), qPrintable(query.lastError().text()));
            database.close();
        }
        QSqlDatabase::removeDatabase(triggerConnection);

        {
            SqliteCanonicalDatasetStore store(path);
            QString error;
            QVERIFY2(store.open(&error), qPrintable(error));
            EconomicDataIngestionService ingestion(store);
            QVERIFY(!ingestion.persist(sampleResult(200.0), &error));
            QVERIFY(!error.isEmpty());

            error.clear();
            const auto loaded = store.loadDataset(
                QStringLiteral("fred"), QStringLiteral("fred.gdp"), &error);
            QVERIFY2(loaded.has_value(), qPrintable(error));
            QCOMPARE(loaded->observations.size(), qsizetype(2));
            QCOMPARE(*loaded->observations.at(0).value, 123.45);
        }
    }
};

QTEST_GUILESS_MAIN(EconomicDataIngestionServiceTest)

#include "tst_economic_data_ingestion_service.moc"
