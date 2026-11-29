#pragma once

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>
#include <optional>

namespace oqt::data {

enum class MacroEventStatus { Scheduled = 0, Released = 1, Cancelled = 2, Delayed = 3 };

struct MacroEventRevision {
    QString providerId;
    QString eventId;
    QString revisionId;
    QString sourceUrl;
    QString eventType;
    QString geography;
    QDateTime scheduledAt;
    QString timeZoneId;
    std::optional<QDateTime> actualReleaseAt;
    std::optional<double> actualValue;
    std::optional<double> previousValue;
    std::optional<double> forecastValue;
    QString unit;
    MacroEventStatus status = MacroEventStatus::Scheduled;
    QDateTime revisedAt;

    [[nodiscard]] QStringList validate() const;
};

struct MacroEventQuery {
    QString providerId;
    QString geography;
    QString eventType;
    std::optional<MacroEventStatus> status;
    std::optional<QDateTime> asOfUtc;
    QDateTime fromUtc;
    QDateTime toUtc;
    qsizetype pageSize = 100;
    qint64 offset = 0;

    [[nodiscard]] QStringList validate() const;
};

struct MacroEventPage {
    QVector<MacroEventRevision> events;
    bool hasMore = false;
    qint64 offset = 0;
    qsizetype pageSize = 0;
};

} // namespace oqt::data
