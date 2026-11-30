#include "app/DashboardPanel.h"

#include "app/ResearchChartWidget.h"
#include "core/data/WatchlistData.h"

#include <QComboBox>
#include <QDateTime>
#include <QFrame>
#include <QDockWidget>
#include <QHeaderView>
#include <QMainWindow>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QMap>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace oqt::app {
namespace {

QFrame* makeTile(QWidget* parent, const QString& title, const QString& objectName,
                 QVBoxLayout** bodyLayout) {
    auto* frame = new QFrame(parent);
    frame->setObjectName(objectName);
    frame->setFrameShape(QFrame::NoFrame);
    frame->setStyleSheet(QStringLiteral(
        "QFrame#%1 { background:#151b24; border:1px solid #2b3543; border-radius:5px; }"
        "QLabel[tileHeading=\"true\"] { color:#dce5ef; font-weight:600; }")
        .arg(objectName));
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(12, 10, 12, 12);
    layout->setSpacing(8);
    auto* heading = new QLabel(title, frame);
    heading->setProperty("tileHeading", true);
    layout->addWidget(heading);
    auto* body = new QVBoxLayout;
    body->setContentsMargins(0, 0, 0, 0);
    body->setSpacing(6);
    layout->addLayout(body, 1);
    *bodyLayout = body;
    return frame;
}

QTableWidget* makeCompactTable(QWidget* parent, const QStringList& columns,
                               const QString& name) {
    auto* table = new QTableWidget(parent);
    table->setObjectName(name);
    table->setColumnCount(columns.size());
    table->setHorizontalHeaderLabels(columns);
    table->verticalHeader()->hide();
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->setAlternatingRowColors(true);
    table->setShowGrid(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);
    table->setMinimumHeight(145);
    return table;
}

void put(QTableWidget* table, int row, int column, const QString& value) {
    auto* item = new QTableWidgetItem(value);
    item->setToolTip(value);
    table->setItem(row, column, item);
}

QString qualityName(oqt::data::DataStatus status) {
    using S = oqt::data::DataStatus;
    switch (status) {
    case S::Ok: return QStringLiteral("OK");
    case S::Partial: return QStringLiteral("PARTIAL");
    case S::Empty: return QStringLiteral("EMPTY");
    case S::Failed: return QStringLiteral("FAILED");
    }
    return QStringLiteral("UNKNOWN");
}

} // namespace

DashboardPanel::DashboardPanel(
    oqt::application::MarketInstrumentCatalogQuery* marketCatalog,
    oqt::application::MarketExplorerQuery* marketQuery,
    oqt::application::WatchlistWorkspace* watchlists,
    oqt::application::MarketOverviewQuery* marketOverview,
    QWidget* parent)
    : QWidget(parent),
      m_marketCatalog(marketCatalog),
      m_marketQuery(marketQuery),
      m_watchlists(watchlists),
      m_marketOverview(marketOverview) {
    setObjectName(QStringLiteral("dashboardPanel"));
    QSettings settings;
    const QStringList legacyIds{QStringLiteral("market"), QStringLiteral("chart"),
                                QStringLiteral("watchlists"), QStringLiteral("alerts")};
    if (settings.value(QStringLiteral("dashboard/layoutVersion"), 1).toInt() < 2) {
        QStringList visible = settings.value(QStringLiteral("dashboard/visibleTiles"), legacyIds).toStringList();
        if (!visible.contains(QStringLiteral("overview"))) visible.append(QStringLiteral("overview"));
        settings.setValue(QStringLiteral("dashboard/visibleTiles"), visible);
        QStringList order = settings.value(QStringLiteral("dashboard/tileOrder"), legacyIds).toStringList();
        if (!order.contains(QStringLiteral("overview"))) order.append(QStringLiteral("overview"));
        settings.setValue(QStringLiteral("dashboard/tileOrder"), order);
        settings.setValue(QStringLiteral("dashboard/layoutVersion"), 2);
    }
    const QByteArray savedState = settings.value(QStringLiteral("dashboard/dockState/v1")).toByteArray();
    buildUi();
    bool restored = false;
    if (!savedState.isEmpty()) {
        restored = m_workspace->restoreState(savedState, 1);
        if (!restored) {
            applyTileVisibility();
        } else {
            // restoreState also restores dock visibility. The explicit
            // visibility preference remains authoritative across restarts.
            const QStringList defaults{QStringLiteral("market"), QStringLiteral("chart"),
                                       QStringLiteral("watchlists"), QStringLiteral("alerts"), QStringLiteral("overview")};
            const QStringList visible = QSettings().value(
                QStringLiteral("dashboard/visibleTiles"), defaults).toStringList();
            m_applyingLayout = true;
            for (const auto& id : defaults) {
                if (auto* dock = m_docks.value(id, nullptr))
                    dock->setVisible(visible.contains(id));
            }
            m_applyingLayout = false;
        }
        const QByteArray geometry = QSettings().value(QStringLiteral("dashboard/dockGeometry/v1")).toByteArray();
        if (!geometry.isEmpty()) m_workspace->restoreGeometry(geometry);
    }
    m_layoutReady = true;
    if (savedState.isEmpty() || !restored) saveDockLayout();
    refresh();
}

