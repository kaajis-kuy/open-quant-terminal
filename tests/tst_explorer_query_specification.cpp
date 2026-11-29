#include "application/ExplorerQuerySpecification.h"

#include <QtTest>\n\n#include <limits>

using namespace oqt::application;

class ExplorerQuerySpecificationTest final : public QObject {
    Q_OBJECT

private slots:
    void acceptsDefaultMarketQuery() {
        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Market;
        QVERIFY(query.validate().isEmpty());
    }

    void acceptsValidMarketFiltersAndSorts() {
        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Market;
        query.filters = {
            {ExplorerField::Timestamp, FilterOperator::GreaterOrEqual,
             QStringLiteral("2026-01-01T00:00:00Z")},
            {ExplorerField::Close, FilterOperator::GreaterThan, QStringLiteral("100.5")},
            {ExplorerField::Volume, FilterOperator::IsNull, {}}
        };
        query.sorting = {
            {ExplorerField::Timestamp, SortDirection::Descending},
            {ExplorerField::Close, SortDirection::Ascending}
        };
        QVERIFY(query.validate().isEmpty());
    }

    void acceptsValidEconomicFilters() {
        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Economic;
        query.filterLogic = FilterLogic::Any;
        query.filters = {
            {ExplorerField::SeriesId, FilterOperator::Contains, QStringLiteral("GDP")},
            {ExplorerField::Period, FilterOperator::GreaterOrEqual, QStringLiteral("2020-01-01")},
            {ExplorerField::Value, FilterOperator::LessThan, QStringLiteral("12.75")}
        };
        QVERIFY(query.validate().isEmpty());
    }

    void rejectsInvalidPageWindow() {
        ExplorerQuerySpecification query;
        query.pageSize = 0;
        query.offset = -1;
        const auto errors = query.validate();
        QCOMPARE(errors.size(), 2);
    }

    void rejectsOverflowingPageWindow() {
        ExplorerQuerySpecification query;
        query.offset = std::numeric_limits<qint64>::max();
        QVERIFY(query.validate().contains(
            QStringLiteral("offset and pageSize exceed the supported range")));
    }

    void rejectsCrossDomainFields() {
        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Market;
        query.filters.append({ExplorerField::Geography, FilterOperator::Equal,
                              QStringLiteral("US")});
        query.sorting.append({ExplorerField::Period, SortDirection::Ascending});
        QCOMPARE(query.validate().size(), 2);
    }

    void rejectsInvalidNumericAndDateValues() {
        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Market;
        query.filters = {
            {ExplorerField::Close, FilterOperator::Equal, QStringLiteral("not-a-number")},
            {ExplorerField::Timestamp, FilterOperator::Equal, QStringLiteral("yesterday")}
        };
        QCOMPARE(query.validate().size(), 2);
    }

    void rejectsTextOperatorsOnNumericFields() {
        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Market;
        query.filters.append({ExplorerField::Volume, FilterOperator::Contains,
                              QStringLiteral("100")});
        QCOMPARE(query.validate().size(), 1);
    }

    void validatesNullSemantics() {
        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Market;
        query.filters = {
            {ExplorerField::AdjustedClose, FilterOperator::IsNull, {}},
            {ExplorerField::Volume, FilterOperator::IsNotNull, QStringLiteral("0")}
        };
        QCOMPARE(query.validate().size(), 1);
    }

    void rejectsDuplicateSortFields() {
        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Economic;
        query.sorting = {
            {ExplorerField::Period, SortDirection::Ascending},
            {ExplorerField::Period, SortDirection::Descending}
        };
        QCOMPARE(query.validate().size(), 1);
    }
};

QTEST_GUILESS_MAIN(ExplorerQuerySpecificationTest)
#include "tst_explorer_query_specification.moc"
