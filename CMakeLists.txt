cmake_minimum_required(VERSION 3.27)

project(OpenQuantTerminal
    VERSION 0.1.0
    DESCRIPTION "Self-hosted quantitative finance research terminal"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets Network Sql)

qt_standard_project_setup()

add_executable(open-quant-terminal
    src/main.cpp
    src/app/AppCompositionRoot.cpp
    src/app/AppCompositionRoot.h
    src/app/WatchlistPanel.cpp
    src/app/WatchlistPanel.h
    src/app/DashboardPanel.cpp
    src/app/DashboardPanel.h
    src/application/DataExplorerQueries.h
    src/application/MacroCalendarQuery.h
    src/application/ExplorerCsvExporter.h
    src/application/CatalogQueries.h
    src/application/MarketOverviewQuery.h
    src/application/MarketMovingAverages.h
    src/application/TechnicalIndicatorContracts.h
    src/application/TechnicalIndicatorRegistry.h
    src/application/MarketTrendIndicators.h
    src/application/MarketMomentumIndicators.h
    src/application/MarketVolatilityIndicators.h
    src/application/MarketVolumeIndicators.h
    src/application/MarketPriceChannelIndicators.h
    src/application/MarketTechnicalIndicators.h
    src/app/TechnicalIndicatorPanel.h
    src/application/WatchlistWorkspace.cpp
    src/application/WatchlistWorkspace.h
    src/application/InstrumentRepository.h
    src/application/ProviderCatalog.h
    src/application/MarketDataProviderPort.h
    src/application/EconomicProviderCatalog.h
    src/application/EconomicDataProviderPort.h
    src/application/RefreshTaskController.h
    src/core/data/CatalogData.h
    src/app/MainWindow.cpp
    src/app/MainWindow.h
    src/app/ResearchChartWidget.h
    src/core/data/CanonicalData.cpp
    src/core/data/CanonicalData.h
    src/core/data/MacroEvent.cpp
    src/core/data/MacroEvent.h
    src/core/storage/SqliteMacroEventStore.cpp
    src/core/storage/SqliteMacroEventStore.h
    src/core/services/MacroEventIngestionService.cpp
    src/core/services/MacroEventIngestionService.h
    src/core/data/CanonicalInstrument.h
    src/core/data/MarketData.cpp
    src/core/data/MarketData.h
    src/core/data/WatchlistData.cpp
    src/core/data/WatchlistData.h
    src/core/storage/SqliteWatchlistStore.cpp
    src/core/storage/SqliteWatchlistStore.h
    src/core/storage/SqliteMarketDataStore.cpp
    src/core/storage/ExplorerSqlQueryBuilder.cpp
    src/core/storage/ExplorerSqlQueryBuilder.h
    src/core/storage/SqliteMarketDataStore.h
    src/core/services/MarketDataIngestionService.cpp
    src/core/services/MarketDataRefreshService.cpp
    src/core/services/MarketDataRefreshService.h
    src/core/providers/YahooMarketDataProvider.cpp
    src/core/providers/YahooMarketDataProvider.h
    src/core/services/MarketDataIngestionService.h
    src/core/services/EconomicDataIngestionService.cpp
    src/core/services/EconomicDataIngestionService.h
    src/core/services/FredEconomicRefreshService.cpp
    src/core/services/FredEconomicRefreshService.h
    src/core/storage/SqliteCanonicalDatasetStore.cpp
    src/core/storage/SqliteCanonicalDatasetStore.h
    src/core/services/ProviderNormalizationService.cpp
    src/core/services/ProviderNormalizationService.h
    src/core/services/YahooMarketDataRefreshService.cpp
    src/core/services/YahooMarketDataRefreshService.h
    src/core/providers/ProviderResponse.cpp
    src/core/providers/ProviderResponse.h
    src/core/providers/ProviderAdapter.cpp
    src/core/providers/ProviderAdapter.h
    src/core/providers/FredAdapter.cpp
    src/core/providers/FredAdapter.h
    src/core/providers/YahooFinanceAdapter.cpp
    src/core/providers/YahooFinanceAdapter.h
    src/core/providers/YahooRequestBuilder.cpp
    src/core/providers/YahooRequestBuilder.h
    src/core/providers/YahooClient.cpp
    src/core/providers/YahooClient.h
    src/core/providers/YahooPipeline.cpp
    src/core/providers/YahooPipeline.h
    src/core/providers/FredRequestBuilder.cpp
    src/core/providers/FredRequestBuilder.h
    src/core/providers/FredClient.cpp
    src/core/providers/FredClient.h
    src/core/providers/FredPipeline.cpp
    src/core/providers/FredPipeline.h
    src/core/providers/FredEconomicDataProvider.cpp
    src/core/providers/FredEconomicDataProvider.h
    src/core/providers/BlsAdapter.cpp
    src/core/providers/BlsAdapter.h
    src/core/providers/BlsEconomicDataProvider.cpp
    src/core/providers/BlsEconomicDataProvider.h
)

