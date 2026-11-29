#include "core/providers/YahooMarketDataProvider.h"
#include <utility>
namespace oqt::providers {
YahooMarketDataProvider::YahooMarketDataProvider(YahooPipeline& pipeline, QObject* parent)
    : QObject(parent), m_pipeline(pipeline) {
    connect(&m_pipeline, &YahooPipeline::finished, this, &YahooMarketDataProvider::handleFinished);
}
QString YahooMarketDataProvider::providerId() const { return QStringLiteral("yahoo_finance"); }
bool YahooMarketDataProvider::isBusy() const {
    return !m_activeRequestId.isEmpty() || m_pipeline.isBusy();
}
bool YahooMarketDataProvider::fetchHistorical(
    const oqt::application::HistoricalMarketDataRequest& request, Completion completion) {
    if (!completion || isBusy() || request.providerId.trimmed() != providerId()
        || !request.validate().isEmpty()) return false;
    YahooChartRequest yahoo;
    yahoo.symbol = request.providerSymbol.trimmed();
    yahoo.interval = request.interval.trimmed();
    yahoo.range = request.range.trimmed();
    if (request.startUtc.isValid() && request.endUtc.isValid()) {
        yahoo.period1 = request.startUtc.toSecsSinceEpoch();
        yahoo.period2 = request.endUtc.toSecsSinceEpoch();
    }
    m_activeRequestId = request.requestId;
    m_completion = std::move(completion);
    m_cancelRequested = false;
    if (!m_pipeline.fetchChart(std::move(yahoo), request.instrumentId, request.requestId)) {
        m_activeRequestId.clear(); m_completion = {}; return false;
    }
    return true;
}
void YahooMarketDataProvider::cancel(const QString& requestId) {
    if (!m_activeRequestId.isEmpty() && requestId == m_activeRequestId) {
        m_cancelRequested = true;
        m_pipeline.cancel();
    }
}
void YahooMarketDataProvider::handleFinished(const QString& requestId, const AdapterResult& source) {
    if (requestId != m_activeRequestId || !m_completion) return;
    oqt::application::MarketDataFetchResult result;
    result.requestId = requestId;
    if (m_cancelRequested) {
        result.status = oqt::application::MarketDataFetchStatus::Cancelled;
        result.warnings.append(QStringLiteral("Provider request was cancelled"));
    } else if (source.marketSeries && source.responseStatus != ResponseStatus::Failed) {
        result.series = source.marketSeries;
        switch (source.responseStatus) {
        case ResponseStatus::Ok: result.status = oqt::application::MarketDataFetchStatus::Success; break;
        case ResponseStatus::Partial: result.status = oqt::application::MarketDataFetchStatus::Partial; break;
        case ResponseStatus::Empty: result.status = oqt::application::MarketDataFetchStatus::Empty; break;
        case ResponseStatus::Failed: result.status = oqt::application::MarketDataFetchStatus::Failed; break;
        }
        result.warnings = source.marketSeries->quality.warnings;
    } else {
        result.status = oqt::application::MarketDataFetchStatus::Failed;
        result.errors = source.errors;
        if (result.errors.isEmpty())
            result.errors.append(source.rawResult.errorMessage.isEmpty()
                ? QStringLiteral("Yahoo Finance request failed") : source.rawResult.errorMessage);
    }
    if (!result.validate()) {
        result.status = oqt::application::MarketDataFetchStatus::Failed;
        result.series.reset();
        result.errors.append(QStringLiteral("Provider returned an invalid market-data result"));
    }
    Completion completion = std::move(m_completion);
    m_activeRequestId.clear();
    m_cancelRequested = false;
    completion(std::move(result));
}
} // namespace oqt::providers
