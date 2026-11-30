#include "app/MainWindow.h"
#include "app/ExplorerFilterPanel.h"
#include "app/ResearchChartWidget.h"
#include "app/TechnicalIndicatorPanel.h"
#include "application/CatalogQueries.h"
#include "application/DataExplorerQueries.h"
#include "application/RefreshTaskController.h"
#include "application/MacroCalendarQuery.h"
#include "application/ProviderCatalog.h"
#include "application/EconomicProviderCatalog.h"

#include <QLabel>
#include <QDateTime>
#include <QTimeZone>
#include <QCheckBox>
#include <QSpinBox>
#include <QComboBox>
#include <QDateEdit>
#include <QLineEdit>
#include <QPushButton>
#include <QProgressBar>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QAction>
#include <QItemSelectionModel>
#include <QtTest>

class FakeRefreshTaskController final : public oqt::application::RefreshTaskController {
public:
    bool startMarketRefresh(const QString& symbol, const QString& instrument,
                            const QString& interval, const QString& requestId) override {
        marketSymbol = symbol;
        marketInstrument = instrument;
        marketInterval = interval;
        marketRequestId = requestId;
        return allowStart;
    }
    bool startEconomicRefresh(const QString& dataset, const QString& requestId,
                              QString* errorMessage) override {
        economicDataset = dataset;
        economicRequestId = requestId;
        if (!allowStart && errorMessage) *errorMessage = QStringLiteral("test start failure");
        return allowStart;
    }
    void cancelMarketRefresh() override { ++marketCancelCount; }
    void cancelEconomicRefresh() override { ++economicCancelCount; }

    void finishMarket(bool persisted, const QString& error = {}) {
        oqt::providers::AdapterResult result;
        emit marketRefreshFinished(marketRequestId, persisted, error, result);
    }
    void finishEconomic(bool persisted, const QString& error = {}) {
        oqt::providers::AdapterResult result;
        emit economicRefreshFinished(economicRequestId, persisted, error, result);
    }

    bool allowStart = true;
    QString marketSymbol;
    QString marketInstrument;
    QString marketInterval;
    QString marketRequestId;
    QString economicDataset;
    QString economicRequestId;
    int marketCancelCount = 0;
    int economicCancelCount = 0;
};

class MainWindowTest final : public QObject {
    Q_OBJECT

private slots:
    void window_has_expected_identity() {
        MainWindow window;

        QCOMPARE(window.objectName(), QString("mainWindow"));
        QCOMPARE(window.windowTitle(), QString("Open Quant Terminal"));
    }

    void window_exposes_welcome_content() {
        MainWindow window;

        const auto* title = window.findChild<QLabel*>("welcomeTitle");
        const auto* subtitle = window.findChild<QLabel*>("welcomeSubtitle");

        QVERIFY(title != nullptr);
        QVERIFY(subtitle != nullptr);
        QVERIFY(title->text().contains("Open Quant Terminal"));
        QVERIFY(subtitle->text().contains("Quantitative research terminal"));
    }

    void window_exposes_market_and_economic_explorers() {
        MainWindow window;
        const auto* tabs = window.findChild<QTabWidget*>("workspaceTabs");
        QVERIFY(tabs != nullptr);
        QCOMPARE(tabs->count(), 3);
        QCOMPARE(tabs->tabText(0), QString("Market Explorer"));
        QCOMPARE(tabs->tabText(1), QString("Economic Data Explorer"));
        QVERIFY(!window.findChild<QLineEdit*>(QStringLiteral("marketCatalogSearchInput"))->isEnabled());
        QVERIFY(!window.findChild<QLineEdit*>(QStringLiteral("economicCatalogSearchInput"))->isEnabled());
        QCOMPARE(tabs->tabText(2), QString("Macro Calendar"));
        QVERIFY(window.findChild<QTableWidget*>("macroCalendarTable") != nullptr);
        QVERIFY(window.findChild<QPushButton*>("macroCalendarApplyButton") != nullptr);
        QVERIFY(window.findChild<QLabel*>("macroCalendarSummary")->text().contains(
            QStringLiteral("unavailable")));
        QCOMPARE(window.findChild<QTableWidget*>("macroCalendarTable")->editTriggers(), QAbstractItemView::NoEditTriggers);
        QVERIFY(window.findChild<QTableWidget*>("marketDataTable") != nullptr);
        QVERIFY(window.findChild<QTableWidget*>("economicDataTable") != nullptr);
        QVERIFY(window.findChild<QWidget*>("marketExplorerFilterPanel") != nullptr);
        QVERIFY(window.findChild<QWidget*>("economicExplorerFilterPanel") != nullptr);
        QVERIFY(window.findChild<QPushButton*>("marketApplyQueryButton") != nullptr);
        QVERIFY(window.findChild<QPushButton*>("economicApplyQueryButton") != nullptr);
        auto* marketExport = window.findChild<QPushButton*>("marketExportCsvButton");
        auto* economicExport = window.findChild<QPushButton*>("economicExportCsvButton");
        QVERIFY(marketExport != nullptr);
        QVERIFY(economicExport != nullptr);
        QVERIFY(!marketExport->isEnabled());
        QVERIFY(!economicExport->isEnabled());
    }

