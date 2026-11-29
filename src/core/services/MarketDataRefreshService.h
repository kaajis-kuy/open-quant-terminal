#pragma once
#include "application/MarketDataProviderPort.h"
#include "core/services/MarketDataIngestionService.h"
#include <QObject>
namespace oqt::services {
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
signals:
    void finished(const QString& requestId, bool persisted, const QString& errorMessage,
                  const oqt::application::MarketDataFetchResult& result);
private:
    void handleFinished(oqt::application::MarketDataFetchResult result);
    oqt::application::MarketDataProviderPort& m_provider;
    MarketDataIngestionService& m_ingestion;
    QString m_activeRequestId;
    MarketDataWriteMode m_mode = MarketDataWriteMode::Upsert;
};
} // namespace oqt::services
