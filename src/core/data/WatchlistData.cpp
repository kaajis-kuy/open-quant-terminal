#include "core/data/WatchlistData.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace oqt::data {

QStringList Watchlist::validate() const {
    QStringList errors;
    if (id.trimmed().isEmpty()) errors.append(QStringLiteral("watchlist id is required"));
    if (name.trimmed().isEmpty()) errors.append(QStringLiteral("watchlist name is required"));
    if (name.trimmed().size() > 100) errors.append(QStringLiteral("watchlist name must be at most 100 characters"));
    return errors;
}

QStringList LocalAlertRule::validate() const {
    QStringList errors;
    if (id.trimmed().isEmpty()) errors.append(QStringLiteral("alert rule id is required"));
    if (instrumentId.trimmed().isEmpty()) errors.append(QStringLiteral("instrument id is required"));
    if (providerId.trimmed().isEmpty()) errors.append(QStringLiteral("provider id is required"));
    if (interval.trimmed().isEmpty()) errors.append(QStringLiteral("interval is required"));
    if (direction != AlertDirection::CrossesAbove && direction != AlertDirection::CrossesBelow)
        errors.append(QStringLiteral("alert direction is not supported"));
    if (!std::isfinite(threshold) || threshold <= 0.0)
        errors.append(QStringLiteral("alert threshold must be finite and greater than zero"));
    return errors;
}

QVector<LocalAlertEvent> evaluateLocalAlert(
    const LocalAlertRule& rule,
    const QVector<CanonicalMarketBar>& bars,
    const QDateTime& evaluatedAtUtc) {
    if (!rule.enabled || !rule.validate().isEmpty() || !evaluatedAtUtc.isValid())
        return {};

    QVector<CanonicalMarketBar> ordered;
    ordered.reserve(bars.size());
    for (const auto& bar : bars) {
        if (bar.timestamp.isValid() && std::isfinite(bar.close))
            ordered.append(bar);
    }
    std::sort(ordered.begin(), ordered.end(), [](const auto& left, const auto& right) {
        return left.timestamp.toUTC() < right.timestamp.toUTC();
    });

    QVector<LocalAlertEvent> events;
    for (qsizetype i = 1; i < ordered.size(); ++i) {
        const double previous = ordered.at(i - 1).close;
        const double current = ordered.at(i).close;
        const bool crossed = rule.direction == AlertDirection::CrossesAbove
            ? previous <= rule.threshold && current > rule.threshold
            : previous >= rule.threshold && current < rule.threshold;
        if (crossed) {
            LocalAlertEvent event{rule.id, ordered.at(i).timestamp.toUTC(), current,
                                  evaluatedAtUtc.toUTC()};
            event.instrumentId = rule.instrumentId;
            event.direction = rule.direction;
            event.threshold = rule.threshold;
            events.append(std::move(event));
        }
    }
    return events;
}

} // namespace oqt::data
