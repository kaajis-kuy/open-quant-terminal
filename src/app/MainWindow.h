#pragma once

#include <QMainWindow>

#include "application/ExplorerQuerySpecification.h"


namespace oqt::providers { struct AdapterResult; }

namespace oqt::application { class RefreshTaskController; class ProviderCatalog; class EconomicProviderCatalog; }

namespace oqt::application {
class MarketExplorerQuery;
class EconomicDataExplorerQuery;
class MarketInstrumentCatalogQuery;
class EconomicDatasetCatalogQuery;
class MacroCalendarQuery;
}

class QLabel;
class QLineEdit;
class QComboBox;
class QTableWidget;
class QPushButton;
class QProgressBar;
class QDateEdit;
class QCheckBox;
class QSpinBox;
namespace oqt::app { class ExplorerFilterPanel; class ResearchChartWidget; class TechnicalIndicatorPanel; }

class MainWindow final : public QMainWindow {
    Q_OBJECT

    static constexpr qsizetype kExplorerPageSize = 200;

public:
    explicit MainWindow(QWidget* parent = nullptr);
    void setProviderCatalogs(const oqt::application::ProviderCatalog* market,
                             const oqt::application::EconomicProviderCatalog* economic);
    MainWindow(oqt::application::MarketExplorerQuery* marketQuery,
               oqt::application::EconomicDataExplorerQuery* economicQuery,
               QWidget* parent = nullptr);
    MainWindow(oqt::application::MarketExplorerQuery* marketQuery,
               oqt::application::EconomicDataExplorerQuery* economicQuery,
               oqt::application::MarketInstrumentCatalogQuery* marketCatalog,
               oqt::application::EconomicDatasetCatalogQuery* economicCatalog,
               QWidget* parent = nullptr);
    MainWindow(oqt::application::MarketExplorerQuery* marketQuery,
               oqt::application::EconomicDataExplorerQuery* economicQuery,
               oqt::application::MarketInstrumentCatalogQuery* marketCatalog,
               oqt::application::EconomicDatasetCatalogQuery* economicCatalog,
               oqt::application::RefreshTaskController* refreshController,
               QWidget* parent = nullptr);
    MainWindow(oqt::application::MarketExplorerQuery* marketQuery,
               oqt::application::EconomicDataExplorerQuery* economicQuery,
               oqt::application::MarketInstrumentCatalogQuery* marketCatalog,
               oqt::application::EconomicDatasetCatalogQuery* economicCatalog,
               oqt::application::RefreshTaskController* refreshController,
               oqt::application::MacroCalendarQuery* macroCalendarQuery,
               QWidget* parent = nullptr);

private:
    void loadMarketSeries();
    void loadEconomicDataset();
    void loadMarketTablePage(qint64 offset);
    void loadEconomicTablePage(qint64 offset);
    void loadMarketChart();
    void loadEconomicChart();
    void loadMacroCalendarPage(qint64 offset);
    void exportMarketCsv();
    void exportEconomicCsv();
    void loadCatalogSelectors();
    void loadMarketCatalogPage(qint64 offset);
    void loadEconomicCatalogPage(qint64 offset);
    void selectMarketCatalogEntry(int index);
    void selectEconomicCatalogEntry(int index);
    void updateRefreshTaskUi();
    void handleMarketRefreshFinished(const QString& requestId, bool persisted,
                                     const QString& errorMessage,
                                     const oqt::providers::AdapterResult& result);
    void handleEconomicRefreshFinished(const QString& requestId, bool persisted,
                                       const QString& errorMessage,
                                       const oqt::providers::AdapterResult& result);

    oqt::application::MarketExplorerQuery* m_marketQuery = nullptr;
    oqt::application::EconomicDataExplorerQuery* m_economicQuery = nullptr;
    oqt::application::MarketInstrumentCatalogQuery* m_marketCatalog = nullptr;
    oqt::application::EconomicDatasetCatalogQuery* m_economicCatalog = nullptr;
    oqt::application::RefreshTaskController* m_refreshController = nullptr;
    oqt::application::MacroCalendarQuery* m_macroCalendarQuery = nullptr;
    QString m_marketRequestId;
    QString m_marketProviderSymbol;
    QString m_economicRequestId;
    bool m_marketCancelRequested = false;
    bool m_economicCancelRequested = false;
    QPushButton* m_marketRefreshButton = nullptr;
    QPushButton* m_economicRefreshButton = nullptr;
    QPushButton* m_cancelRefreshButton = nullptr;
    QProgressBar* m_refreshProgress = nullptr;
    QLabel* m_refreshTaskLabel = nullptr;