void DashboardPanel::buildUi() {
    setStyleSheet(QStringLiteral(
        "QWidget#dashboardPanel { background:#0d1219; color:#cbd5e1; }"
        "QLabel { color:#cbd5e1; }"
        "QLabel#dashboardEyebrow { color:#8b9bad; font-size:10px; font-weight:600; }"
        "QLabel#dashboardValue { color:#e6edf5; font-size:20px; font-weight:700; }"
        "QPushButton { background:#202a37; color:#dce5ef; border:1px solid #354354;"
        " border-radius:3px; padding:5px 10px; }"
        "QPushButton:hover { background:#2b394a; }"
        "QTableWidget { background:#111821; alternate-background-color:#17212c;"
        " color:#cbd5e1; border:0; gridline-color:#253140; }"
        "QHeaderView::section { background:#202a37; color:#9fb0c3; border:0;"
        " padding:5px; font-size:10px; font-weight:600; }"
        "QComboBox { background:#111821; color:#dce5ef; border:1px solid #354354;"
        " padding:4px; }"));

    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(12, 10, 12, 12);
    root->setSpacing(9);

    auto* toolbar = new QHBoxLayout;
    auto* titleBox = new QVBoxLayout;
    auto* title = new QLabel(QStringLiteral("OPEN QUANT TERMINAL  /  DASHBOARD"), this);
    title->setStyleSheet(QStringLiteral("font-size:15px;font-weight:700;color:#e6edf5;"));
    auto* subtitle = new QLabel(QStringLiteral("LOCAL RESEARCH WORKSPACE  ·  PERSISTED DATA ONLY"), this);
    subtitle->setObjectName(QStringLiteral("dashboardEyebrow"));
    titleBox->addWidget(title);
    titleBox->addWidget(subtitle);
    toolbar->addLayout(titleBox);
    toolbar->addStretch(1);

    auto* tilesButton = new QPushButton(QStringLiteral("PANELS  ▾"), this);
    tilesButton->setObjectName(QStringLiteral("dashboardPanelsButton"));
    auto* tilesMenu = new QMenu(tilesButton);
    const QStringList ids{QStringLiteral("market"), QStringLiteral("chart"),
                          QStringLiteral("watchlists"), QStringLiteral("alerts"), QStringLiteral("overview")};
    const QStringList labels{QStringLiteral("Market Catalog"), QStringLiteral("Market Chart"),
                             QStringLiteral("Watchlists"), QStringLiteral("Local Alerts"), QStringLiteral("Market Overview")};
    const QStringList visible = QSettings().value(QStringLiteral("dashboard/visibleTiles"), ids).toStringList();
    for (int i = 0; i < ids.size(); ++i) {
        auto* action = tilesMenu->addAction(labels.at(i));
        action->setCheckable(true);
        action->setChecked(visible.contains(ids.at(i)));
        connect(action, &QAction::toggled, this, [this, id = ids.at(i)](bool checked) {
            setTileVisible(id, checked);
        });
    }
    tilesMenu->addSeparator();
    auto* earlierMenu = tilesMenu->addMenu(QStringLiteral("Move panel earlier"));
    auto* laterMenu = tilesMenu->addMenu(QStringLiteral("Move panel later"));
    for (int i = 0; i < ids.size(); ++i) {
        auto* earlier = earlierMenu->addAction(labels.at(i));
        auto* later = laterMenu->addAction(labels.at(i));
        connect(earlier, &QAction::triggered, this, [this, id = ids.at(i)] { moveTile(id, -1); });
        connect(later, &QAction::triggered, this, [this, id = ids.at(i)] { moveTile(id, 1); });
    }
    tilesButton->setMenu(tilesMenu);
    toolbar->addWidget(tilesButton);

    auto* resetButton = new QPushButton(QStringLiteral("RESET LAYOUT"), this);
    resetButton->setObjectName(QStringLiteral("dashboardResetLayout"));
    connect(resetButton, &QPushButton::clicked, this, [this] {
        QSettings settings;
        settings.remove(QStringLiteral("dashboard/dockState/v1"));
        settings.remove(QStringLiteral("dashboard/dockGeometry/v1"));
        settings.setValue(QStringLiteral("dashboard/layoutVersion"), 2);
        settings.setValue(QStringLiteral("dashboard/tileOrder"),
            QStringList{QStringLiteral("market"), QStringLiteral("chart"),
                        QStringLiteral("watchlists"), QStringLiteral("alerts"), QStringLiteral("overview")});
        settings.setValue(QStringLiteral("dashboard/visibleTiles"),
            QStringList{QStringLiteral("market"), QStringLiteral("chart"),
                        QStringLiteral("watchlists"), QStringLiteral("alerts"), QStringLiteral("overview")});
        applyTileVisibility();
        saveDockLayout();
    });
    toolbar->addWidget(resetButton);

    auto* refreshButton = new QPushButton(QStringLiteral("REFRESH"), this);
    connect(refreshButton, &QPushButton::clicked, this, &DashboardPanel::refresh);
    toolbar->addWidget(refreshButton);
    root->addLayout(toolbar);

    m_sourceStatus = new QLabel(QStringLiteral("SOURCE: LOCAL SQLITE  |  STATUS: WAITING"), this);
    m_sourceStatus->setObjectName(QStringLiteral("dashboardSourceStatus"));
    root->addWidget(m_sourceStatus);

    m_tickerBar = new QFrame(this);
    m_tickerBar->setObjectName(QStringLiteral("dashboardTickerBar"));
    m_tickerBar->setStyleSheet(QStringLiteral(
        "QFrame#dashboardTickerBar { background:#111821; border:1px solid #283444; border-radius:3px; }"));
    m_tickerLayout = new QHBoxLayout(m_tickerBar);
    m_tickerLayout->setContentsMargins(9, 5, 9, 5);
    m_tickerLayout->setSpacing(16);
    root->addWidget(m_tickerBar);

    m_workspace = new QMainWindow(this);
    m_workspace->setObjectName(QStringLiteral("dashboardDockHost"));
    m_workspace->setDockOptions(QMainWindow::AllowNestedDocks
                                | QMainWindow::AllowTabbedDocks
                                | QMainWindow::AnimatedDocks
                                | QMainWindow::GroupedDragging);
    m_workspace->setStyleSheet(QStringLiteral(
        "QMainWindow#dashboardDockHost { background:#0d1219; }"
        "QDockWidget { color:#dce5ef; font-weight:600; }"
        "QDockWidget::title { background:#202a37; padding:6px; border:1px solid #354354; }"));
    m_workspace->setCentralWidget(new QWidget(m_workspace));
    root->addWidget(m_workspace, 1);

    QVBoxLayout* body = nullptr;
    m_marketTile = makeTile(this, QStringLiteral("MARKET DATA  /  STORED SERIES"),
                            QStringLiteral("dashboardMarketTile"), &body);
    m_marketSummary = new QLabel(QStringLiteral("No local Market catalog loaded"), m_marketTile);
    m_marketSummary->setObjectName(QStringLiteral("dashboardEyebrow"));
    body->addWidget(m_marketSummary);
    m_marketTable = makeCompactTable(m_marketTile,
        {QStringLiteral("INSTRUMENT"), QStringLiteral("SOURCE"), QStringLiteral("INTERVAL"),
         QStringLiteral("BARS"), QStringLiteral("LATEST"), QStringLiteral("QUALITY")},
        QStringLiteral("dashboardMarketTable"));
    body->addWidget(m_marketTable, 1);

    m_chartTile = makeTile(this, QStringLiteral("MARKET CHART  /  LOCAL OHLCV"),
                           QStringLiteral("dashboardChartTile"), &body);
    m_chartSeries = new QComboBox(m_chartTile);
    m_chartSeries->setObjectName(QStringLiteral("dashboardChartSeries"));
    connect(m_chartSeries, &QComboBox::currentIndexChanged, this,
            [this](int) { loadSelectedChart(); });
    body->addWidget(m_chartSeries);
    auto* chart = new ResearchChartWidget(m_chartTile);
    chart->setObjectName(QStringLiteral("dashboardMarketChart"));
    chart->setMinimumHeight(230);
    m_chartWidget = chart;
    body->addWidget(chart, 1);

    m_watchlistTile = makeTile(this, QStringLiteral("WATCHLISTS  /  LOCAL COLLECTIONS"),
                               QStringLiteral("dashboardWatchlistTile"), &body);
    m_watchlistSummary = new QLabel(QStringLiteral("Watchlist module unavailable"), m_watchlistTile);
    m_watchlistSummary->setObjectName(QStringLiteral("dashboardEyebrow"));
    body->addWidget(m_watchlistSummary);
    m_watchlistTable = makeCompactTable(m_watchlistTile,
        {QStringLiteral("WATCHLIST"), QStringLiteral("INSTRUMENTS"), QStringLiteral("UPDATED")},
        QStringLiteral("dashboardWatchlistTable"));
    body->addWidget(m_watchlistTable, 1);

    m_alertTile = makeTile(this, QStringLiteral("LOCAL ALERTS  /  RULES"),
                           QStringLiteral("dashboardAlertTile"), &body);
    m_alertSummary = new QLabel(QStringLiteral("No local alert rules loaded"), m_alertTile);
    m_alertSummary->setObjectName(QStringLiteral("dashboardEyebrow"));
    body->addWidget(m_alertSummary);
    m_alertTable = makeCompactTable(m_alertTile,
        {QStringLiteral("INSTRUMENT"), QStringLiteral("SOURCE"), QStringLiteral("INTERVAL"),
         QStringLiteral("CONDITION"), QStringLiteral("STATE")},
        QStringLiteral("dashboardAlertTable"));
    body->addWidget(m_alertTable, 1);

    m_overviewTile = makeTile(this, QStringLiteral("MARKET OVERVIEW  /  PERSISTED DATA"),
                              QStringLiteral("dashboardOverviewTile"), &body);
    m_overviewSummary = new QLabel(QStringLiteral("No persisted market overview loaded"), m_overviewTile);
    m_overviewSummary->setObjectName(QStringLiteral("dashboardEyebrow"));
    body->addWidget(m_overviewSummary);
    m_overviewTable = makeCompactTable(m_overviewTile,
        {QStringLiteral("INSTRUMENT"), QStringLiteral("LAST CLOSE"), QStringLiteral("CHANGE"),
         QStringLiteral("SOURCE"), QStringLiteral("INTERVAL"), QStringLiteral("CANDLE UTC"),
         QStringLiteral("RETRIEVED UTC"), QStringLiteral("QUALITY")},
        QStringLiteral("dashboardOverviewTable"));
    body->addWidget(m_overviewTable, 1);

    const auto addDock = [this](const QString& id, const QString& title, QFrame* tile) {
        auto* dock = new QDockWidget(title, m_workspace);
        dock->setObjectName(QStringLiteral("dashboardDock_") + id);
        dock->setFeatures(QDockWidget::DockWidgetMovable
                          | QDockWidget::DockWidgetFloatable
                          | QDockWidget::DockWidgetClosable);
        dock->setAllowedAreas(Qt::AllDockWidgetAreas);
        dock->setWidget(tile);
        m_docks.insert(id, dock);
        m_workspace->addDockWidget(Qt::LeftDockWidgetArea, dock);
        connect(dock, &QDockWidget::visibilityChanged, this, [this, id](bool visible) {
            if (m_applyingLayout) return;
            QSettings settings;
            QStringList ids = settings.value(QStringLiteral("dashboard/visibleTiles"),
                QStringList{QStringLiteral("market"), QStringLiteral("chart"),
                            QStringLiteral("watchlists"), QStringLiteral("alerts"), QStringLiteral("overview")}).toStringList();
            if (visible && !ids.contains(id)) ids.append(id);
            if (!visible) ids.removeAll(id);
            settings.setValue(QStringLiteral("dashboard/visibleTiles"), ids);
            saveDockLayout();
        });
        connect(dock, &QDockWidget::dockLocationChanged, this, [this] { saveDockLayout(); });
        connect(dock, &QDockWidget::topLevelChanged, this, [this] { saveDockLayout(); });
        return dock;
    };
    auto* marketDock = addDock(QStringLiteral("market"), QStringLiteral("MARKET CATALOG"), m_marketTile);
    auto* chartDock = addDock(QStringLiteral("chart"), QStringLiteral("MARKET CHART"), m_chartTile);
    auto* watchlistDock = addDock(QStringLiteral("watchlists"), QStringLiteral("WATCHLISTS"), m_watchlistTile);
    auto* alertDock = addDock(QStringLiteral("alerts"), QStringLiteral("LOCAL ALERTS"), m_alertTile);
    auto* overviewDock = addDock(QStringLiteral("overview"), QStringLiteral("MARKET OVERVIEW"), m_overviewTile);
    m_workspace->splitDockWidget(marketDock, chartDock, Qt::Horizontal);
    m_workspace->splitDockWidget(marketDock, watchlistDock, Qt::Vertical);
    m_workspace->splitDockWidget(chartDock, alertDock, Qt::Vertical);
    m_workspace->splitDockWidget(watchlistDock, overviewDock, Qt::Vertical);
    applyTileVisibility();
}

