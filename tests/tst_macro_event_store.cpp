#include "core/data/MacroEvent.h"
#include "core/storage/SqliteCanonicalDatasetStore.h"
#include "core/storage/SqliteMacroEventStore.h"
#include "core/services/MacroEventIngestionService.h"

#include <QTemporaryDir>
#include <QtTest>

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
private slots:
    void validatesRequiredIdentityTimezoneAndFiniteValues() {
        auto event = fixture(QStringLiteral("r1"), 3.2);
        QVERIFY(event.validate().isEmpty());
        event.timeZoneId.clear();
        QVERIFY(!event.validate().isEmpty());
        event = fixture(QStringLiteral("r1"), std::numeric_limits<double>::infinity());
        QVERIFY(!event.validate().isEmpty());
    }
    void migrationPreservesEconomicRowsAndAddsEventSchema() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("economic.sqlite"));
        {
            SqliteCanonicalDatasetStore legacy(path);
            QString error; QVERIFY2(legacy.open(&error), qPrintable(error));
            CanonicalDataset dataset; dataset.providerId="fixture"; dataset.datasetId="series";
            dataset.provenance.retrievedAt = QDateTime::fromString("2026-11-29T00:00:00Z", Qt::ISODate);
            CanonicalObservation observation; observation.providerId="fixture"; observation.datasetId="series";
            observation.seriesId="GDP"; observation.period=QDate(2026,1,1); observation.value=1.0;
            observation.unit="index"; dataset.observations.append(observation);
            QVERIFY2(legacy.upsertDataset(dataset,nullptr,&error),qPrintable(error));
        }
        {
            SqliteCanonicalDatasetStore migrated(path); QString error;
            QVERIFY2(migrated.open(&error),qPrintable(error));
            const auto restored=migrated.loadDataset("fixture","series",&error);
            QVERIFY2(restored.has_value(),qPrintable(error));
            QCOMPARE(restored->observations.size(),qsizetype(1));
        }
        SqliteMacroEventStore events(path); QString error;
        QVERIFY2(events.open(&error),qPrintable(error));
        QSqlQuery version;
        QVERIFY(events.upsertRevision(fixture("r1",3.2),&error));
    }
    void retainsRevisionsAndUpsertsIdempotently() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        const QString path=dir.filePath(QStringLiteral("events.sqlite"));
        SqliteCanonicalDatasetStore schema(path); QString error;
        QVERIFY2(schema.open(&error),qPrintable(error));
        SqliteMacroEventStore store(path); QVERIFY2(store.open(&error),qPrintable(error));
        MacroEventIngestionService ingestion(store);
        auto a=fixture("r1",3.2), b=fixture("r2",3.3);
        QVERIFY2(ingestion.persist(a,&error),qPrintable(error));
        QVERIFY2(ingestion.persist(a,&error),qPrintable(error));
        QVERIFY2(ingestion.persist(b,&error),qPrintable(error));
        MacroEventQuery q; q.fromUtc=QDateTime::fromString("2026-12-01T00:00:00Z",Qt::ISODate);
        q.toUtc=QDateTime::fromString("2026-12-31T23:59:59Z",Qt::ISODate); q.pageSize=1;
        auto first=store.query(q,&error); QVERIFY2(first.has_value(),qPrintable(error));
        QCOMPARE(first->events.size(),qsizetype(1)); QVERIFY(first->hasMore);
        q.pageSize=10; auto all=store.query(q,&error); QVERIFY(all.has_value());
        QCOMPARE(all->events.size(),qsizetype(2));
        QCOMPARE(all->events.at(0).revisionId,QStringLiteral("r2"));
    }
};
QTEST_GUILESS_MAIN(MacroEventStoreTest)
#include "tst_macro_event_store.moc"
