#pragma once
#include "application/MarketDataProviderPort.h"
#include "core/providers/YahooPipeline.h"
#include <QObject>
namespace oqt::providers {
class YahooMarketDataProvider final : public QObject, public oqt::application::MarketDataProviderPort {
    Q_OBJECT
public:
    explicit YahooMarketDataProvider(YahooPipeline& pipeline, QObject* parent = nullptr);
    [[nodiscard]] QString providerId() const override;
    [[nodiscard]] bool isBusy() const override;
    [[nodiscard]] bool fetchHistorical(const oqt::application::HistoricalMarketDataRequest& request,
                                       Completion completion) override;
    void cancel(const QString& requestId) override;
private slots:
    void handleFinished(const QString& requestId, const AdapterResult& result);
private:
    YahooPipeline& m_pipeline;
    QString m_activeRequestId;
    Completion m_completion;
    bool m_cancelRequested = false;
};
} // namespace oqt::providers
