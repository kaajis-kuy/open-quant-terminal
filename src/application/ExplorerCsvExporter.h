#pragma once

#include "application/DataExplorerQueries.h"

#include <QIODevice>
#include <QStringList>

#include <functional>
#include <limits>
#include <optional>

namespace oqt::application {

// Streams one applied Explorer query through bounded page reads. The callback
// is the application read boundary; this exporter never knows about SQL.
class ExplorerCsvExporter final {
public:
    using MarketPageLoader = std::function<std::optional<MarketSeriesReadModel>(
        const ExplorerQuerySpecification&, QString*)>;
    using EconomicPageLoader = std::function<std::optional<EconomicDatasetReadModel>(
        const ExplorerQuerySpecification&, QString*)>;

    static constexpr qsizetype kExportPageSize = 1000;

    [[nodiscard]] static bool writeMarket(
        QIODevice* output, ExplorerQuerySpecification specification,
        const QString& providerId, const QString& instrumentId, const QString& interval,
        const MarketPageLoader& loader, QString* errorMessage = nullptr) {
        if (!validateOutput(output, specification, ExplorerDomain::Market, errorMessage))
            return false;
        if (!loader) {
            setError(errorMessage, QStringLiteral("Market export loader is unavailable"));
            return false;
        }

        const QStringList header = {
            QStringLiteral("provider_id"), QStringLiteral("instrument_id"),
            QStringLiteral("interval"), QStringLiteral("timestamp_utc"),
            QStringLiteral("open"), QStringLiteral("high"), QStringLiteral("low"),
            QStringLiteral("close"), QStringLiteral("adjusted_close"), QStringLiteral("volume"),
            QStringLiteral("source_url"), QStringLiteral("attribution_id"),
            QStringLiteral("retrieved_at_utc"), QStringLiteral("quality_status"),
            QStringLiteral("is_partial"), QStringLiteral("is_truncated")
        };
        if (!writeRecord(output, header, errorMessage)) return false;

        specification.pageSize = kExportPageSize;
        specification.offset = 0;
        qint64 offset = 0;
        while (true) {
            specification.offset = offset;
            auto page = loader(specification, errorMessage);
            if (!page) {
                if (errorMessage && errorMessage->isEmpty())
                    setError(errorMessage, QStringLiteral("Market export query failed"));
                return false;
            }
            const auto& series = page->series;
            for (const auto& bar : series.bars) {
                const QStringList row = {
                    providerId, instrumentId, interval,
                    bar.timestamp.toUTC().toString(Qt::ISODateWithMs),
                    number(bar.open), number(bar.high), number(bar.low), number(bar.close),
                    optionalNumber(bar.adjustedClose), optionalNumber(bar.volume),
                    series.provenance.sourceUrl, series.provenance.attributionId,
                    utcDateTime(series.provenance.retrievedAt),
                    QString::number(static_cast<int>(series.quality.status)),
                    boolText(series.quality.isPartial), boolText(series.quality.isTruncated)
                };
                if (!writeRecord(output, row, errorMessage)) return false;
            }
            if (!page->hasMore) break;
            if (series.bars.isEmpty()) {
                setError(errorMessage, QStringLiteral("Market export stopped: query reported more rows but returned an empty page"));
                return false;
            }
            if (offset > std::numeric_limits<qint64>::max() - series.bars.size()) {
                setError(errorMessage, QStringLiteral("Market export offset exceeded the supported range"));
                return false;
            }
            offset += series.bars.size();
        }
        if (errorMessage) errorMessage->clear();
        return true;
    }

