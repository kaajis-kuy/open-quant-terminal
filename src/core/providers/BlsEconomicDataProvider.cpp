#include "core/providers/BlsEconomicDataProvider.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkRequest>
#include <QSettings>
#include <QUrl>

#include <utility>

namespace {

bool consumeBlsV1Budget(QString* errorMessage) {
    QSettings settings(QSettings::IniFormat, QSettings::UserScope,
                       QStringLiteral("OpenQuantTerminal"), QStringLiteral("OpenQuantTerminal"));
    const QDateTime now = QDateTime::currentDateTimeUtc();
    QVariantList timestamps = settings.value(QStringLiteral("providers/bls/v1_request_times")).toList();
    QVariantList retained;
    int recentTenSeconds = 0;
    for (const QVariant& value : timestamps) {
        const QDateTime timestamp = QDateTime::fromString(value.toString(), Qt::ISODateWithMs);
        if (!timestamp.isValid() || timestamp.secsTo(now) < 0 || timestamp.secsTo(now) >= 86400)
            continue;
        retained.append(timestamp.toString(Qt::ISODateWithMs));
        if (timestamp.secsTo(now) < 10) ++recentTenSeconds;
    }
    if (retained.size() >= 25 || recentTenSeconds >= 50) {
        if (errorMessage) *errorMessage = QStringLiteral(
            "BLS Public Data API v1 local quota reached (25 requests per rolling 24 hours)");
        return false;
    }
    retained.append(now.toString(Qt::ISODateWithMs));
    settings.setValue(QStringLiteral("providers/bls/v1_request_times"), retained);
    settings.sync();
    if (settings.status() != QSettings::NoError) {
        if (errorMessage) *errorMessage = QStringLiteral(
            "Cannot persist BLS request quota state; request blocked to avoid exceeding API limits");
        return false;
    }
    return true;
}

} // namespace

