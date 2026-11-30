#include "app/AppCompositionRoot.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>

#include <utility>

namespace oqt::app {
namespace {

QString normalizedPath(const QString& path) {
    const QFileInfo info(path);
    const QString canonical = info.canonicalFilePath();
    return QDir::cleanPath(canonical.isEmpty() ? info.absoluteFilePath() : canonical);
}

bool ensureParentDirectory(const QString& databasePath, QString* errorMessage) {
    const QFileInfo info(databasePath);
    if (QDir().mkpath(info.absolutePath())) return true;
    if (errorMessage) {
        *errorMessage = QStringLiteral("Cannot create database directory: %1")
                            .arg(info.absolutePath());
    }
    return false;
}

} // namespace

void AppCompositionRoot::reset() {
    m_providerCatalog = {};
    m_economicProviderCatalog = {};
    m_marketInstrumentCatalogQuery.reset();
    m_marketOverviewQuery.reset();
    m_economicDatasetCatalogQuery.reset();
    m_macroCalendarQuery.reset();
    m_watchlistWorkspace.reset();
    m_watchlistStore.reset();
    m_marketExplorerQuery.reset();
    m_economicDataExplorerQuery.reset();
    m_blsRefresh.reset();
    m_fredRefresh.reset();
    m_marketRefresh.reset();
    m_yahooProvider.reset();
    m_blsEconomicProvider.reset();
    m_fredEconomicProvider.reset();
    m_fredPipeline.reset();
    m_yahooPipeline.reset();
    m_macroEventIngestion.reset();
    m_macroEventStore.reset();
    m_economicIngestion.reset();
    m_marketIngestion.reset();
    m_economicStore.reset();
    m_marketStore.reset();
    m_marketDatabasePath.clear();
    m_economicDatabasePath.clear();
    m_marketStatus = {};
    m_economicStatus = {};
}

bool AppCompositionRoot::initialize(const AppCompositionConfig& config,
                                    QString* errorMessage) {
    reset();

    QString dataDirectory = config.appDataDirectory.trimmed();
    if (dataDirectory.isEmpty())
        dataDirectory = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dataDirectory.isEmpty()) {
        const QString error = QStringLiteral("Application data directory is unavailable");
        m_marketStatus.errorMessage = error;
        m_economicStatus.errorMessage = error;
        if (errorMessage) *errorMessage = error;
        return false;
    }
    dataDirectory = QFileInfo(dataDirectory).absoluteFilePath();
    if (!QDir().mkpath(dataDirectory)) {
        const QString error = QStringLiteral("Cannot create application data directory");
        m_marketStatus.errorMessage = error;
        m_economicStatus.errorMessage = error;
        if (errorMessage) *errorMessage = error;
        return false;
    }

    m_marketDatabasePath = config.marketDatabasePath.trimmed().isEmpty()
        ? QDir(dataDirectory).filePath(QStringLiteral("market-data.sqlite"))
        : QFileInfo(config.marketDatabasePath).absoluteFilePath();
    m_economicDatabasePath = config.economicDatabasePath.trimmed().isEmpty()
        ? QDir(dataDirectory).filePath(QStringLiteral("economic-data.sqlite"))
        : QFileInfo(config.economicDatabasePath).absoluteFilePath();

    if (normalizedPath(m_marketDatabasePath) == normalizedPath(m_economicDatabasePath)) {
        const QString error = QStringLiteral("Market and economic databases must use different files");
        m_marketStatus.errorMessage = error;
        m_economicStatus.errorMessage = error;
        if (errorMessage) *errorMessage = error;
        return false;
    }

