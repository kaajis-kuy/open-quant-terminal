#pragma once

#include <QDate>
#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

#include <cmath>
#include <limits>

namespace oqt::application {

// Typed, provider-neutral query contract shared by the Market and Economic
// Explorer. SQL identifiers are deliberately not part of this public API.
enum class ExplorerDomain { Market, Economic };
enum class FilterLogic { All, Any };
enum class FilterOperator {
    Equal, NotEqual, LessThan, LessOrEqual, GreaterThan, GreaterOrEqual,
    Contains, StartsWith, IsNull, IsNotNull
};
enum class SortDirection { Ascending, Descending };
enum class ExplorerField {
    Timestamp, Open, High, Low, Close, AdjustedClose, Volume,
    SeriesId, Period, Value, Unit, Frequency, Geography,
    SeasonalAdjustment, MeasureType, Currency, BaseCurrency,
    QuoteCurrency, ScaleMultiplier, Denominator
};

struct ExplorerFilter {
    ExplorerField field = ExplorerField::Timestamp;
    FilterOperator operation = FilterOperator::Equal;
    QString value;
};

struct ExplorerSort {
    ExplorerField field = ExplorerField::Timestamp;
    SortDirection direction = SortDirection::Ascending;
};

struct ExplorerQuerySpecification {
    ExplorerDomain domain = ExplorerDomain::Market;
    QVector<ExplorerFilter> filters;
    FilterLogic filterLogic = FilterLogic::All;
    QVector<ExplorerSort> sorting;
    qsizetype pageSize = 200;
    qint64 offset = 0;

    [[nodiscard]] QStringList validate() const {
        QStringList errors;
        if (pageSize <= 0 || pageSize > 5000)
            errors.append(QStringLiteral("pageSize must be between 1 and 5000"));
        if (offset < 0)
            errors.append(QStringLiteral("offset cannot be negative"));
        else if (offset > std::numeric_limits<qint64>::max() - pageSize)
            errors.append(QStringLiteral("offset and pageSize exceed the supported range"));

        for (qsizetype i = 0; i < filters.size(); ++i) {
            const auto& filter = filters.at(i);
            const bool marketField = isMarketField(filter.field);
            const bool economicField = isEconomicField(filter.field);
            if ((domain == ExplorerDomain::Market && !marketField)
                || (domain == ExplorerDomain::Economic && !economicField)) {
                errors.append(QStringLiteral("filter %1 uses a field outside the selected domain").arg(i));
                continue;
            }
            const bool nullCheck = filter.operation == FilterOperator::IsNull
                || filter.operation == FilterOperator::IsNotNull;
            if (nullCheck) {
                if (!filter.value.isEmpty())
                    errors.append(QStringLiteral("filter %1 null checks must not include a value").arg(i));
                continue;
            }
            if (filter.value.trimmed().isEmpty()) {
                errors.append(QStringLiteral("filter %1 requires a non-empty value").arg(i));
                continue;
            }
            if (!supportsOperator(filter.field, filter.operation))
                errors.append(QStringLiteral("filter %1 uses an unsupported operator for its field").arg(i));
            if (isNumericField(filter.field)) {
                bool ok = false;
                const double number = filter.value.toDouble(&ok);
                if (!ok || !std::isfinite(number))
                    errors.append(QStringLiteral("filter %1 requires a finite numeric value").arg(i));
            } else if (filter.field == ExplorerField::Timestamp
                       || filter.field == ExplorerField::Period) {
                const bool valid = filter.field == ExplorerField::Timestamp
                    ? QDateTime::fromString(filter.value, Qt::ISODate).isValid()
                    : QDate::fromString(filter.value, Qt::ISODate).isValid();
                if (!valid)
                    errors.append(QStringLiteral("filter %1 requires an ISO date/time value").arg(i));
            }
        }

        for (qsizetype i = 0; i < sorting.size(); ++i) {
            const auto field = sorting.at(i).field;
            if ((domain == ExplorerDomain::Market && !isMarketField(field))
                || (domain == ExplorerDomain::Economic && !isEconomicField(field)))
                errors.append(QStringLiteral("sort %1 uses a field outside the selected domain").arg(i));
            for (qsizetype previous = 0; previous < i; ++previous) {
                if (sorting.at(previous).field == field) {
                    errors.append(QStringLiteral("sort fields must be unique"));
                    break;
                }
            }
        }
        return errors;
    }

private:
    static bool isMarketField(ExplorerField field) {
        return field >= ExplorerField::Timestamp && field <= ExplorerField::Volume;
    }
    static bool isEconomicField(ExplorerField field) {
        return field >= ExplorerField::SeriesId && field <= ExplorerField::Denominator;
    }
    static bool isNumericField(ExplorerField field) {
        switch (field) {
        case ExplorerField::Open: case ExplorerField::High: case ExplorerField::Low:
        case ExplorerField::Close: case ExplorerField::AdjustedClose:
        case ExplorerField::Volume: case ExplorerField::Value:
        case ExplorerField::ScaleMultiplier:
            return true;
        default: return false;
        }
    }
    static bool isTextField(ExplorerField field) {
        switch (field) {
        case ExplorerField::SeriesId: case ExplorerField::Unit:
        case ExplorerField::Frequency: case ExplorerField::Geography:
        case ExplorerField::SeasonalAdjustment: case ExplorerField::MeasureType:
        case ExplorerField::Currency: case ExplorerField::BaseCurrency:
        case ExplorerField::QuoteCurrency: case ExplorerField::Denominator:
            return true;
        default: return false;
        }
    }
    static bool supportsOperator(ExplorerField field, FilterOperator operation) {
        if (operation == FilterOperator::Contains || operation == FilterOperator::StartsWith)
            return isTextField(field);
        return true;
    }
};

} // namespace oqt::application
