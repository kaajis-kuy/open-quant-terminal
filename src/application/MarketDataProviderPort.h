#pragma once

#include "core/data/MarketData.h"

#include <QDateTime>
#include <QMetaType>
#include <QString>
#include <QStringList>

#include <functional>
#include <optional>

namespace oqt::application {

struct HistoricalMarketDataRequest {
    QString providerId;
    QString instrumentId;
    QString providerSymbol;
    QString interval;
    QString requestId;
    QDateTime startUtc;
    QDateTime endUtc;
    QString range;

    [[nodiscard]] QStringList validate() const {
        QStringList errors;
        if (providerId.trimmed().isEmpty()) errors.append(QStringLiteral("Provider ID is required"));
        if (instrumentId.trimmed().isEmpty()) errors.append(QStringLiteral("Canonical instrument ID is required"));
        if (providerSymbol.trimmed().isEmpty()) errors.append(QStringLiteral("Provider symbol is required"));
        if (interval.trimmed().isEmpty()) errors.append(QStringLiteral("Interval is required"));
        if (requestId.trimmed().isEmpty()) errors.append(QStringLiteral("Request ID is required"));
        if (startUtc.isValid() != endUtc.isValid())
            errors.append(QStringLiteral("Historical range must provide both start and end timestamps"));
        if (startUtc.isValid() && endUtc.isValid()
            && (startUtc.timeSpec() != Qt::UTC || endUtc.timeSpec() != Qt::UTC
                || startUtc >= endUtc))
            errors.append(QStringLiteral("Historical range must be an increasing UTC interval"));
        if (!startUtc.isValid() && range.trimmed().isEmpty())
            errors.append(QStringLiteral("A date range or named range is required"));
        return errors;
    }
};

enum class MarketDataFetchStatus {
    Success,
    Partial,
    Empty,
    Failed,
    Cancelled
};

struct MarketDataFetchResult {
    QString requestId;
    MarketDataFetchStatus status = MarketDataFetchStatus::Failed;
    std::optional<oqt::data::CanonicalMarketSeries> series;
    QStringList warnings;
    QStringList errors;

    [[nodiscard]] bool validate() const {
        if (requestId.trimmed().isEmpty()) return false;
        if ((status == MarketDataFetchStatus::Success
             || status == MarketDataFetchStatus::Partial
             || status == MarketDataFetchStatus::Empty) && !series.has_value())
            return false;
        if ((status == MarketDataFetchStatus::Failed
             || status == MarketDataFetchStatus::Cancelled) && series.has_value())
            return false;
        if (status == MarketDataFetchStatus::Failed && errors.isEmpty())
            return false;
        return !series.has_value() || series->validate().isEmpty();
    }
};

// Provider-neutral asynchronous application boundary. Implementations own
// transport, provider-specific request construction and response normalization.
class MarketDataProviderPort {
public:
    using Completion = std::function<void(MarketDataFetchResult)>;

    virtual ~MarketDataProviderPort() = default;
    [[nodiscard]] virtual QString providerId() const = 0;
    [[nodiscard]] virtual bool isBusy() const = 0;
    [[nodiscard]] virtual bool fetchHistorical(
        const HistoricalMarketDataRequest& request, Completion completion) = 0;
    virtual void cancel(const QString& requestId) = 0;
};

} // namespace oqt::application

Q_DECLARE_METATYPE(oqt::application::HistoricalMarketDataRequest)
Q_DECLARE_METATYPE(oqt::application::MarketDataFetchResult)