    QString marketError;
    if (ensureParentDirectory(m_marketDatabasePath, &marketError)) {
        m_marketStore = std::make_unique<storage::SqliteMarketDataStore>(m_marketDatabasePath);
        if (m_marketStore->open(&marketError)) {
            m_watchlistStore = std::make_unique<storage::SqliteWatchlistStore>(m_marketDatabasePath);
            QString watchlistError;
            if (m_watchlistStore->open(&watchlistError)) {
                m_watchlistWorkspace = std::make_unique<application::WatchlistWorkspace>(
                    *m_watchlistStore, *m_marketStore);
            }
            m_marketIngestion = std::make_unique<services::MarketDataIngestionService>(*m_marketStore);
            m_yahooPipeline = std::make_unique<providers::YahooPipeline>();
            m_yahooProvider = std::make_unique<providers::YahooMarketDataProvider>(*m_yahooPipeline);
            m_marketRefresh = std::make_unique<services::MarketDataRefreshService>(
                *m_yahooProvider, *m_marketIngestion);
            application::ProviderDescriptor yahoo;
            yahoo.providerId = QStringLiteral("yahoo_finance");
            yahoo.displayName = QStringLiteral("Yahoo Finance");
            yahoo.attribution = QStringLiteral("Yahoo Finance");
            yahoo.termsUrl = QStringLiteral("https://legal.yahoo.com/");
            yahoo.availability = application::ProviderAvailability::Enabled;
            yahoo.capabilities.operations = {QStringLiteral("historical_ohlcv")};
            yahoo.capabilities.assetClasses = {
                QStringLiteral("equity"), QStringLiteral("etf"), QStringLiteral("index")};
            yahoo.capabilities.intervals = {
                QStringLiteral("1d"), QStringLiteral("1wk"), QStringLiteral("1mo")};
            yahoo.capabilities.supportsHistoricalRanges = true;
            QString catalogError;
            m_providerCatalog.registerProvider(std::move(yahoo), &catalogError);
            connect(m_marketRefresh.get(), &services::MarketDataRefreshService::finished,
                    this, [this](const QString& requestId, bool persisted,
                                 const QString& errorMessage,
                                 const application::MarketDataFetchResult& fetched) {
                oqt::providers::AdapterResult adapted;
                adapted.responseStatus = fetched.status == application::MarketDataFetchStatus::Partial
                    ? providers::ResponseStatus::Partial
                    : fetched.status == application::MarketDataFetchStatus::Empty
                        ? providers::ResponseStatus::Empty
                        : (fetched.status == application::MarketDataFetchStatus::Failed
                           || fetched.status == application::MarketDataFetchStatus::Cancelled)
                            ? providers::ResponseStatus::Failed : providers::ResponseStatus::Ok;
                adapted.marketSeries = fetched.series;
                adapted.errors = fetched.errors;
                adapted.errors.append(fetched.warnings);
                adapted.rawResult.providerId = QStringLiteral("yahoo_finance");
                adapted.rawResult.operationId = QStringLiteral("historical_ohlcv");
                adapted.rawResult.requestId = requestId;
                adapted.rawResult.responseSchemaVersion = QStringLiteral("1.0");
                adapted.rawResult.fetchedAt = QDateTime::currentDateTimeUtc();
                adapted.rawResult.errorMessage = errorMessage;
                emit marketRefreshFinished(requestId, persisted, errorMessage, adapted);
            });
            m_marketExplorerQuery = std::make_unique<application::MarketExplorerQuery>(
                [store = m_marketStore.get()](const QString& providerId,
                                              const QString& instrumentId,
                                              const QString& interval,
                                              const application::ExplorerQuerySpecification& specification,
                                              QString* error)
                    -> std::optional<application::QueryPage<oqt::data::CanonicalMarketSeries>> {
                    auto page = store->querySeries(providerId, instrumentId, interval,
                                                   specification, error);
                    if (!page) return std::nullopt;
                    auto metadata = store->loadSeriesPage(providerId, instrumentId, interval,
                                                           1, 0, error);
                    if (!metadata) return std::nullopt;
                    metadata->series.bars = std::move(page->bars);
                    return application::QueryPage<oqt::data::CanonicalMarketSeries>{
                        std::move(metadata->series), page->hasMore,
                        page->offset, page->pageSize};
                });
            m_marketInstrumentCatalogQuery = std::make_unique<application::MarketInstrumentCatalogQuery>(
                [store = m_marketStore.get()](const QString& search, qsizetype pageSize,
                                              qint64 offset, QString* error) {
                    return store->loadInstrumentCatalog(search, pageSize, offset, error);
                });
            m_marketOverviewQuery = std::make_unique<application::MarketOverviewQuery>(
                [store = m_marketStore.get()](
                    const oqt::data::MarketInstrumentCatalogEntry& entry, QString* error)
                    -> std::optional<oqt::data::CanonicalMarketSeries> {
                    const qint64 offset = qMax<qint64>(0, entry.candleCount - 2);
                    auto page = store->loadSeriesPage(entry.providerId, entry.instrumentId,
                                                       entry.interval, 2, offset, error);
                    if (!page) return std::nullopt;
                    return std::move(page->series);
                });
            m_marketStatus.available = true;
        } else {
            m_marketStore.reset();
        }
    }
    m_marketStatus.errorMessage = marketError;

