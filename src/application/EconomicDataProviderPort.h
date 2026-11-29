#pragma once

#include "core/providers/ProviderAdapter.h"

#include <QDate>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

namespace oqt::application {

struct EconomicDatasetDiscoveryRequest {
    QString providerId;
    QString query;
    QString requestId;
    qsizetype pageSize = 50;
    QString pageCursor;

    [[nodiscard]] QStringList validate() const {
        QStringList errors;
        if (providerId.trimmed().isEmpty())
            errors.append(QStringLiteral("Provider ID is required"));
        if (requestId.trimmed().isEmpty())
            errors.append(QStringLiteral("Request ID is required"));
        if (query.trimmed().isEmpty())
            errors.append(QStringLiteral("Dataset discovery query is required"));
        if (pageSize < 1 || pageSize > 500)
            errors.append(QStringLiteral("Discovery page size must be between 1 and 500"));
        return errors;
    }
};

struct EconomicDatasetDescriptor {
    QString providerId;
    QString datasetId;
    QString title;
    QString description;
    QString frequency;
    QString units;
    QString geography;
    QString sourceUrl;

    [[nodiscard]] QStringList validate() const {
        QStringList errors;
        if (providerId.trimmed().isEmpty())
            errors.append(QStringLiteral("Dataset provider ID is required"));
        if (datasetId.trimmed().isEmpty())
            errors.append(QStringLiteral("Dataset ID is required"));
        if (title.trimmed().isEmpty())
            errors.append(QStringLiteral("Dataset title is required"));
        return errors;
    }
};

enum class EconomicDiscoveryStatus { Success, Partial, Empty, Failed, Cancelled };

struct EconomicDatasetDiscoveryResult {
    QString requestId;
    EconomicDiscoveryStatus status = EconomicDiscoveryStatus::Failed;
    QList<EconomicDatasetDescriptor> datasets;
    QString nextPageCursor;
    QStringList warnings;
    QStringList errors;

    [[nodiscard]] bool validate() const {
        if (requestId.trimmed().isEmpty()) return false;
        if ((status == EconomicDiscoveryStatus::Success
             || status == EconomicDiscoveryStatus::Partial
             || status == EconomicDiscoveryStatus::Empty) && !errors.isEmpty())
            return false;
        if (status == EconomicDiscoveryStatus::Failed && errors.isEmpty())
            return false;
        if (status == EconomicDiscoveryStatus::Empty && !datasets.isEmpty())
            return false;
        for (const auto& dataset : datasets)
            if (!dataset.validate().isEmpty()) return false;
        return true;
    }
};

struct EconomicObservationFetchRequest {
    QString providerId;
    QString datasetId;
    QString seriesId;
    QString requestId;
    std::optional<QDate> startDate;
    std::optional<QDate> endDate;
    std::optional<QDate> asOfDate;
    QString units;
    QString frequency;
    QString aggregationMethod;
    std::optional<int> outputType;
    QString sortOrder = QStringLiteral("asc");
    QString orderBy = QStringLiteral("observation_date");
    int limit = 100000;
    int offset = 0;
    int maxPages = 10;

    [[nodiscard]] QStringList validate() const {
        QStringList errors;
        if (providerId.trimmed().isEmpty())
            errors.append(QStringLiteral("Provider ID is required"));
        if (datasetId.trimmed().isEmpty())
            errors.append(QStringLiteral("Dataset ID is required"));
        if (seriesId.trimmed().isEmpty())
            errors.append(QStringLiteral("Series ID is required"));
        if (requestId.trimmed().isEmpty())
            errors.append(QStringLiteral("Request ID is required"));
        if (startDate && !startDate->isValid())
            errors.append(QStringLiteral("Start date must be valid"));
        if (endDate && !endDate->isValid())
            errors.append(QStringLiteral("End date must be valid"));
        if (startDate && endDate && *startDate > *endDate)
            errors.append(QStringLiteral("Start date cannot be after end date"));
        if (asOfDate && !asOfDate->isValid())
            errors.append(QStringLiteral("As-of date must be valid"));
        if (limit < 1 || limit > 100000)
            errors.append(QStringLiteral("Observation limit must be between 1 and 100000"));
        if (offset < 0)
            errors.append(QStringLiteral("Observation offset cannot be negative"));
        if (maxPages < 1 || maxPages > 100)
            errors.append(QStringLiteral("Maximum pages must be between 1 and 100"));
        if (sortOrder != QStringLiteral("asc") && sortOrder != QStringLiteral("desc"))
            errors.append(QStringLiteral("Sort order must be asc or desc"));
        return errors;
    }
};

enum class EconomicFetchStatus { Success, Partial, Empty, Failed, Cancelled };

struct EconomicObservationFetchResult {
    QString requestId;
    EconomicFetchStatus status = EconomicFetchStatus::Failed;
    std::optional<oqt::providers::AdapterResult> normalized;
    QStringList warnings;
    QStringList errors;

    [[nodiscard]] bool validate() const {
        if (requestId.trimmed().isEmpty()) return false;
        if ((status == EconomicFetchStatus::Success
             || status == EconomicFetchStatus::Partial
             || status == EconomicFetchStatus::Empty) && !normalized.has_value())
            return false;
        if ((status == EconomicFetchStatus::Failed
             || status == EconomicFetchStatus::Cancelled) && normalized.has_value())
            return false;
        if (status == EconomicFetchStatus::Failed && errors.isEmpty())
            return false;
        if (normalized && !normalized->isValid()) return false;
        return true;
    }
};

// Provider-neutral economic boundary. Provider credentials and transport details
// must remain inside implementations, never in these application requests.
class EconomicDataProviderPort {
public:
    using DiscoveryCompletion = std::function<void(EconomicDatasetDiscoveryResult)>;
    using FetchCompletion = std::function<void(EconomicObservationFetchResult)>;

    virtual ~EconomicDataProviderPort() = default;
    [[nodiscard]] virtual QString providerId() const = 0;
    [[nodiscard]] virtual bool isBusy() const = 0;
    [[nodiscard]] virtual bool discoverDatasets(
        const EconomicDatasetDiscoveryRequest& request,
        DiscoveryCompletion completion) = 0;
    [[nodiscard]] virtual bool fetchObservations(
        const EconomicObservationFetchRequest& request,
        FetchCompletion completion) = 0;
    virtual void cancel(const QString& requestId) = 0;
};

} // namespace oqt::application

Q_DECLARE_METATYPE(oqt::application::EconomicDatasetDiscoveryRequest)
Q_DECLARE_METATYPE(oqt::application::EconomicDatasetDiscoveryResult)
Q_DECLARE_METATYPE(oqt::application::EconomicObservationFetchRequest)
Q_DECLARE_METATYPE(oqt::application::EconomicObservationFetchResult)