void DashboardPanel::setTileVisible(const QString& id, bool visible) {
    auto* dock = m_docks.value(id, nullptr);
    if (!dock) return;
    dock->setVisible(visible);
    QSettings settings;
    QStringList ids = settings.value(QStringLiteral("dashboard/visibleTiles"),
        QStringList{QStringLiteral("market"), QStringLiteral("chart"),
                    QStringLiteral("watchlists"), QStringLiteral("alerts"), QStringLiteral("overview")}).toStringList();
    if (visible && !ids.contains(id)) ids.append(id);
    if (!visible) ids.removeAll(id);
    settings.setValue(QStringLiteral("dashboard/visibleTiles"), ids);
    saveDockLayout();
}

void DashboardPanel::moveTile(const QString& id, int direction) {
    QStringList order = QSettings().value(QStringLiteral("dashboard/tileOrder"),
        QStringList{QStringLiteral("market"), QStringLiteral("chart"),
                    QStringLiteral("watchlists"), QStringLiteral("alerts"), QStringLiteral("overview")}).toStringList();
    const int index = order.indexOf(id);
    const int target = index + direction;
    if (index < 0 || target < 0 || target >= order.size()) return;
    order.swapItemsAt(index, target);
    QSettings().setValue(QStringLiteral("dashboard/tileOrder"), order);
    applyTileVisibility();
    saveDockLayout();
}

