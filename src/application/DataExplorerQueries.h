#pragma once

#include "application/ExplorerQuerySpecification.h"
#include "core/data/CanonicalData.h"
#include "core/data/MarketData.h"

#include <functional>
#include <limits>
#include <optional>
#include <utility>

namespace oqt::application {

template <typename T>
struct QueryPage {
    T data;
    bool hasMore = false;
    qint64 offset = 0;
    qsizetype pageSize = 0;
};

struct MarketSeriesReadModel {
    oqt::data::CanonicalMarketSeries series;
    bool displayTruncated = false;
    bool hasMore = false;
    qint64 nextOffset = 0;
    qsizetype pageSize = 0;
};

struct EconomicDatasetReadModel {
    oqt::data::CanonicalDataset dataset;
    bool displayTruncated = false;
    bool hasMore = false;
    qint64 nextOffset = 0;
    qsizetype pageSize = 0;
};

// Application-facing read boundary. Infrastructure is supplied by the
// composition root; feature UI never receives a concrete SQLite store.
class MarketExplorerQuery final {
public:
    using Loader = std::function<std::optional<QueryPage<oqt::data::CanonicalMarketSeries>>(
        const QString&, const QString&, const QString&, qsizetype, qint64, QString*)>;
    using SpecificationLoader = std::function<std::optional<QueryPage<oqt::data::CanonicalMarketSeries>>(
        const QString&, const QString&, const QString&,
        const ExplorerQuerySpecification&, QString*)>;

    explicit MarketExplorerQuery(Loader loader) : m_loader(std::move(loader)) {}
    explicit MarketExplorerQuery(SpecificationLoader loader)
        : m_specificationLoader(std::move(loader)) {}

    [[nodiscard]] std::optional<MarketSeriesReadModel> execute(
        const QString& providerId, const QString& instrumentId,
        const QString& interval, QString* errorMessage = nullptr,
        qsizetype pageSize = 1000, qint64 offset = 0) const {
        ExplorerQuerySpecification specification;
        specification.domain = ExplorerDomain::Market;
        specification.pageSize = pageSize;
        specification.offset = offset;
        return execute(providerId, instrumentId, interval, specification, errorMessage);
    }

    [[nodiscard]] std::optional<MarketSeriesReadModel> execute(
        const QString& providerId, const QString& instrumentId,
        const QString& interval, const ExplorerQuerySpecification& specification,
        QString* errorMessage = nullptr) const {
        const QString provider = providerId.trimmed();
        const QString instrument = instrumentId.trimmed();
        const QString barInterval = interval.trimmed();
        if (provider.isEmpty() || instrument.isEmpty() || barInterval.isEmpty()) {
            if (errorMessage) *errorMessage = QStringLiteral("Provider, instrument and interval are required");
            return std::nullopt;
        }
        if (specification.domain != ExplorerDomain::Market) {
            if (errorMessage) *errorMessage = QStringLiteral("Market Explorer requires a Market query specification");
            return std::nullopt;
        }
        const QStringList validationErrors = specification.validate();
        if (!validationErrors.isEmpty()) {
            if (errorMessage) *errorMessage = validationErrors.join(QStringLiteral("; "));
            return std::nullopt;
        }
        if (!m_specificationLoader && !m_loader) {
            if (errorMessage) *errorMessage = QStringLiteral("Market data query is unavailable");
            return std::nullopt;
        }
        if (m_specificationLoader) {
            auto page = m_specificationLoader(provider, instrument, barInterval,
                                              specification, errorMessage);
            if (!page) {
                if (errorMessage && errorMessage->isEmpty())
                    *errorMessage = QStringLiteral("No stored market series matches this query");
                return std::nullopt;
            }
            MarketSeriesReadModel model;
            model.series = std::move(page->data);
            model.displayTruncated = page->hasMore;
            model.hasMore = page->hasMore;
            model.nextOffset = specification.offset + model.series.bars.size();
            model.pageSize = specification.pageSize;
            if (errorMessage) errorMessage->clear();
            return model;
        }
        if (!specification.filters.isEmpty() || !specification.sorting.isEmpty()) {
            if (errorMessage) *errorMessage = QStringLiteral("Filtered Market queries are not supported by this loader");
            return std::nullopt;
        }
        auto page = m_loader(provider, instrument, barInterval,
                             specification.pageSize, specification.offset, errorMessage);
        if (!page) {
            if (errorMessage && errorMessage->isEmpty())
                *errorMessage = QStringLiteral("No stored market series matches this query");
            return std::nullopt;
        }
        MarketSeriesReadModel model;
        model.series = std::move(page->data);
        model.displayTruncated = page->hasMore;
        model.hasMore = page->hasMore;
        model.nextOffset = specification.offset + model.series.bars.size();
        model.pageSize = specification.pageSize;
        if (errorMessage) errorMessage->clear();
        return model;
    }

private:
    Loader m_loader;
    SpecificationLoader m_specificationLoader;
};

class EconomicDataExplorerQuery final {
public:
    using Loader = std::function<std::optional<QueryPage<oqt::data::CanonicalDataset>>(
        const QString&, const QString&, qsizetype, qint64, QString*)>;
    using SpecificationLoader = std::function<std::optional<QueryPage<oqt::data::CanonicalDataset>>(
        const QString&, const QString&, const ExplorerQuerySpecification&, QString*)>;

