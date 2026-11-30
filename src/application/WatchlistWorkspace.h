#pragma once

#include "core/data/WatchlistData.h"

#include <QString>
#include <QVector>

namespace oqt::storage {
class SqliteMarketDataStore;
class SqliteWatchlistStore;
}

namespace oqt::application {

// Application use-case boundary for local watchlists and persisted-data alerts.
class WatchlistWorkspace final {
public:
    WatchlistWorkspace(oqt::storage::SqliteWatchlistStore& watchlists,
                       oqt::storage::SqliteMarketDataStore& marketData);

    [[nodiscard]] bool createWatchlist(const oqt::data::Watchlist& value, QString* error = nullptr);
    [[nodiscard]] bool renameWatchlist(const QString& id, const QString& name, QString* error = nullptr);
    [[nodiscard]] bool deleteWatchlist(const QString& id, QString* error = nullptr);
    [[nodiscard]] QVector<oqt::data::Watchlist> loadWatchlists(QString* error = nullptr) const;
    [[nodiscard]] QVector<oqt::data::WatchlistItem> loadWatchlistItems(
        const QString& id, QString* error = nullptr) const;
    [[nodiscard]] bool addInstrument(const QString& watchlistId, const QString& instrumentId,
                                     QString* error = nullptr);
    [[nodiscard]] bool removeInstrument(const QString& watchlistId, const QString& instrumentId,
                                        QString* error = nullptr);

    [[nodiscard]] bool saveAlertRule(const oqt::data::LocalAlertRule& rule, QString* error = nullptr);
    [[nodiscard]] bool setAlertRuleEnabled(const QString& id, bool enabled, QString* error = nullptr);
    [[nodiscard]] bool deleteAlertRule(const QString& id, QString* error = nullptr);
    [[nodiscard]] QVector<oqt::data::LocalAlertRule> loadAlertRules(QString* error = nullptr) const;
    [[nodiscard]] QVector<oqt::data::LocalAlertEvent> loadAlertEvents(
        qsizetype limit = 200, QString* error = nullptr) const;

    // Evaluates enabled rules against all persisted bars in bounded 5,000-row pages.
    // It never contacts a provider or starts a refresh. Event inserts are idempotent.
    [[nodiscard]] bool evaluateSavedData(qsizetype* matchedEvents = nullptr,
                                         QString* error = nullptr);

private:
    oqt::storage::SqliteWatchlistStore& m_watchlists;
    oqt::storage::SqliteMarketDataStore& m_marketData;
};

} // namespace oqt::application