void DashboardPanel::applyTileVisibility() {
    m_applyingLayout = true;
    const QStringList defaults{QStringLiteral("market"), QStringLiteral("chart"),
                               QStringLiteral("watchlists"), QStringLiteral("alerts"), QStringLiteral("overview")};
    const QStringList savedOrder = QSettings().value(QStringLiteral("dashboard/tileOrder"), defaults).toStringList();
    QStringList order;
    for (const auto& id : savedOrder)
        if (defaults.contains(id) && !order.contains(id)) order.append(id);
    for (const auto& id : defaults)
        if (!order.contains(id)) order.append(id);

    // Rebuild the documented 2x2 default arrangement. User docking changes
    // are restored from the versioned native QMainWindow state below.
    for (const auto& id : defaults) {
        auto* dock = m_docks.value(id, nullptr);
        if (dock) {
            dock->setFloating(false);
            m_workspace->removeDockWidget(dock);
        }
    }
    for (const auto& id : order) {
        auto* dock = m_docks.value(id, nullptr);
        if (dock) m_workspace->addDockWidget(Qt::LeftDockWidgetArea, dock);
    }
    if (m_docks.contains(QStringLiteral("market")) && m_docks.contains(QStringLiteral("chart")))
        m_workspace->splitDockWidget(m_docks.value(QStringLiteral("market")),
                                     m_docks.value(QStringLiteral("chart")), Qt::Horizontal);
    if (m_docks.contains(QStringLiteral("market")) && m_docks.contains(QStringLiteral("watchlists")))
        m_workspace->splitDockWidget(m_docks.value(QStringLiteral("market")),
                                     m_docks.value(QStringLiteral("watchlists")), Qt::Vertical);
    if (m_docks.contains(QStringLiteral("chart")) && m_docks.contains(QStringLiteral("alerts")))
        m_workspace->splitDockWidget(m_docks.value(QStringLiteral("chart")),
                                     m_docks.value(QStringLiteral("alerts")), Qt::Vertical);

    m_applyingLayout = false;
    const QStringList visible = QSettings().value(QStringLiteral("dashboard/visibleTiles"), defaults).toStringList();
    for (const auto& id : defaults) {
        if (auto* dock = m_docks.value(id, nullptr))
            dock->setVisible(visible.contains(id));
    }
}

