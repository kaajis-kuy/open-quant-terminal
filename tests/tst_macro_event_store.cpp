#include "core/data/MacroEvent.h"
#include "core/storage/SqliteCanonicalDatasetStore.h"
#include "core/storage/SqliteMacroEventStore.h"
#include "core/services/MacroEventIngestionService.h"

#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QtTest>

#include <limits>

using namespace oqt::data;
using namespace oqt::storage;
using namespace oqt::services;

class MacroEventStoreTest final : public QObject {
    Q_OBJECT
private:
    static MacroEventRevision fixture(const QString& revision, double forecast) {
        MacroEventRevision event;
        event.providerId = QStringLiteral("fixture");
        event.eventId = QStringLiteral("us.cpi.2026-11");
        event.revisionId = revision;
        event.sourceUrl = QStringLiteral("https://example.invalid/calendar");
        event.eventType = QStringLiteral("inflation");
        event.geography = QStringLiteral("US");
        event.scheduledAt = QDateTime::fromString(QStringLiteral("2026-12-10T08:30:00-05:00"), Qt::ISODate);
        event.timeZoneId = QStringLiteral("America/New_York");
        event.previousValue = 3.1;
        event.forecastValue = forecast;
        event.unit = QStringLiteral("percent");
        event.status = MacroEventStatus::Scheduled;
        event.revisedAt = QDateTime::fromString(QStringLiteral("2026-11-29T12:00:00Z"), Qt::ISODate);
        return event;
    }

    static bool createVersion2Fixture(const QString& path, QString* error) {
        const QString connectionName = QStringLiteral("macro-event-v2-fixture");
        {
            QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            db.setDatabaseName(path);
            if (!db.open()) {
                if (error) *error = db.lastError().text();
                return false;
            }
            QSqlQuery query(db);
            const QStringList statements = {
                QStringLiteral("PRAGMA foreign_keys = ON"),
                QStringLiteral("CREATE TABLE economic_datasets (provider_id TEXT NOT NULL,dataset_id TEXT NOT NULL,schema_version TEXT NOT NULL,source_url TEXT NOT NULL,attribution_id TEXT NOT NULL,provider_release TEXT NOT NULL DEFAULT '',provider_vintage TEXT NOT NULL DEFAULT '',retrieved_at TEXT NOT NULL,quality_status INTEGER NOT NULL,is_partial INTEGER NOT NULL,is_truncated INTEGER NOT NULL,missing_value_counts TEXT NOT NULL,warnings TEXT NOT NULL,next_page_cursor TEXT NOT NULL,PRIMARY KEY(provider_id,dataset_id))"),
                QStringLiteral("CREATE TABLE economic_observations (provider_id TEXT NOT NULL,dataset_id TEXT NOT NULL,series_id TEXT NOT NULL,period TEXT NOT NULL,realtime_start TEXT NOT NULL DEFAULT '',realtime_end TEXT NOT NULL DEFAULT '',value REAL NULL,unit TEXT NOT NULL,frequency TEXT NOT NULL,geography TEXT NOT NULL,seasonal_adjustment TEXT NOT NULL,measure_type TEXT NOT NULL,currency TEXT NOT NULL,base_currency TEXT NOT NULL,quote_currency TEXT NOT NULL,scale_multiplier REAL NOT NULL,denominator TEXT NOT NULL,PRIMARY KEY(provider_id,dataset_id,series_id,period,unit,frequency,geography,seasonal_adjustment,measure_type,currency,base_currency,quote_currency,denominator,realtime_start,realtime_end),FOREIGN KEY(provider_id,dataset_id) REFERENCES economic_datasets(provider_id,dataset_id) ON DELETE CASCADE)"),
                QStringLiteral("INSERT INTO economic_datasets VALUES('fixture','series','1.0','','','','','2026-11-29T00:00:00.000Z',0,0,0,'{}','[]','')"),
                QStringLiteral("INSERT INTO economic_observations VALUES('fixture','series','GDP','2026-01-01','','',1.0,'index','','','','','','','',1.0,'')"),
                QStringLiteral("PRAGMA user_version = 2")
            };
            for (const QString& statement : statements) {
                if (!query.exec(statement)) {
                    if (error) *error = query.lastError().text();
                    db.close();
                    return false;
                }
            }
            db.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
        if (error) error->clear();
        return true;
    }

private slots:
    void validatesRequiredIdentityTimezoneAndFiniteValues() {
        auto event = fixture(QStringLiteral("r1"), 3.2);
        QVERIFY(event.validate().isEmpty());
        event.timeZoneId = QStringLiteral("Not/A_Real_Zone");
        QVERIFY(!event.validate().isEmpty());
        event = fixture(QStringLiteral("r1"), 3.2);
        event.status = static_cast<MacroEventStatus>(99);
        QVERIFY(!event.validate().isEmpty());
        event = fixture(QStringLiteral("r1"), std::numeric_limits<double>::infinity());
        QVERIFY(!event.validate().isEmpty());
    }

    void migrationPreservesEconomicRowsAndAddsEventSchema() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("economic-v2.sqlite"));
        QString error;
        QVERIFY2(createVersion2Fixture(path, &error), qPrintable(error));