    explicit EconomicDataExplorerQuery(Loader loader) : m_loader(std::move(loader)) {}
    explicit EconomicDataExplorerQuery(SpecificationLoader loader)
        : m_specificationLoader(std::move(loader)) {}

    [[nodiscard]] std::optional<EconomicDatasetReadModel> execute(
        const QString& providerId, const QString& datasetId,
        QString* errorMessage = nullptr, qsizetype pageSize = 1000,
        qint64 offset = 0) const {
        ExplorerQuerySpecification specification;
        specification.domain = ExplorerDomain::Economic;
        specification.pageSize = pageSize;
        specification.offset = offset;
        return execute(providerId, datasetId, specification, errorMessage);
    }

    [[nodiscard]] std::optional<EconomicDatasetReadModel> execute(
        const QString& providerId, const QString& datasetId,
        const ExplorerQuerySpecification& specification,
        QString* errorMessage = nullptr) const {
        const QString provider = providerId.trimmed();
        const QString dataset = datasetId.trimmed();
        if (provider.isEmpty() || dataset.isEmpty()) {
            if (errorMessage) *errorMessage = QStringLiteral("Provider and dataset are required");
            return std::nullopt;
        }
        if (specification.domain != ExplorerDomain::Economic) {
            if (errorMessage) *errorMessage = QStringLiteral("Economic Explorer requires an Economic query specification");
            return std::nullopt;
        }
        const QStringList validationErrors = specification.validate();
        if (!validationErrors.isEmpty()) {
            if (errorMessage) *errorMessage = validationErrors.join(QStringLiteral("; "));
            return std::nullopt;
        }
        if (!m_specificationLoader && !m_loader) {
            if (errorMessage) *errorMessage = QStringLiteral("Economic data query is unavailable");
            return std::nullopt;
        }
        if (m_specificationLoader) {
            auto page = m_specificationLoader(provider, dataset, specification, errorMessage);
            if (!page) {
                if (errorMessage && errorMessage->isEmpty())
                    *errorMessage = QStringLiteral("No stored economic dataset matches this query");
                return std::nullopt;
            }
            EconomicDatasetReadModel model;
            model.dataset = std::move(page->data);
            model.displayTruncated = page->hasMore;
            model.hasMore = page->hasMore;
            model.nextOffset = specification.offset + model.dataset.observations.size();
            model.pageSize = specification.pageSize;
            if (errorMessage) errorMessage->clear();
            return model;
        }
        if (!specification.filters.isEmpty() || !specification.sorting.isEmpty()) {
            if (errorMessage) *errorMessage = QStringLiteral("Filtered Economic queries are not supported by this loader");
            return std::nullopt;
        }
        auto page = m_loader(provider, dataset, specification.pageSize,
                             specification.offset, errorMessage);
        if (!page) {
            if (errorMessage && errorMessage->isEmpty())
                *errorMessage = QStringLiteral("No stored economic dataset matches this query");
            return std::nullopt;
        }
        EconomicDatasetReadModel model;
        model.dataset = std::move(page->data);
        model.displayTruncated = page->hasMore;
        model.hasMore = page->hasMore;
        model.nextOffset = specification.offset + model.dataset.observations.size();
        model.pageSize = specification.pageSize;
        if (errorMessage) errorMessage->clear();
        return model;
    }

private:
    Loader m_loader;
    SpecificationLoader m_specificationLoader;
};

} // namespace oqt::application