void DashboardPanel::saveDockLayout() {
    if (!m_layoutReady || !m_workspace || m_docks.size() != 5) return;
    QSettings settings;
    settings.setValue(QStringLiteral("dashboard/layoutVersion"), 2);
    settings.setValue(QStringLiteral("dashboard/dockState/v1"), m_workspace->saveState(1));
    settings.setValue(QStringLiteral("dashboard/dockGeometry/v1"), m_workspace->saveGeometry());
}

void DashboardPanel::refresh() {
    refreshMarketTile();
    refreshOverviewTile();
    refreshWatchlistTile();
    refreshAlertTile();
    refreshChartTile();
    m_sourceStatus->setText(QStringLiteral("MARKET: %1  |  WATCHLISTS: %2  |  SOURCE: LOCAL SQLITE  |  NETWORK: NOT USED  |  REFRESH: MANUAL")
        .arg(m_marketCatalog && m_marketQuery ? QStringLiteral("READY") : QStringLiteral("UNAVAILABLE"))
        .arg(m_watchlists ? QStringLiteral("READY") : QStringLiteral("UNAVAILABLE")));
}

void DashboardPanel::refreshMarketTile() {
    m_marketTable->setRowCount(0);
    m_chartSeries->clear();
    if (!m_marketCatalog) {
        m_marketSummary->setText(QStringLiteral("Market module unavailable"));
        refreshTickerBar({});
        return;
    }
    QString error;
    const auto page = m_marketCatalog->execute({}, 100, 0, &error);
    if (!page) {
        m_marketSummary->setText(QStringLiteral("Catalog unavailable: %1").arg(error));
        refreshTickerBar({});
        return;
    }
    m_marketTable->setRowCount(page->entries.size());
    for (int row = 0; row < page->entries.size(); ++row) {
        const auto& entry = page->entries.at(row);
        put(m_marketTable, row, 0, entry.instrumentId);
        put(m_marketTable, row, 1, entry.providerId);
        put(m_marketTable, row, 2, entry.interval);
        put(m_marketTable, row, 3, QString::number(entry.candleCount));
        put(m_marketTable, row, 4, entry.latestCandleAt.isValid()
            ? entry.latestCandleAt.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm")) + QStringLiteral(" UTC")
            : QStringLiteral("—"));
        put(m_marketTable, row, 5, qualityName(entry.qualityStatus));
        m_chartSeries->addItem(QStringLiteral("%1  ·  %2  ·  %3")
            .arg(entry.instrumentId, entry.providerId, entry.interval),
            QStringList{entry.providerId, entry.instrumentId, entry.interval});
    }
    m_marketSummary->setText(QStringLiteral("%1 local series shown%2")
        .arg(page->entries.size())
        .arg(page->hasMore ? QStringLiteral("  ·  more available") : QString()));
    m_marketTable->resizeRowsToContents();
    refreshTickerBar(page->entries);
}


