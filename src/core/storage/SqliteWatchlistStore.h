#pragma once

#include "core/data/WatchlistData.h"

#include <QSqlDatabase>
#include <QString>
#include <QVector>

namespace oqt::storage {

// Local watchlist and alert configuration store sharing the existing Market SQLite file.
// Schema creation/migration is owned by SqliteMarketDataStore (schema version 3).
class SqliteWatchlistStore final {
public:
    explicit SqliteWatchlistStore(QString databasePath);
    ~SqliteWatchlistStore();

    SqliteWatchlistStore(const SqliteWatchlistStore&) = delete;
    SqliteWatchlistStore& operator=(const SqliteWatchlistStore&) = delete;

    [[nodiscard]] bool open(QString* errorMessage = nullptr);
    [[nodiscard]] bool isOpen() const;

    [[nodiscard]] bool createWatchlist(const oqt::data::Watchlist& watchlist,
                                        QString* errorMessage = nullptr);
    [[nodiscard]] bool renameWatchlist(const QString& watchlistId, const QString& name,
                                       QString* errorMessage = nullptr);
    [[nodiscard]] bool deleteWatchlist(const QString& watchlistId,
                                       QString* errorMessage = nullptr);
    [[nodiscard]] QVector<oqt::data::Watchlist> loadWatchlists(
        QString* errorMessage = nullptr) const;
    [[nodiscard]] QVector<oqt::data::WatchlistItem> loadWatchlistItems(
        const QString& watchlistId, QString* errorMessage = nullptr) const;
    [[nodiscard]] bool addInstrument(const QString& watchlistId, const QString& instrumentId,
                                     QString* errorMessage = nullptr);
    [[nodiscard]] bool removeInstrument(const QString& watchlistId, const QString& instrumentId,
                                        QString* errorMessage = nullptr);

    [[nodiscard]] bool saveAlertRule(const oqt::data::LocalAlertRule& rule,
                                     QString* errorMessage = nullptr);
    [[nodiscard]] bool setAlertRuleEnabled(const QString& ruleId, bool enabled,
                                           QString* errorMessage = nullptr);
    [[nodiscard]] bool deleteAlertRule(const QString& ruleId,
                                       QString* errorMessage = nullptr);
    [[nodiscard]] QVector<oqt::data::LocalAlertRule> loadAlertRules(
        QString* errorMessage = nullptr) const;
    [[nodiscard]] bool insertAlertEvents(const QVector<oqt::data::LocalAlertEvent>& events,
                                         QString* errorMessage = nullptr);
    [[nodiscard]] QVector<oqt::data::LocalAlertEvent> loadAlertEvents(
        qsizetype limit = 200, QString* errorMessage = nullptr) const;

private:
    QString m_databasePath;
    QString m_connectionName;
    QSqlDatabase m_database;
};

} // namespace oqt::storage