    void catalogSelectorsPopulateAndFillExplorerInputs() {
        oqt::application::MarketExplorerQuery marketQuery(
            [](const QString&, const QString&, const QString&, qsizetype, qint64, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>> {
                return std::nullopt;
            });
        oqt::application::EconomicDataExplorerQuery economicQuery(
            [](const QString&, const QString&, qsizetype, qint64, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalDataset>> {
                return std::nullopt;
            });
        oqt::application::MarketInstrumentCatalogQuery marketCatalog(
            [](const QString&, qsizetype pageSize, qint64 offset, QString*)
                -> std::optional<oqt::data::MarketInstrumentCatalogPage> {
                oqt::data::MarketInstrumentCatalogPage page;
                page.pageSize = pageSize;
                page.offset = offset;
                oqt::data::MarketInstrumentCatalogEntry entry;
                entry.providerId = QStringLiteral("yahoo_finance");
                entry.instrumentId = QStringLiteral("equity.aapl");
                entry.providerSymbol = QStringLiteral("AAPL");
                entry.interval = QStringLiteral("1d");
                entry.candleCount = 42;
                page.entries.append(entry);
                return page;
            });
        oqt::application::EconomicDatasetCatalogQuery economicCatalog(
            [](const QString&, qsizetype pageSize, qint64 offset, QString*)
                -> std::optional<oqt::data::EconomicDatasetCatalogPage> {
                oqt::data::EconomicDatasetCatalogPage page;
                page.pageSize = pageSize;
                page.offset = offset;
                oqt::data::EconomicDatasetCatalogEntry entry;
                entry.providerId = QStringLiteral("fred");
                entry.datasetId = QStringLiteral("fred.gdp");
                entry.observationCount = 8;
                page.entries.append(entry);
                return page;
            });

        MainWindow window(&marketQuery, &economicQuery, &marketCatalog, &economicCatalog);
        auto* marketSelector = window.findChild<QComboBox*>("marketCatalogSelector");
        auto* economicSelector = window.findChild<QComboBox*>("economicCatalogSelector");
        QVERIFY(marketSelector != nullptr);
        QVERIFY(economicSelector != nullptr);
        QCOMPARE(marketSelector->count(), 2);
        QCOMPARE(economicSelector->count(), 2);

        QVERIFY(QMetaObject::invokeMethod(marketSelector, "activated",
                                          Qt::DirectConnection, Q_ARG(int, 1)));
        QVERIFY(QMetaObject::invokeMethod(economicSelector, "activated",
                                          Qt::DirectConnection, Q_ARG(int, 1)));
        QCOMPARE(window.findChild<QLineEdit*>("marketProviderInput")->text(),
                 QStringLiteral("yahoo_finance"));
        QCOMPARE(window.findChild<QLineEdit*>("marketInstrumentInput")->text(),
                 QStringLiteral("equity.aapl"));
        QCOMPARE(window.findChild<QLineEdit*>("marketIntervalInput")->text(),
                 QStringLiteral("1d"));
        QCOMPARE(window.findChild<QLineEdit*>("economicProviderInput")->text(),
                 QStringLiteral("fred"));
        QCOMPARE(window.findChild<QLineEdit*>("economicDatasetInput")->text(),
                 QStringLiteral("fred.gdp"));
    }


    void catalogSearchIsIndependentAndShowsProviderCapabilities() {
        QStringList marketSearches;
        QList<qint64> marketOffsets;
        QStringList economicSearches;
        QList<qint64> economicOffsets;
        oqt::application::MarketInstrumentCatalogQuery marketCatalog(
            [&marketSearches, &marketOffsets](const QString& search, qsizetype pageSize,
                                              qint64 offset, QString*) {
                marketSearches.append(search);
                marketOffsets.append(offset);
                oqt::data::MarketInstrumentCatalogPage page;
                page.pageSize = pageSize;
                page.offset = offset;
                page.hasMore = offset == 0;
                oqt::data::MarketInstrumentCatalogEntry entry;
                entry.providerId = QStringLiteral("test_market");
                entry.instrumentId = QStringLiteral("equity.test");
                entry.providerSymbol = QStringLiteral("TEST");
                entry.interval = QStringLiteral("1d");
                entry.candleCount = 7;
                entry.sourceUrl = QStringLiteral("https://example.invalid/market");
                entry.qualityStatus = oqt::data::DataStatus::Partial;
                entry.isPartial = true;
                entry.retrievedAt = QDateTime::fromString(
                    QStringLiteral("2026-11-29T00:00:00.000Z"), Qt::ISODateWithMs);
                page.entries.append(entry);
                return std::optional<oqt::data::MarketInstrumentCatalogPage>(page);
            });
        oqt::application::EconomicDatasetCatalogQuery economicCatalog(
            [&economicSearches, &economicOffsets](const QString& search, qsizetype pageSize,
                                                  qint64 offset, QString*) {
                economicSearches.append(search);
                economicOffsets.append(offset);
                oqt::data::EconomicDatasetCatalogPage page;
                page.pageSize = pageSize;
                page.offset = offset;
                oqt::data::EconomicDatasetCatalogEntry entry;
                entry.providerId = QStringLiteral("test_economic");
                entry.datasetId = QStringLiteral("test.dataset");
                entry.observationCount = 5;
                entry.earliestPeriod = QDate(2026, 1, 1);
                entry.latestPeriod = QDate(2026, 5, 1);
                entry.sourceUrl = QStringLiteral("https://example.invalid/economic");
                entry.attributionId = QStringLiteral("fixture-attribution");
                page.entries.append(entry);
                return std::optional<oqt::data::EconomicDatasetCatalogPage>(page);
            });

        oqt::application::ProviderCatalog marketProviders;
        oqt::application::ProviderDescriptor marketDescriptor;
        marketDescriptor.providerId = QStringLiteral("test_market");
        marketDescriptor.displayName = QStringLiteral("Test Market");
        marketDescriptor.attribution = QStringLiteral("Market attribution");
        marketDescriptor.termsUrl = QStringLiteral("https://example.invalid/terms");
        marketDescriptor.capabilities.operations = {QStringLiteral("historical_ohlcv")};
        marketDescriptor.capabilities.assetClasses = {QStringLiteral("equity")};
        marketDescriptor.capabilities.intervals = {QStringLiteral("1d")};
        QVERIFY(marketProviders.registerProvider(marketDescriptor));

        oqt::application::EconomicProviderCatalog economicProviders;
        oqt::application::EconomicProviderDescriptor economicDescriptor;
        economicDescriptor.providerId = QStringLiteral("test_economic");
        economicDescriptor.displayName = QStringLiteral("Test Economic");
        economicDescriptor.attribution = QStringLiteral("Economic attribution");
        economicDescriptor.termsUrl = QStringLiteral("https://example.invalid/economic-terms");
        economicDescriptor.authentication = oqt::application::EconomicProviderAuthentication::ApiKey;
        economicDescriptor.availability = oqt::application::EconomicProviderAvailability::RequiresConfiguration;
        economicDescriptor.capabilities.operations = {QStringLiteral("observations")};
        economicDescriptor.capabilities.frequencies = {QStringLiteral("monthly")};
        economicDescriptor.capabilities.supportsDatasetDiscovery = false;
        QVERIFY(economicProviders.registerProvider(economicDescriptor));

        MainWindow window(nullptr, nullptr, &marketCatalog, &economicCatalog);
        window.setProviderCatalogs(&marketProviders, &economicProviders);
        auto* marketSearch = window.findChild<QLineEdit*>(QStringLiteral("marketCatalogSearchInput"));
        auto* economicSearch = window.findChild<QLineEdit*>(QStringLiteral("economicCatalogSearchInput"));
        auto* marketSearchButton = window.findChild<QPushButton*>(QStringLiteral("marketCatalogSearchButton"));
        auto* economicSearchButton = window.findChild<QPushButton*>(QStringLiteral("economicCatalogSearchButton"));
        auto* marketNext = window.findChild<QPushButton*>(QStringLiteral("marketCatalogNextButton"));
        auto* marketDetails = window.findChild<QLabel*>(QStringLiteral("marketCatalogDetails"));
        auto* economicDetails = window.findChild<QLabel*>(QStringLiteral("economicCatalogDetails"));
        QVERIFY(marketSearch && economicSearch && marketSearchButton && economicSearchButton);
        QVERIFY(marketNext && marketDetails && economicDetails);
        QCOMPARE(marketSearches.last(), QString());
        QCOMPARE(economicSearches.last(), QString());

        marketNext->click();
        QCOMPARE(marketOffsets.last(), qint64(500));
        marketSearch->setText(QStringLiteral("  MSFT  "));
        marketSearchButton->click();
        QCOMPARE(marketSearches.last(), QStringLiteral("MSFT"));
        QCOMPARE(marketOffsets.last(), qint64(0));
        QCOMPARE(economicSearches.last(), QString());
        QCOMPARE(economicOffsets.last(), qint64(0));

        economicSearch->setText(QStringLiteral("GDP"));
        economicSearchButton->click();
        QCOMPARE(economicSearches.last(), QStringLiteral("GDP"));
        QCOMPARE(marketSearches.last(), QStringLiteral("MSFT"));

        auto* marketSelector = window.findChild<QComboBox*>(QStringLiteral("marketCatalogSelector"));
        auto* economicSelector = window.findChild<QComboBox*>(QStringLiteral("economicCatalogSelector"));
        QVERIFY(QMetaObject::invokeMethod(marketSelector, "activated",
                                          Qt::DirectConnection, Q_ARG(int, 1)));
        QVERIFY(QMetaObject::invokeMethod(economicSelector, "activated",
                                          Qt::DirectConnection, Q_ARG(int, 1)));
        QVERIFY(marketDetails->text().contains(QStringLiteral("Market attribution")));
        QVERIFY(marketDetails->text().contains(QStringLiteral("Partial: Yes")));
        QVERIFY(economicDetails->text().contains(QStringLiteral("Requires configuration")));
        QVERIFY(economicDetails->text().contains(QStringLiteral("Remote dataset discovery: Not supported")));
    }

    void catalogPaginationControlsNavigateAndDisableAtBoundaries() {
        oqt::application::MarketInstrumentCatalogQuery marketCatalog(
            [](const QString&, qsizetype pageSize, qint64 offset, QString*) {
                oqt::data::MarketInstrumentCatalogPage page;
                page.pageSize = pageSize;
                page.offset = offset;
                oqt::data::MarketInstrumentCatalogEntry entry;
                entry.providerId = QStringLiteral("yahoo_finance");
                entry.interval = QStringLiteral("1d");
                entry.providerSymbol = offset == 0 ? QStringLiteral("AAPL") : QStringLiteral("MSFT");
                entry.instrumentId = offset == 0 ? QStringLiteral("equity.aapl")
                                                 : QStringLiteral("equity.msft");
                page.entries.append(entry);
                page.hasMore = offset == 0;
                return std::optional<oqt::data::MarketInstrumentCatalogPage>(page);
            });
        oqt::application::EconomicDatasetCatalogQuery economicCatalog(
            [](const QString&, qsizetype pageSize, qint64 offset, QString*) {
                oqt::data::EconomicDatasetCatalogPage page;
                page.pageSize = pageSize;
                page.offset = offset;
                oqt::data::EconomicDatasetCatalogEntry entry;
                entry.providerId = QStringLiteral("fred");
                entry.datasetId = offset == 0 ? QStringLiteral("fred.gdp")
                                              : QStringLiteral("fred.cpi");
                page.entries.append(entry);
                page.hasMore = offset == 0;
                return std::optional<oqt::data::EconomicDatasetCatalogPage>(page);
            });

        MainWindow window(nullptr, nullptr, &marketCatalog, &economicCatalog);
        auto* marketSelector = window.findChild<QComboBox*>("marketCatalogSelector");
        auto* marketPrevious = window.findChild<QPushButton*>("marketCatalogPreviousButton");
        auto* marketNext = window.findChild<QPushButton*>("marketCatalogNextButton");
        auto* marketPageLabel = window.findChild<QLabel*>("marketCatalogPageLabel");
        auto* economicSelector = window.findChild<QComboBox*>("economicCatalogSelector");
        auto* economicPrevious = window.findChild<QPushButton*>("economicCatalogPreviousButton");
        auto* economicNext = window.findChild<QPushButton*>("economicCatalogNextButton");
        auto* economicPageLabel = window.findChild<QLabel*>("economicCatalogPageLabel");

        QVERIFY(marketSelector && marketPrevious && marketNext && marketPageLabel);
        QVERIFY(economicSelector && economicPrevious && economicNext && economicPageLabel);
        QVERIFY(!marketPrevious->isEnabled());
        QVERIFY(marketNext->isEnabled());
        QVERIFY(!economicPrevious->isEnabled());
        QVERIFY(economicNext->isEnabled());

        marketNext->click();
        economicNext->click();
        QCOMPARE(marketPageLabel->text(), QStringLiteral("Page 2"));
        QCOMPARE(economicPageLabel->text(), QStringLiteral("Page 2"));
        QVERIFY(marketSelector->itemText(1).contains(QStringLiteral("MSFT")));
        QVERIFY(economicSelector->itemText(1).contains(QStringLiteral("fred.cpi")));
        QVERIFY(marketPrevious->isEnabled());
        QVERIFY(!marketNext->isEnabled());
        QVERIFY(economicPrevious->isEnabled());
        QVERIFY(!economicNext->isEnabled());

        marketPrevious->click();
        economicPrevious->click();
        QCOMPARE(marketPageLabel->text(), QStringLiteral("Page 1"));
        QCOMPARE(economicPageLabel->text(), QStringLiteral("Page 1"));
        QVERIFY(marketNext->isEnabled());
        QVERIFY(economicNext->isEnabled());
        QVERIFY(!marketPrevious->isEnabled());
        QVERIFY(!economicPrevious->isEnabled());
    }

    void explorersExposeDedicatedChartViews() {
        MainWindow window;
        auto* marketChart = window.findChild<QWidget*>("marketChart");
        auto* economicChart = window.findChild<QWidget*>("economicChart");
        QVERIFY(marketChart != nullptr);
        QVERIFY(economicChart != nullptr);
        QVERIFY(marketChart->minimumHeight() >= 200);
        QVERIFY(economicChart->minimumHeight() >= 200);
    }

    void refreshTaskControlsExposeIdleStateWithoutProviders() {
        MainWindow window;
        auto* status = window.findChild<QLabel*>("refreshTaskStatus");
        auto* progress = window.findChild<QProgressBar*>("refreshTaskProgress");
        auto* cancel = window.findChild<QPushButton*>("cancelRefreshButton");
        auto* marketRefresh = window.findChild<QPushButton*>("refreshMarketButton");
        auto* economicRefresh = window.findChild<QPushButton*>("refreshEconomicButton");
        QVERIFY(status && progress && cancel && marketRefresh && economicRefresh);
        QCOMPARE(status->text(), QStringLiteral("No refresh task running"));
        QVERIFY(!cancel->isEnabled());
        QVERIFY(!marketRefresh->isEnabled());
        QVERIFY(!economicRefresh->isEnabled());
        QCOMPARE(progress->minimum(), 0);
        QCOMPARE(progress->maximum(), 1);
        QCOMPARE(progress->value(), 0);
    }

    void refreshActionsStartTasksAndExposeCancellation() {
        oqt::application::MarketExplorerQuery marketQuery(
            [](const QString&, const QString&, const QString&, qsizetype, qint64, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>> {
                return std::nullopt;
            });
        FakeRefreshTaskController controller;
        MainWindow window(&marketQuery, nullptr, nullptr, nullptr, &controller);
        auto* marketInstrument = window.findChild<QLineEdit*>("marketInstrumentInput");
        auto* marketRefresh = window.findChild<QPushButton*>("refreshMarketButton");
        auto* cancel = window.findChild<QPushButton*>("cancelRefreshButton");
        auto* status = window.findChild<QLabel*>("refreshTaskStatus");
        auto* progress = window.findChild<QProgressBar*>("refreshTaskProgress");
        QVERIFY(marketInstrument && marketRefresh && cancel && status && progress);

        marketInstrument->setText(QStringLiteral("equity.msft"));
        marketRefresh->click();
        QCOMPARE(controller.marketSymbol, QStringLiteral("equity.msft"));
        QCOMPARE(controller.marketInstrument, QStringLiteral("equity.msft"));
        QCOMPARE(controller.marketInterval, QStringLiteral("1d"));
        QVERIFY(!controller.marketRequestId.isEmpty());
        QVERIFY(cancel->isEnabled());
        QCOMPARE(progress->maximum(), 0);
        QCOMPARE(status->text(), QStringLiteral("Refreshing market data…"));

        cancel->click();
        QCOMPARE(controller.marketCancelCount, 1);
        QCOMPARE(status->text(), QStringLiteral("Cancelling market refresh…"));
    }


    void marketRefreshCompletionRestoresIdleUiAndReportsPersistence() {
        oqt::application::MarketExplorerQuery marketQuery(
            [](const QString&, const QString&, const QString&, qsizetype, qint64, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>> {
                return std::nullopt;
            });
        FakeRefreshTaskController controller;
        MainWindow window(&marketQuery, nullptr, nullptr, nullptr, &controller);
        auto* refresh = window.findChild<QPushButton*>("refreshMarketButton");
        auto* cancel = window.findChild<QPushButton*>("cancelRefreshButton");
        auto* status = window.findChild<QLabel*>("refreshTaskStatus");
        auto* progress = window.findChild<QProgressBar*>("refreshTaskProgress");
        QVERIFY(refresh && cancel && status && progress);

        refresh->click();
        QVERIFY(cancel->isEnabled());
        controller.finishMarket(true);

        QCOMPARE(status->text(), QStringLiteral("Market refresh completed and persisted"));
        QVERIFY(!cancel->isEnabled());
        QVERIFY(refresh->isEnabled());
        QCOMPARE(progress->maximum(), 1);
        QCOMPARE(progress->value(), 0);
    }

    void marketRefreshFailureShowsActionableErrorAndRestoresControls() {
        oqt::application::MarketExplorerQuery marketQuery(
            [](const QString&, const QString&, const QString&, qsizetype, qint64, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>> {
                return std::nullopt;
            });
        FakeRefreshTaskController controller;
        MainWindow window(&marketQuery, nullptr, nullptr, nullptr, &controller);
        auto* refresh = window.findChild<QPushButton*>("refreshMarketButton");
        auto* cancel = window.findChild<QPushButton*>("cancelRefreshButton");
        auto* status = window.findChild<QLabel*>("refreshTaskStatus");
        QVERIFY(refresh && cancel && status);

        refresh->click();
        controller.finishMarket(false, QStringLiteral("mock provider unavailable"));

        QCOMPARE(status->text(),
                 QStringLiteral("Market refresh failed: mock provider unavailable"));
        QVERIFY(!cancel->isEnabled());
        QVERIFY(refresh->isEnabled());
        QVERIFY(window.statusBar()->currentMessage().contains(
            QStringLiteral("mock provider unavailable")));
    }

    void economicRefreshCancellationRestoresIdleUi() {
        oqt::application::EconomicDataExplorerQuery economicQuery(
            [](const QString&, const QString&, qsizetype, qint64, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalDataset>> {
                return std::nullopt;
            });
        FakeRefreshTaskController controller;
        MainWindow window(nullptr, &economicQuery, nullptr, nullptr, &controller);
        auto* refresh = window.findChild<QPushButton*>("refreshEconomicButton");
        auto* cancel = window.findChild<QPushButton*>("cancelRefreshButton");
        auto* status = window.findChild<QLabel*>("refreshTaskStatus");
        auto* progress = window.findChild<QProgressBar*>("refreshTaskProgress");
        QVERIFY(refresh && cancel && status && progress);

        refresh->click();
        cancel->click();
        QCOMPARE(status->text(), QStringLiteral("Cancelling economic refresh…"));
        controller.finishEconomic(false, QStringLiteral("cancelled"));

        QCOMPARE(status->text(), QStringLiteral("Economic refresh cancelled"));
        QVERIFY(!cancel->isEnabled());
        QVERIFY(refresh->isEnabled());
        QCOMPARE(progress->maximum(), 1);
        QCOMPARE(progress->value(), 0);
    }

    void marketAndEconomicRefreshControlsRemainIndependent() {
        oqt::application::MarketExplorerQuery marketQuery(
            [](const QString&, const QString&, const QString&, qsizetype, qint64, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>> {
                return std::nullopt;
            });
        oqt::application::EconomicDataExplorerQuery economicQuery(
            [](const QString&, const QString&, qsizetype, qint64, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalDataset>> {
                return std::nullopt;
            });
        FakeRefreshTaskController controller;
        MainWindow window(&marketQuery, &economicQuery, nullptr, nullptr, &controller);
        auto* marketRefresh = window.findChild<QPushButton*>("refreshMarketButton");
        auto* economicRefresh = window.findChild<QPushButton*>("refreshEconomicButton");
        auto* status = window.findChild<QLabel*>("refreshTaskStatus");
        QVERIFY(marketRefresh && economicRefresh && status);

        marketRefresh->click();
        QVERIFY(!marketRefresh->isEnabled());
        QVERIFY(economicRefresh->isEnabled());

        economicRefresh->click();
        QVERIFY(!marketRefresh->isEnabled());
        QVERIFY(!economicRefresh->isEnabled());
        QCOMPARE(status->text(), QStringLiteral("Market and economic refresh running…"));

        controller.finishMarket(true);
        QVERIFY(marketRefresh->isEnabled());
        QVERIFY(!economicRefresh->isEnabled());
        controller.finishEconomic(false, QStringLiteral("mock FRED failure"));
        QVERIFY(economicRefresh->isEnabled());
        QVERIFY(marketRefresh->isEnabled());
        QVERIFY(!window.findChild<QPushButton*>("cancelRefreshButton")->isEnabled());
    }


    void refreshActionsRespectIndependentModuleAvailability() {
        oqt::application::MarketExplorerQuery marketQuery(
            [](const QString&, const QString&, const QString&, qsizetype, qint64, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>> {
                return std::nullopt;
            });
        oqt::application::EconomicDataExplorerQuery economicQuery(
            [](const QString&, const QString&, qsizetype, qint64, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalDataset>> {
                return std::nullopt;
            });
        FakeRefreshTaskController controller;

        MainWindow economicOnly(nullptr, &economicQuery, nullptr, nullptr, &controller);
        QVERIFY(!economicOnly.findChild<QPushButton*>("refreshMarketButton")->isEnabled());
        QVERIFY(economicOnly.findChild<QPushButton*>("refreshEconomicButton")->isEnabled());

        MainWindow marketOnly(&marketQuery, nullptr, nullptr, nullptr, &controller);
        QVERIFY(marketOnly.findChild<QPushButton*>("refreshMarketButton")->isEnabled());
        QVERIFY(!marketOnly.findChild<QPushButton*>("refreshEconomicButton")->isEnabled());
    }

    void explorerTablesPaginateIndependentlyWithBoundedQueries() {
        QVector<qint64> marketOffsets;
        QVector<qint64> economicOffsets;
        QVector<qsizetype> marketPageSizes;
        QVector<qsizetype> economicPageSizes;
        oqt::application::MarketExplorerQuery marketQuery(
            [&marketOffsets, &marketPageSizes](const QString& provider, const QString& instrument,
                             const QString& interval, qsizetype pageSize, qint64 offset,
                             QString*) -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>> {
                marketOffsets.append(offset);
                marketPageSizes.append(pageSize);
                oqt::data::CanonicalMarketSeries series;
                series.providerId = provider;
                series.instrumentId = instrument;
                series.interval = interval;
                oqt::data::CanonicalMarketBar bar;
                bar.timestamp = QDateTime::fromString(QStringLiteral("2026-01-01T00:00:00Z"), Qt::ISODate);
                bar.open = 1.0; bar.high = 2.0; bar.low = 0.5; bar.close = 1.5;
                series.bars.append(bar);
                return oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>{
                    series, offset == 0, offset, pageSize};
            });
        oqt::application::EconomicDataExplorerQuery economicQuery(
            [&economicOffsets, &economicPageSizes](const QString& provider, const QString& dataset,
                              qsizetype pageSize, qint64 offset, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalDataset>> {
                economicOffsets.append(offset);
                economicPageSizes.append(pageSize);
                oqt::data::CanonicalDataset data;
                data.providerId = provider;
                data.datasetId = dataset;
                oqt::data::CanonicalObservation observation;
                observation.providerId = provider;
                observation.datasetId = dataset;
                observation.seriesId = dataset;
                observation.period = QDate(2026, 1, 1);
                observation.value = 1.0;
                data.observations.append(observation);
                return oqt::application::QueryPage<oqt::data::CanonicalDataset>{
                    data, offset == 0, offset, pageSize};
            });

        MainWindow window(&marketQuery, &economicQuery);
        auto* marketLoad = window.findChild<QPushButton*>("loadMarketSeriesButton");
        auto* economicLoad = window.findChild<QPushButton*>("loadEconomicDatasetButton");
        auto* marketNext = window.findChild<QPushButton*>("marketTableNextButton");
        auto* marketPrevious = window.findChild<QPushButton*>("marketTablePreviousButton");
        auto* economicNext = window.findChild<QPushButton*>("economicTableNextButton");
        auto* economicPrevious = window.findChild<QPushButton*>("economicTablePreviousButton");
        auto* marketTable = window.findChild<QTableWidget*>("marketDataTable");
        auto* economicTable = window.findChild<QTableWidget*>("economicDataTable");
        auto* marketLabel = window.findChild<QLabel*>("marketTablePageLabel");
        auto* economicLabel = window.findChild<QLabel*>("economicTablePageLabel");
        QVERIFY(marketLoad && economicLoad && marketNext && marketPrevious);
        QVERIFY(economicNext && economicPrevious && marketTable && economicTable);
        QVERIFY(marketLabel && economicLabel);

        marketLoad->click();
        economicLoad->click();
        QCOMPARE(marketOffsets, QVector<qint64>{0});
        QCOMPARE(economicOffsets, QVector<qint64>{0});
        QCOMPARE(marketPageSizes, QVector<qsizetype>{200});
        QCOMPARE(economicPageSizes, QVector<qsizetype>{200});
        QCOMPARE(marketTable->rowCount(), 1);
        QCOMPARE(economicTable->rowCount(), 1);
        QCOMPARE(marketLabel->text(), QStringLiteral("Rows 1–1"));
        QCOMPARE(economicLabel->text(), QStringLiteral("Rows 1–1"));
        QVERIFY(!marketPrevious->isEnabled());
        QVERIFY(marketNext->isEnabled());
        QVERIFY(!economicPrevious->isEnabled());
        QVERIFY(economicNext->isEnabled());

        marketNext->click();
        QCOMPARE(marketOffsets.last(), qint64(200));
        QCOMPARE(economicOffsets.size(), 1);
        QVERIFY(!marketNext->isEnabled());
        QVERIFY(marketPrevious->isEnabled());
        QCOMPARE(marketLabel->text(), QStringLiteral("Rows 201–201"));

        economicNext->click();
        QCOMPARE(economicOffsets.last(), qint64(200));
        QVERIFY(!economicNext->isEnabled());
        QVERIFY(economicPrevious->isEnabled());
        QCOMPARE(economicLabel->text(), QStringLiteral("Rows 201–201"));

        marketPrevious->click();
        QCOMPARE(marketOffsets.last(), qint64(0));
        QVERIFY(marketNext->isEnabled());
        economicPrevious->click();
        QCOMPARE(economicOffsets.last(), qint64(0));
        QVERIFY(economicNext->isEnabled());
    }

    void filterPanelsBuildIndependentTypedSpecifications() {
        oqt::app::ExplorerFilterPanel market(
            oqt::application::ExplorerDomain::Market, QStringLiteral("marketTest"));
        oqt::app::ExplorerFilterPanel economic(
            oqt::application::ExplorerDomain::Economic, QStringLiteral("economicTest"));

        auto marketFields = market.findChildren<QComboBox*>("marketTestFilterField");
        auto marketOperators = market.findChildren<QComboBox*>("marketTestFilterOperator");
        auto marketValues = market.findChildren<QLineEdit*>("marketTestFilterValue");
        QVERIFY(marketFields.size() == 1);
        QVERIFY(marketOperators.size() == 1);
        QVERIFY(marketValues.size() == 1);

        marketFields.first()->setCurrentIndex(4); // Close
        marketOperators.first()->setCurrentIndex(4); // Greater than
        marketValues.first()->setText(QStringLiteral("200"));
        auto* marketLogic = market.findChild<QComboBox*>("marketTestFilterLogic");
        QVERIFY(marketLogic != nullptr);
        marketLogic->setCurrentIndex(1); // OR

        auto* addMarketFilter = market.findChild<QPushButton*>("marketTestAddFilterButton");
        QVERIFY(addMarketFilter != nullptr);
        addMarketFilter->click();
        marketFields = market.findChildren<QComboBox*>("marketTestFilterField");
        marketOperators = market.findChildren<QComboBox*>("marketTestFilterOperator");
        marketValues = market.findChildren<QLineEdit*>("marketTestFilterValue");
        QCOMPARE(marketFields.size(), 2);
        marketFields.at(1)->setCurrentIndex(6); // Volume
        marketOperators.at(1)->setCurrentIndex(4); // Greater than
        marketValues.at(1)->setText(QStringLiteral("1000"));

        auto* addMarketSort = market.findChild<QPushButton*>("marketTestAddSortButton");
        QVERIFY(addMarketSort != nullptr);
        addMarketSort->click();
        auto* marketSortField = market.findChild<QComboBox*>("marketTestSortField");
        auto* marketSortDirection = market.findChild<QComboBox*>("marketTestSortDirection");
        QVERIFY(marketSortField && marketSortDirection);
        marketSortField->setCurrentIndex(0); // Timestamp
        marketSortDirection->setCurrentIndex(1); // Descending

        const auto marketSpec = market.specification(200, 400);
        QCOMPARE(static_cast<int>(marketSpec.domain),
                 static_cast<int>(oqt::application::ExplorerDomain::Market));
        QCOMPARE(static_cast<int>(marketSpec.filterLogic),
                 static_cast<int>(oqt::application::FilterLogic::Any));
        QCOMPARE(marketSpec.filters.size(), 2);
        QCOMPARE(static_cast<int>(marketSpec.filters.at(0).field),
                 static_cast<int>(oqt::application::ExplorerField::Close));
        QCOMPARE(static_cast<int>(marketSpec.filters.at(1).field),
                 static_cast<int>(oqt::application::ExplorerField::Volume));
        QCOMPARE(marketSpec.sorting.size(), 1);
        QCOMPARE(static_cast<int>(marketSpec.sorting.first().direction),
                 static_cast<int>(oqt::application::SortDirection::Descending));
        QCOMPARE(marketSpec.pageSize, qsizetype(200));
        QCOMPARE(marketSpec.offset, qint64(400));

        auto economicFields = economic.findChildren<QComboBox*>("economicTestFilterField");
        auto economicOperators = economic.findChildren<QComboBox*>("economicTestFilterOperator");
        auto economicValues = economic.findChildren<QLineEdit*>("economicTestFilterValue");
        economicFields.first()->setCurrentIndex(0); // Series ID
        economicOperators.first()->setCurrentIndex(6); // Contains
        economicValues.first()->setText(QStringLiteral("GDP"));
        const auto economicSpec = economic.specification(100, 0);
        QCOMPARE(static_cast<int>(economicSpec.domain),
                 static_cast<int>(oqt::application::ExplorerDomain::Economic));
        QCOMPARE(economicSpec.filters.size(), 1);
        QCOMPARE(static_cast<int>(economicSpec.filters.first().operation),
                 static_cast<int>(oqt::application::FilterOperator::Contains));
        QCOMPARE(market.specification(200, 0).filters.size(), 2);
    }

    void paginationRetainsLastAppliedFilterSpecifications() {
        QVector<oqt::application::ExplorerQuerySpecification> marketSpecs;
        QVector<oqt::application::ExplorerQuerySpecification> economicSpecs;
        oqt::application::MarketExplorerQuery::SpecificationLoader marketLoader =
            [&marketSpecs](const QString& provider, const QString& instrument,
                           const QString& interval,
                           const oqt::application::ExplorerQuerySpecification& specification,
                           QString*) -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>> {
                if (specification.pageSize == 200) marketSpecs.append(specification);
                oqt::data::CanonicalMarketSeries series;
                series.providerId = provider;
                series.instrumentId = instrument;
                series.interval = interval;
                oqt::data::CanonicalMarketBar bar;
                bar.timestamp = QDateTime::fromString(QStringLiteral("2026-01-01T00:00:00Z"), Qt::ISODate);
                bar.open = 1.0; bar.high = 2.0; bar.low = 0.5; bar.close = 1.5;
                series.bars.append(bar);
                return oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>{
                    series, specification.offset == 0, specification.offset, specification.pageSize};
            };
        oqt::application::EconomicDataExplorerQuery::SpecificationLoader economicLoader =
            [&economicSpecs](const QString& provider, const QString& dataset,
                             const oqt::application::ExplorerQuerySpecification& specification,
                             QString*) -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalDataset>> {
                if (specification.pageSize == 200) economicSpecs.append(specification);
                oqt::data::CanonicalDataset data;
                data.providerId = provider;
                data.datasetId = dataset;
                oqt::data::CanonicalObservation observation;
                observation.providerId = provider;
                observation.datasetId = dataset;
                observation.seriesId = dataset;
                observation.period = QDate(2026, 1, 1);
                observation.value = 1.0;
                data.observations.append(observation);
                return oqt::application::QueryPage<oqt::data::CanonicalDataset>{
                    data, specification.offset == 0, specification.offset, specification.pageSize};
            };

        oqt::application::MarketExplorerQuery marketQuery(marketLoader);
        oqt::application::EconomicDataExplorerQuery economicQuery(economicLoader);
        MainWindow window(&marketQuery, &economicQuery);

        auto* marketField = window.findChild<QComboBox*>("marketFilterField");
        auto* marketOperator = window.findChild<QComboBox*>("marketFilterOperator");
        auto* marketValue = window.findChild<QLineEdit*>("marketFilterValue");
        auto* economicField = window.findChild<QComboBox*>("economicFilterField");
        auto* economicOperator = window.findChild<QComboBox*>("economicFilterOperator");
        auto* economicValue = window.findChild<QLineEdit*>("economicFilterValue");
        QVERIFY(marketField && marketOperator && marketValue);
        QVERIFY(economicField && economicOperator && economicValue);

        marketField->setCurrentIndex(4); // Close
        marketOperator->setCurrentIndex(4); // Greater than
        marketValue->setText(QStringLiteral("200"));
        economicField->setCurrentIndex(0); // Series ID
        economicOperator->setCurrentIndex(6); // Contains
        economicValue->setText(QStringLiteral("GDP"));

        window.findChild<QPushButton*>("loadMarketSeriesButton")->click();
        window.findChild<QPushButton*>("loadEconomicDatasetButton")->click();
        QCOMPARE(marketSpecs.size(), 1);
        QCOMPARE(economicSpecs.size(), 1);

        // Editing controls without Apply must not silently change the active
        // query when the user moves to the next data page.
        marketValue->setText(QStringLiteral("500"));
        economicValue->setText(QStringLiteral("CPI"));
        window.findChild<QPushButton*>("marketTableNextButton")->click();
        window.findChild<QPushButton*>("economicTableNextButton")->click();

        QCOMPARE(marketSpecs.size(), 2);
        QCOMPARE(economicSpecs.size(), 2);
        QCOMPARE(marketSpecs.last().offset, qint64(200));
        QCOMPARE(economicSpecs.last().offset, qint64(200));
        QCOMPARE(marketSpecs.last().filters.first().value, QStringLiteral("200"));
        QCOMPARE(economicSpecs.last().filters.first().value, QStringLiteral("GDP"));
    }

    void explorerTablesSupportIndependentColumnVisibilityAndRangeSelection() {
        MainWindow window;
        auto* market = window.findChild<QTableWidget*>("marketDataTable");
        auto* economic = window.findChild<QTableWidget*>("economicDataTable");
        QVERIFY(market != nullptr);
        QVERIFY(economic != nullptr);

        QCOMPARE(market->selectionBehavior(), QAbstractItemView::SelectRows);
        QCOMPARE(economic->selectionBehavior(), QAbstractItemView::SelectRows);
        QCOMPARE(market->selectionMode(), QAbstractItemView::ExtendedSelection);
        QCOMPARE(economic->selectionMode(), QAbstractItemView::ExtendedSelection);

        auto* marketFirst = market->findChild<QAction*>("marketDataTableColumnVisibleAction0");
        auto* marketSecond = market->findChild<QAction*>("marketDataTableColumnVisibleAction1");
        auto* economicFirst = economic->findChild<QAction*>("economicDataTableColumnVisibleAction0");
        QVERIFY(marketFirst && marketSecond && economicFirst);
        QVERIFY(!market->isColumnHidden(0));
        QVERIFY(!economic->isColumnHidden(0));

        marketFirst->setChecked(false);
        QVERIFY(market->isColumnHidden(0));
        QVERIFY(!economic->isColumnHidden(0));
        marketSecond->setChecked(false);
        for (int column = 2; column < market->columnCount() - 1; ++column) {
            auto* action = market->findChild<QAction*>(
                QStringLiteral("marketDataTableColumnVisibleAction%1").arg(column));
            QVERIFY(action != nullptr);
            action->setChecked(false);
        }
        auto* lastColumn = market->findChild<QAction*>(
            QStringLiteral("marketDataTableColumnVisibleAction%1").arg(market->columnCount() - 1));
        QVERIFY(lastColumn != nullptr);
        lastColumn->setChecked(false);
        QVERIFY(!market->isColumnHidden(market->columnCount() - 1)); // Last visible column is protected.
        marketFirst->setChecked(true);
        QVERIFY(!market->isColumnHidden(0));
        QVERIFY(!economic->isColumnHidden(0));
        economicFirst->setChecked(false);
        QVERIFY(economic->isColumnHidden(0));
        QVERIFY(!market->isColumnHidden(0));
        economicFirst->setChecked(true);

        market->setRowCount(4);
        for (int row = 0; row < 4; ++row)
            market->setItem(row, 0, new QTableWidgetItem(QString::number(row)));
        QItemSelection range(market->model()->index(1, 0), market->model()->index(3, 0));
        market->selectionModel()->select(range, QItemSelectionModel::Select | QItemSelectionModel::Rows);
        QCOMPARE(market->selectionModel()->selectedRows().size(), 3);

        economic->setRowCount(3);
        for (int row = 0; row < 3; ++row)
            economic->setItem(row, 0, new QTableWidgetItem(QString::number(row)));
        QItemSelection economicRange(economic->model()->index(0, 0), economic->model()->index(1, 0));
        economic->selectionModel()->select(economicRange,
            QItemSelectionModel::Select | QItemSelectionModel::Rows);
        QCOMPARE(economic->selectionModel()->selectedRows().size(), 2);
    }


    void macroCalendarDisplaysEffectiveEventsThroughApplicationQuery() {
        int calls = 0;
        QString capturedProvider;
        qsizetype capturedPageSize = 0;
        oqt::application::MacroCalendarQuery calendarQuery(
            [&calls, &capturedProvider, &capturedPageSize](
                const oqt::data::MacroEventQuery& request, QString*)
                -> std::optional<oqt::data::MacroEventPage> {
                ++calls;
                capturedProvider = request.providerId;
                capturedPageSize = request.pageSize;
                oqt::data::MacroEventPage page;
                page.pageSize = request.pageSize;
                page.offset = request.offset;
                oqt::data::MacroEventRevision event;
                event.providerId = QStringLiteral("fixture");
                event.eventId = QStringLiteral("us.cpi.2026-12");
                event.revisionId = QStringLiteral("r2");
                event.eventType = QStringLiteral("inflation");
                event.geography = QStringLiteral("US");
                event.scheduledAt = QDateTime::fromString(
                    QStringLiteral("2026-12-10T13:30:00Z"), Qt::ISODate);
                event.timeZoneId = QStringLiteral("America/New_York");
                event.forecastValue = 3.2;
                event.previousValue = 3.1;
                event.unit = QStringLiteral("percent");
                event.status = oqt::data::MacroEventStatus::Scheduled;
                event.revisedAt = QDateTime::fromString(
                    QStringLiteral("2026-11-30T12:00:00Z"), Qt::ISODate);
                page.events.append(event);
                return page;
            });
        MainWindow window(nullptr, nullptr, nullptr, nullptr, nullptr, &calendarQuery);
        auto* table = window.findChild<QTableWidget*>("macroCalendarTable");
        auto* provider = window.findChild<QLineEdit*>("macroCalendarProviderFilter");
        auto* apply = window.findChild<QPushButton*>("macroCalendarApplyButton");
        auto* summary = window.findChild<QLabel*>("macroCalendarSummary");
        QVERIFY(table && provider && apply && summary);
        QCOMPARE(calls, 1);
        QCOMPARE(capturedProvider, QString());
        QCOMPARE(capturedPageSize, qsizetype(100));
        QCOMPARE(table->rowCount(), 1);
        QCOMPARE(table->item(0, 1)->text(), QStringLiteral("fixture"));
        QCOMPARE(table->item(0, 10)->text(), QStringLiteral("r2"));
        QVERIFY(table->item(0, 3)->text().contains(QStringLiteral("America/New_York")));
        QCOMPARE(table->editTriggers(), QAbstractItemView::NoEditTriggers);
        provider->setText(QStringLiteral("fixture"));
        apply->click();
        QCOMPARE(calls, 2);
        QCOMPARE(capturedProvider, QStringLiteral("fixture"));
        QCOMPARE(table->rowCount(), 1);
        QVERIFY(summary->text().contains(QStringLiteral("read-only")));
        QVERIFY(window.findChild<QPushButton*>("macroCalendarPersistButton") == nullptr);
    }

    void macroCalendarValidatesFiltersPagesAndReportsErrors() {
        int calls = 0;
        bool failQuery = false;
        oqt::data::MacroEventQuery lastRequest;
        oqt::application::MacroCalendarQuery calendarQuery(
            [&calls, &failQuery, &lastRequest](
                const oqt::data::MacroEventQuery& request, QString* error)
                -> std::optional<oqt::data::MacroEventPage> {
                ++calls;
                lastRequest = request;
                if (failQuery) {
                    if (error) *error = QStringLiteral("fixture database failure");
                    return std::nullopt;
                }
                oqt::data::MacroEventPage page;
                page.pageSize = request.pageSize;
                page.offset = request.offset;
                page.hasMore = request.offset == 0;
                if (request.eventType == QStringLiteral("empty"))
                    return page;
                oqt::data::MacroEventRevision event;
                event.providerId = QStringLiteral("fixture");
                event.eventId = QStringLiteral("event-%1").arg(request.offset);
                event.revisionId = QStringLiteral("r1");
                event.eventType = QStringLiteral("inflation");
                event.geography = QStringLiteral("US");
                event.scheduledAt = QDateTime::fromString(
                    QStringLiteral("2026-12-10T13:30:00Z"), Qt::ISODate);
                event.timeZoneId = QStringLiteral("America/New_York");
                event.status = oqt::data::MacroEventStatus::Scheduled;
                event.revisedAt = QDateTime::fromString(
                    QStringLiteral("2026-11-30T12:00:00Z"), Qt::ISODate);
                page.events.append(event);
                return page;
            });
        MainWindow window(nullptr, nullptr, nullptr, nullptr, nullptr, &calendarQuery);
        auto* from = window.findChild<QDateEdit*>("macroCalendarFromDate");
        auto* to = window.findChild<QDateEdit*>("macroCalendarToDate");
        auto* provider = window.findChild<QLineEdit*>("macroCalendarProviderFilter");
        auto* geography = window.findChild<QLineEdit*>("macroCalendarGeographyFilter");
        auto* eventType = window.findChild<QLineEdit*>("macroCalendarEventTypeFilter");
        auto* status = window.findChild<QComboBox*>("macroCalendarStatusFilter");
        auto* apply = window.findChild<QPushButton*>("macroCalendarApplyButton");
        auto* next = window.findChild<QPushButton*>("macroCalendarNextButton");
        auto* previous = window.findChild<QPushButton*>("macroCalendarPreviousButton");
        auto* summary = window.findChild<QLabel*>("macroCalendarSummary");
        auto* table = window.findChild<QTableWidget*>("macroCalendarTable");
        QVERIFY(from && to && provider && geography && eventType && status);
        QVERIFY(apply && next && previous && summary && table);

        QCOMPARE(calls, 1);
        QCOMPARE(table->rowCount(), 1);
        QCOMPARE(table->item(0, 7)->text(), QStringLiteral("—"));
        QVERIFY(next->isEnabled());
        QVERIFY(!previous->isEnabled());

        provider->setText(QStringLiteral(" fixture "));
        geography->setText(QStringLiteral(" US "));
        eventType->setText(QStringLiteral(" inflation "));
        status->setCurrentIndex(status->findData(
            static_cast<int>(oqt::data::MacroEventStatus::Scheduled)));
        apply->click();
        QCOMPARE(calls, 2);
        QCOMPARE(lastRequest.providerId, QStringLiteral("fixture"));
        QCOMPARE(lastRequest.geography, QStringLiteral("US"));
        QCOMPARE(lastRequest.eventType, QStringLiteral("inflation"));
        QVERIFY(lastRequest.status.has_value());
        QCOMPARE(*lastRequest.status, oqt::data::MacroEventStatus::Scheduled);
        QVERIFY(lastRequest.fromUtc.timeSpec() == Qt::UTC);
        QVERIFY(lastRequest.toUtc.timeSpec() == Qt::UTC);

        next->click();
        QCOMPARE(calls, 3);
        QCOMPARE(lastRequest.offset, qint64(100));
        QVERIFY(!next->isEnabled());
        QVERIFY(previous->isEnabled());
        previous->click();
        QCOMPARE(calls, 4);
        QCOMPARE(lastRequest.offset, qint64(0));

        const int callsBeforeInvalidRange = calls;
        from->setDate(QDate(2026, 12, 20));
        to->setDate(QDate(2026, 12, 10));
        apply->click();
        QCOMPARE(calls, callsBeforeInvalidRange);
        QVERIFY(summary->text().contains(QStringLiteral("Invalid date range")));
        QVERIFY(!next->isEnabled());
        QVERIFY(!previous->isEnabled());

        from->setDate(QDate(2026, 12, 1));
        to->setDate(QDate(2026, 12, 31));
        failQuery = true;
        apply->click();
        QCOMPARE(calls, callsBeforeInvalidRange + 1);
        QVERIFY(summary->text().contains(QStringLiteral("fixture database failure")));
        QCOMPARE(window.findChild<QLabel*>("macroCalendarPageLabel")->text(),
                 QStringLiteral("Unavailable"));

        failQuery = false;
        eventType->setText(QStringLiteral("empty"));
        apply->click();
        QCOMPARE(table->rowCount(), 0);
        QVERIFY(summary->text().contains(QStringLiteral("No macro events match")));
    }

    void marketMovingAverageControlsRecalculateChartOverlays() {
        oqt::application::MarketExplorerQuery marketQuery(
            [](const QString&, const QString&, const QString&,
               const oqt::application::ExplorerQuerySpecification& specification,
               QString*) {
                oqt::data::CanonicalMarketSeries series;
                series.providerId = QStringLiteral("fixture");
                series.instrumentId = QStringLiteral("equity.fixture");
                series.interval = QStringLiteral("1d");
                for (int i = 0; i < 60; ++i) {
                    oqt::data::CanonicalMarketBar bar;
                    bar.timestamp = QDateTime::fromSecsSinceEpoch(i + 100, QTimeZone::UTC);
                    bar.open = 10.0 + i;
                    bar.high = 11.0 + i;
                    bar.low = 9.0 + i;
                    bar.close = 10.5 + i;
                    series.bars.append(bar);
                }
                return std::optional<oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>>(
                    oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>{
                        series, false, specification.offset, specification.pageSize});
            });
        oqt::application::EconomicDataExplorerQuery economicQuery(
            [](const QString&, const QString&,
               const oqt::application::ExplorerQuerySpecification& specification,
               QString*) {
                oqt::data::CanonicalDataset dataset;
                return std::optional<oqt::application::QueryPage<oqt::data::CanonicalDataset>>(
                    oqt::application::QueryPage<oqt::data::CanonicalDataset>{
                        dataset, false, specification.offset, specification.pageSize});
            });
        MainWindow window(&marketQuery, &economicQuery);
        auto* smaEnabled = window.findChild<QCheckBox*>(QStringLiteral("marketSmaEnabled"));
        auto* smaPeriod = window.findChild<QSpinBox*>(QStringLiteral("marketSmaPeriod"));
        auto* emaEnabled = window.findChild<QCheckBox*>(QStringLiteral("marketEmaEnabled"));
        auto* emaPeriod = window.findChild<QSpinBox*>(QStringLiteral("marketEmaPeriod"));
        auto* chartWidget = window.findChild<QWidget*>(QStringLiteral("marketChart"));
        QVERIFY(chartWidget);
        auto* chart = static_cast<oqt::app::ResearchChartWidget*>(chartWidget);
        QVERIFY(smaEnabled);
        QVERIFY(smaPeriod);
        QVERIFY(emaEnabled);
        QVERIFY(emaPeriod);
        QVERIFY(chart);
        QCOMPARE(smaPeriod->value(), 20);
        QCOMPARE(emaPeriod->value(), 50);

        window.findChild<QPushButton*>(QStringLiteral("loadMarketSeriesButton"))->click();
        QCOMPARE(chart->overlayCount(), qsizetype(0));
        smaEnabled->setChecked(true);
        QCOMPARE(chart->overlayCount(), qsizetype(1));
        smaPeriod->setValue(10);
        QCOMPARE(chart->overlayCount(), qsizetype(1));
        emaEnabled->setChecked(true);
        QCOMPARE(chart->overlayCount(), qsizetype(2));
        smaEnabled->setChecked(false);
        QCOMPARE(chart->overlayCount(), qsizetype(1));
        emaEnabled->setChecked(false);
        QCOMPARE(chart->overlayCount(), qsizetype(0));
    }

    void chartQueriesAreIndependentFromTablePaginationAndSorting() {
        QVector<oqt::application::ExplorerQuerySpecification> marketSpecifications;
        QVector<oqt::application::ExplorerQuerySpecification> economicSpecifications;
        oqt::application::MarketExplorerQuery marketQuery(
            [&marketSpecifications](const QString&, const QString&, const QString&,
                                    const oqt::application::ExplorerQuerySpecification& specification,
                                    QString*) {
                marketSpecifications.append(specification);
                oqt::data::CanonicalMarketSeries series;
                series.providerId = QStringLiteral("fixture");
                series.instrumentId = QStringLiteral("equity.fixture");
                series.interval = QStringLiteral("1d");
                oqt::data::CanonicalMarketBar bar;
                bar.timestamp = QDateTime(QDate(2026, 11, 30), QTime(0, 0), Qt::UTC);
                bar.open = 10.0;
                bar.high = 12.0;
                bar.low = 9.0;
                bar.close = 11.0;
                series.bars.append(bar);
                return std::optional<oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>>(
                    oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>{
                        series, true, specification.offset, specification.pageSize});
            });
        oqt::application::EconomicDataExplorerQuery economicQuery(
            [&economicSpecifications](const QString&, const QString&,
                                      const oqt::application::ExplorerQuerySpecification& specification,
                                      QString*) {
                economicSpecifications.append(specification);
                oqt::data::CanonicalDataset dataset;
                dataset.providerId = QStringLiteral("fixture");
                dataset.datasetId = QStringLiteral("fixture.dataset");
                oqt::data::CanonicalObservation observation;
                observation.seriesId = QStringLiteral("GDP");
                observation.period = QDate(2026, 10, 1);
                observation.value = 100.0;
                dataset.observations.append(observation);
                return std::optional<oqt::application::QueryPage<oqt::data::CanonicalDataset>>(
                    oqt::application::QueryPage<oqt::data::CanonicalDataset>{
                        dataset, true, specification.offset, specification.pageSize});
            });

        MainWindow window(&marketQuery, &economicQuery);
        QVERIFY(window.findChild<QDateEdit*>(QStringLiteral("marketChartFromDate")));
        QVERIFY(window.findChild<QDateEdit*>(QStringLiteral("marketChartToDate")));
        QVERIFY(window.findChild<QDateEdit*>(QStringLiteral("economicChartFromDate")));
        QVERIFY(window.findChild<QDateEdit*>(QStringLiteral("economicChartToDate")));
        auto* marketFrom = window.findChild<QDateEdit*>(QStringLiteral("marketChartFromDate"));
        auto* marketTo = window.findChild<QDateEdit*>(QStringLiteral("marketChartToDate"));
        auto* economicFrom = window.findChild<QDateEdit*>(QStringLiteral("economicChartFromDate"));
        auto* economicTo = window.findChild<QDateEdit*>(QStringLiteral("economicChartToDate"));
        marketFrom->setDate(QDate(2026, 11, 1));
        marketTo->setDate(QDate(2026, 11, 30));
        economicFrom->setDate(QDate(2026, 11, 1));
        economicTo->setDate(QDate(2026, 11, 30));

        window.findChild<QPushButton*>(QStringLiteral("loadMarketSeriesButton"))->click();
        QCOMPARE(marketSpecifications.size(), 2);
        QCOMPARE(marketSpecifications.at(0).pageSize, qsizetype(200));
        QCOMPARE(marketSpecifications.at(1).pageSize, qsizetype(5000));
        QCOMPARE(marketSpecifications.at(1).offset, qint64(0));
        QCOMPARE(marketSpecifications.at(1).sorting.size(), 1);
        QCOMPARE(marketSpecifications.at(1).sorting.first().field,
                 oqt::application::ExplorerField::Timestamp);
        QCOMPARE(marketSpecifications.at(1).sorting.first().direction,
                 oqt::application::SortDirection::Ascending);
        QCOMPARE(marketSpecifications.at(1).filters.size(), 2);
        QCOMPARE(marketSpecifications.at(1).filters.at(0).field,
                 oqt::application::ExplorerField::Timestamp);
        QCOMPARE(marketSpecifications.at(1).filters.at(0).operation,
                 oqt::application::FilterOperator::GreaterOrEqual);
        QCOMPARE(marketSpecifications.at(1).filters.at(1).operation,
                 oqt::application::FilterOperator::LessThan);
        QCOMPARE(marketSpecifications.at(1).filters.at(0).value,
                 QStringLiteral("2026-11-01T00:00:00.000Z"));
        QCOMPARE(marketSpecifications.at(1).filters.at(1).value,
                 QStringLiteral("2026-12-01T00:00:00.000Z"));

        window.findChild<QPushButton*>(QStringLiteral("marketTableNextButton"))->click();
        QCOMPARE(marketSpecifications.size(), 3);
        QCOMPARE(marketSpecifications.last().offset, qint64(200));
        window.findChild<QPushButton*>(QStringLiteral("marketChartApplyButton"))->click();
        QCOMPARE(marketSpecifications.size(), 4);
        QCOMPARE(marketSpecifications.last().pageSize, qsizetype(5000));
        QCOMPARE(marketSpecifications.last().offset, qint64(0));

        window.findChild<QPushButton*>(QStringLiteral("loadEconomicDatasetButton"))->click();
        QCOMPARE(economicSpecifications.size(), 2);
        QCOMPARE(economicSpecifications.at(0).pageSize, qsizetype(200));
        QCOMPARE(economicSpecifications.at(1).pageSize, qsizetype(5000));
        QCOMPARE(economicSpecifications.at(1).sorting.size(), 1);
        QCOMPARE(economicSpecifications.at(1).sorting.first().field,
                 oqt::application::ExplorerField::Period);
        QCOMPARE(economicSpecifications.at(1).sorting.first().direction,
                 oqt::application::SortDirection::Ascending);
        QCOMPARE(economicSpecifications.at(1).filters.size(), 2);
        QCOMPARE(economicSpecifications.at(1).filters.at(0).field,
                 oqt::application::ExplorerField::Period);
        QCOMPARE(economicSpecifications.at(1).filters.at(0).operation,
                 oqt::application::FilterOperator::GreaterOrEqual);
        QCOMPARE(economicSpecifications.at(1).filters.at(1).operation,
                 oqt::application::FilterOperator::LessOrEqual);
        QCOMPARE(economicSpecifications.at(1).filters.at(0).value,
                 QStringLiteral("2026-11-01"));
        QCOMPARE(economicSpecifications.at(1).filters.at(1).value,
                 QStringLiteral("2026-11-30"));

        window.findChild<QPushButton*>(QStringLiteral("economicTableNextButton"))->click();
        QCOMPARE(economicSpecifications.size(), 3);
        QCOMPARE(economicSpecifications.last().offset, qint64(200));
        window.findChild<QPushButton*>(QStringLiteral("economicChartApplyButton"))->click();
        QCOMPARE(economicSpecifications.size(), 4);
        QCOMPARE(economicSpecifications.last().pageSize, qsizetype(5000));
        QCOMPARE(economicSpecifications.last().offset, qint64(0));
    }

    void indicatorCatalogDrivesMarketChartPanes() {
        oqt::application::MarketExplorerQuery marketQuery(
            [](const QString&, const QString&, const QString&,
               const oqt::application::ExplorerQuerySpecification& specification,
               QString*) {
                oqt::data::CanonicalMarketSeries series;
                series.providerId = QStringLiteral("fixture");
                series.instrumentId = QStringLiteral("equity.fixture");
                series.interval = QStringLiteral("1d");
                for (int i = 0; i < 80; ++i) {
                    oqt::data::CanonicalMarketBar bar;
                    bar.timestamp = QDateTime::fromSecsSinceEpoch(1700000000 + i * 86400, QTimeZone::UTC);
                    bar.open = bar.high = bar.low = bar.close = 100.0 + i * 0.5 + (i % 4) * 0.2;
                    bar.volume = 1000.0 + i * 10.0;
                    series.bars.append(bar);
                }
                return std::optional<oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>>(
                    oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>{
                        series, false, specification.offset, specification.pageSize});
            });
        oqt::application::EconomicDataExplorerQuery economicQuery(
            [](const QString&, const QString&,
               const oqt::application::ExplorerQuerySpecification& specification,
               QString*) {
                oqt::data::CanonicalDataset dataset;
                return std::optional<oqt::application::QueryPage<oqt::data::CanonicalDataset>>(
                    oqt::application::QueryPage<oqt::data::CanonicalDataset>{
                        dataset, false, specification.offset, specification.pageSize});
            });
        MainWindow window(&marketQuery, &economicQuery);
        auto* panelWidget = window.findChild<QWidget*>(
            QStringLiteral("technicalIndicatorPanel"));
        auto* chartWidget = window.findChild<QWidget*>(QStringLiteral("marketChart"));
        QVERIFY(panelWidget && chartWidget);
        auto* panel = static_cast<oqt::app::TechnicalIndicatorPanel*>(panelWidget);
        auto* chart = static_cast<oqt::app::ResearchChartWidget*>(chartWidget);
        window.findChild<QPushButton*>(QStringLiteral("loadMarketSeriesButton"))->click();

        auto* selector = panel->findChild<QComboBox*>(QStringLiteral("technicalIndicatorSelector"));
        auto* add = panel->findChild<QPushButton*>(QStringLiteral("addTechnicalIndicatorButton"));
        QVERIFY(selector && add);
        selector->setCurrentIndex(selector->findData(QStringLiteral("rsi")));
        add->click();
        QCOMPARE(chart->indicatorPaneCount(), qsizetype(1));

        selector->setCurrentIndex(selector->findData(QStringLiteral("macd")));
        add->click();
        QCOMPARE(chart->indicatorPaneCount(), qsizetype(2));
    }

    void window_starts_in_ready_state() {
        MainWindow window;

        QVERIFY(window.statusBar() != nullptr);
        QCOMPARE(window.statusBar()->currentMessage(), QString("Ready"));
    }
};

QTEST_MAIN(MainWindowTest)

#include "tst_main_window.moc"
