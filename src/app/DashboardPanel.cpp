#include "app/DashboardPanel.h"

#include "app/ResearchChartWidget.h"
#include "core/data/WatchlistData.h"

#include <QComboBox>
#include <QDateTime>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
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
    QWidget* parent)
    : QWidget(parent),
      m_marketCatalog(marketCatalog),
      m_marketQuery(marketQuery),
      m_watchlists(watchlists) {
    setObjectName(QStringLiteral("dashboardPanel"));
    buildUi();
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
    auto* tilesMenu = new QMenu(tilesButton);
    const QStringList ids{QStringLiteral("market"), QStringLiteral("chart"),
                          QStringLiteral("watchlists"), QStringLiteral("alerts")};
    const QStringList labels{QStringLiteral("Market Catalog"), QStringLiteral("Market Chart"),
                             QStringLiteral("Watchlists"), QStringLiteral("Local Alerts")};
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

    m_grid = new QGridLayout;
    m_grid->setContentsMargins(0, 0, 0, 0);
    m_grid->setHorizontalSpacing(9);
    m_grid->setVerticalSpacing(9);
    root->addLayout(m_grid, 1);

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

    m_grid->setColumnStretch(0, 1);
    m_grid->setColumnStretch(1, 1);
    applyTileVisibility();
}

void DashboardPanel::setTileVisible(const QString& id, bool visible) {
    QWidget* tile = nullptr;
    if (id == QStringLiteral("market")) tile = m_marketTile;
    else if (id == QStringLiteral("chart")) tile = m_chartTile;
    else if (id == QStringLiteral("watchlists")) tile = m_watchlistTile;
    else if (id == QStringLiteral("alerts")) tile = m_alertTile;
    if (!tile) return;
    tile->setVisible(visible);
    QStringList visibleIds = QSettings().value(QStringLiteral("dashboard/visibleTiles"),
        QStringList{QStringLiteral("market"), QStringLiteral("chart"),
                    QStringLiteral("watchlists"), QStringLiteral("alerts")}).toStringList();
    if (visible && !visibleIds.contains(id)) visibleIds.append(id);
    if (!visible) visibleIds.removeAll(id);
    QSettings().setValue(QStringLiteral("dashboard/visibleTiles"), visibleIds);
    applyTileVisibility();
}

void DashboardPanel::moveTile(const QString& id, int direction) {
    QStringList order = QSettings().value(QStringLiteral("dashboard/tileOrder"),
        QStringList{QStringLiteral("market"), QStringLiteral("chart"),
                    QStringLiteral("watchlists"), QStringLiteral("alerts")}).toStringList();
    const int index = order.indexOf(id);
    const int target = index + direction;
    if (index < 0 || target < 0 || target >= order.size()) return;
    order.swapItemsAt(index, target);
    QSettings().setValue(QStringLiteral("dashboard/tileOrder"), order);
    applyTileVisibility();
}

void DashboardPanel::applyTileVisibility() {
    const QStringList visible = QSettings().value(QStringLiteral("dashboard/visibleTiles"),
        QStringList{QStringLiteral("market"), QStringLiteral("chart"),
                    QStringLiteral("watchlists"), QStringLiteral("alerts")}).toStringList();
    const QStringList defaults{QStringLiteral("market"), QStringLiteral("chart"),
                               QStringLiteral("watchlists"), QStringLiteral("alerts")};
    const QStringList savedOrder = QSettings().value(QStringLiteral("dashboard/tileOrder"), defaults).toStringList();
    QStringList order;
    for (const auto& id : savedOrder)
        if (defaults.contains(id) && !order.contains(id)) order.append(id);
    for (const auto& id : defaults)
        if (!order.contains(id)) order.append(id);
    const QMap<QString, QFrame*> tiles{
        {QStringLiteral("market"), m_marketTile},
        {QStringLiteral("chart"), m_chartTile},
        {QStringLiteral("watchlists"), m_watchlistTile},
        {QStringLiteral("alerts"), m_alertTile}
    };
    for (auto* tile : tiles) {
        m_grid->removeWidget(tile);
        tile->hide();
    }
    int position = 0;
    for (const auto& id : order) {
        if (!tiles.contains(id) || !visible.contains(id)) continue;
        auto* tile = tiles.value(id);
        m_grid->addWidget(tile, position / 2, position % 2);
        tile->show();
        ++position;
    }
}

void DashboardPanel::refresh() {
    refreshMarketTile();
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
