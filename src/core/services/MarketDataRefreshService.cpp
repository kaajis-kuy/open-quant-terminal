#include "core/services/MarketDataRefreshService.h"
#include <QPointer>
#include <utility>

namespace oqt::services {
namespace {
constexpr qint64 kMaximumOverlapMilliseconds = 365LL * 24 * 60 * 60 * 1000;
}

MarketDataRefreshService::MarketDataRefreshService(
    oqt::application::MarketDataProviderPort& provider, MarketDataIngestionService& ingestion,
    QObject* parent) : QObject(parent), m_provider(provider), m_ingestion(ingestion) {
    qRegisterMetaType<oqt::application::MarketDataFetchResult>();
    qRegisterMetaType<oqt::services::MarketDataRefreshOutcome>();
}
MarketDataRefreshService::~MarketDataRefreshService() { cancel(); }
bool MarketDataRefreshService::isBusy() const {
    return !m_activeRequestId.isEmpty() || m_provider.isBusy();
}
void MarketDataRefreshService::cancel() {
    if (!m_activeRequestId.isEmpty()) m_provider.cancel(m_activeRequestId);
}
bool MarketDataRefreshService::refresh(
    oqt::application::HistoricalMarketDataRequest request, MarketDataWriteMode mode) {
    return startRefresh(std::move(request), mode, false, {});
}
bool MarketDataRefreshService::refreshIncremental(
    oqt::application::HistoricalMarketDataRequest request,
    oqt::storage::SqliteMarketDataStore& store,
    qint64 overlapMilliseconds,
    MarketDataWriteMode mode) {
    if (isBusy() || !store.isOpen() || overlapMilliseconds < 0
        || overlapMilliseconds > kMaximumOverlapMilliseconds) {
        return false;
    }

    QDateTime latestStoredAt;
    QString storageError;
    const auto latestPage = store.loadSeriesPage(
        request.providerId, request.instrumentId, request.interval, 1, 0, &storageError);
    if (!latestPage) {
        // A missing series is a valid first-refresh condition. A non-empty
        // storage error means the watermark could not be read safely.
        if (!storageError.isEmpty()) return false;
    } else if (!latestPage->series.bars.isEmpty()) {
        latestStoredAt = latestPage->series.bars.constLast().timestamp;
    }

    if (latestStoredAt.isValid()) {
        const QDateTime overlapStart = latestStoredAt.addMSecs(-overlapMilliseconds);
        if (!overlapStart.isValid()) return false;
        request.startUtc = request.startUtc.isValid() && request.startUtc > overlapStart
            ? request.startUtc : overlapStart;
        request.endUtc = request.endUtc.isValid()
            ? request.endUtc : QDateTime::currentDateTimeUtc();
        request.range.clear();
    } else if (request.startUtc.isValid() && !request.endUtc.isValid()) {
        request.endUtc = QDateTime::currentDateTimeUtc();
        request.range.clear();
    }

    return startRefresh(std::move(request), mode, true, latestStoredAt);
}
bool MarketDataRefreshService::startRefresh(
    oqt::application::HistoricalMarketDataRequest request, MarketDataWriteMode mode,
    bool incremental, const QDateTime& latestStoredAt) {
    if (isBusy() || !request.validate().isEmpty()
        || request.providerId.trimmed() != m_provider.providerId()) return false;
    m_activeRequestId = request.requestId;
    m_mode = mode;
    m_outcome = {};
    m_outcome.requestId = request.requestId;
    m_outcome.incremental = incremental;
    m_outcome.requestedStartUtc = request.startUtc;
    m_outcome.requestedEndUtc = request.endUtc;
    m_outcome.latestStoredAt = latestStoredAt;
    QPointer<MarketDataRefreshService> guard(this);
    const bool started = m_provider.fetchHistorical(request,
        [guard](oqt::application::MarketDataFetchResult result) mutable {
            if (guard) guard->handleFinished(std::move(result));
        });
    if (!started) {
        m_activeRequestId.clear();
        m_outcome.errors.append(QStringLiteral("Provider rejected the market data request"));
    }
    return started;
}
void MarketDataRefreshService::handleFinished(oqt::application::MarketDataFetchResult result) {
    if (m_activeRequestId.isEmpty() || result.requestId != m_activeRequestId) return;
    QString error;
    bool persisted = false;
    const bool canPersist = result.validate() && result.series
        && (result.status == oqt::application::MarketDataFetchStatus::Success
            || result.status == oqt::application::MarketDataFetchStatus::Partial
            || result.status == oqt::application::MarketDataFetchStatus::Empty);
    if (canPersist) persisted = m_ingestion.persist(*result.series, m_mode, &error);
    else if (result.status == oqt::application::MarketDataFetchStatus::Cancelled)
        error = QStringLiteral("Market data request cancelled");
    else {
        error = result.errors.join(QStringLiteral("; "));
        if (error.isEmpty()) error = QStringLiteral("Provider returned an invalid or empty result");
    }

    m_outcome.persisted = persisted;
    m_outcome.fetchedBarCount = result.series ? result.series->bars.size() : 0;
    m_outcome.persistedBarCount = persisted ? m_outcome.fetchedBarCount : 0;
    m_outcome.warnings = result.warnings;
    if (!result.errors.isEmpty()) m_outcome.errors.append(result.errors);
    if (!error.isEmpty() && !m_outcome.errors.contains(error)) m_outcome.errors.append(error);

    const QString requestId = m_activeRequestId;
    m_activeRequestId.clear();
    emit finished(requestId, persisted, error, result);
    emit outcomeReady(m_outcome);
}
} // namespace oqt::services
