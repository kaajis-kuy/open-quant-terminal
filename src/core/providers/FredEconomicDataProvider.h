#pragma once

#include "application/EconomicDataProviderPort.h"
#include "core/providers/FredPipeline.h"

#include <QObject>

#include <functional>

namespace oqt::providers {

// FRED transport/credential adapter for the provider-neutral economic port.
// The API key is resolved inside this boundary and never enters application requests.
class FredEconomicDataProvider final : public QObject,
                                       public oqt::application::EconomicDataProviderPort {
    Q_OBJECT
public:
    using ApiKeyProvider = std::function<QString()>;

    explicit FredEconomicDataProvider(FredPipeline& pipeline,
                                      ApiKeyProvider apiKeyProvider,
                                      QObject* parent = nullptr);

    [[nodiscard]] QString providerId() const override;
    [[nodiscard]] bool isBusy() const override;
    [[nodiscard]] QString lastError() const;
    [[nodiscard]] bool discoverDatasets(
        const oqt::application::EconomicDatasetDiscoveryRequest& request,
        DiscoveryCompletion completion) override;
    [[nodiscard]] bool fetchObservations(
        const oqt::application::EconomicObservationFetchRequest& request,
        FetchCompletion completion) override;
    void cancel(const QString& requestId) override;

private:
    void handlePipelineFinished(const QString& requestId, const AdapterResult& result);

    FredPipeline& m_pipeline;
    ApiKeyProvider m_apiKeyProvider;
    QString m_activeRequestId;
    FetchCompletion m_fetchCompletion;
    bool m_cancelRequested = false;
    QString m_lastError;
};

} // namespace oqt::providers
