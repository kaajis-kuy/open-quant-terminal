#include "core/providers/BlsAdapter.h"

#include <QJsonArray>
#include <QJsonObject>

#include <algorithm>
#include <cmath>
#include <utility>

namespace oqt::providers {
namespace {

QString requestParameter(const QJsonObject& parameters, const QString& key) {
    const QJsonValue value = parameters.value(key);
    return value.isString() ? value.toString().trimmed() : QString{};
}

QStringList redactedArguments(const QJsonObject& parameters) {
    QStringList values;
    for (auto it = parameters.begin(); it != parameters.end(); ++it)
        values.append(it.key() + QLatin1Char('=') + it.value().toVariant().toString());
    values.sort(Qt::CaseSensitive);
    return values;
}

QDate parseBlsPeriod(const QString& yearText, const QString& periodText) {
    bool yearOk = false;
    const int year = yearText.toInt(&yearOk);
    if (!yearOk || year < 1 || year > 9999) return {};
    if (periodText.size() != 3 || periodText.at(0) != QLatin1Char('M')) return {};
    bool monthOk = false;
    const int month = periodText.mid(1).toInt(&monthOk);
    if (!monthOk || month < 1 || month > 12) return {};
    return QDate(year, month, 1);
}

} // namespace

QString BlsAdapter::providerId() const {
    return QStringLiteral("bls");
}

QStringList BlsAdapter::supportedOperations() const {
    return {QStringLiteral("observations")};
}

AdapterResult BlsAdapter::normalize(
    const ProviderResponse& response,
    const ProviderRequestContext& context) const {
    AdapterResult result;
    result.responseStatus = response.status;
    result.rawResult.providerId = providerId();
    result.rawResult.operationId = context.operationId;
    result.rawResult.requestId = context.requestId;
    result.rawResult.responseSchemaVersion = QStringLiteral("1.0");
    result.rawResult.fetchedAt = QDateTime::currentDateTimeUtc();
    result.rawResult.rawPayload = response.data;
    result.rawResult.redactedRequestArguments = redactedArguments(context.redactedParameters);
    result.rawResult.errorMessage = response.errorMessage;

    if (context.providerId != providerId() || context.operationId != QStringLiteral("observations")) {
        result.errors.append(QStringLiteral("BLS request provider or operation is invalid"));
        return result;
    }
    if (context.datasetId != QStringLiteral("bls.LNS14000000")
        || requestParameter(context.redactedParameters, QStringLiteral("series_id"))
            != QStringLiteral("LNS14000000")) {
        result.errors.append(QStringLiteral("BLS series is not in the curated series catalog"));
        return result;
    }
    if (!response.data.isObject()) {
        result.errors.append(QStringLiteral("BLS response must be a JSON object"));
        return result;
    }

    const QJsonObject root = response.data.toObject();
    const QString apiStatus = root.value(QStringLiteral("status")).toString();
    if (apiStatus != QStringLiteral("REQUEST_SUCCEEDED")) {
        QStringList messages;
        const QJsonArray apiMessages = root.value(QStringLiteral("message")).toArray();
        for (const QJsonValue& item : apiMessages)
            if (item.isString()) messages.append(item.toString());
        const QString message = messages.isEmpty()
            ? QStringLiteral("BLS API request failed (status: %1)").arg(apiStatus)
            : messages.join(QStringLiteral("; "));
        result.rawResult.errorMessage = message;
        result.errors.append(message);
        result.responseStatus = ResponseStatus::Failed;
        return result;
    }

    const QJsonObject results = root.value(QStringLiteral("Results")).toObject();
    const QJsonArray series = results.value(QStringLiteral("series")).toArray();
    if (series.isEmpty() || !series.first().isObject()) {
        result.errors.append(QStringLiteral("BLS response is missing Results.series data"));
        result.responseStatus = ResponseStatus::Failed;
        return result;
    }
    const QJsonObject seriesObject = series.first().toObject();
    if (seriesObject.value(QStringLiteral("seriesID")).toString()
        != QStringLiteral("LNS14000000")) {
        result.errors.append(QStringLiteral("BLS response series ID does not match the request"));
        result.responseStatus = ResponseStatus::Failed;
        return result;
    }

    oqt::data::CanonicalDataset dataset;
    dataset.providerId = providerId();
    dataset.datasetId = context.datasetId;
    dataset.schemaVersion = QStringLiteral("1.0");
    dataset.provenance.sourceUrl = QStringLiteral("https://data.bls.gov/timeseries/LNS14000000");
    dataset.provenance.retrievedAt = QDateTime::currentDateTimeUtc();
    dataset.provenance.attributionId = QStringLiteral(
        "U.S. Bureau of Labor Statistics (BLS); retrieved %1. "
        "BLS.gov cannot vouch for the data or analyses derived from these data after the data have been retrieved from BLS.gov.")
        .arg(dataset.provenance.retrievedAt.date().toString(Qt::ISODate));

    const QJsonArray rows = seriesObject.value(QStringLiteral("data")).toArray();
    const QDate requestedStart = QDate::fromString(
        requestParameter(context.redactedParameters, QStringLiteral("start_date")), Qt::ISODate);
    const QDate requestedEnd = QDate::fromString(
        requestParameter(context.redactedParameters, QStringLiteral("end_date")), Qt::ISODate);
    const bool descending = requestParameter(
        context.redactedParameters, QStringLiteral("sort_order")) == QStringLiteral("desc");
    bool limitOk = false;
    const int observationLimit = requestParameter(
        context.redactedParameters, QStringLiteral("limit")).toInt(&limitOk);
    qsizetype missingValues = 0;
    qsizetype skippedRows = 0;
    for (const QJsonValue& rowValue : rows) {
        if (!rowValue.isObject()) {
            ++skippedRows;
            continue;
        }
        const QJsonObject row = rowValue.toObject();
        const QString periodCode = row.value(QStringLiteral("period")).toString();
        const QDate period = parseBlsPeriod(
            row.value(QStringLiteral("year")).toString(), periodCode);
        // M13 is an annual average, not January. This monthly dataset deliberately
        // excludes it rather than assigning it a misleading calendar date.
        if (!period.isValid()) {
            ++skippedRows;
            continue;
        }
        if ((requestedStart.isValid() && period < QDate(requestedStart.year(), requestedStart.month(), 1))
            || (requestedEnd.isValid() && period > QDate(requestedEnd.year(), requestedEnd.month(), 1)))
            continue;

        oqt::data::CanonicalObservation observation;
        observation.providerId = providerId();
        observation.datasetId = context.datasetId;
        observation.seriesId = QStringLiteral("LNS14000000");
        observation.period = period;
        observation.unit = QStringLiteral("percent");
        observation.frequency = QStringLiteral("monthly");
        observation.geography = QStringLiteral("US");
        observation.seasonalAdjustment = QStringLiteral("seasonally_adjusted");
        observation.measureType = QStringLiteral("unemployment_rate");

        const QString rawValue = row.value(QStringLiteral("value")).toString().trimmed();
        bool numericOk = false;
        const double numericValue = rawValue.toDouble(&numericOk);
        if (rawValue.isEmpty() || rawValue == QStringLiteral("-")
            || !numericOk || !std::isfinite(numericValue)) {
            ++missingValues;
        } else {
            observation.value = numericValue;
        }

        const QJsonArray footnotes = row.value(QStringLiteral("footnotes")).toArray();
        for (const QJsonValue& footnoteValue : footnotes) {
            if (!footnoteValue.isObject()) continue;
            const QJsonObject footnote = footnoteValue.toObject();
            const QString code = footnote.value(QStringLiteral("code")).toString().trimmed();
            const QString note = footnote.value(QStringLiteral("text")).toString().trimmed();
            if (!code.isEmpty() || !note.isEmpty()) {
                dataset.quality.warnings.append(
                    QStringLiteral("BLS footnote %1: %2").arg(code, note));
            }
        }
        dataset.observations.append(std::move(observation));
    }

    std::sort(dataset.observations.begin(), dataset.observations.end(),
              [descending](const auto& left, const auto& right) {
                  return descending ? left.period > right.period : left.period < right.period;
              });
    if (limitOk && observationLimit > 0 && dataset.observations.size() > observationLimit)
        dataset.observations.resize(observationLimit);
    if (missingValues > 0)
        dataset.quality.missingValueCounts.insert(QStringLiteral("bls_missing_values"), missingValues);
    if (skippedRows > 0) {
        dataset.quality.isPartial = true;
        dataset.quality.status = oqt::data::DataStatus::Partial;
        dataset.quality.warnings.append(
            QStringLiteral("%1 unsupported or malformed BLS period row(s) were skipped")
                .arg(skippedRows));
    }
    if (!dataset.quality.warnings.isEmpty() && dataset.quality.status == oqt::data::DataStatus::Ok) {
        dataset.quality.isPartial = true;
        dataset.quality.status = oqt::data::DataStatus::Partial;
    }
    if (dataset.observations.isEmpty()) {
        dataset.quality.status = oqt::data::DataStatus::Empty;
        result.responseStatus = ResponseStatus::Empty;
    } else if (dataset.quality.isPartial || response.status == ResponseStatus::Partial) {
        dataset.quality.status = oqt::data::DataStatus::Partial;
        dataset.quality.isPartial = true;
        result.responseStatus = ResponseStatus::Partial;
    } else {
        dataset.quality.status = oqt::data::DataStatus::Ok;
        result.responseStatus = ResponseStatus::Ok;
    }
    result.dataset = std::move(dataset);
    return result;
}

} // namespace oqt::providers
