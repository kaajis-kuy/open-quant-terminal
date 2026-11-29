#include "core/storage/ExplorerSqlQueryBuilder.h"

#include <QtTest>

using namespace oqt::application;
using namespace oqt::storage;

class ExplorerSqlQueryBuilderTest final : public QObject {
    Q_OBJECT

private slots:
    void compilesMarketFiltersAsBoundValues() {
        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Market;
        query.filters = {
            {ExplorerField::Timestamp, FilterOperator::GreaterOrEqual,
             QStringLiteral("2026-01-01T00:00:00Z")},
            {ExplorerField::Close, FilterOperator::GreaterThan, QStringLiteral("100.5")},
            {ExplorerField::Volume, FilterOperator::IsNull, {}}
        };
        query.sorting = {{ExplorerField::Close, SortDirection::Descending}};
        query.pageSize = 50;
        query.offset = 100;

        QString error;
        const auto plan = ExplorerSqlQueryBuilder::build(query, &error);
        QVERIFY2(plan.has_value(), qPrintable(error));
        QVERIFY(plan->whereClause.contains(QStringLiteral("b.timestamp_ms >= ?")));
        QVERIFY(plan->whereClause.contains(QStringLiteral("b.close > ?")));
        QVERIFY(plan->whereClause.contains(QStringLiteral("b.volume IS NULL")));
        QCOMPARE(plan->bindings.size(), 2);
        QCOMPARE(plan->bindings.at(1).toDouble(), 100.5);
        QCOMPARE(plan->limit, qint64(50));
        QCOMPARE(plan->offset, qint64(100));
        QVERIFY(plan->orderByClause.startsWith(QStringLiteral("ORDER BY b.close DESC")));
        QVERIFY(plan->orderByClause.contains(QStringLiteral("b.timestamp_ms ASC")));
    }

    void compilesEconomicOrFiltersAndStableKey() {
        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Economic;
        query.filterLogic = FilterLogic::Any;
        query.filters = {
            {ExplorerField::SeriesId, FilterOperator::Contains, QStringLiteral("GDP")},
            {ExplorerField::Value, FilterOperator::LessThan, QStringLiteral("12.5")}
        };
        query.sorting = {{ExplorerField::Period, SortDirection::Descending}};

        const auto plan = ExplorerSqlQueryBuilder::build(query);
        QVERIFY(plan.has_value());
        QVERIFY(plan->whereClause.contains(QStringLiteral(" OR ")));
        QVERIFY(plan->whereClause.contains(QStringLiteral("o.series_id LIKE ?")));
        QVERIFY(plan->whereClause.contains(QStringLiteral("o.value < ?")));
        QVERIFY(plan->orderByClause.contains(QStringLiteral("o.period DESC")));
        QVERIFY(plan->orderByClause.contains(QStringLiteral("o.series_id ASC")));
        QVERIFY(plan->orderByClause.contains(QStringLiteral("o.denominator ASC")));
        QCOMPARE(plan->bindings.at(0).toString(), QStringLiteral("%GDP%"));
    }

    void escapesLikeWildcardsAndKeepsInputOutOfSql() {
        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Economic;
        const QString hostile = QStringLiteral("x%' OR 1=1 --_%");
        query.filters = {
            {ExplorerField::SeriesId, FilterOperator::Contains, hostile}
        };

        const auto plan = ExplorerSqlQueryBuilder::build(query);
        QVERIFY(plan.has_value());
        QVERIFY(!plan->whereClause.contains(hostile));
        QCOMPARE(plan->bindings.size(), 1);
        QCOMPARE(plan->bindings.first().toString(),
                 QStringLiteral("%x\\%' OR 1=1 --\\_\\%%"));
    }

    void rejectsInvalidSpecifications() {
        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Market;
        query.filters = {
            {ExplorerField::Geography, FilterOperator::Equal, QStringLiteral("US")}
        };
        QString error;
        const auto plan = ExplorerSqlQueryBuilder::build(query, &error);
        QVERIFY(!plan.has_value());
        QVERIFY(error.contains(QStringLiteral("outside the selected domain")));
    }

    void usesIsNotNullWithoutBinding() {
        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Market;
        query.filters = {
            {ExplorerField::AdjustedClose, FilterOperator::IsNotNull, {}}
        };
        const auto plan = ExplorerSqlQueryBuilder::build(query);
        QVERIFY(plan.has_value());
        QCOMPARE(plan->whereClause, QStringLiteral("WHERE b.adjusted_close IS NOT NULL"));
        QVERIFY(plan->bindings.isEmpty());
    }
};

QTEST_GUILESS_MAIN(ExplorerSqlQueryBuilderTest)
#include "tst_explorer_sql_query_builder.moc"
