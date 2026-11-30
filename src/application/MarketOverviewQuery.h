#pragma once

#include "core/data/CatalogData.h"
#include "core/data/MarketData.h"

#include <QDateTime>
#include <QString>
#include <QVector>

#include <cmath>
#include <functional>
#include <optional>
#include <utility>
#include <algorithm>

namespace oqt::application {

struct MarketOverviewInstrument {
    oqt::data::MarketInstrumentCatalogEntry catalogEntry;
    QString status;
    std::optional<double> latestClose;
    std::optional<double> previousClose;
    std::optional<double> percentageChange;
    QDateTime candleTimestamp;
    QString changeUnavailableReason;
    QString errorMessage;
};

struct MarketOverviewReadModel {
    QVector<MarketOverviewInstrument> instruments;
    qsizetype totalAvailable = 0;
    bool truncated = false;
};

// Bounded cross-instrument summary over already-persisted Market series.
// The loader is injected by the composition root; this query never performs
// network access and never exposes persistence infrastructure to the UI.
class MarketOverviewQuery final {
public:
    using SeriesLoader = std::function<std::optional<oqt::data::CanonicalMarketSeries>(
        const oqt::data::MarketInstrumentCatalogEntry&, QString*)>;

    explicit MarketOverviewQuery(SeriesLoader loader) : m_loader(std::move(loader)) {}

    [[nodiscard]] std::optional<MarketOverviewReadModel> execute(
        const QVector<oqt::data::MarketInstrumentCatalogEntry>& entries,
        qsizetype maxInstruments = 20, QString* errorMessage = nullptr) const {
        if (!m_loader) {
            if (errorMessage) *errorMessage = QStringLiteral("Market Overview query is unavailable");
            return std::nullopt;
        }
        if (maxInstruments <= 0 || maxInstruments > 50) {
            if (errorMessage) *errorMessage = QStringLiteral("Market Overview limit must be 1..50");
            return std::nullopt;
        }

        auto ordered = entries;
        std::stable_sort(ordered.begin(), ordered.end(),
            [](const auto& left, const auto& right) {
                if (left.providerId != right.providerId) return left.providerId < right.providerId;
                if (left.instrumentId != right.instrumentId) return left.instrumentId < right.instrumentId;
                return left.interval < right.interval;
            });

        MarketOverviewReadModel result;
        result.totalAvailable = ordered.size();
        result.truncated = ordered.size() > maxInstruments;
        const qsizetype count = std::min(maxInstruments, ordered.size());
        result.instruments.reserve(count);

        for (qsizetype index = 0; index < count; ++index) {
            const auto& entry = ordered.at(index);
            MarketOverviewInstrument row;
            row.catalogEntry = entry;
            row.candleTimestamp = entry.latestCandleAt;

            if (entry.candleCount <= 0 || entry.qualityStatus == oqt::data::DataStatus::Empty) {
                row.status = QStringLiteral("EMPTY");
                row.changeUnavailableReason = QStringLiteral("No persisted candles");
                result.instruments.append(std::move(row));
                continue;
            }
            if (entry.qualityStatus == oqt::data::DataStatus::Failed) {
                row.status = QStringLiteral("FAILED");
                row.errorMessage = QStringLiteral("Catalog reports a failed data quality state");
                result.instruments.append(std::move(row));
                continue;
            }

            QString loadError;
            const auto series = m_loader(entry, &loadError);
            if (!series) {
                row.status = QStringLiteral("UNAVAILABLE");
                row.errorMessage = loadError.isEmpty()
                    ? QStringLiteral("Stored series could not be read") : loadError;
                result.instruments.append(std::move(row));
                continue;
            }
            if (series->bars.isEmpty()) {
                row.status = QStringLiteral("EMPTY");
                row.changeUnavailableReason = QStringLiteral("No persisted candles");
                result.instruments.append(std::move(row));
                continue;
            }

            const auto& latest = series->bars.constLast();
            row.candleTimestamp = latest.timestamp.isValid()
                ? latest.timestamp.toUTC() : entry.latestCandleAt;
            if (std::isfinite(latest.close)) row.latestClose = latest.close;

            if (series->bars.size() >= 2) {
                const double previous = series->bars.at(series->bars.size() - 2).close;
                if (std::isfinite(previous)) row.previousClose = previous;
                if (!row.latestClose || !row.previousClose) {
                    row.changeUnavailableReason = QStringLiteral("Close value is missing or non-finite");
                } else if (*row.previousClose == 0.0) {
                    row.changeUnavailableReason = QStringLiteral("Previous close is zero");
                } else {
                    const double change = ((*row.latestClose - *row.previousClose)
                                           / *row.previousClose) * 100.0;
                    if (std::isfinite(change)) row.percentageChange = change;
                    else row.changeUnavailableReason = QStringLiteral("Percentage change is non-finite");
                }
            } else {
                row.changeUnavailableReason = QStringLiteral("Previous candle is not available");
            }

            row.status = (entry.qualityStatus == oqt::data::DataStatus::Partial
                          || entry.isPartial || entry.isTruncated)
                ? QStringLiteral("PARTIAL") : QStringLiteral("READY");
            result.instruments.append(std::move(row));
        }

        if (errorMessage) errorMessage->clear();
        return result;
    }

private:
    SeriesLoader m_loader;
};

} // namespace oqt::application
