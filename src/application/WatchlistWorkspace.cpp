#include "application/WatchlistWorkspace.h"

#include "core/storage/SqliteMarketDataStore.h"
#include "core/storage/SqliteWatchlistStore.h"

namespace oqt::application {

WatchlistWorkspace::WatchlistWorkspace(oqt::storage::SqliteWatchlistStore& watchlists,
                                       oqt::storage::SqliteMarketDataStore& marketData)
    : m_watchlists(watchlists), m_marketData(marketData) {}

bool WatchlistWorkspace::createWatchlist(const oqt::data::Watchlist& value, QString* error) {
    return m_watchlists.createWatchlist(value, error);
}
bool WatchlistWorkspace::renameWatchlist(const QString& id, const QString& name, QString* error) {
    return m_watchlists.renameWatchlist(id, name, error);
}
bool WatchlistWorkspace::deleteWatchlist(const QString& id, QString* error) {
    return m_watchlists.deleteWatchlist(id, error);
}
QVector<oqt::data::Watchlist> WatchlistWorkspace::loadWatchlists(QString* error) const {
    return m_watchlists.loadWatchlists(error);
}
QVector<oqt::data::WatchlistItem> WatchlistWorkspace::loadWatchlistItems(
    const QString& id, QString* error) const {
    return m_watchlists.loadWatchlistItems(id, error);
}
bool WatchlistWorkspace::addInstrument(const QString& watchlistId, const QString& instrumentId,
                                       QString* error) {
    return m_watchlists.addInstrument(watchlistId, instrumentId, error);
}
bool WatchlistWorkspace::removeInstrument(const QString& watchlistId, const QString& instrumentId,
                                          QString* error) {
    return m_watchlists.removeInstrument(watchlistId, instrumentId, error);
}
bool WatchlistWorkspace::saveAlertRule(const oqt::data::LocalAlertRule& rule, QString* error) {
    return m_watchlists.saveAlertRule(rule, error);
}
bool WatchlistWorkspace::setAlertRuleEnabled(const QString& id, bool enabled, QString* error) {
    return m_watchlists.setAlertRuleEnabled(id, enabled, error);
}
bool WatchlistWorkspace::deleteAlertRule(const QString& id, QString* error) {
    return m_watchlists.deleteAlertRule(id, error);
}
QVector<oqt::data::LocalAlertRule> WatchlistWorkspace::loadAlertRules(QString* error) const {
    return m_watchlists.loadAlertRules(error);
}
QVector<oqt::data::LocalAlertEvent> WatchlistWorkspace::loadAlertEvents(
    qsizetype limit, QString* error) const {
    return m_watchlists.loadAlertEvents(limit, error);
}

bool WatchlistWorkspace::evaluateSavedData(qsizetype* matchedEvents, QString* error) {
    if (matchedEvents) *matchedEvents = 0;
    const auto rules = m_watchlists.loadAlertRules(error);
    if (error && !error->isEmpty()) return false;
    const QDateTime evaluatedAt = QDateTime::currentDateTimeUtc();

    for (const auto& rule : rules) {
        if (!rule.enabled) continue;
        qint64 offset = 0;
        std::optional<oqt::data::CanonicalMarketBar> previous;
        bool hasMore = true;
        while (hasMore) {
            QString queryError;
            auto page = m_marketData.loadSeriesPage(
                rule.providerId, rule.instrumentId, rule.interval, 5000, offset, &queryError);
            if (!page) {
                if (error) *error = queryError.isEmpty()
                    ? QStringLiteral("Could not read persisted market bars for alert rule %1").arg(rule.id)
                    : queryError;
                return false;
            }

            QVector<oqt::data::CanonicalMarketBar> window;
            window.reserve(page->series.bars.size() + (previous ? 1 : 0));
            if (previous) window.append(*previous);
            for (const auto& bar : page->series.bars) window.append(bar);
            const auto events = oqt::data::evaluateLocalAlert(rule, window, evaluatedAt);
            if (!m_watchlists.insertAlertEvents(events, error)) return false;

            if (!page->series.bars.isEmpty())
                previous = page->series.bars.last();
            hasMore = page->hasMore;
            offset += page->pageSize;
            if (matchedEvents) *matchedEvents += events.size();
        }
    }
    if (error) error->clear();
    return true;
}

} // namespace oqt::application
