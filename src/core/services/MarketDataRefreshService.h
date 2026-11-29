#pragma once
#include "application/MarketDataProviderPort.h"
#include "core/services/MarketDataIngestionService.h"
#include "core/storage/SqliteMarketDataStore.h"
#include <QDateTime>
#include <QObject>
#include <QStringList>

namespace oqt::services {

struct MarketDataRefreshOutcome {
    QString requestId;
    bool incremental = false;
    bool persisted = false;
    QDateTime requestedStartUtc;
    QDateTime requestedEndUtc;
    QDateTime latestStoredAt;
    qsizetype fetchedBarCount = 0;
    // Number of fetched bars successfully submitted through the atomic upsert.
    // This is not a count of newly inserted rows; overlap bars may be updates.
    qsizetype persistedBarCount = 0;
    QStringList warnings;
    QStringList errors;
};

class MarketDataRefreshService final : public QObject {
    Q_OBJECT
public:
    explicit MarketDataRefreshService(oqt::application::MarketDataProviderPort& provider,
                                      MarketDataIngestionService& ingestion,
                                      QObject* parent = nullptr);
    ~MarketDataRefreshService() override;
    [[nodiscard]] bool isBusy() const;
    void cancel();
    [[nodiscard]] bool refresh(oqt::application::HistoricalMarketDataRequest request,
                               MarketDataWriteMode mode = MarketDataWriteMode::Upsert);
    // Uses the latest persisted candle as the incremental watermark. The
    // requested start is moved back by overlapMilliseconds so recent candles
    // can be corrected by the provider. A missing series falls back to the
    // caller's original named range or explicit start/end range.
    [[nodiscard]] bool refreshIncremental(
        oqt::application::HistoricalMarketDataRequest request,
        oqt::storage::SqliteMarketDataStore& store,
        qint64 overlapMilliseconds,
        MarketDataWriteMode mode = MarketDataWriteMode::Upsert);
signals:
    void finished(const QString& requestId, bool persisted, const QString& errorMessage,
                  const oqt::application::MarketDataFetchResult& result);
    void outcomeReady(const oqt::services::MarketDataRefreshOutcome& outcome);
private:
    [[nodiscard]] bool startRefresh(oqt::application::HistoricalMarketDataRequest request,
                                    MarketDataWriteMode mode, bool incremental,
                                    const QDateTime& latestStoredAt);
    void handleFinished(oqt::application::MarketDataFetchResult result);
    oqt::application::MarketDataProviderPort& m_provider;
    MarketDataIngestionService& m_ingestion;
    QString m_activeRequestId;
    MarketDataWriteMode m_mode = MarketDataWriteMode::Upsert;
    MarketDataRefreshOutcome m_outcome;
};
} // namespace oqt::services

Q_DECLARE_METATYPE(oqt::services::MarketDataRefreshOutcome)
