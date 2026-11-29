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
        spec.offset = 0;
        spec.providerId = QString(129, QLatin1Char('x'));
        QVERIFY(!query.execute(spec, &error));
        spec.providerId.clear();
        spec.status = static_cast<oqt::data::MacroEventStatus>(99);
        QVERIFY(!query.execute(spec, &error));
        spec.status.reset();
        spec.asOfUtc = QDateTime(QDate(2026, 12, 1), QTime(0, 0));
        QVERIFY(!query.execute(spec, &error));
        QVERIFY(!called);
    }

    void forwardsNormalizedSpecificationAndClearsError() {
        bool called = false;
        oqt::data::MacroEventQuery captured;
        MacroCalendarQuery query([&called, &captured](const oqt::data::MacroEventQuery& request, QString*)
            -> std::optional<oqt::data::MacroEventPage> {
            called = true;
            captured = request;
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
        QCOMPARE(captured.providerId, QStringLiteral("fred"));
        QCOMPARE(captured.geography, QStringLiteral("US"));
        QCOMPARE(captured.eventType, QStringLiteral("inflation"));
        QCOMPARE(captured.pageSize, qsizetype(25));
        QCOMPARE(captured.offset, qint64(50));
        QVERIFY(captured.asOfUtc.has_value());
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
