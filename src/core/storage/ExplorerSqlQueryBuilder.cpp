#include "core/storage/ExplorerSqlQueryBuilder.h"

#include <QDate>
#include <algorithm>
#include <QDateTime>
#include <QStringList>

namespace oqt::storage {
namespace {

using oqt::application::ExplorerDomain;
using oqt::application::ExplorerField;
using oqt::application::ExplorerFilter;
using oqt::application::FilterOperator;
using oqt::application::SortDirection;

void setError(QString* target, const QString& message) {
    if (target) *target = message;
}

QString columnFor(ExplorerDomain domain, ExplorerField field) {
    if (domain == ExplorerDomain::Market) {
        switch (field) {
        case ExplorerField::Timestamp: return QStringLiteral("b.timestamp_ms");
        case ExplorerField::Open: return QStringLiteral("b.open");
        case ExplorerField::High: return QStringLiteral("b.high");
        case ExplorerField::Low: return QStringLiteral("b.low");
        case ExplorerField::Close: return QStringLiteral("b.close");
        case ExplorerField::AdjustedClose: return QStringLiteral("b.adjusted_close");
        case ExplorerField::Volume: return QStringLiteral("b.volume");
        default: return {};
        }
    }

    switch (field) {
    case ExplorerField::SeriesId: return QStringLiteral("o.series_id");
    case ExplorerField::Period: return QStringLiteral("o.period");
    case ExplorerField::Value: return QStringLiteral("o.value");
    case ExplorerField::Unit: return QStringLiteral("o.unit");
    case ExplorerField::Frequency: return QStringLiteral("o.frequency");
    case ExplorerField::Geography: return QStringLiteral("o.geography");
    case ExplorerField::SeasonalAdjustment: return QStringLiteral("o.seasonal_adjustment");
    case ExplorerField::MeasureType: return QStringLiteral("o.measure_type");
    case ExplorerField::Currency: return QStringLiteral("o.currency");
    case ExplorerField::BaseCurrency: return QStringLiteral("o.base_currency");
    case ExplorerField::QuoteCurrency: return QStringLiteral("o.quote_currency");
    case ExplorerField::ScaleMultiplier: return QStringLiteral("o.scale_multiplier");
    case ExplorerField::Denominator: return QStringLiteral("o.denominator");
    default: return {};
    }
}

QString operatorSql(FilterOperator operation) {
    switch (operation) {
    case FilterOperator::Equal: return QStringLiteral("=");
    case FilterOperator::NotEqual: return QStringLiteral("<>");
    case FilterOperator::LessThan: return QStringLiteral("<");
    case FilterOperator::LessOrEqual: return QStringLiteral("<=");
    case FilterOperator::GreaterThan: return QStringLiteral(">");
    case FilterOperator::GreaterOrEqual: return QStringLiteral(">=");
    default: return {};
    }
}

QString escapeLike(QString value) {
    value.replace(QStringLiteral("\\"), QStringLiteral("\\\\"));
    value.replace(QStringLiteral("%"), QStringLiteral("\\%"));
    value.replace(QStringLiteral("_"), QStringLiteral("\\_"));
    return value;
}

QVariant bindingFor(const ExplorerFilter& filter) {
    if (filter.field == ExplorerField::Timestamp) {
        return QDateTime::fromString(filter.value, Qt::ISODate).toUTC().toMSecsSinceEpoch();
    }
    if (filter.field == ExplorerField::Period) {
        return QDate::fromString(filter.value, Qt::ISODate).toString(Qt::ISODate);
    }
    switch (filter.field) {
    case ExplorerField::Open: case ExplorerField::High: case ExplorerField::Low:
    case ExplorerField::Close: case ExplorerField::AdjustedClose:
    case ExplorerField::Volume: case ExplorerField::Value:
    case ExplorerField::ScaleMultiplier:
        return filter.value.toDouble();
    default:
        return filter.value;
    }
}

QString directionSql(SortDirection direction) {
    return direction == SortDirection::Ascending
        ? QStringLiteral(" ASC") : QStringLiteral(" DESC");
}

} // namespace

std::optional<ExplorerSqlQueryPlan> ExplorerSqlQueryBuilder::build(
    const oqt::application::ExplorerQuerySpecification& specification,
    QString* errorMessage) {
    const QStringList validationErrors = specification.validate();
    if (!validationErrors.isEmpty()) {
        setError(errorMessage, validationErrors.join(QStringLiteral("; ")));
        return std::nullopt;
    }

    ExplorerSqlQueryPlan plan;
    plan.limit = specification.pageSize;
    plan.offset = specification.offset;

    QStringList predicates;
    for (const ExplorerFilter& filter : specification.filters) {
        const QString column = columnFor(specification.domain, filter.field);
        if (column.isEmpty()) {
            setError(errorMessage, QStringLiteral("unsupported Explorer field"));
            return std::nullopt;
        }

        if (filter.operation == FilterOperator::IsNull) {
            predicates.append(column + QStringLiteral(" IS NULL"));
        } else if (filter.operation == FilterOperator::IsNotNull) {
            predicates.append(column + QStringLiteral(" IS NOT NULL"));
        } else if (filter.operation == FilterOperator::Contains
                   || filter.operation == FilterOperator::StartsWith) {
            const QString pattern = filter.operation == FilterOperator::Contains
                ? QStringLiteral("%") + escapeLike(filter.value) + QStringLiteral("%")
                : escapeLike(filter.value) + QStringLiteral("%");
            predicates.append(column + QStringLiteral(" LIKE ? ESCAPE '\\'"));
            plan.bindings.append(pattern);
        } else {
            const QString operation = operatorSql(filter.operation);
            if (operation.isEmpty()) {
                setError(errorMessage, QStringLiteral("unsupported Explorer filter operator"));
                return std::nullopt;
            }
            predicates.append(column + QLatin1Char(' ') + operation + QStringLiteral(" ?"));
            plan.bindings.append(bindingFor(filter));
        }
    }

    if (!predicates.isEmpty()) {
        const QString joiner = specification.filterLogic == oqt::application::FilterLogic::All
            ? QStringLiteral(" AND ") : QStringLiteral(" OR ");
        plan.whereClause = QStringLiteral("WHERE ") + predicates.join(joiner);
    }

    QStringList ordering;
    for (const auto& sort : specification.sorting) {
        const QString column = columnFor(specification.domain, sort.field);
        if (column.isEmpty()) {
            setError(errorMessage, QStringLiteral("unsupported Explorer sort field"));
            return std::nullopt;
        }
        ordering.append(column + directionSql(sort.direction));
    }

    // Append the complete stable key so equal user-selected sort values never
    // cause rows to move nondeterministically between pages.
    const QStringList stableKey = specification.domain == ExplorerDomain::Market
        ? QStringList{QStringLiteral("b.timestamp_ms")}
        : QStringList{QStringLiteral("o.series_id"), QStringLiteral("o.period"),
                      QStringLiteral("o.unit"), QStringLiteral("o.frequency"),
                      QStringLiteral("o.geography"), QStringLiteral("o.seasonal_adjustment"),
                      QStringLiteral("o.measure_type"), QStringLiteral("o.currency"),
                      QStringLiteral("o.base_currency"), QStringLiteral("o.quote_currency"),
                      QStringLiteral("o.denominator"), QStringLiteral("o.realtime_start"),
                      QStringLiteral("o.realtime_end")};
    for (const QString& key : stableKey) {
        const bool alreadyPresent = std::any_of(ordering.cbegin(), ordering.cend(),
            [&key](const QString& item) { return item.startsWith(key + QLatin1Char(' ')); });
        if (!alreadyPresent) ordering.append(key + QStringLiteral(" ASC"));
    }
    plan.orderByClause = QStringLiteral("ORDER BY ") + ordering.join(QStringLiteral(", "));
    return plan;
}

} // namespace oqt::storage