    QString economicError;
    if (ensureParentDirectory(m_economicDatabasePath, &economicError)) {
        m_economicStore = std::make_unique<storage::SqliteCanonicalDatasetStore>(
            m_economicDatabasePath);
        if (m_economicStore->open(&economicError)) {
            m_economicIngestion = std::make_unique<services::EconomicDataIngestionService>(
                *m_economicStore);
            m_macroEventStore = std::make_unique<storage::SqliteMacroEventStore>(
                m_economicDatabasePath);
            if (m_macroEventStore->open(&economicError)) {
                m_macroEventIngestion = std::make_unique<services::MacroEventIngestionService>(
                    *m_macroEventStore);
                m_macroCalendarQuery = std::make_unique<application::MacroCalendarQuery>(
                    [store = m_macroEventStore.get()](
                        const oqt::data::MacroEventQuery& request, QString* error) {
                        return store->queryLatestEvents(request, error);
                    });
            } else {
                m_macroEventStore.reset();
            }
            m_fredPipeline = std::make_unique<providers::FredPipeline>();
            m_fredEconomicProvider = std::make_unique<providers::FredEconomicDataProvider>(
                *m_fredPipeline, [] { return qEnvironmentVariable("OQT_FRED_API_KEY").trimmed(); });
            m_fredRefresh = std::make_unique<services::FredEconomicRefreshService>(
                *m_fredEconomicProvider, *m_economicIngestion);
            m_blsEconomicProvider = std::make_unique<providers::BlsEconomicDataProvider>();
            m_blsRefresh = std::make_unique<services::FredEconomicRefreshService>(
                *m_blsEconomicProvider, *m_economicIngestion);
            application::EconomicProviderDescriptor bls;
            bls.providerId = QStringLiteral("bls");
            bls.displayName = QStringLiteral("U.S. Bureau of Labor Statistics");
            bls.attribution = QStringLiteral(
                "U.S. Bureau of Labor Statistics; retrieved date and the required BLS disclaimer are preserved in provenance");
            bls.termsUrl = QStringLiteral("https://www.bls.gov/developers/termsOfService.htm");
            bls.authentication = application::EconomicProviderAuthentication::None;
            bls.availability = application::EconomicProviderAvailability::Enabled;
            bls.capabilities.operations = {QStringLiteral("observations.fetch")};
            bls.capabilities.frequencies = {QStringLiteral("monthly")};
            bls.capabilities.supportsDateRanges = true;
            bls.capabilities.supportsVintages = false;
            bls.capabilities.supportsDatasetDiscovery = false;
            QString blsCatalogError;
            m_economicProviderCatalog.registerProvider(std::move(bls), &blsCatalogError);
            connect(m_blsRefresh.get(),
                    &services::FredEconomicRefreshService::finished,
                    this, &application::RefreshTaskController::economicRefreshFinished);
            application::EconomicProviderDescriptor fred;
            fred.providerId = QStringLiteral("fred");
            fred.displayName = QStringLiteral("Federal Reserve Economic Data");
            fred.attribution = QStringLiteral("Federal Reserve Bank of St. Louis");
            fred.termsUrl = QStringLiteral("https://fred.stlouisfed.org/docs/api/terms_of_use.html");
            fred.authentication = application::EconomicProviderAuthentication::ApiKey;
            fred.availability = application::EconomicProviderAvailability::RequiresConfiguration;
            fred.capabilities.operations = {QStringLiteral("observations.fetch")};
            fred.capabilities.frequencies = {
                QStringLiteral("daily"), QStringLiteral("weekly"),
                QStringLiteral("monthly"), QStringLiteral("quarterly"), QStringLiteral("annual")};
            fred.capabilities.supportsDateRanges = true;
            fred.capabilities.supportsVintages = true;
            fred.capabilities.supportsDatasetDiscovery = false;
            QString economicCatalogError;
            m_economicProviderCatalog.registerProvider(std::move(fred), &economicCatalogError);
            connect(m_fredRefresh.get(),
                    &services::FredEconomicRefreshService::finished,
                    this, &application::RefreshTaskController::economicRefreshFinished);
            m_economicDataExplorerQuery = std::make_unique<application::EconomicDataExplorerQuery>(
                [store = m_economicStore.get()](const QString& providerId,
                                                const QString& datasetId,
                                                const application::ExplorerQuerySpecification& specification,
                                                QString* error)
                    -> std::optional<application::QueryPage<oqt::data::CanonicalDataset>> {
                    auto page = store->queryDataset(providerId, datasetId, specification, error);
                    if (!page) return std::nullopt;
                    auto metadata = store->loadDatasetPage(providerId, datasetId, 1, 0, error);
                    if (!metadata) return std::nullopt;
                    metadata->dataset.observations = std::move(page->observations);
                    return application::QueryPage<oqt::data::CanonicalDataset>{
                        std::move(metadata->dataset), page->hasMore,
                        page->offset, page->pageSize};
                });
            m_economicDatasetCatalogQuery = std::make_unique<application::EconomicDatasetCatalogQuery>(
                [store = m_economicStore.get()](const QString& search, qsizetype pageSize,
                                                qint64 offset, QString* error) {
                    return store->loadDatasetCatalog(search, pageSize, offset, error);
                });
            m_economicStatus.available = true;
        } else {
            m_economicStore.reset();
        }
    }
    m_economicStatus.errorMessage = economicError;

