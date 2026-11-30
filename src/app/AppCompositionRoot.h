#pragma once

#include "application/DataExplorerQueries.h"
#include "application/MacroCalendarQuery.h"
#include "application/CatalogQueries.h"
#include "application/MarketOverviewQuery.h"
#include "application/RefreshTaskController.h"
#include "core/providers/FredPipeline.h"
#include "core/providers/FredEconomicDataProvider.h"
#include "core/providers/BlsEconomicDataProvider.h"
#include "core/providers/YahooPipeline.h"
#include "core/providers/YahooMarketDataProvider.h"
#include "application/ProviderCatalog.h"
#include "application/EconomicProviderCatalog.h"
#include "application/WatchlistWorkspace.h"
#include "core/services/EconomicDataIngestionService.h"
#include "core/services/FredEconomicRefreshService.h"
#include "core/services/MarketDataIngestionService.h"
#include "core/services/MarketDataRefreshService.h"
#include "core/services/MacroEventIngestionService.h"
#include "core/storage/SqliteMacroEventStore.h"
#include "core/storage/SqliteCanonicalDatasetStore.h"
#include "core/storage/SqliteMarketDataStore.h"
#include "core/storage/SqliteWatchlistStore.h"

#include <memory>

#include <QString>

namespace oqt::app {

struct AppCompositionConfig {
    // Empty means use QStandardPaths::AppDataLocation.
    QString appDataDirectory;
    // Empty paths resolve to market-data.sqlite and economic-data.sqlite
    // beneath appDataDirectory.
    QString marketDatabasePath;
    QString economicDatabasePath;
};

struct ModuleStartupStatus {
    bool available = false;
    QString errorMessage;
};

// Owns application services and their dependencies; UI classes remain consumers.
class AppCompositionRoot final : public application::RefreshTaskController {
    Q_OBJECT
public:
    AppCompositionRoot() = default;
    ~AppCompositionRoot() = default;

    AppCompositionRoot(const AppCompositionRoot&) = delete;
    AppCompositionRoot& operator=(const AppCompositionRoot&) = delete;

    // Initializes market and economic modules independently (degraded mode).
    [[nodiscard]] bool initialize(const AppCompositionConfig& config = {},
                                  QString* errorMessage = nullptr);

    [[nodiscard]] const ModuleStartupStatus& marketStatus() const;
    [[nodiscard]] const ModuleStartupStatus& economicStatus() const;
    [[nodiscard]] QString marketDatabasePath() const;
    [[nodiscard]] QString economicDatabasePath() const;

    // Reads OQT_FRED_API_KEY only when a refresh is requested. The key is not
    // retained by this object, persisted, or included in application diagnostics.
    [[nodiscard]] bool refreshEconomicObservations(
        oqt::application::EconomicObservationFetchRequest request,
        QString* errorMessage = nullptr);

    [[nodiscard]] bool persistMacroEventRevision(
        const oqt::data::MacroEventRevision& event, QString* errorMessage = nullptr);
    [[nodiscard]] std::optional<oqt::data::MacroEventPage> queryMacroEvents(
        const oqt::data::MacroEventQuery& query, QString* errorMessage = nullptr) const;

    [[nodiscard]] bool refreshEconomicData(
        oqt::providers::FredObservationRequest request,
        QString datasetId,
        QString requestId,
        QString* errorMessage = nullptr,
        int maxPages = 10);

    [[nodiscard]] bool startMarketRefresh(
        const QString& providerSymbol, const QString& canonicalInstrumentId,
        const QString& interval, const QString& requestId) override;
    [[nodiscard]] bool startEconomicRefresh(
        const QString& datasetId, const QString& requestId,
        QString* errorMessage = nullptr) override;
    void cancelMarketRefresh() override;
    void cancelEconomicRefresh() override;

    [[nodiscard]] services::MarketDataRefreshService* marketRefreshService();
    [[nodiscard]] const application::ProviderCatalog& providerCatalog() const;
    [[nodiscard]] const application::EconomicProviderCatalog& economicProviderCatalog() const;
    [[nodiscard]] services::FredEconomicRefreshService* economicRefreshService();
    [[nodiscard]] application::MarketExplorerQuery* marketExplorerQuery();
    [[nodiscard]] application::EconomicDataExplorerQuery* economicDataExplorerQuery();
    [[nodiscard]] application::MarketInstrumentCatalogQuery* marketInstrumentCatalogQuery();
    application::MarketOverviewQuery* marketOverviewQuery();
    [[nodiscard]] application::EconomicDatasetCatalogQuery* economicDatasetCatalogQuery();
    [[nodiscard]] application::MacroCalendarQuery* macroCalendarQuery();
    [[nodiscard]] application::WatchlistWorkspace* watchlistWorkspace();

private:
    void reset();

    QString m_marketDatabasePath;
    QString m_economicDatabasePath;
    ModuleStartupStatus m_marketStatus;
    ModuleStartupStatus m_economicStatus;

    std::unique_ptr<application::MarketExplorerQuery> m_marketExplorerQuery;
    std::unique_ptr<application::EconomicDataExplorerQuery> m_economicDataExplorerQuery;
    std::unique_ptr<application::MarketInstrumentCatalogQuery> m_marketInstrumentCatalogQuery;
    std::unique_ptr<application::MarketOverviewQuery> m_marketOverviewQuery;
    std::unique_ptr<application::EconomicDatasetCatalogQuery> m_economicDatasetCatalogQuery;
    std::unique_ptr<application::MacroCalendarQuery> m_macroCalendarQuery;
    std::unique_ptr<storage::SqliteMarketDataStore> m_marketStore;
    std::unique_ptr<storage::SqliteWatchlistStore> m_watchlistStore;
    std::unique_ptr<application::WatchlistWorkspace> m_watchlistWorkspace;
    std::unique_ptr<storage::SqliteCanonicalDatasetStore> m_economicStore;
    std::unique_ptr<storage::SqliteMacroEventStore> m_macroEventStore;
    std::unique_ptr<services::MarketDataIngestionService> m_marketIngestion;
    std::unique_ptr<services::EconomicDataIngestionService> m_economicIngestion;
    std::unique_ptr<services::MacroEventIngestionService> m_macroEventIngestion;
    application::ProviderCatalog m_providerCatalog;
    application::EconomicProviderCatalog m_economicProviderCatalog;
    std::unique_ptr<providers::YahooPipeline> m_yahooPipeline;
    std::unique_ptr<providers::YahooMarketDataProvider> m_yahooProvider;
    std::unique_ptr<providers::FredPipeline> m_fredPipeline;
    std::unique_ptr<providers::FredEconomicDataProvider> m_fredEconomicProvider;
    std::unique_ptr<providers::BlsEconomicDataProvider> m_blsEconomicProvider;
    std::unique_ptr<services::MarketDataRefreshService> m_marketRefresh;
    std::unique_ptr<services::FredEconomicRefreshService> m_fredRefresh;
    std::unique_ptr<services::FredEconomicRefreshService> m_blsRefresh;
};

} // namespace oqt::app