    QLineEdit* m_marketCatalogSearch = nullptr;
    QPushButton* m_marketCatalogSearchButton = nullptr;
    QPushButton* m_marketCatalogClearButton = nullptr;
    QLabel* m_marketCatalogDetails = nullptr;
    const oqt::application::ProviderCatalog* m_providerCatalog = nullptr;
    QComboBox* m_marketCatalogSelector = nullptr;
    QPushButton* m_marketCatalogPrevious = nullptr;
    QPushButton* m_marketCatalogNext = nullptr;
    QLabel* m_marketCatalogPageLabel = nullptr;
    qint64 m_marketCatalogOffset = 0;
    bool m_marketCatalogHasMore = false;
    QLineEdit* m_marketProvider = nullptr;
    QLineEdit* m_marketInstrument = nullptr;
    QLineEdit* m_marketInterval = nullptr;
    QTableWidget* m_marketTable = nullptr;
    QPushButton* m_marketTablePrevious = nullptr;
    QPushButton* m_marketTableNext = nullptr;
    QLabel* m_marketTablePageLabel = nullptr;
    qint64 m_marketTableOffset = 0;
    bool m_marketTableHasMore = false;
    QLabel* m_marketSummary = nullptr;
    QDateEdit* m_marketChartFromDate = nullptr;
    QDateEdit* m_marketChartToDate = nullptr;
    QCheckBox* m_marketSmaEnabled = nullptr;
    QSpinBox* m_marketSmaPeriod = nullptr;
    QCheckBox* m_marketEmaEnabled = nullptr;
    QSpinBox* m_marketEmaPeriod = nullptr;
    QPushButton* m_marketChartApply = nullptr;
    QLabel* m_marketChartStatus = nullptr;
    oqt::app::ResearchChartWidget* m_marketChart = nullptr;
    oqt::app::TechnicalIndicatorPanel* m_technicalIndicatorPanel = nullptr;
    oqt::app::ExplorerFilterPanel* m_marketFilterPanel = nullptr;
    oqt::application::ExplorerQuerySpecification m_marketActiveSpecification;
    QString m_marketActiveProvider;
    QString m_marketActiveInstrument;
    QString m_marketActiveInterval;
    bool m_marketHasLoadedQuery = false;

    QLineEdit* m_economicCatalogSearch = nullptr;
    QPushButton* m_economicCatalogSearchButton = nullptr;
    QPushButton* m_economicCatalogClearButton = nullptr;
    QLabel* m_economicCatalogDetails = nullptr;
    const oqt::application::EconomicProviderCatalog* m_economicProviderCatalog = nullptr;
    QComboBox* m_economicCatalogSelector = nullptr;
    QPushButton* m_economicCatalogPrevious = nullptr;
    QPushButton* m_economicCatalogNext = nullptr;
    QLabel* m_economicCatalogPageLabel = nullptr;
    qint64 m_economicCatalogOffset = 0;
    bool m_economicCatalogHasMore = false;
    QLineEdit* m_economicProvider = nullptr;
    QLineEdit* m_economicDataset = nullptr;
    QTableWidget* m_economicTable = nullptr;
    QPushButton* m_economicTablePrevious = nullptr;
    QPushButton* m_economicTableNext = nullptr;
    QLabel* m_economicTablePageLabel = nullptr;
    qint64 m_economicTableOffset = 0;
    bool m_economicTableHasMore = false;
    QLabel* m_economicSummary = nullptr;
    QDateEdit* m_economicChartFromDate = nullptr;
    QDateEdit* m_economicChartToDate = nullptr;
    QPushButton* m_economicChartApply = nullptr;
    QLabel* m_economicChartStatus = nullptr;
    oqt::app::ResearchChartWidget* m_economicChart = nullptr;
    oqt::app::ExplorerFilterPanel* m_economicFilterPanel = nullptr;
    oqt::application::ExplorerQuerySpecification m_economicActiveSpecification;
    QString m_economicActiveProvider;
    QString m_economicActiveDataset;
    bool m_economicHasLoadedQuery = false;

    QDateEdit* m_macroCalendarFromDate = nullptr;
    QDateEdit* m_macroCalendarToDate = nullptr;
    QLineEdit* m_macroCalendarProvider = nullptr;
    QLineEdit* m_macroCalendarGeography = nullptr;
    QLineEdit* m_macroCalendarEventType = nullptr;
    QComboBox* m_macroCalendarStatusFilter = nullptr;
    QLabel* m_macroCalendarSummary = nullptr;
    QTableWidget* m_macroCalendarTable = nullptr;
    QPushButton* m_macroCalendarPrevious = nullptr;
    QPushButton* m_macroCalendarNext = nullptr;
    QLabel* m_macroCalendarPageLabel = nullptr;
    qint64 m_macroCalendarOffset = 0;
    bool m_macroCalendarHasMore = false;
};