target_link_libraries(open-quant-terminal
    PRIVATE
        Qt6::Widgets
        Qt6::Network
        Qt6::Sql
)

target_include_directories(open-quant-terminal
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

option(OQT_BUILD_TESTS "Build Open Quant Terminal tests" OFF)

if(OQT_BUILD_TESTS)
    enable_testing()
    find_package(Qt6 6.8 REQUIRED COMPONENTS Test)

    add_executable(tst_main_window
        tests/tst_main_window.cpp
        src/app/MainWindow.cpp
        src/app/MainWindow.h
        src/app/ResearchChartWidget.h
        src/application/DataExplorerQueries.h
        src/application/MarketMovingAverages.h
        src/application/MacroCalendarQuery.h
        src/core/data/MacroEvent.h
        src/application/CatalogQueries.h
        src/application/RefreshTaskController.h
        src/core/data/CatalogData.h
    )

    target_link_libraries(tst_main_window
        PRIVATE
            Qt6::Test
            Qt6::Widgets
    )

    target_include_directories(tst_main_window
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_main_window COMMAND tst_main_window)

    add_executable(tst_research_chart_widget
        tests/tst_research_chart_widget.cpp
        src/app/ResearchChartWidget.h
        src/application/TechnicalIndicatorContracts.h
    )

    target_link_libraries(tst_research_chart_widget
        PRIVATE
            Qt6::Test
            Qt6::Widgets
    )

    target_include_directories(tst_research_chart_widget
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_research_chart_widget COMMAND tst_research_chart_widget)

    add_executable(tst_market_overview_query
        tests/tst_market_overview_query.cpp
        src/application/MarketOverviewQuery.h
        src/core/data/CatalogData.h
        src/core/data/MarketData.h
        src/core/data/CanonicalData.h
    )
    target_link_libraries(tst_market_overview_query PRIVATE Qt6::Test Qt6::Core)
    target_include_directories(tst_market_overview_query PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_market_overview_query COMMAND tst_market_overview_query)

    add_executable(tst_market_volatility_indicators
        tests/tst_market_volatility_indicators.cpp
        src/application/MarketVolatilityIndicators.h
        src/application/MarketVolumeIndicators.h
        src/application/MarketTechnicalIndicators.h
        src/application/TechnicalIndicatorRegistry.h
        src/application/TechnicalIndicatorContracts.h
        src/core/data/MarketData.h
        src/core/data/CanonicalData.h
    )
    target_link_libraries(tst_market_volatility_indicators PRIVATE Qt6::Test Qt6::Core)
    target_include_directories(tst_market_volatility_indicators PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_market_volatility_indicators COMMAND tst_market_volatility_indicators)


    add_executable(tst_market_volume_indicators
        tests/tst_market_volume_indicators.cpp
        src/application/MarketVolumeIndicators.h
        src/application/MarketTechnicalIndicators.h
        src/application/MarketVolatilityIndicators.h
        src/application/MarketMomentumIndicators.h
        src/application/MarketTrendIndicators.h
        src/application/TechnicalIndicatorRegistry.h
        src/application/TechnicalIndicatorContracts.h
        src/core/data/MarketData.h
        src/core/data/CanonicalData.h
    )
    target_link_libraries(tst_market_volume_indicators PRIVATE Qt6::Test Qt6::Core)
    target_include_directories(tst_market_volume_indicators PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_market_volume_indicators COMMAND tst_market_volume_indicators)

    add_executable(tst_technical_indicator_contracts
        tests/tst_technical_indicator_contracts.cpp
        src/application/TechnicalIndicatorContracts.h
        src/core/data/MarketData.h
        src/core/data/CanonicalData.h
    )
    target_link_libraries(tst_technical_indicator_contracts PRIVATE Qt6::Test Qt6::Core)
    target_include_directories(tst_technical_indicator_contracts PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_technical_indicator_contracts COMMAND tst_technical_indicator_contracts)

    add_executable(tst_market_trend_indicators
        tests/tst_market_trend_indicators.cpp
        src/application/MarketTrendIndicators.h
        src/application/TechnicalIndicatorRegistry.h
        src/application/TechnicalIndicatorContracts.h
        src/application/MarketMovingAverages.h
        src/core/data/MarketData.h
        src/core/data/CanonicalData.h
    )
    target_link_libraries(tst_market_trend_indicators PRIVATE Qt6::Test Qt6::Core)
    target_include_directories(tst_market_trend_indicators PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_market_trend_indicators COMMAND tst_market_trend_indicators)


    add_executable(tst_market_momentum_indicators
        tests/tst_market_momentum_indicators.cpp
        src/application/MarketMomentumIndicators.h
        src/application/TechnicalIndicatorRegistry.h
        src/application/TechnicalIndicatorContracts.h
        src/core/data/MarketData.h
        src/core/data/CanonicalData.h
    )
    target_link_libraries(tst_market_momentum_indicators PRIVATE Qt6::Test Qt6::Core)
    target_include_directories(tst_market_momentum_indicators PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_market_momentum_indicators COMMAND tst_market_momentum_indicators)

    add_executable(tst_market_technical_indicators
        tests/tst_market_technical_indicators.cpp
        src/application/MarketTechnicalIndicators.h
        src/application/MarketTrendIndicators.h
        src/application/MarketMomentumIndicators.h
        src/application/TechnicalIndicatorRegistry.h
        src/application/TechnicalIndicatorContracts.h
        src/application/MarketMovingAverages.h
        src/core/data/MarketData.h
        src/core/data/CanonicalData.h
    )
    target_link_libraries(tst_market_technical_indicators PRIVATE Qt6::Test Qt6::Core)
    target_include_directories(tst_market_technical_indicators PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_market_technical_indicators COMMAND tst_market_technical_indicators)

    add_executable(tst_market_price_channel_indicators
        tests/tst_market_price_channel_indicators.cpp
        src/application/MarketPriceChannelIndicators.h
        src/application/MarketTechnicalIndicators.h
        src/application/MarketVolatilityIndicators.h
        src/application/MarketVolumeIndicators.h
        src/application/MarketMomentumIndicators.h
        src/application/MarketTrendIndicators.h
        src/application/TechnicalIndicatorRegistry.h
        src/application/TechnicalIndicatorContracts.h
        src/core/data/MarketData.h
        src/core/data/CanonicalData.h
    )
    target_link_libraries(tst_market_price_channel_indicators PRIVATE Qt6::Test Qt6::Core)
    target_include_directories(tst_market_price_channel_indicators PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_market_price_channel_indicators COMMAND tst_market_price_channel_indicators)

    add_executable(tst_technical_indicator_panel
        tests/tst_technical_indicator_panel.cpp
        src/app/TechnicalIndicatorPanel.h
        src/application/TechnicalIndicatorRegistry.h
        src/application/TechnicalIndicatorContracts.h
        src/core/data/MarketData.h
        src/core/data/CanonicalData.h
    )
    target_link_libraries(tst_technical_indicator_panel PRIVATE Qt6::Test Qt6::Widgets)
    target_include_directories(tst_technical_indicator_panel PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_technical_indicator_panel COMMAND tst_technical_indicator_panel)
    set_tests_properties(tst_technical_indicator_panel PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(tst_dashboard_panel
        tests/tst_dashboard_panel.cpp
        src/app/DashboardPanel.cpp
        src/app/DashboardPanel.h
        src/app/ResearchChartWidget.h
        src/application/CatalogQueries.h
        src/application/DataExplorerQueries.h
        src/application/WatchlistWorkspace.h
        src/core/data/WatchlistData.h
        src/core/data/CatalogData.h
    )
    target_link_libraries(tst_dashboard_panel PRIVATE Qt6::Test Qt6::Widgets)
    target_include_directories(tst_dashboard_panel PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_dashboard_panel COMMAND tst_dashboard_panel)
    set_tests_properties(tst_dashboard_panel PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(tst_explorer_csv_exporter
        tests/tst_explorer_csv_exporter.cpp
        src/application/ExplorerCsvExporter.h
        src/application/DataExplorerQueries.h
        src/application/ExplorerQuerySpecification.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )

    target_link_libraries(tst_explorer_csv_exporter
        PRIVATE
            Qt6::Test
            Qt6::Core
    )

    target_include_directories(tst_explorer_csv_exporter
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_explorer_csv_exporter COMMAND tst_explorer_csv_exporter)

    add_executable(tst_canonical_data
        tests/tst_canonical_data.cpp
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
    )

    target_link_libraries(tst_canonical_data
        PRIVATE
            Qt6::Test
            Qt6::Core
    )

    target_include_directories(tst_canonical_data
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_canonical_data COMMAND tst_canonical_data)

    add_executable(tst_market_data
        tests/tst_market_data.cpp
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
    )

    target_link_libraries(tst_market_data
        PRIVATE
            Qt6::Test
            Qt6::Core
    )

    target_include_directories(tst_market_data
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_market_data COMMAND tst_market_data)

    add_executable(tst_sqlite_market_data_store
        tests/tst_sqlite_market_data_store.cpp
        src/core/storage/SqliteMarketDataStore.cpp
        src/core/storage/ExplorerSqlQueryBuilder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.h
        src/core/storage/SqliteMarketDataStore.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
            src/core/data/CanonicalInstrument.h
    )

    target_link_libraries(tst_sqlite_market_data_store
        PRIVATE
            Qt6::Test
            Qt6::Core
            Qt6::Sql
    )

    target_include_directories(tst_sqlite_market_data_store
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_sqlite_market_data_store COMMAND tst_sqlite_market_data_store)

    add_executable(tst_watchlist_data
        tests/tst_watchlist_data.cpp
        src/core/data/WatchlistData.cpp
        src/core/data/WatchlistData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
    )
    target_link_libraries(tst_watchlist_data PRIVATE Qt6::Test Qt6::Core)
    target_include_directories(tst_watchlist_data PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_watchlist_data COMMAND tst_watchlist_data)

    add_executable(tst_sqlite_watchlist_store
        tests/tst_sqlite_watchlist_store.cpp
        src/core/storage/SqliteWatchlistStore.cpp
        src/core/storage/SqliteWatchlistStore.h
        src/core/storage/SqliteMarketDataStore.cpp
        src/core/storage/SqliteMarketDataStore.h
        src/core/storage/ExplorerSqlQueryBuilder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.h
        src/core/data/WatchlistData.cpp
        src/core/data/WatchlistData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
    )
    target_link_libraries(tst_sqlite_watchlist_store PRIVATE Qt6::Test Qt6::Core Qt6::Sql)
    target_include_directories(tst_sqlite_watchlist_store PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_sqlite_watchlist_store COMMAND tst_sqlite_watchlist_store)

    add_executable(tst_watchlist_workspace
        tests/tst_watchlist_workspace.cpp
        src/application/WatchlistWorkspace.cpp
        src/application/WatchlistWorkspace.h
        src/core/storage/SqliteWatchlistStore.cpp
        src/core/storage/SqliteWatchlistStore.h
        src/core/storage/SqliteMarketDataStore.cpp
        src/core/storage/SqliteMarketDataStore.h
        src/core/storage/ExplorerSqlQueryBuilder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.h
        src/core/data/WatchlistData.cpp
        src/core/data/WatchlistData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
    )
    target_link_libraries(tst_watchlist_workspace PRIVATE Qt6::Test Qt6::Core Qt6::Sql)
    target_include_directories(tst_watchlist_workspace PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_watchlist_workspace COMMAND tst_watchlist_workspace)

    add_executable(tst_market_data_ingestion_service
        tests/tst_market_data_ingestion_service.cpp
        src/core/services/MarketDataIngestionService.cpp
        src/core/services/MarketDataIngestionService.h
        src/core/storage/SqliteMarketDataStore.cpp
        src/core/storage/ExplorerSqlQueryBuilder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.h
        src/core/storage/SqliteMarketDataStore.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
    )

    target_link_libraries(tst_market_data_ingestion_service
        PRIVATE
            Qt6::Test
            Qt6::Core
            Qt6::Sql
    )

    target_include_directories(tst_market_data_ingestion_service
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_market_data_ingestion_service COMMAND tst_market_data_ingestion_service)

    add_executable(tst_provider_normalization_service
        tests/tst_provider_normalization_service.cpp
        src/core/services/ProviderNormalizationService.cpp
        src/core/services/ProviderNormalizationService.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/providers/FredAdapter.cpp
        src/core/providers/FredAdapter.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )

    target_link_libraries(tst_provider_normalization_service
        PRIVATE
            Qt6::Test
            Qt6::Core
    )

    target_include_directories(tst_provider_normalization_service
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_provider_normalization_service COMMAND tst_provider_normalization_service)

    add_executable(tst_provider_response
        tests/tst_provider_response.cpp
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
    )

    target_link_libraries(tst_provider_response
        PRIVATE
            Qt6::Test
            Qt6::Core
    )

    target_include_directories(tst_provider_response
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_provider_response COMMAND tst_provider_response)

    add_executable(tst_provider_adapter
        tests/tst_provider_adapter.cpp
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )

    target_link_libraries(tst_provider_adapter
        PRIVATE
            Qt6::Test
            Qt6::Core
    )

    target_include_directories(tst_provider_adapter
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_provider_adapter COMMAND tst_provider_adapter)

    add_executable(tst_fred_adapter
        tests/tst_fred_adapter.cpp
        src/core/providers/FredAdapter.cpp
        src/core/providers/FredAdapter.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )

    target_link_libraries(tst_fred_adapter
        PRIVATE
            Qt6::Test
            Qt6::Core
    )

    target_include_directories(tst_fred_adapter
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_fred_adapter COMMAND tst_fred_adapter)

    add_executable(tst_bls_adapter
        tests/tst_bls_adapter.cpp
        src/core/providers/BlsAdapter.cpp
        src/core/providers/BlsAdapter.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )

    target_link_libraries(tst_bls_adapter
        PRIVATE
            Qt6::Test
            Qt6::Core
    )

    target_include_directories(tst_bls_adapter
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_bls_adapter COMMAND tst_bls_adapter)

    add_executable(tst_bls_economic_data_provider
        tests/tst_bls_economic_data_provider.cpp
        src/core/providers/BlsEconomicDataProvider.cpp
        src/core/providers/BlsEconomicDataProvider.h
        src/core/providers/BlsAdapter.cpp
        src/core/providers/BlsAdapter.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )
    target_link_libraries(tst_bls_economic_data_provider
        PRIVATE Qt6::Test Qt6::Core Qt6::Network
    )
    target_include_directories(tst_bls_economic_data_provider
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    add_test(NAME tst_bls_economic_data_provider COMMAND tst_bls_economic_data_provider)

    add_executable(tst_yahoo_finance_adapter
        tests/tst_yahoo_finance_adapter.cpp
        src/core/providers/YahooFinanceAdapter.cpp
        src/core/providers/YahooFinanceAdapter.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
    )

    target_link_libraries(tst_yahoo_finance_adapter
        PRIVATE
            Qt6::Test
            Qt6::Core
    )

    target_include_directories(tst_yahoo_finance_adapter
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_yahoo_finance_adapter COMMAND tst_yahoo_finance_adapter)

    add_executable(tst_fred_request_builder
        tests/tst_fred_request_builder.cpp
        src/core/providers/FredRequestBuilder.cpp
        src/core/providers/FredRequestBuilder.h
    )

    target_link_libraries(tst_fred_request_builder
        PRIVATE
            Qt6::Test
            Qt6::Core
    )

    target_include_directories(tst_fred_request_builder
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_fred_request_builder COMMAND tst_fred_request_builder)

    add_executable(tst_yahoo_request_builder
        tests/tst_yahoo_request_builder.cpp
        src/core/providers/YahooRequestBuilder.cpp
        src/core/providers/YahooRequestBuilder.h
    )

    target_link_libraries(tst_yahoo_request_builder
        PRIVATE
            Qt6::Test
            Qt6::Core
    )

    target_include_directories(tst_yahoo_request_builder
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_yahoo_request_builder COMMAND tst_yahoo_request_builder)

    add_executable(tst_yahoo_client
        tests/tst_yahoo_client.cpp
        src/core/providers/YahooClient.cpp
        src/core/providers/YahooClient.h
        src/core/providers/YahooRequestBuilder.cpp
        src/core/providers/YahooRequestBuilder.h
    )

    target_link_libraries(tst_yahoo_client
        PRIVATE
            Qt6::Test
            Qt6::Core
            Qt6::Network
    )

    target_include_directories(tst_yahoo_client
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_yahoo_client COMMAND tst_yahoo_client)

    add_executable(tst_yahoo_pipeline
        tests/tst_yahoo_pipeline.cpp
        src/core/providers/YahooPipeline.cpp
        src/core/providers/YahooPipeline.h
        src/core/services/ProviderNormalizationService.cpp
        src/core/services/ProviderNormalizationService.h
        src/core/providers/YahooClient.cpp
        src/core/providers/YahooClient.h
        src/core/providers/YahooRequestBuilder.cpp
        src/core/providers/YahooRequestBuilder.h
        src/core/providers/YahooFinanceAdapter.cpp
        src/core/providers/YahooFinanceAdapter.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )

    target_link_libraries(tst_yahoo_pipeline
        PRIVATE
            Qt6::Test
            Qt6::Core
            Qt6::Network
    )

    target_include_directories(tst_yahoo_pipeline
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_yahoo_pipeline COMMAND tst_yahoo_pipeline)

    add_executable(tst_fred_client
        tests/tst_fred_client.cpp
        src/core/providers/FredClient.cpp
        src/core/providers/FredClient.h
        src/core/providers/FredRequestBuilder.cpp
        src/core/providers/FredRequestBuilder.h
    )

    target_link_libraries(tst_fred_client
        PRIVATE
            Qt6::Test
            Qt6::Core
            Qt6::Network
    )

    target_include_directories(tst_fred_client
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_fred_client COMMAND tst_fred_client)

    add_executable(tst_fred_pipeline
        tests/tst_fred_pipeline.cpp
        src/core/providers/FredPipeline.cpp
        src/core/providers/FredPipeline.h
        src/core/providers/FredEconomicDataProvider.cpp
        src/core/providers/FredEconomicDataProvider.h
        src/core/services/ProviderNormalizationService.cpp
        src/core/services/ProviderNormalizationService.h
        src/core/providers/FredClient.cpp
        src/core/providers/FredClient.h
        src/core/providers/FredRequestBuilder.cpp
        src/core/providers/FredRequestBuilder.h
        src/core/providers/FredAdapter.cpp
        src/core/providers/FredAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )

    target_link_libraries(tst_fred_pipeline
        PRIVATE
            Qt6::Test
            Qt6::Core
            Qt6::Network
    )

    target_include_directories(tst_fred_pipeline
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_fred_pipeline COMMAND tst_fred_pipeline)

    add_executable(tst_yahoo_market_data_refresh_service
        tests/tst_yahoo_market_data_refresh_service.cpp
        src/core/services/YahooMarketDataRefreshService.cpp
        src/core/services/YahooMarketDataRefreshService.h
        src/core/services/MarketDataIngestionService.cpp
        src/core/services/MarketDataIngestionService.h
        src/core/storage/SqliteMarketDataStore.cpp
        src/core/storage/ExplorerSqlQueryBuilder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.h
        src/core/storage/SqliteMarketDataStore.h
        src/core/providers/YahooPipeline.cpp
        src/core/providers/YahooPipeline.h
        src/core/services/ProviderNormalizationService.cpp
        src/core/services/ProviderNormalizationService.h
        src/core/providers/YahooClient.cpp
        src/core/providers/YahooClient.h
        src/core/providers/YahooRequestBuilder.cpp
        src/core/providers/YahooRequestBuilder.h
        src/core/providers/YahooFinanceAdapter.cpp
        src/core/providers/YahooFinanceAdapter.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )

    target_link_libraries(tst_yahoo_market_data_refresh_service
        PRIVATE
            Qt6::Test
            Qt6::Core
            Qt6::Network
            Qt6::Sql
    )

    target_include_directories(tst_yahoo_market_data_refresh_service
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_yahoo_market_data_refresh_service
             COMMAND tst_yahoo_market_data_refresh_service)

    add_executable(tst_economic_data_ingestion_service
        tests/tst_economic_data_ingestion_service.cpp
        src/core/services/EconomicDataIngestionService.cpp
        src/core/services/EconomicDataIngestionService.h
        src/core/storage/SqliteCanonicalDatasetStore.cpp
        src/core/storage/ExplorerSqlQueryBuilder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.h
        src/core/storage/SqliteCanonicalDatasetStore.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )

    target_link_libraries(tst_economic_data_ingestion_service
        PRIVATE
            Qt6::Test
            Qt6::Core
            Qt6::Sql
    )

    target_include_directories(tst_economic_data_ingestion_service
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/src
    )

    add_test(NAME tst_economic_data_ingestion_service
             COMMAND tst_economic_data_ingestion_service)

    add_executable(tst_fred_economic_refresh_service
        tests/tst_fred_economic_refresh_service.cpp
        src/core/services/FredEconomicRefreshService.cpp
        src/core/services/FredEconomicRefreshService.h
        src/core/services/EconomicDataIngestionService.cpp
        src/core/services/EconomicDataIngestionService.h
        src/core/storage/SqliteCanonicalDatasetStore.cpp
        src/core/storage/ExplorerSqlQueryBuilder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.h
        src/core/storage/SqliteCanonicalDatasetStore.h
        src/core/providers/FredPipeline.cpp
        src/core/providers/FredPipeline.h
        src/core/providers/FredEconomicDataProvider.cpp
        src/core/providers/FredEconomicDataProvider.h
        src/core/providers/FredClient.cpp
        src/core/providers/FredClient.h
        src/core/providers/FredRequestBuilder.cpp
        src/core/providers/FredRequestBuilder.h
        src/core/providers/FredAdapter.cpp
        src/core/providers/FredAdapter.h
        src/core/services/ProviderNormalizationService.cpp
        src/core/services/ProviderNormalizationService.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )

    target_link_libraries(tst_fred_economic_refresh_service
        PRIVATE Qt6::Test Qt6::Core Qt6::Network Qt6::Sql
    )
    target_include_directories(tst_fred_economic_refresh_service
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    add_test(NAME tst_fred_economic_refresh_service
             COMMAND tst_fred_economic_refresh_service)

    add_executable(tst_app_composition_root
        tests/tst_app_composition_root.cpp
        src/application/MacroCalendarQuery.h
        src/app/AppCompositionRoot.cpp
        src/app/AppCompositionRoot.h
        src/application/WatchlistWorkspace.cpp
        src/application/WatchlistWorkspace.h
        src/core/storage/SqliteWatchlistStore.cpp
        src/core/storage/SqliteWatchlistStore.h
        src/core/data/WatchlistData.cpp
        src/core/data/WatchlistData.h
        src/core/data/MacroEvent.cpp
        src/core/data/MacroEvent.h
        src/core/storage/SqliteMacroEventStore.cpp
        src/core/storage/SqliteMacroEventStore.h
        src/core/services/MacroEventIngestionService.cpp
        src/core/services/MacroEventIngestionService.h
        src/application/RefreshTaskController.h
        src/core/services/FredEconomicRefreshService.cpp
        src/core/services/FredEconomicRefreshService.h
        src/core/services/MarketDataRefreshService.cpp
        src/core/services/MarketDataRefreshService.h
        src/core/providers/YahooMarketDataProvider.cpp
        src/core/providers/YahooMarketDataProvider.h
        src/core/services/EconomicDataIngestionService.cpp
        src/core/services/EconomicDataIngestionService.h
        src/core/services/MarketDataIngestionService.cpp
        src/core/services/MarketDataIngestionService.h
        src/core/services/ProviderNormalizationService.cpp
        src/core/services/ProviderNormalizationService.h
        src/core/storage/SqliteCanonicalDatasetStore.cpp
        src/core/storage/SqliteCanonicalDatasetStore.h
        src/core/storage/SqliteMarketDataStore.cpp
        src/core/storage/ExplorerSqlQueryBuilder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.h
        src/core/storage/SqliteMarketDataStore.h
        src/core/providers/FredPipeline.cpp
        src/core/providers/FredPipeline.h
        src/core/providers/FredEconomicDataProvider.cpp
        src/core/providers/FredEconomicDataProvider.h
        src/core/providers/BlsAdapter.cpp
        src/core/providers/BlsAdapter.h
        src/core/providers/BlsEconomicDataProvider.cpp
        src/core/providers/BlsEconomicDataProvider.h
        src/core/providers/FredClient.cpp
        src/core/providers/FredClient.h
        src/core/providers/FredRequestBuilder.cpp
        src/core/providers/FredRequestBuilder.h
        src/core/providers/FredAdapter.cpp
        src/core/providers/FredAdapter.h
        src/core/providers/YahooPipeline.cpp
        src/core/providers/YahooPipeline.h
        src/core/providers/YahooClient.cpp
        src/core/providers/YahooClient.h
        src/core/providers/YahooRequestBuilder.cpp
        src/core/providers/YahooRequestBuilder.h
        src/core/providers/YahooFinanceAdapter.cpp
        src/core/providers/YahooFinanceAdapter.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )
    target_link_libraries(tst_app_composition_root
        PRIVATE Qt6::Test Qt6::Core Qt6::Network Qt6::Sql
    )
    target_include_directories(tst_app_composition_root
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    add_test(NAME tst_app_composition_root COMMAND tst_app_composition_root)

    add_executable(tst_explorer_query_specification
        tests/tst_explorer_query_specification.cpp
        src/application/ExplorerQuerySpecification.h
    )
    target_link_libraries(tst_explorer_query_specification
        PRIVATE Qt6::Test Qt6::Core
    )
    target_include_directories(tst_explorer_query_specification
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    add_test(NAME tst_explorer_query_specification
             COMMAND tst_explorer_query_specification)

    add_executable(tst_explorer_sql_query_builder
        tests/tst_explorer_sql_query_builder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.h
        src/application/ExplorerQuerySpecification.h
    )
    target_link_libraries(tst_explorer_sql_query_builder
        PRIVATE Qt6::Test Qt6::Core
    )
    target_include_directories(tst_explorer_sql_query_builder
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    add_test(NAME tst_explorer_sql_query_builder
             COMMAND tst_explorer_sql_query_builder)

    add_executable(tst_explorer_store_query_execution
        tests/tst_explorer_store_query_execution.cpp
        src/core/storage/SqliteMarketDataStore.cpp
        src/core/storage/ExplorerSqlQueryBuilder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.h
        src/core/storage/SqliteMarketDataStore.h
        src/core/storage/SqliteCanonicalDatasetStore.cpp
        src/core/storage/SqliteCanonicalDatasetStore.h
        src/core/storage/ExplorerSqlQueryBuilder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.h
        src/application/ExplorerQuerySpecification.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )
    target_link_libraries(tst_explorer_store_query_execution
        PRIVATE Qt6::Test Qt6::Core Qt6::Sql
    )
    target_include_directories(tst_explorer_store_query_execution
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src
    )
    add_test(NAME tst_explorer_store_query_execution
             COMMAND tst_explorer_store_query_execution)


    add_executable(tst_macro_event_store
        tests/tst_macro_event_store.cpp
        src/core/data/MacroEvent.cpp
        src/core/data/MacroEvent.h
        src/core/storage/SqliteMacroEventStore.cpp
        src/core/storage/SqliteMacroEventStore.h
        src/core/storage/SqliteCanonicalDatasetStore.cpp
        src/core/storage/SqliteCanonicalDatasetStore.h
        src/core/storage/ExplorerSqlQueryBuilder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.h
        src/core/services/MacroEventIngestionService.cpp
        src/core/services/MacroEventIngestionService.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/CatalogData.h
        src/application/ExplorerQuerySpecification.h
    )
    target_link_libraries(tst_macro_event_store PRIVATE Qt6::Test Qt6::Core Qt6::Sql)
    target_include_directories(tst_macro_event_store PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_macro_event_store COMMAND tst_macro_event_store)

    add_executable(tst_provider_catalog_and_port
        tests/tst_provider_catalog_and_port.cpp
        src/application/ProviderCatalog.h
        src/application/MarketDataProviderPort.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
    )
    target_link_libraries(tst_provider_catalog_and_port PRIVATE Qt6::Test Qt6::Core)
    target_include_directories(tst_provider_catalog_and_port PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_provider_catalog_and_port COMMAND tst_provider_catalog_and_port)

    add_executable(tst_economic_provider_port
        tests/tst_economic_provider_port.cpp
        src/application/EconomicProviderCatalog.h
        src/application/EconomicDataProviderPort.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )
    target_link_libraries(tst_economic_provider_port PRIVATE Qt6::Test Qt6::Core)
    target_include_directories(tst_economic_provider_port PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_economic_provider_port COMMAND tst_economic_provider_port)

    add_executable(tst_market_data_refresh_service
        tests/tst_market_data_refresh_service.cpp
        src/core/services/MarketDataRefreshService.cpp
        src/core/services/MarketDataRefreshService.h
        src/core/services/MarketDataIngestionService.cpp
        src/core/services/MarketDataIngestionService.h
        src/core/storage/SqliteMarketDataStore.cpp
        src/core/storage/SqliteMarketDataStore.h
        src/core/storage/ExplorerSqlQueryBuilder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )
    target_link_libraries(tst_market_data_refresh_service PRIVATE Qt6::Test Qt6::Core Qt6::Sql)
    target_include_directories(tst_market_data_refresh_service PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_market_data_refresh_service COMMAND tst_market_data_refresh_service)

    add_executable(tst_yahoo_market_data_provider
        tests/tst_yahoo_market_data_provider.cpp
        src/core/providers/YahooMarketDataProvider.cpp
        src/core/providers/YahooMarketDataProvider.h
        src/core/providers/YahooPipeline.cpp
        src/core/providers/YahooPipeline.h
        src/core/providers/YahooClient.cpp
        src/core/providers/YahooClient.h
        src/core/providers/YahooRequestBuilder.cpp
        src/core/providers/YahooRequestBuilder.h
        src/core/providers/YahooFinanceAdapter.cpp
        src/core/providers/YahooFinanceAdapter.h
        src/core/providers/ProviderAdapter.cpp
        src/core/providers/ProviderAdapter.h
        src/core/providers/ProviderResponse.cpp
        src/core/providers/ProviderResponse.h
        src/core/services/ProviderNormalizationService.cpp
        src/core/services/ProviderNormalizationService.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
        src/application/MarketDataProviderPort.h
    )
    target_link_libraries(tst_yahoo_market_data_provider PRIVATE Qt6::Test Qt6::Core Qt6::Network)
    target_include_directories(tst_yahoo_market_data_provider PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_yahoo_market_data_provider COMMAND tst_yahoo_market_data_provider)

    add_executable(tst_instrument_master
        tests/tst_instrument_master.cpp
        src/core/storage/SqliteMarketDataStore.cpp
        src/core/storage/ExplorerSqlQueryBuilder.cpp
        src/core/storage/ExplorerSqlQueryBuilder.h
        src/core/storage/SqliteMarketDataStore.h
            src/core/data/CanonicalInstrument.h
        src/application/InstrumentRepository.h
        src/core/data/CanonicalData.cpp
        src/core/data/CanonicalData.h
        src/core/data/MarketData.cpp
        src/core/data/MarketData.h
    )
    target_link_libraries(tst_instrument_master PRIVATE Qt6::Test Qt6::Core Qt6::Sql)
    target_include_directories(tst_instrument_master PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_instrument_master COMMAND tst_instrument_master)


    add_executable(tst_macro_calendar_query
        tests/tst_macro_calendar_query.cpp
        src/application/MacroCalendarQuery.h
        src/core/data/MacroEvent.h
    )
    target_link_libraries(tst_macro_calendar_query PRIVATE Qt6::Test Qt6::Core)
    target_include_directories(tst_macro_calendar_query PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_macro_calendar_query COMMAND tst_macro_calendar_query)

    add_executable(tst_market_moving_averages
        tests/tst_market_moving_averages.cpp
        src/application/MarketMovingAverages.h
        src/core/data/MarketData.h
        src/core/data/CanonicalData.h
    )
    target_link_libraries(tst_market_moving_averages PRIVATE Qt6::Test Qt6::Core)
    target_include_directories(tst_market_moving_averages PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    add_test(NAME tst_market_moving_averages COMMAND tst_market_moving_averages)

    set_tests_properties(tst_main_window PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    )
endif()