    if (!m_marketStatus.available && !m_economicStatus.available && errorMessage) {
        *errorMessage = QStringLiteral("No data module could be initialized (market: %1; economic: %2)")
                            .arg(m_marketStatus.errorMessage, m_economicStatus.errorMessage);
    } else if (errorMessage) {
        errorMessage->clear();
    }
    return true;
}

const ModuleStartupStatus& AppCompositionRoot::marketStatus() const { return m_marketStatus; }
const ModuleStartupStatus& AppCompositionRoot::economicStatus() const { return m_economicStatus; }
QString AppCompositionRoot::marketDatabasePath() const { return m_marketDatabasePath; }
QString AppCompositionRoot::economicDatabasePath() const { return m_economicDatabasePath; }

bool AppCompositionRoot::persistMacroEventRevision(
    const oqt::data::MacroEventRevision& event, QString* errorMessage) {
    if (!m_economicStatus.available || !m_macroEventIngestion) {
        if (errorMessage) *errorMessage = QStringLiteral("Economic macro event module is unavailable");
        return false;
    }
    return m_macroEventIngestion->persist(event, errorMessage);
}

std::optional<oqt::data::MacroEventPage> AppCompositionRoot::queryMacroEvents(
    const oqt::data::MacroEventQuery& query, QString* errorMessage) const {
    if (!m_economicStatus.available || !m_macroEventStore) {
        if (errorMessage) *errorMessage = QStringLiteral("Economic macro event module is unavailable");
        return std::nullopt;
    }
    return m_macroEventStore->query(query, errorMessage);
}

bool AppCompositionRoot::refreshEconomicObservations(
    application::EconomicObservationFetchRequest request, QString* errorMessage) {
    if (!m_economicStatus.available) {
        if (errorMessage) *errorMessage = QStringLiteral("Economic data module is unavailable");
        return false;
    }
    services::FredEconomicRefreshService* refresh = nullptr;
    if (request.providerId == QStringLiteral("bls")) refresh = m_blsRefresh.get();
    else if (request.providerId == QStringLiteral("fred")) refresh = m_fredRefresh.get();
    if (!refresh) {
        if (errorMessage) *errorMessage = QStringLiteral("Economic provider is not registered for refresh");
        return false;
    }
    const bool started = refresh->refresh(std::move(request));
    if (!started && errorMessage) {
        *errorMessage = QStringLiteral("Economic observation refresh could not be started");
    } else if (errorMessage) {
        errorMessage->clear();
    }
    return started;
}

