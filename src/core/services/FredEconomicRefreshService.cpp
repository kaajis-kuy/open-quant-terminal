#include "core/services/FredEconomicRefreshService.h"

#include <utility>

namespace oqt::services {

FredEconomicRefreshService::FredEconomicRefreshService(
    oqt::providers::FredPipeline& pipeline,
    EconomicDataIngestionService& ingestion,
    QObject* parent)
    : QObject(parent), m_pipeline(&pipeline), m_ingestion(ingestion) {
    connect(&pipeline, &oqt::providers::FredPipeline::finished,
            this, &FredEconomicRefreshService::handlePipelineFinished);
}

FredEconomicRefreshService::FredEconomicRefreshService(
    oqt::application::EconomicDataProviderPort& provider,
    EconomicDataIngestionService& ingestion,
    QObject* parent)
    : QObject(parent), m_provider(&provider), m_ingestion(ingestion) {
}

bool FredEconomicRefreshService::isBusy() const {
    return !m_activeRequestId.isEmpty();
}

void FredEconomicRefreshService::cancel() {
    if (!isBusy()) return;
    if (m_provider) m_provider->cancel(m_activeRequestId);
    else if (m_pipeline) m_pipeline->cancel();
}

bool FredEconomicRefreshService::refresh(
    oqt::providers::FredObservationRequest request,
    QString datasetId,
    QString requestId,
    int maxPages) {
    if (m_provider || !m_pipeline || isBusy() || m_pipeline->isBusy()
        || datasetId.trimmed().isEmpty()
        || requestId.trimmed().isEmpty()
        || request.apiKey.trimmed().isEmpty()) {
        return false;
    }

    m_activeRequestId = requestId;
    if (!m_pipeline->fetchObservations(std::move(request), std::move(datasetId),
                                       requestId, maxPages)) {
        m_activeRequestId.clear();
        return false;
    }
    return true;
}

bool FredEconomicRefreshService::refresh(
    oqt::application::EconomicObservationFetchRequest request) {
    if (!m_provider || isBusy() || !request.validate().isEmpty()
        || request.providerId != m_provider->providerId()) {
        return false;
    }
    m_activeRequestId = request.requestId;
    const bool started = m_provider->fetchObservations(
        request, [this](oqt::application::EconomicObservationFetchResult result) {
            if (result.requestId != m_activeRequestId || !isBusy()) return;
            oqt::providers::AdapterResult adapterResult;
            QString errorMessage;
            bool persisted = false;
            if (result.normalized.has_value()) {
                adapterResult = *result.normalized;
                persisted = m_ingestion.persist(adapterResult, &errorMessage);
            } else {
                adapterResult.responseStatus = oqt::providers::ResponseStatus::Failed;
                adapterResult.errors = result.errors;
                errorMessage = result.errors.join(QStringLiteral("; "));
                if (errorMessage.isEmpty())
                    errorMessage = QStringLiteral("Economic provider request did not return normalized data");
            }
            const QString requestId = result.requestId;
            m_activeRequestId.clear();
            emit finished(requestId, persisted, errorMessage, adapterResult);
        });
    if (!started) m_activeRequestId.clear();
    return started;
}

void FredEconomicRefreshService::handlePipelineFinished(
    const QString& requestId,
    const oqt::providers::AdapterResult& result) {
    if (!isBusy() || requestId != m_activeRequestId) return;
    QString errorMessage;
    const bool persisted = m_ingestion.persist(result, &errorMessage);
    m_activeRequestId.clear();
    emit finished(requestId, persisted, errorMessage, result);
}

} // namespace oqt::services
