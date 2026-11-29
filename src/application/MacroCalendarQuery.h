#pragma once

#include "core/data/MacroEvent.h"

#include <functional>
#include <limits>
#include <optional>
#include <utility>

namespace oqt::application {

struct MacroCalendarQuerySpecification {
    QString providerId;
    QString geography;
    QString eventType;
    std::optional<oqt::data::MacroEventStatus> status;
    QDateTime fromUtc;
    QDateTime toUtc;
    std::optional<QDateTime> asOfUtc;
    qsizetype pageSize = 100;
    qint64 offset = 0;

    [[nodiscard]] QStringList validate() const {
        QStringList errors;
        if (!fromUtc.isValid() || fromUtc.timeSpec() == Qt::LocalTime
            || !toUtc.isValid() || toUtc.timeSpec() == Qt::LocalTime) {
            errors << QStringLiteral("calendar bounds must be valid offset-aware timestamps");
        } else if (fromUtc > toUtc) {
            errors << QStringLiteral("calendar fromUtc cannot be after toUtc");
        }
        if (asOfUtc.has_value()
            && (!asOfUtc->isValid() || asOfUtc->timeSpec() == Qt::LocalTime))
            errors << QStringLiteral("calendar asOfUtc must be a valid offset-aware timestamp");
        if (providerId.trimmed().size() > 128
            || geography.trimmed().size() > 128
            || eventType.trimmed().size() > 128)
            errors << QStringLiteral("calendar filter exceeds 128 characters");
        if (status.has_value()) {
            const int value = static_cast<int>(*status);
            if (value < static_cast<int>(oqt::data::MacroEventStatus::Scheduled)
                || value > static_cast<int>(oqt::data::MacroEventStatus::Delayed))
                errors << QStringLiteral("calendar status filter is invalid");
        }
        if (pageSize < 1 || pageSize > 500)
            errors << QStringLiteral("calendar page size must be between 1 and 500");
        if (offset < 0)
            errors << QStringLiteral("calendar offset is invalid");
        else if (pageSize >= 1 && pageSize <= 500
                 && offset > std::numeric_limits<qint64>::max() - pageSize - 1)
            errors << QStringLiteral("calendar offset is invalid");
        return errors;
    }

    [[nodiscard]] oqt::data::MacroEventQuery toStorageQuery() const {
        oqt::data::MacroEventQuery query;
        query.providerId = providerId.trimmed();
        query.geography = geography.trimmed();
        query.eventType = eventType.trimmed();
        query.status = status;
        query.fromUtc = fromUtc;
        query.toUtc = toUtc;
        query.asOfUtc = asOfUtc;
        query.pageSize = pageSize;
        query.offset = offset;
        return query;
    }
};

class MacroCalendarQuery final {
public:
    using Loader = std::function<std::optional<oqt::data::MacroEventPage>(
        const oqt::data::MacroEventQuery&, QString*)>;

    explicit MacroCalendarQuery(Loader loader) : m_loader(std::move(loader)) {}

    [[nodiscard]] std::optional<oqt::data::MacroEventPage> execute(
        const MacroCalendarQuerySpecification& specification,
        QString* errorMessage = nullptr) const {
        if (!m_loader) {
            if (errorMessage) *errorMessage = QStringLiteral("Macro calendar is unavailable");
            return std::nullopt;
        }
        const auto errors = specification.validate();
        if (!errors.isEmpty()) {
            if (errorMessage) *errorMessage = errors.join(QStringLiteral("; "));
            return std::nullopt;
        }
        auto result = m_loader(specification.toStorageQuery(), errorMessage);
        if (!result && errorMessage && errorMessage->isEmpty())
            *errorMessage = QStringLiteral("Macro calendar query failed");
        if (result && errorMessage) errorMessage->clear();
        return result;
    }

private:
    Loader m_loader;
};

} // namespace oqt::application