void DashboardPanel::refreshOverviewTile() {
    m_overviewTable->setRowCount(0);
    if (!m_marketCatalog || !m_marketOverview) {
        m_overviewSummary->setText(QStringLiteral("Market Overview unavailable"));
        return;
    }

    QString error;
    const auto catalog = m_marketCatalog->execute({}, 50, 0, &error);
    if (!catalog) {
        m_overviewSummary->setText(QStringLiteral("Local catalog unavailable: %1").arg(error));
        return;
    }
    const auto overview = m_marketOverview->execute(catalog->entries, 20, &error);
    if (!overview) {
        m_overviewSummary->setText(QStringLiteral("Overview query unavailable: %1").arg(error));
        return;
    }

    m_overviewTable->setRowCount(overview->instruments.size());
    for (int row = 0; row < overview->instruments.size(); ++row) {
        const auto& item = overview->instruments.at(row);
        const auto& entry = item.catalogEntry;
        const QString close = item.latestClose
            ? QString::number(*item.latestClose, 'g', 10) : QStringLiteral("—");
        const QString change = item.percentageChange
            ? QStringLiteral("%1%2%")
                .arg(*item.percentageChange >= 0.0 ? QStringLiteral("+") : QString())
                .arg(QString::number(*item.percentageChange, 'f', 2))
            : QStringLiteral("—");
        const QString candleAt = item.candleTimestamp.isValid()
            ? item.candleTimestamp.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm")) + QStringLiteral(" UTC")
            : QStringLiteral("—");
        const QString retrievedAt = entry.retrievedAt.isValid()
            ? entry.retrievedAt.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm")) + QStringLiteral(" UTC")
            : QStringLiteral("—");

        put(m_overviewTable, row, 0, entry.instrumentId);
        put(m_overviewTable, row, 1, close);
        put(m_overviewTable, row, 2, change);
        put(m_overviewTable, row, 3, entry.providerId);
        put(m_overviewTable, row, 4, entry.interval);
        put(m_overviewTable, row, 5, entry.currency.isEmpty() ? QStringLiteral("—") : entry.currency);
        put(m_overviewTable, row, 6, candleAt);
        put(m_overviewTable, row, 7, retrievedAt);
        put(m_overviewTable, row, 8, item.status);
        if (!item.changeUnavailableReason.isEmpty())
            m_overviewTable->item(row, 2)->setToolTip(item.changeUnavailableReason);
        if (!item.errorMessage.isEmpty())
            m_overviewTable->item(row, 8)->setToolTip(item.errorMessage);
        else
            m_overviewTable->item(row, 8)->setToolTip(
                QStringLiteral("Catalog quality: %1%2%3")
                    .arg(qualityName(entry.qualityStatus),
                         entry.isPartial ? QStringLiteral(" · partial") : QString(),
                         entry.sourceUrl.isEmpty() ? QString() : QStringLiteral(" · %1").arg(entry.sourceUrl)));
    }
    m_overviewTable->resizeRowsToContents();
    QString summary = QStringLiteral("%1 of %2 local series · persisted data only · NOT LIVE")
        .arg(overview->instruments.size()).arg(overview->totalAvailable);
    if (overview->truncated || catalog->hasMore)
        summary += QStringLiteral(" · bounded view; additional series may exist");
    m_overviewSummary->setText(summary);
}


