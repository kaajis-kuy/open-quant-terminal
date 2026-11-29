#include "application/MacroCalendarQuery.h"

#include <QtTest>

using namespace oqt::application;

class MacroCalendarQueryTest final : public QObject {
    Q_OBJECT
private slots:
    void rejectsInvalidBoundsAndFiltersBeforeLoader() {
        bool called = false;
        MacroCalendarQuery query([&called](const oqt::data::MacroEventQuery&, QString*)
            -> std::optional<oqt::data::MacroEventPage> { called = true; return {}; });
        MacroCalendarQuerySpecification spec;
        QString error;
        QVERIFY(!query.execute(spec, &error));
        QVERIFY(error.contains(QStringLiteral("offset-aware")));
        spec.fromUtc = QDateTime::fromString("2026-12-01T00:00:00Z", Qt::ISODate);
        spec.toUtc = QDateTime::fromString("2026-11-01T00:00:00Z", Qt::ISODate);
        QVERIFY(!query.execute(spec, &error));
        QVERIFY(error.contains(QStringLiteral("cannot be after")));
        spec.toUtc = QDateTime::fromString("2026-12-31T00:00:00Z", Qt::ISODate);
        spec.pageSize = 501;
        QVERIFY(!query.execute(spec, &error));
        QVERIFY(error.contains(QStringLiteral("page size")));
        spec.pageSize = 100;
        spec.offset = -1;
        QVERIFY(!query.execute(spec, &error));
        QVERIFY(!called);
    }

    void forwardsNormalizedSpecificationAndClearsError() {
        bool called = false;
        MacroCalendarQuery query([&called](const oqt::data::MacroEventQuery& request, QString*)
            -> std::optional<oqt::data::MacroEventPage> {
            called = true;
            QCOMPARE(request.providerId, QStringLiteral("fred"));
            QCOMPARE(request.geography, QStringLiteral("US"));
            QCOMPARE(request.eventType, QStringLiteral("inflation"));
            QCOMPARE(request.pageSize, qsizetype(25));
            QCOMPARE(request.offset, qint64(50));
            QVERIFY(request.asOfUtc.has_value());
            oqt::data::MacroEventPage page;
            page.pageSize = request.pageSize;
            page.offset = request.offset;
            return page;
        });
        MacroCalendarQuerySpecification spec;
        spec.providerId = QStringLiteral(" fred ");
        spec.geography = QStringLiteral(" US ");
        spec.eventType = QStringLiteral(" inflation ");
        spec.fromUtc = QDateTime::fromString("2026-12-01T00:00:00Z", Qt::ISODate);
        spec.toUtc = QDateTime::fromString("2026-12-31T23:59:59Z", Qt::ISODate);
        spec.asOfUtc = QDateTime::fromString("2026-11-29T00:00:00Z", Qt::ISODate);
        spec.pageSize = 25;
        spec.offset = 50;
        QString error = QStringLiteral("stale");
        const auto result = query.execute(spec, &error);
        QVERIFY(result.has_value());
        QVERIFY(called);
        QVERIFY(error.isEmpty());
    }

    void reportsMissingLoader() {
        MacroCalendarQuery query({});
        MacroCalendarQuerySpecification spec;
        QString error;
        QVERIFY(!query.execute(spec, &error));
        QCOMPARE(error, QStringLiteral("Macro calendar is unavailable"));
    }
};

QTEST_GUILESS_MAIN(MacroCalendarQueryTest)
#include "tst_macro_calendar_query.moc"
