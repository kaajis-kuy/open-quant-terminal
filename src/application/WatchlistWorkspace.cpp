#include "application/WatchlistWorkspace.h"

#include "core/storage/SqliteMarketDataStore.h"
#include "core/storage/SqliteWatchlistStore.h"

#include <algorithm>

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
    const auto validationErrors = rule.validate();
    if (!validationErrors.isEmpty()) {
        if (error) *error = validationErrors.join(QStringLiteral("; "));
        return false;
    }
    bool hasPersistedSeries = false;
    qint64 offset = 0;
    bool hasMore = true;
    while (hasMore && !hasPersistedSeries) {
        auto catalog = m_marketData.loadInstrumentCatalog(rule.instrumentId, 500, offset, error);
        if (!catalog) return false;
        hasPersistedSeries = std::any_of(
            catalog->entries.cbegin(), catalog->entries.cend(),
            [&rule](const oqt::data::MarketInstrumentCatalogEntry& entry) {
                return entry.providerId == rule.providerId
                    && entry.instrumentId == rule.instrumentId
                    && entry.interval == rule.interval;
            });
        hasMore = catalog->hasMore;
        offset += catalog->pageSize;
    }
    if (!hasPersistedSeries) {
        if (error) *error = QStringLiteral("Alert rule must reference an existing persisted Market series");
        return false;
    }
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

        // Catalog count determines the first (oldest) descending-page offset.
        // Pages are then consumed oldest-to-newest with bounded memory.
        qint64 candleCount = -1;
        qint64 catalogOffset = 0;
        bool catalogHasMore = true;
        while (catalogHasMore && candleCount < 0) {
            auto catalog = m_marketData.loadInstrumentCatalog(
                rule.instrumentId, 500, catalogOffset, error);
            if (!catalog) return false;
            for (const auto& entry : catalog->entries) {
                if (entry.providerId == rule.providerId
                    && entry.instrumentId == rule.instrumentId
                    && entry.interval == rule.interval) {
                    candleCount = entry.candleCount;
                    break;
                }
            }
            catalogHasMore = catalog->hasMore;
            catalogOffset += catalog->pageSize;
        }
        if (candleCount < 0) {
            if (error) *error = QStringLiteral("No persisted market series found for alert rule %1").arg(rule.id);
            return false;
        }
        if (candleCount == 0) continue;

        constexpr qint64 pageSize = 5000;
        qint64 offset = ((candleCount - 1) / pageSize) * pageSize;
        std::optional<oqt::data::CanonicalMarketBar> previous;
        while (offset >= 0) {
            QString queryError;
            auto page = m_marketData.loadSeriesPage(
                rule.providerId, rule.instrumentId, rule.interval,
                static_cast<qsizetype>(pageSize), offset, &queryError);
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
            if (matchedEvents) *matchedEvents += events.size();

            if (!page->series.bars.isEmpty())
                previous = page->series.bars.last();
            if (offset == 0) break;
            offset = qMax<qint64>(0, offset - pageSize);
        }
    }
    if (error) error->clear();
    return true;
}

} // namespace oqt::application