void DashboardPanel::refreshTickerBar(
    const QVector<oqt::data::MarketInstrumentCatalogEntry>& entries) {
    while (auto* item = m_tickerLayout->takeAt(0)) {
        if (auto* widget = item->widget()) delete widget;
        delete item;
    }
    auto* heading = new QLabel(QStringLiteral("LOCAL TAPE"), m_tickerBar);
    heading->setStyleSheet(QStringLiteral("color:#8294a8;font-size:10px;font-weight:700;"));
    m_tickerLayout->addWidget(heading);

    if (!m_marketQuery || entries.isEmpty()) {
        auto* empty = new QLabel(QStringLiteral("No persisted market series available"), m_tickerBar);
        empty->setStyleSheet(QStringLiteral("color:#8294a8;"));
        m_tickerLayout->addWidget(empty, 1);
        return;
    }

    int shown = 0;
    for (const auto& entry : entries) {
        if (shown >= 5) break;
        if (entry.candleCount <= 0) continue;
        QString error;
        const qint64 offset = qMax<qint64>(0, entry.candleCount - 2);
        const auto model = m_marketQuery->execute(entry.providerId, entry.instrumentId,
                                                   entry.interval, &error, 2, offset);
        if (!model || model->series.bars.isEmpty()) continue;
        const auto& latest = model->series.bars.constLast();
        QString changeText = QStringLiteral("n/a");
        bool positive = true;
        if (model->series.bars.size() >= 2) {
            const double previous = model->series.bars.at(model->series.bars.size() - 2).close;
            if (previous != 0.0) {
                const double change = ((latest.close - previous) / previous) * 100.0;
                positive = change >= 0.0;
                changeText = QStringLiteral("%1%2%")
                    .arg(change >= 0.0 ? QStringLiteral("+") : QString())
                    .arg(QString::number(change, 'f', 2));
            }
        }
        auto* ticker = new QLabel(QStringLiteral("%1  %2  %3")
            .arg(entry.instrumentId)
            .arg(QString::number(latest.close, 'g', 8))
            .arg(changeText), m_tickerBar);
        ticker->setToolTip(QStringLiteral("%1 · %2 · %3 · stored %4 UTC")
            .arg(entry.providerId, entry.instrumentId, entry.interval,
                 latest.timestamp.toUTC().toString(Qt::ISODate)));
        ticker->setStyleSheet(QStringLiteral("color:%1;font-weight:600;")
            .arg(positive ? QStringLiteral("#39c68a") : QStringLiteral("#ed7777")));
        m_tickerLayout->addWidget(ticker);
        ++shown;
    }
    if (shown == 0) {
        auto* empty = new QLabel(QStringLiteral("No stored bars available"), m_tickerBar);
        empty->setStyleSheet(QStringLiteral("color:#8294a8;"));
        m_tickerLayout->addWidget(empty, 1);
    } else {
        m_tickerLayout->addStretch(1);
    }
}