namespace oqt::providers {

BlsEconomicDataProvider::BlsEconomicDataProvider(QObject* parent)
    : QObject(parent), m_network() {
    m_timeout.setSingleShot(true);
    m_timeout.setInterval(15000);
    connect(&m_timeout, &QTimer::timeout, this, [this] {
        if (m_reply) m_reply->abort();
    });
}

QString BlsEconomicDataProvider::providerId() const {
    return QStringLiteral("bls");
}

bool BlsEconomicDataProvider::isBusy() const {
    return !m_activeRequestId.isEmpty();
}

QString BlsEconomicDataProvider::lastError() const {
    return m_lastError;
}

bool BlsEconomicDataProvider::discoverDatasets(
    const oqt::application::EconomicDatasetDiscoveryRequest& request,
    DiscoveryCompletion completion) {
    Q_UNUSED(request);
    Q_UNUSED(completion);
    m_lastError = QStringLiteral(
        "BLS Public Data API v1 requires known series IDs; remote series discovery is unavailable");
    return false;
}

bool BlsEconomicDataProvider::fetchObservations(
    const oqt::application::EconomicObservationFetchRequest& request,
    FetchCompletion completion) {
    m_lastError.clear();
    if (isBusy()) {
        m_lastError = QStringLiteral("BLS provider is busy");
        return false;
    }
    if (!completion) {
        m_lastError = QStringLiteral("BLS fetch completion callback is required");
        return false;
    }
    const QStringList errors = request.validate();
    if (!errors.isEmpty()) {
        m_lastError = errors.join(QStringLiteral("; "));
        return false;
    }
    if (request.providerId != providerId()
        || request.datasetId != QStringLiteral("bls.LNS14000000")
        || request.seriesId != QStringLiteral("LNS14000000")) {
        m_lastError = QStringLiteral("Only curated BLS series LNS14000000 is currently supported");
        return false;
    }
    if (!request.startDate || !request.endDate) {
        m_lastError = QStringLiteral("BLS requests require explicit start and end dates");
        return false;
    }
    if (request.endDate->year() - request.startDate->year() > 9) {
        m_lastError = QStringLiteral("BLS API v1 requests are limited to ten calendar years");
        return false;
    }
    if (request.asOfDate
        || (!request.units.isEmpty() && request.units != QStringLiteral("percent"))
        || (!request.frequency.isEmpty() && request.frequency != QStringLiteral("monthly"))
        || !request.aggregationMethod.isEmpty() || request.outputType.has_value()
        || request.offset != 0 || request.orderBy != QStringLiteral("observation_date")) {
        m_lastError = QStringLiteral(
            "BLS API v1 does not support vintage, unit conversion, aggregation, or offset filters");
        return false;
    }

    QJsonObject body;
    body.insert(QStringLiteral("seriesid"), QJsonArray{QStringLiteral("LNS14000000")});
    body.insert(QStringLiteral("startyear"), QString::number(request.startDate->year()));
    body.insert(QStringLiteral("endyear"), QString::number(request.endDate->year()));

    QString budgetError;
    if (!consumeBlsV1Budget(&budgetError)) {
        m_lastError = budgetError;
        return false;
    }

    QNetworkRequest networkRequest(QUrl(
        QStringLiteral("https://api.bls.gov/publicAPI/v1/timeseries/data/")));
    networkRequest.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    networkRequest.setTransferTimeout(15000);

    m_context = {};
    m_context.providerId = providerId();
    m_context.operationId = QStringLiteral("observations");
    m_context.datasetId = request.datasetId;
    m_context.requestId = request.requestId;
    m_context.requestedAt = QDateTime::currentDateTimeUtc();
    m_context.redactedParameters.insert(QStringLiteral("series_id"), QStringLiteral("LNS14000000"));
    m_context.redactedParameters.insert(QStringLiteral("startyear"), QString::number(request.startDate->year()));
    m_context.redactedParameters.insert(QStringLiteral("endyear"), QString::number(request.endDate->year()));
    m_context.redactedParameters.insert(QStringLiteral("start_date"), request.startDate->toString(Qt::ISODate));
    m_context.redactedParameters.insert(QStringLiteral("end_date"), request.endDate->toString(Qt::ISODate));
    m_context.redactedParameters.insert(QStringLiteral("sort_order"), request.sortOrder);
    m_context.redactedParameters.insert(QStringLiteral("limit"), QString::number(request.limit));

    m_activeRequestId = request.requestId;
    m_completion = std::move(completion);
    m_cancelled = false;
    m_reply = m_network.post(networkRequest, QJsonDocument(body).toJson(QJsonDocument::Compact));
    if (!m_reply) {
        m_activeRequestId.clear();
        m_completion = {};
        m_lastError = QStringLiteral("BLS HTTP request could not be created");
        return false;
    }
    connect(m_reply, &QNetworkReply::finished, this, &BlsEconomicDataProvider::finishRequest);
    m_timeout.start();
    return true;
}

void BlsEconomicDataProvider::cancel(const QString& requestId) {
    if (!m_reply || requestId != m_activeRequestId) return;
    m_cancelled = true;
    m_reply->abort();
}

void BlsEconomicDataProvider::finishRequest() {
    m_timeout.stop();
    QNetworkReply* reply = m_reply;
    m_reply = nullptr;
    if (!reply) return;

    oqt::application::EconomicObservationFetchResult result;
    result.requestId = m_activeRequestId;
    if (m_cancelled) {
        result.status = oqt::application::EconomicFetchStatus::Cancelled;
        result.errors.append(QStringLiteral("BLS request cancelled"));
    } else if (reply->error() != QNetworkReply::NoError) {
        const QString message = reply->errorString();
        result.status = oqt::application::EconomicFetchStatus::Failed;
        result.errors.append(message);
        m_lastError = message;
    } else {
        const QByteArray payload = reply->readAll();
        const ProviderResponse decoded = ProviderResponse::decode(payload);
        const AdapterResult adapted = m_adapter.normalize(decoded, m_context);
        if (!adapted.isValid()) {
            result.status = oqt::application::EconomicFetchStatus::Failed;
            result.errors = adapted.errors;
            if (result.errors.isEmpty())
                result.errors.append(QStringLiteral("BLS response could not be normalized"));
            m_lastError = result.errors.join(QStringLiteral("; "));
        } else {
            result.normalized = adapted;
            result.warnings = adapted.dataset ? adapted.dataset->quality.warnings : QStringList{};
            if (adapted.responseStatus == ResponseStatus::Empty)
                result.status = oqt::application::EconomicFetchStatus::Empty;
            else if (adapted.responseStatus == ResponseStatus::Partial)
                result.status = oqt::application::EconomicFetchStatus::Partial;
            else
                result.status = oqt::application::EconomicFetchStatus::Success;
        }
    }
    reply->deleteLater();
    auto completion = std::move(m_completion);
    m_activeRequestId.clear();
    m_cancelled = false;
    m_context = {};
    if (completion) completion(std::move(result));
}

} // namespace oqt::providers
