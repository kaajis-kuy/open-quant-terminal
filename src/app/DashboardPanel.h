#pragma once

#include "application/CatalogQueries.h"
#include "application/DataExplorerQueries.h"
#include "application/WatchlistWorkspace.h"
#include "application/MarketOverviewQuery.h"

#include <QMap>
#include <QWidget>

class QComboBox;
class QFrame;
class QLabel;
class QTableWidget;
class QDockWidget;
class QHBoxLayout;
class QMainWindow;

namespace oqt::app {

/// Fincept-inspired, original OQT dashboard shell.
/// Tiles are populated exclusively from existing application read/use-case boundaries.
class DashboardPanel final : public QWidget {
public:
    DashboardPanel(oqt::application::MarketInstrumentCatalogQuery* marketCatalog,
                   oqt::application::MarketExplorerQuery* marketQuery,
                   oqt::application::WatchlistWorkspace* watchlists,
                   oqt::application::MarketOverviewQuery* marketOverview = nullptr,
                   QWidget* parent = nullptr);

    void refresh();

private:
    void buildUi();
    void buildTileMenu();
    void applyTileVisibility();
    void saveDockLayout();
    void setTileVisible(const QString& id, bool visible);
    void moveTile(const QString& id, int direction);
    void refreshMarketTile();
    void refreshOverviewTile();
    void refreshTickerBar(const QVector<oqt::data::MarketInstrumentCatalogEntry>& entries);
    void refreshWatchlistTile();
    void refreshAlertTile();
    void refreshChartTile();
    void loadSelectedChart();

    oqt::application::MarketInstrumentCatalogQuery* m_marketCatalog = nullptr;
    oqt::application::MarketExplorerQuery* m_marketQuery = nullptr;
    oqt::application::WatchlistWorkspace* m_watchlists = nullptr;
    oqt::application::MarketOverviewQuery* m_marketOverview = nullptr;

    QMainWindow* m_workspace = nullptr;
    QMap<QString, QDockWidget*> m_docks;
    bool m_layoutReady = false;
    bool m_applyingLayout = false;
    QWidget* m_tickerBar = nullptr;
    QHBoxLayout* m_tickerLayout = nullptr;
    QFrame* m_marketTile = nullptr;
    QFrame* m_chartTile = nullptr;
    QFrame* m_watchlistTile = nullptr;
    QFrame* m_alertTile = nullptr;
    QFrame* m_overviewTile = nullptr;
    QLabel* m_marketSummary = nullptr;
    QLabel* m_watchlistSummary = nullptr;
    QLabel* m_alertSummary = nullptr;
    QLabel* m_overviewSummary = nullptr;
    QLabel* m_sourceStatus = nullptr;
    QTableWidget* m_marketTable = nullptr;
    QTableWidget* m_watchlistTable = nullptr;
    QTableWidget* m_alertTable = nullptr;
    QTableWidget* m_overviewTable = nullptr;
    QComboBox* m_chartSeries = nullptr;
    QWidget* m_chartWidget = nullptr;
};

} // namespace oqt::app