    [[nodiscard]] static bool writeEconomic(
        QIODevice* output, ExplorerQuerySpecification specification,
        const QString& providerId, const QString& datasetId,
        const EconomicPageLoader& loader, QString* errorMessage = nullptr) {
        if (!validateOutput(output, specification, ExplorerDomain::Economic, errorMessage))
            return false;
        if (!loader) {
            setError(errorMessage, QStringLiteral("Economic export loader is unavailable"));
            return false;
        }

        const QStringList header = {
            QStringLiteral("provider_id"), QStringLiteral("dataset_id"),
            QStringLiteral("series_id"), QStringLiteral("period"), QStringLiteral("value"),
            QStringLiteral("unit"), QStringLiteral("frequency"), QStringLiteral("geography"),
            QStringLiteral("seasonal_adjustment"), QStringLiteral("measure_type"),
            QStringLiteral("currency"), QStringLiteral("base_currency"),
            QStringLiteral("quote_currency"), QStringLiteral("scale_multiplier"),
            QStringLiteral("denominator"), QStringLiteral("source_url"),
            QStringLiteral("attribution_id"), QStringLiteral("retrieved_at_utc"),
            QStringLiteral("quality_status"), QStringLiteral("is_partial"),
            QStringLiteral("is_truncated")
        };
        if (!writeRecord(output, header, errorMessage)) return false;

        specification.pageSize = kExportPageSize;
        specification.offset = 0;
        qint64 offset = 0;
        while (true) {
            specification.offset = offset;
            auto page = loader(specification, errorMessage);
            if (!page) {
                if (errorMessage && errorMessage->isEmpty())
                    setError(errorMessage, QStringLiteral("Economic export query failed"));
                return false;
            }
            const auto& dataset = page->dataset;
            for (const auto& item : dataset.observations) {
                const QStringList row = {
                    providerId, datasetId, item.seriesId, item.period.toString(Qt::ISODate),
                    optionalNumber(item.value), item.unit, item.frequency, item.geography,
                    item.seasonalAdjustment, item.measureType, item.currency,
                    item.baseCurrency, item.quoteCurrency, number(item.scaleMultiplier),
                    item.denominator, dataset.provenance.sourceUrl,
                    dataset.provenance.attributionId,
                    utcDateTime(dataset.provenance.retrievedAt),
                    QString::number(static_cast<int>(dataset.quality.status)),
                    boolText(dataset.quality.isPartial), boolText(dataset.quality.isTruncated)
                };
                if (!writeRecord(output, row, errorMessage)) return false;
            }
            if (!page->hasMore) break;
            if (dataset.observations.isEmpty()) {
                setError(errorMessage, QStringLiteral("Economic export stopped: query reported more rows but returned an empty page"));
                return false;
            }
            if (offset > std::numeric_limits<qint64>::max() - dataset.observations.size()) {
                setError(errorMessage, QStringLiteral("Economic export offset exceeded the supported range"));
                return false;
            }
            offset += dataset.observations.size();
        }
        if (errorMessage) errorMessage->clear();
        return true;
    }

private:
    static void setError(QString* target, const QString& message) {
        if (target) *target = message;
    }

    static bool validateOutput(QIODevice* output,
                               const ExplorerQuerySpecification& specification,
                               ExplorerDomain domain, QString* errorMessage) {
        if (!output || !output->isOpen() || !output->isWritable()) {
            setError(errorMessage, QStringLiteral("CSV output device must be open and writable"));
            return false;
        }
        if (specification.domain != domain) {
            setError(errorMessage, QStringLiteral("CSV exporter received a query for the wrong Explorer domain"));
            return false;
        }
        const QStringList errors = specification.validate();
        if (!errors.isEmpty()) {
            setError(errorMessage, errors.join(QStringLiteral("; ")));
            return false;
        }
        return true;
    }

    static QString csvCell(const QString& value) {
        if (!value.contains(QLatin1Char(',')) && !value.contains(QLatin1Char('"'))
            && !value.contains(QLatin1Char('\n')) && !value.contains(QLatin1Char('\r')))
            return value;
        QString escaped = value;
        escaped.replace(QStringLiteral("\""), QStringLiteral("\"\""));
        return QStringLiteral("\"") + escaped + QStringLiteral("\"");
    }

    static bool writeRecord(QIODevice* output, const QStringList& cells,
                            QString* errorMessage) {
        QStringList escaped;
        escaped.reserve(cells.size());
        for (const QString& cell : cells) escaped.append(csvCell(cell));
        const QByteArray bytes = (escaped.join(QLatin1Char(',')) + QLatin1Char('\n')).toUtf8();
        if (output->write(bytes) != bytes.size()) {
            setError(errorMessage, output->errorString().isEmpty()
                ? QStringLiteral("Failed to write CSV output") : output->errorString());
            return false;
        }
        return true;
    }

    static QString number(double value) {
        return QString::number(value, 'g', 17);
    }

    static QString optionalNumber(const std::optional<double>& value) {
        return value ? number(*value) : QString();
    }

    static QString utcDateTime(const QDateTime& value) {
        return value.isValid() ? value.toUTC().toString(Qt::ISODateWithMs) : QString();
    }

    static QString boolText(bool value) {
        return value ? QStringLiteral("true") : QStringLiteral("false");
    }
};

} // namespace oqt::application