bool AppCompositionRoot::refreshEconomicData(
    providers::FredObservationRequest request, QString datasetId, QString requestId,
    QString* errorMessage, int maxPages) {
    if (!m_economicStatus.available || !m_fredRefresh || !m_fredEconomicProvider) {
        if (errorMessage) *errorMessage = QStringLiteral("Economic data module is unavailable");
        return false;
    }
    application::EconomicObservationFetchRequest neutral;
    neutral.providerId = QStringLiteral("fred");
    neutral.datasetId = datasetId.trimmed();
    neutral.seriesId = request.seriesId.trimmed();
    neutral.requestId = requestId.trimmed();
    neutral.startDate = request.observationStart;
    neutral.endDate = request.observationEnd;
    neutral.units = request.units;
    neutral.frequency = request.frequency;
    neutral.aggregationMethod = request.aggregationMethod;
    neutral.outputType = request.outputType;
    neutral.sortOrder = request.sortOrder;
    neutral.orderBy = request.orderBy;
    neutral.limit = request.limit;
    neutral.offset = request.offset;
    neutral.maxPages = maxPages;
    request.apiKey.clear(); // Credentials are resolved only inside FredEconomicDataProvider.
    const bool started = m_fredRefresh->refresh(std::move(neutral));
    if (!started && errorMessage) {
        const QString providerError = m_fredEconomicProvider->lastError();
        *errorMessage = providerError.isEmpty()
            ? QStringLiteral("FRED refresh could not be started")
            : providerError;
    }
    else if (errorMessage)
        errorMessage->clear();
    return started;
}

bool AppCompositionRoot::startMarketRefresh(
    const QString& providerSymbol, const QString& canonicalInstrumentId,
    const QString& interval, const QString& requestId) {
    if (!m_marketStatus.available || !m_marketRefresh || !m_yahooProvider) return false;
    application::HistoricalMarketDataRequest request;
    request.providerId = m_yahooProvider->providerId();
    request.providerSymbol = providerSymbol.trimmed();
    request.instrumentId = canonicalInstrumentId.trimmed();
    request.interval = interval.trimmed();
    request.requestId = requestId.trimmed();
    request.range = QStringLiteral("1y");
    return m_marketRefresh->refresh(std::move(request));
}

bool AppCompositionRoot::startEconomicRefresh(
    const QString& datasetId, const QString& requestId, QString* errorMessage) {
    providers::FredObservationRequest request;
    request.seriesId = datasetId.startsWith(QStringLiteral("fred."))
        ? datasetId.mid(5) : datasetId;
    return refreshEconomicData(std::move(request), datasetId, requestId, errorMessage);
}

void AppCompositionRoot::cancelMarketRefresh() { if (m_marketRefresh) m_marketRefresh->cancel(); }
void AppCompositionRoot::cancelEconomicRefresh() { if (m_fredRefresh) m_fredRefresh->cancel(); if (m_blsRefresh) m_blsRefresh->cancel(); }

services::MarketDataRefreshService* AppCompositionRoot::marketRefreshService() {
    return m_marketRefresh.get();
}
const application::ProviderCatalog& AppCompositionRoot::providerCatalog() const {
    return m_providerCatalog;
}
const application::EconomicProviderCatalog& AppCompositionRoot::economicProviderCatalog() const {
    return m_economicProviderCatalog;
}
services::FredEconomicRefreshService* AppCompositionRoot::economicRefreshService() {
    return m_fredRefresh.get();
}
application::MarketExplorerQuery* AppCompositionRoot::marketExplorerQuery() {
    return m_marketExplorerQuery.get();
}
application::EconomicDataExplorerQuery* AppCompositionRoot::economicDataExplorerQuery() {
    return m_economicDataExplorerQuery.get();
}
application::MarketInstrumentCatalogQuery* AppCompositionRoot::marketInstrumentCatalogQuery() {
    return m_marketInstrumentCatalogQuery.get();
}
application::MarketOverviewQuery* AppCompositionRoot::marketOverviewQuery() {
    return m_marketOverviewQuery.get();
}
application::EconomicDatasetCatalogQuery* AppCompositionRoot::economicDatasetCatalogQuery() {
    return m_economicDatasetCatalogQuery.get();
}
application::MacroCalendarQuery* AppCompositionRoot::macroCalendarQuery() {
    return m_macroCalendarQuery.get();
}
application::WatchlistWorkspace* AppCompositionRoot::watchlistWorkspace() {
    return m_watchlistWorkspace.get();
}

} // namespace oqt::app