        {
            SqliteCanonicalDatasetStore migrated(path);
            QVERIFY2(migrated.open(&error), qPrintable(error));
            const auto restored = migrated.loadDataset(QStringLiteral("fixture"), QStringLiteral("series"), &error);
            QVERIFY2(restored.has_value(), qPrintable(error));
            QCOMPARE(restored->observations.size(), qsizetype(1));
            QCOMPARE(restored->observations.first().seriesId, QStringLiteral("GDP"));
            QCOMPARE(restored->observations.first().value.value_or(0.0), 1.0);
        }

        SqliteMacroEventStore events(path);
        QVERIFY2(events.open(&error), qPrintable(error));
        QVERIFY(events.upsertRevision(fixture(QStringLiteral("r1"), 3.2), &error));
    }

    void retainsRevisionsAndUpsertsIdempotently() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("events.sqlite"));
        QString error;
        SqliteCanonicalDatasetStore schema(path);
        QVERIFY2(schema.open(&error), qPrintable(error));
        SqliteMacroEventStore store(path);
        QVERIFY2(store.open(&error), qPrintable(error));
        MacroEventIngestionService ingestion(store);
        auto a = fixture(QStringLiteral("r1"), 3.2);
        auto b = fixture(QStringLiteral("r2"), 3.3);
        b.revisedAt = QDateTime::fromString(QStringLiteral("2026-11-30T12:00:00Z"), Qt::ISODate);
        QVERIFY2(ingestion.persist(a, &error), qPrintable(error));
        QVERIFY2(ingestion.persist(a, &error), qPrintable(error));
        QVERIFY2(ingestion.persist(b, &error), qPrintable(error));

        MacroEventQuery q;
        q.fromUtc = QDateTime::fromString(QStringLiteral("2026-12-01T00:00:00Z"), Qt::ISODate);
        q.toUtc = QDateTime::fromString(QStringLiteral("2026-12-31T23:59:59Z"), Qt::ISODate);
        q.pageSize = 1;
        auto first = store.query(q, &error);
        QVERIFY2(first.has_value(), qPrintable(error));
        QCOMPARE(first->events.size(), qsizetype(1));
        QVERIFY(first->hasMore);
        q.pageSize = 10;
        auto all = store.query(q, &error);
        QVERIFY(all.has_value());
        QCOMPARE(all->events.size(), qsizetype(2));
        QCOMPARE(all->events.at(0).revisionId, QStringLiteral("r2"));
    }
    void calendarQueryCollapsesRevisionsBeforeFilteringAndPaging() {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("calendar.sqlite"));
        QString error;
        SqliteCanonicalDatasetStore schema(path);
        QVERIFY2(schema.open(&error), qPrintable(error));
        SqliteMacroEventStore store(path);
        QVERIFY2(store.open(&error), qPrintable(error));

        auto oldRevision = fixture(QStringLiteral("r1"), 3.2);
        auto latestRevision = fixture(QStringLiteral("r2"), 3.3);
        latestRevision.revisedAt = QDateTime::fromString(
            QStringLiteral("2026-11-30T12:00:00Z"), Qt::ISODate);
        latestRevision.geography = QStringLiteral("CA");
        latestRevision.scheduledAt = QDateTime::fromString(
            QStringLiteral("2026-12-12T08:30:00-05:00"), Qt::ISODate);
        QVERIFY2(store.upsertRevision(oldRevision, &error), qPrintable(error));
        QVERIFY2(store.upsertRevision(latestRevision, &error), qPrintable(error));

        MacroEventQuery query;
        query.fromUtc = QDateTime::fromString(
            QStringLiteral("2026-12-01T00:00:00Z"), Qt::ISODate);
        query.toUtc = QDateTime::fromString(
            QStringLiteral("2026-12-31T23:59:59Z"), Qt::ISODate);
        query.geography = QStringLiteral("CA");
        query.pageSize = 1;
        auto latest = store.queryLatestEvents(query, &error);
        QVERIFY2(latest.has_value(), qPrintable(error));
        QCOMPARE(latest->events.size(), qsizetype(1));
        QCOMPARE(latest->events.first().revisionId, QStringLiteral("r2"));
        QVERIFY(!latest->hasMore);

        query.geography = QStringLiteral("US");
        auto oldFilter = store.queryLatestEvents(query, &error);
        QVERIFY2(oldFilter.has_value(), qPrintable(error));
        QVERIFY(oldFilter->events.isEmpty());

        auto tieEarlier = fixture(QStringLiteral("tie-a"), 4.0);
        tieEarlier.providerId = QStringLiteral("provider-b");
        tieEarlier.eventId = QStringLiteral("us.jobs.2026-12");
        tieEarlier.revisedAt = QDateTime::fromString(
            QStringLiteral("2026-11-29T12:00:00Z"), Qt::ISODate);
        auto tieLater = tieEarlier;
        tieLater.revisionId = QStringLiteral("tie-z");
        tieLater.forecastValue = 4.1;
        QVERIFY2(store.upsertRevision(tieEarlier, &error), qPrintable(error));
        QVERIFY2(store.upsertRevision(tieLater, &error), qPrintable(error));

        query.geography.clear();
        query.asOfUtc = QDateTime::fromString(
            QStringLiteral("2026-11-29T18:00:00Z"), Qt::ISODate);
        query.pageSize = 1;
        query.offset = 0;
        auto firstHistoricalPage = store.queryLatestEvents(query, &error);
        QVERIFY2(firstHistoricalPage.has_value(), qPrintable(error));
        QCOMPARE(firstHistoricalPage->events.size(), qsizetype(1));
        QCOMPARE(firstHistoricalPage->events.first().revisionId, QStringLiteral("r1"));
        QVERIFY(firstHistoricalPage->hasMore);

        query.offset = 1;
        auto secondHistoricalPage = store.queryLatestEvents(query, &error);
        QVERIFY2(secondHistoricalPage.has_value(), qPrintable(error));
        QCOMPARE(secondHistoricalPage->events.size(), qsizetype(1));
        QCOMPARE(secondHistoricalPage->events.first().providerId, QStringLiteral("provider-b"));
        QCOMPARE(secondHistoricalPage->events.first().revisionId, QStringLiteral("tie-z"));
        QVERIFY(!secondHistoricalPage->events.first().actualValue.has_value());
        QVERIFY(!secondHistoricalPage->hasMore);
    }

};

QTEST_GUILESS_MAIN(MacroEventStoreTest)
#include "tst_macro_event_store.moc"
