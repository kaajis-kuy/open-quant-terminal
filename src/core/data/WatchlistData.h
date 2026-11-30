#pragma once

#include "core/data/MarketData.h"

#include <QDateTime>
#include <QString>
#include <QStringList>
#include <QVector>

namespace oqt::data {

struct Watchlist {
    QString id;
    QString name;
    QDateTime createdAtUtc;
    QDateTime updatedAtUtc;

    [[nodiscard]] QStringList validate() const;
};

struct WatchlistItem {
    QString watchlistId;
    QString instrumentId;
    QDateTime addedAtUtc;
};

enum class AlertDirection {
    CrossesAbove,
    CrossesBelow
};

struct LocalAlertRule {
    QString id;
    QString instrumentId;
    QString providerId;
    QString interval;
    AlertDirection direction = AlertDirection::CrossesAbove;
    double threshold = 0.0;
    bool enabled = true;
    QDateTime createdAtUtc;
    QDateTime updatedAtUtc;

    [[nodiscard]] QStringList validate() const;
};

struct LocalAlertEvent {
    QString ruleId;
    QDateTime candleTimestampUtc;
    double observedClose = 0.0;
    QDateTime evaluatedAtUtc;
    QString instrumentId;
    AlertDirection direction = AlertDirection::CrossesAbove;
    double threshold = 0.0;
};

[[nodiscard]] QVector<LocalAlertEvent> evaluateLocalAlert(
    const LocalAlertRule& rule,
    const QVector<CanonicalMarketBar>& bars,
    const QDateTime& evaluatedAtUtc);

} // namespace oqt::data