void DashboardPanel::refreshWatchlistTile() {
    m_watchlistTable->setRowCount(0);
    if (!m_watchlists) {
        m_watchlistSummary->setText(QStringLiteral("Watchlist module unavailable"));
        return;
    }
    QString error;
    const auto lists = m_watchlists->loadWatchlists(&error);
    if (!error.isEmpty()) {
        m_watchlistSummary->setText(QStringLiteral("Watchlists unavailable: %1").arg(error));
        return;
    }
    m_watchlistTable->setRowCount(lists.size());
    for (int row = 0; row < lists.size(); ++row) {
        const auto& list = lists.at(row);
        const auto members = m_watchlists->loadWatchlistItems(list.id, &error);
        put(m_watchlistTable, row, 0, list.name);
        put(m_watchlistTable, row, 1, error.isEmpty() ? QString::number(members.size()) : QStringLiteral("—"));
        put(m_watchlistTable, row, 2, list.updatedAtUtc.isValid()
            ? list.updatedAtUtc.toUTC().toString(QStringLiteral("yyyy-MM-dd HH:mm")) + QStringLiteral(" UTC")
            : QStringLiteral("—"));
        if (!error.isEmpty()) error.clear();
    }
    m_watchlistSummary->setText(QStringLiteral("%1 local watchlists").arg(lists.size()));
}

void DashboardPanel::refreshAlertTile() {
    m_alertTable->setRowCount(0);
    if (!m_watchlists) {
        m_alertSummary->setText(QStringLiteral("Alert module unavailable"));
        return;
    }
    QString error;
    const auto rules = m_watchlists->loadAlertRules(&error);
    if (!error.isEmpty()) {
        m_alertSummary->setText(QStringLiteral("Alert rules unavailable: %1").arg(error));
        return;
    }
    m_alertTable->setRowCount(rules.size());
    for (int row = 0; row < rules.size(); ++row) {
        const auto& rule = rules.at(row);
        const QString condition = QStringLiteral("%1 %2")
            .arg(rule.direction == oqt::data::AlertDirection::CrossesAbove
                    ? QStringLiteral("CROSS ABOVE") : QStringLiteral("CROSS BELOW"))
            .arg(QString::number(rule.threshold, 'g', 10));
        put(m_alertTable, row, 0, rule.instrumentId);
        put(m_alertTable, row, 1, rule.providerId);
        put(m_alertTable, row, 2, rule.interval);
        put(m_alertTable, row, 3, condition);
        put(m_alertTable, row, 4, rule.enabled ? QStringLiteral("ENABLED") : QStringLiteral("DISABLED"));
    }
    m_alertSummary->setText(QStringLiteral("%1 local rules  ·  evaluation is explicit").arg(rules.size()));
}

void DashboardPanel::refreshChartTile() {
    if (m_chartSeries->count() == 0) {
        if (m_chartWidget) static_cast<ResearchChartWidget*>(m_chartWidget)->clearData();
        return;
    }
    loadSelectedChart();
}

void DashboardPanel::loadSelectedChart() {
    if (!m_marketQuery || !m_chartSeries || m_chartSeries->currentIndex() < 0) return;
    const QStringList key = m_chartSeries->currentData().toStringList();
    if (key.size() != 3) return;
    QString error;
    const auto model = m_marketQuery->execute(key.at(0), key.at(1), key.at(2),
                                               &error, 120, 0);
    auto* chart = static_cast<ResearchChartWidget*>(m_chartWidget);
    if (!chart) return;
    if (!model) {
        chart->clearData();
        return;
    }
    chart->setMarketBars(model->series.bars);
}

} // namespace oqt::app
