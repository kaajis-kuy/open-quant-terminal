#include "core/data/MacroEvent.h"

#include <QTimeZone>

#include <cmath>
#include <limits>

namespace oqt::data {

QStringList MacroEventRevision::validate() const {
    QStringList errors;
    if (providerId.trimmed().isEmpty()) errors << QStringLiteral("providerId is required");
    if (eventId.trimmed().isEmpty()) errors << QStringLiteral("eventId is required");
    if (revisionId.trimmed().isEmpty()) errors << QStringLiteral("revisionId is required");
    if (eventType.trimmed().isEmpty()) errors << QStringLiteral("eventType is required");
    if (geography.trimmed().isEmpty()) errors << QStringLiteral("geography is required");
    if (!scheduledAt.isValid() || scheduledAt.timeSpec() == Qt::LocalTime)
        errors << QStringLiteral("scheduledAt must be a valid offset-aware timestamp");
    const QByteArray zoneId = timeZoneId.trimmed().toUtf8();
    if (zoneId.isEmpty() || !QTimeZone::isTimeZoneIdAvailable(zoneId))
        errors << QStringLiteral("timeZoneId must be a valid IANA timezone identifier");
    if (actualReleaseAt.has_value()
        && (!actualReleaseAt->isValid() || actualReleaseAt->timeSpec() == Qt::LocalTime))
        errors << QStringLiteral("actualReleaseAt must be a valid offset-aware timestamp");
    if (unit.trimmed().isEmpty()) errors << QStringLiteral("unit is required");
    if (!revisedAt.isValid() || revisedAt.timeSpec() == Qt::LocalTime)
        errors << QStringLiteral("revisedAt must be a valid offset-aware timestamp");
    const auto finite = [](const std::optional<double>& value) {
        return !value.has_value() || std::isfinite(*value);
    };
    if (!finite(actualValue) || !finite(previousValue) || !finite(forecastValue))
        errors << QStringLiteral("event values must be finite when present");
    const int statusValue = static_cast<int>(status);
    if (statusValue < static_cast<int>(MacroEventStatus::Scheduled)
        || statusValue > static_cast<int>(MacroEventStatus::Delayed))
        errors << QStringLiteral("status is invalid");
    if (status == MacroEventStatus::Released && !actualReleaseAt.has_value())
        errors << QStringLiteral("released events require actualReleaseAt");
    return errors;
}

QStringList MacroEventQuery::validate() const {
    QStringList errors;
    if (providerId.trimmed().size() > 128)
        errors << QStringLiteral("providerId is too long");
    if (geography.trimmed().size() > 128)
        errors << QStringLiteral("geography is too long");
    if (eventType.trimmed().size() > 128)
        errors << QStringLiteral("eventType is too long");
    if (status.has_value()) {
        const int value = static_cast<int>(*status);
        if (value < static_cast<int>(MacroEventStatus::Scheduled)
            || value > static_cast<int>(MacroEventStatus::Delayed))
            errors << QStringLiteral("status filter is invalid");
    }
    if (asOfUtc.has_value()
        && (!asOfUtc->isValid() || asOfUtc->timeSpec() == Qt::LocalTime))
        errors << QStringLiteral("asOfUtc must be a valid offset-aware timestamp");
    if (!fromUtc.isValid() || fromUtc.timeSpec() == Qt::LocalTime
        || !toUtc.isValid() || toUtc.timeSpec() == Qt::LocalTime)
        errors << QStringLiteral("query bounds must be valid offset-aware timestamps");
    else if (fromUtc > toUtc)
        errors << QStringLiteral("query fromUtc cannot be after toUtc");
    if (pageSize < 1 || pageSize > 1000)
        errors << QStringLiteral("pageSize must be between 1 and 1000");
    if (offset < 0)
        errors << QStringLiteral("offset cannot be negative");
    else if (pageSize >= 1 && pageSize <= 1000
             && offset > std::numeric_limits<qint64>::max() - pageSize - 1)
        errors << QStringLiteral("offset is too large");
    return errors;
}

} // namespace oqt::data
