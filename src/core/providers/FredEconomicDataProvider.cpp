#include "core/providers/FredEconomicDataProvider.h"

#include <utility>

namespace oqt::providers {

FredEconomicDataProvider::FredEconomicDataProvider(
    FredPipeline& pipeline, ApiKeyProvider apiKeyProvider, QObject* parent)
    : QObject(parent), m_pipeline(pipeline), m_apiKeyProvider(std::move(apiKeyProvider)) {
    connect(&m_pipeline, &FredPipeline::finished, this,
            &FredEconomicDataProvider::handlePipelineFinished);
}

QString FredEconomicDataProvider::providerId() const {
    return QStringLiteral("fred");
}

bool FredEconomicDataProvider::isBusy() const {
    return !m_activeRequestId.isEmpty() || m_pipeline.isBusy();
}

QString FredEconomicDataProvider::lastError() const {
    return m_lastError;
}

bool FredEconomicDataProvider::discoverDatasets(
    const oqt::application::EconomicDatasetDiscoveryRequest& request,
    DiscoveryCompletion completion) {
    Q_UNUSED(request);
    Q_UNUSED(completion);
    // FRED series search is intentionally not advertised until implemented
    // with its own request, pagination and normalization contract.
    return false;
}

bool FredEconomicDataProvider::fetchObservations(
    const oqt::application::EconomicObservationFetchRequest& request,
    FetchCompletion completion) {
    m_lastError.clear();
    if (isBusy()) {
        m_lastError = QStringLiteral("FRED provider is busy");
        return false;
    }
    if (!completion) {
        m_lastError = QStringLiteral("FRED fetch completion callback is required");
        return false;
    }
    const QStringList validationErrors = request.validate();
    if (!validationErrors.isEmpty()) {
        m_lastError = validationErrors.join(QStringLiteral("; "));
        return false;
    }
    if (request.providerId.trimmed() != providerId()) {
        m_lastError = QStringLiteral("Economic request provider does not match FRED");
        return false;
    }
    if (!m_apiKeyProvider) {
        m_lastError = QStringLiteral("FRED API key provider is not configured");
        return false;
    }

    const QString apiKey = m_apiKeyProvider().trimmed();
    if (apiKey.isEmpty()) {
        m_lastError = QStringLiteral("Missing FRED API key; configure OQT_FRED_API_KEY");
        return false;
    }

    FredObservationRequest fredRequest;
    fredRequest.apiKey = apiKey;
    fredRequest.seriesId = request.seriesId.trimmed();
    fredRequest.observationStart = request.startDate;
    fredRequest.observationEnd = request.endDate;
    fredRequest.units = request.units;
    fredRequest.frequency = request.frequency;
    fredRequest.aggregationMethod = request.aggregationMethod;
    fredRequest.outputType = request.outputType;
    fredRequest.sortOrder = request.sortOrder;
    fredRequest.orderBy = request.orderBy;
    fredRequest.limit = request.limit;
    fredRequest.offset = request.offset;
    if (request.asOfDate) {
        fredRequest.realtimeStart = request.asOfDate->toString(Qt::ISODate);
        fredRequest.realtimeEnd = request.asOfDate->toString(Qt::ISODate);
    }

    m_activeRequestId = request.requestId;
    m_fetchCompletion = std::move(completion);
    m_cancelRequested = false;
    if (!m_pipeline.fetchObservations(std::move(fredRequest), request.datasetId,
                                      request.requestId, request.maxPages)) {
        m_activeRequestId.clear();
        m_fetchCompletion = {};
        m_lastError = QStringLiteral("FRED observation request could not be started");
        return false;
    }
    return true;
}

void FredEconomicDataProvider::cancel(const QString& requestId) {
    if (m_activeRequestId.isEmpty() || requestId != m_activeRequestId) return;
    m_cancelRequested = true;
    m_pipeline.cancel();
}

void FredEconomicDataProvider::handlePipelineFinished(
    const QString& requestId, const AdapterResult& adapterResult) {
    if (m_activeRequestId.isEmpty() || requestId != m_activeRequestId) return;

    oqt::application::EconomicObservationFetchResult result;
    result.requestId = requestId;
    if (m_cancelRequested) {
        result.status = oqt::application::EconomicFetchStatus::Cancelled;
        result.errors.append(QStringLiteral("FRED request cancelled"));
    } else if (adapterResult.responseStatus == ResponseStatus::Failed) {
        result.status = oqt::application::EconomicFetchStatus::Failed;
        result.errors = adapterResult.errors;
        if (result.errors.isEmpty())
            result.errors.append(QStringLiteral("FRED observation fetch failed"));
    } else {
        result.normalized = adapterResult;
        result.warnings = adapterResult.dataset
            ? adapterResult.dataset->quality.warnings : QStringList{};
        if (adapterResult.responseStatus == ResponseStatus::Partial)
            result.status = oqt::application::EconomicFetchStatus::Partial;
        else if (adapterResult.responseStatus == ResponseStatus::Empty)
            result.status = oqt::application::EconomicFetchStatus::Empty;
        else
            result.status = oqt::application::EconomicFetchStatus::Success;
    }

    auto completion = std::move(m_fetchCompletion);
    m_activeRequestId.clear();
    m_cancelRequested = false;
    m_fetchCompletion = {};
    if (completion) completion(std::move(result));
}

} // namespace oqt::providers
