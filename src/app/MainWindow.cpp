#include "app/MainWindow.h"
#include "app/ExplorerFilterPanel.h"

#include "application/DataExplorerQueries.h"
#include "application/ExplorerCsvExporter.h"
#include "application/CatalogQueries.h"
#include "application/RefreshTaskController.h"
#include "application/MacroCalendarQuery.h"

#include <QHeaderView>
#include <QAction>
#include <QMenu>
#include <QFileDialog>
#include <QSaveFile>
#include <QPainter>
#include <QPaintEvent>
#include <QMap>
#include <QPointF>
#include <QColor>
#include <QPolygonF>
#include <QSizePolicy>
#include <limits>
#include <utility>
#include <QComboBox>
#include <QDateEdit>
#include <QDate>
#include <QTimeZone>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QProgressBar>
#include <QUuid>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>
#include <QWidget>

namespace {

QString qualityText(oqt::data::DataStatus status) {
    switch (status) {
    case oqt::data::DataStatus::Ok: return QStringLiteral("OK");
    case oqt::data::DataStatus::Partial: return QStringLiteral("Partial");
    case oqt::data::DataStatus::Empty: return QStringLiteral("Empty");
    case oqt::data::DataStatus::Failed: return QStringLiteral("Failed");
    }
    return QStringLiteral("Unknown");
}

QTableWidget* makeTable(QWidget* parent, const QStringList& columns,
                          const QString& objectName) {
    auto* table = new QTableWidget(parent);
    table->setObjectName(objectName);
    table->setColumnCount(columns.size());
    table->setHorizontalHeaderLabels(columns);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    table->horizontalHeader()->setStretchLastSection(true);

    // Each Explorer table owns its own visibility menu and column state.
    auto* menu = new QMenu(table);
    menu->setObjectName(objectName + QStringLiteral("ColumnVisibilityMenu"));
    for (int column = 0; column < columns.size(); ++column) {
        auto* action = menu->addAction(columns.at(column));
        action->setObjectName(objectName + QStringLiteral("ColumnVisibleAction%1").arg(column));
        action->setCheckable(true);
        action->setChecked(true);
        QObject::connect(action, &QAction::toggled, table, [table, action, column](bool visible) {
            if (!visible) {
                int visibleCount = 0;
                for (int i = 0; i < table->columnCount(); ++i)
                    if (!table->isColumnHidden(i)) ++visibleCount;
                if (visibleCount <= 1) {
                    action->setChecked(true);
                    return;
                }
            }
            table->setColumnHidden(column, !visible);
        });
    }
    QObject::connect(menu, &QMenu::aboutToShow, table, [table, menu] {
        const auto actions = menu->actions();
        for (int column = 0; column < actions.size(); ++column)
            actions.at(column)->setChecked(!table->isColumnHidden(column));
    });
    auto* header = table->horizontalHeader();
    header->setContextMenuPolicy(Qt::CustomContextMenu);
    QObject::connect(header, &QHeaderView::customContextMenuRequested, menu,
                     [header, menu](const QPoint& position) {
        menu->exec(header->mapToGlobal(position));
    });
    return table;
}

void setCell(QTableWidget* table, int row, int column, const QString& value) {
    table->setItem(row, column, new QTableWidgetItem(value));
}

QString optionalNumber(const std::optional<double>& value) {
    return value ? QString::number(*value, 'g', 12) : QStringLiteral("—");
}

QString macroEventStatusText(oqt::data::MacroEventStatus status) {
    switch (status) {
    case oqt::data::MacroEventStatus::Scheduled: return QStringLiteral("Scheduled");
    case oqt::data::MacroEventStatus::Released: return QStringLiteral("Released");
    case oqt::data::MacroEventStatus::Cancelled: return QStringLiteral("Cancelled");
    case oqt::data::MacroEventStatus::Delayed: return QStringLiteral("Delayed");
    }
    return QStringLiteral("Unknown");
}

} // namespace


class OqtChartWidget final : public QWidget {
public:
    explicit OqtChartWidget(QWidget* parent = nullptr) : QWidget(parent) {
        setMinimumHeight(250);
        setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    }

    void setMarketBars(const QVector<oqt::data::CanonicalMarketBar>& bars) {
        m_mode = Mode::Market;
        m_bars = bars;
        m_observations.clear();
        update();
    }

    void setEconomicObservations(const QVector<oqt::data::CanonicalObservation>& observations) {
        m_mode = Mode::Economic;
        m_observations = observations;
        m_bars.clear();
        update();
    }

    void clearData() {
        m_bars.clear();
        m_observations.clear();
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.fillRect(rect(), palette().base());
        const QRectF area = QRectF(rect()).adjusted(54, 28, -18, -30);
        painter.setPen(palette().text().color());
        painter.drawText(QRectF(12, 5, width() - 24, 20),
                         Qt::AlignLeft | Qt::AlignVCenter,
                         m_mode == Mode::Market ? QStringLiteral("OHLCV · Candles and volume")
                                                : QStringLiteral("Economic observations · Time series"));

        if (m_mode == Mode::Market) paintMarket(painter, area);
        else paintEconomic(painter, area);
    }

private:
    enum class Mode { Market, Economic };
    Mode m_mode = Mode::Market;
    QVector<oqt::data::CanonicalMarketBar> m_bars;
    QVector<oqt::data::CanonicalObservation> m_observations;

    void drawGrid(QPainter& painter, const QRectF& area) const {
        painter.setPen(QPen(palette().mid().color(), 1, Qt::DotLine));
        for (int i = 0; i <= 4; ++i) {
            const qreal y = area.top() + area.height() * i / 4.0;
            painter.drawLine(QPointF(area.left(), y), QPointF(area.right(), y));
        }
    }

    void paintMarket(QPainter& painter, const QRectF& area) const {
        if (m_bars.isEmpty()) {
            painter.setPen(palette().mid().color());
            painter.drawText(area, Qt::AlignCenter, QStringLiteral("No market data loaded"));
            return;
        }
        double minPrice = std::numeric_limits<double>::max();
        double maxPrice = std::numeric_limits<double>::lowest();
        double maxVolume = 0.0;
        for (const auto& bar : m_bars) {
            minPrice = qMin(minPrice, bar.low);
            maxPrice = qMax(maxPrice, bar.high);
            if (bar.volume) maxVolume = qMax(maxVolume, *bar.volume);
        }
        if (qFuzzyCompare(minPrice, maxPrice)) { minPrice -= 1.0; maxPrice += 1.0; }
        const qreal volumeTop = area.top() + area.height() * 0.72;
        const QRectF priceArea(area.left(), area.top(), area.width(), volumeTop - area.top());
        drawGrid(painter, priceArea);
        const qreal step = priceArea.width() / qMax<qsizetype>(1, m_bars.size());
        const qreal candleWidth = qMax<qreal>(1.0, qMin<qreal>(12.0, step * 0.65));
        for (qsizetype i = 0; i < m_bars.size(); ++i) {
            const auto& bar = m_bars.at(i);
            const qreal x = priceArea.left() + (i + 0.5) * step;
            const auto y = [&](double value) {
                return priceArea.bottom() - (value - minPrice) / (maxPrice - minPrice) * priceArea.height();
            };
            const QColor candle = bar.close >= bar.open ? QColor(30, 160, 105) : QColor(210, 75, 75);
            painter.setPen(QPen(candle, 1.2));
            painter.drawLine(QPointF(x, y(bar.high)), QPointF(x, y(bar.low)));
            const qreal bodyTop = qMin(y(bar.open), y(bar.close));
            const qreal bodyHeight = qMax<qreal>(1.0, qAbs(y(bar.open) - y(bar.close)));
            painter.fillRect(QRectF(x - candleWidth / 2, bodyTop, candleWidth, bodyHeight), candle);
            if (bar.volume && maxVolume > 0.0) {
                const qreal h = (*bar.volume / maxVolume) * (area.bottom() - volumeTop - 3);
                painter.setPen(Qt::NoPen);
                painter.setBrush(candle);
                painter.drawRect(QRectF(x - candleWidth / 2, area.bottom() - h,
                                         candleWidth, h));
            }
        }
        painter.setPen(palette().text().color());
        painter.drawText(QRectF(4, priceArea.top(), 46, 16), Qt::AlignRight,
                         QString::number(maxPrice, 'g', 6));
        painter.drawText(QRectF(4, priceArea.bottom() - 16, 46, 16), Qt::AlignRight,
                         QString::number(minPrice, 'g', 6));
        painter.drawText(QRectF(area.left(), volumeTop, area.width(), 18),
                         Qt::AlignLeft, QStringLiteral("Volume"));
    }

    void paintEconomic(QPainter& painter, const QRectF& area) const {
        QMap<QString, QVector<QPointF>> series;
        double minValue = std::numeric_limits<double>::max();
        double maxValue = std::numeric_limits<double>::lowest();
        for (const auto& observation : m_observations) {
            if (!observation.value || !observation.period.isValid()) continue;
            series[observation.seriesId].append(
                QPointF(observation.period.toJulianDay(), *observation.value));
            minValue = qMin(minValue, *observation.value);
            maxValue = qMax(maxValue, *observation.value);
        }
        if (series.isEmpty()) {
            painter.setPen(palette().mid().color());
            painter.drawText(area, Qt::AlignCenter, QStringLiteral("No numeric economic observations loaded"));
            return;
        }
        if (qFuzzyCompare(minValue, maxValue)) { minValue -= 1.0; maxValue += 1.0; }
        qint64 minDate = std::numeric_limits<qint64>::max();
        qint64 maxDate = std::numeric_limits<qint64>::lowest();
        for (auto it = series.cbegin(); it != series.cend(); ++it) {
            for (const auto& point : it.value()) {
                minDate = qMin(minDate, static_cast<qint64>(point.x()));
                maxDate = qMax(maxDate, static_cast<qint64>(point.x()));
            }
        }
        if (minDate == maxDate) ++maxDate;
        drawGrid(painter, area);
        const QList<QColor> paletteColors = {QColor(40, 120, 210), QColor(30, 160, 105),
                                             QColor(210, 120, 45), QColor(160, 90, 190)};
        int colorIndex = 0;
        for (auto it = series.cbegin(); it != series.cend(); ++it, ++colorIndex) {
            const QColor color = paletteColors.at(colorIndex % paletteColors.size());
            painter.setPen(QPen(color, 2));
            QPolygonF line;
            for (const auto& point : it.value()) {
                const qreal x = area.left() + (point.x() - minDate) / qreal(maxDate - minDate) * area.width();
                const qreal y = area.bottom() - (point.y() - minValue) / (maxValue - minValue) * area.height();
                line << QPointF(x, y);
            }
            painter.drawPolyline(line);
            painter.drawText(QRectF(area.left() + 6, area.top() + 4 + (colorIndex * 17),
                                    area.width() - 12, 16), Qt::AlignLeft,
                             it.key().isEmpty() ? QStringLiteral("Series") : it.key());
        }
        painter.setPen(palette().text().color());
        painter.drawText(QRectF(4, area.top(), 46, 16), Qt::AlignRight,
                         QString::number(maxValue, 'g', 6));
        painter.drawText(QRectF(4, area.bottom() - 16, 46, 16), Qt::AlignRight,
                         QString::number(minValue, 'g', 6));
    }
};

MainWindow::MainWindow(QWidget* parent)
    : MainWindow(nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, parent) {
}

MainWindow::MainWindow(oqt::application::MarketExplorerQuery* marketQuery,
                       oqt::application::EconomicDataExplorerQuery* economicQuery,
                       QWidget* parent)
    : MainWindow(marketQuery, economicQuery, nullptr, nullptr, nullptr, nullptr, parent) {
}

MainWindow::MainWindow(oqt::application::MarketExplorerQuery* marketQuery,
                       oqt::application::EconomicDataExplorerQuery* economicQuery,
                       oqt::application::MarketInstrumentCatalogQuery* marketCatalog,
                       oqt::application::EconomicDatasetCatalogQuery* economicCatalog,
                       QWidget* parent)
    : MainWindow(marketQuery, economicQuery, marketCatalog, economicCatalog,
                 nullptr, nullptr, parent) {
}

MainWindow::MainWindow(oqt::application::MarketExplorerQuery* marketQuery,
                       oqt::application::EconomicDataExplorerQuery* economicQuery,
                       oqt::application::MarketInstrumentCatalogQuery* marketCatalog,
                       oqt::application::EconomicDatasetCatalogQuery* economicCatalog,
                       oqt::application::RefreshTaskController* refreshController,
                       QWidget* parent)
    : MainWindow(marketQuery, economicQuery, marketCatalog, economicCatalog,
                 refreshController, nullptr, parent) {
}

MainWindow::MainWindow(oqt::application::MarketExplorerQuery* marketQuery,
                       oqt::application::EconomicDataExplorerQuery* economicQuery,
                       oqt::application::MarketInstrumentCatalogQuery* marketCatalog,
                       oqt::application::EconomicDatasetCatalogQuery* economicCatalog,
                       oqt::application::RefreshTaskController* refreshController,
                       oqt::application::MacroCalendarQuery* macroCalendarQuery,
                       QWidget* parent)
    : QMainWindow(parent),
      m_marketQuery(marketQuery),
      m_economicQuery(economicQuery),
      m_marketCatalog(marketCatalog),
      m_economicCatalog(economicCatalog),
      m_refreshController(refreshController),
      m_macroCalendarQuery(macroCalendarQuery) {
    setObjectName("mainWindow");
    setWindowTitle("Open Quant Terminal");
    resize(1280, 800);

    auto* central = new QWidget(this);
    auto* rootLayout = new QVBoxLayout(central);

    auto* title = new QLabel("Open Quant Terminal", central);
    title->setObjectName("welcomeTitle");
    title->setAlignment(Qt::AlignLeft);

    auto* subtitle = new QLabel(
        "Quantitative research terminal — market and economic data workspace",
        central
    );
    subtitle->setObjectName("welcomeSubtitle");

    auto* taskLayout = new QHBoxLayout();
    m_refreshTaskLabel = new QLabel(QStringLiteral("No refresh task running"), central);
    m_refreshTaskLabel->setObjectName("refreshTaskStatus");
    m_refreshProgress = new QProgressBar(central);
    m_refreshProgress->setObjectName("refreshTaskProgress");
    m_refreshProgress->setRange(0, 1);
    m_refreshProgress->setValue(0);
    m_refreshProgress->setTextVisible(false);
    m_refreshProgress->setMaximumWidth(180);
    m_cancelRefreshButton = new QPushButton(QStringLiteral("Cancel refresh"), central);
    m_cancelRefreshButton->setObjectName("cancelRefreshButton");
    m_cancelRefreshButton->setEnabled(false);
    taskLayout->addWidget(m_refreshTaskLabel, 1);
    taskLayout->addWidget(m_refreshProgress);
    taskLayout->addWidget(m_cancelRefreshButton);
    rootLayout->addLayout(taskLayout);
    QObject::connect(m_cancelRefreshButton, &QPushButton::clicked, this, [this] {
        if (!m_marketRequestId.isEmpty() && m_refreshController) {
            m_marketCancelRequested = true;
            m_refreshController->cancelMarketRefresh();
        }
        if (!m_economicRequestId.isEmpty() && m_refreshController) {
            m_economicCancelRequested = true;
            m_refreshController->cancelEconomicRefresh();
        }
        updateRefreshTaskUi();
    });

    auto* tabs = new QTabWidget(central);
    tabs->setObjectName("workspaceTabs");

    // Market Explorer: application query only; no provider or SQLite access in UI.
    auto* marketPage = new QWidget(tabs);
    auto* marketLayout = new QVBoxLayout(marketPage);
    m_marketCatalogSelector = new QComboBox(marketPage);
    m_marketCatalogSelector->setObjectName("marketCatalogSelector");
    m_marketCatalogSelector->addItem(QStringLiteral("Select a stored instrument…"));
    m_marketCatalogSelector->setEnabled(m_marketCatalog != nullptr);
    marketLayout->addWidget(m_marketCatalogSelector);
    auto* marketCatalogNavigation = new QHBoxLayout();
    m_marketCatalogPrevious = new QPushButton(QStringLiteral("Previous"), marketPage);
    m_marketCatalogPrevious->setObjectName("marketCatalogPreviousButton");
    m_marketCatalogPageLabel = new QLabel(QStringLiteral("Page 1"), marketPage);
    m_marketCatalogPageLabel->setObjectName("marketCatalogPageLabel");
    m_marketCatalogNext = new QPushButton(QStringLiteral("Next"), marketPage);
    m_marketCatalogNext->setObjectName("marketCatalogNextButton");
    m_marketCatalogPrevious->setEnabled(false);
    m_marketCatalogNext->setEnabled(false);
    marketCatalogNavigation->addWidget(m_marketCatalogPrevious);
    marketCatalogNavigation->addWidget(m_marketCatalogPageLabel);
    marketCatalogNavigation->addWidget(m_marketCatalogNext);
    marketCatalogNavigation->addStretch(1);
    marketLayout->addLayout(marketCatalogNavigation);
    QObject::connect(m_marketCatalogPrevious, &QPushButton::clicked, this, [this] {
        loadMarketCatalogPage(qMax<qint64>(0, m_marketCatalogOffset - 500));
    });
    QObject::connect(m_marketCatalogNext, &QPushButton::clicked, this, [this] {
        loadMarketCatalogPage(m_marketCatalogOffset + 500);
    });
    QObject::connect(m_marketCatalogSelector, qOverload<int>(&QComboBox::activated),
                     this, [this](int index) { selectMarketCatalogEntry(index); });

    auto* marketInputs = new QHBoxLayout();
    m_marketProvider = new QLineEdit(QStringLiteral("yahoo_finance"), marketPage);
    m_marketProvider->setObjectName("marketProviderInput");
    m_marketProvider->setPlaceholderText("Provider ID");
    m_marketInstrument = new QLineEdit(QStringLiteral("AAPL"), marketPage);
    m_marketInstrument->setObjectName("marketInstrumentInput");
    m_marketInstrument->setPlaceholderText("Instrument ID");
    QObject::connect(m_marketInstrument, &QLineEdit::textEdited, this,
                     [this] { m_marketProviderSymbol.clear(); });
    m_marketInterval = new QLineEdit(QStringLiteral("1d"), marketPage);
    m_marketInterval->setObjectName("marketIntervalInput");
    m_marketInterval->setMaximumWidth(100);
    auto* marketLoad = new QPushButton(QStringLiteral("Load series"), marketPage);
    m_marketRefreshButton = new QPushButton(QStringLiteral("Refresh from Yahoo"), marketPage);
    m_marketRefreshButton->setObjectName("refreshMarketButton");
    m_marketRefreshButton->setEnabled(m_refreshController != nullptr && m_marketQuery != nullptr);
    marketLoad->setObjectName("loadMarketSeriesButton");
    marketLoad->setEnabled(m_marketQuery != nullptr);
    marketInputs->addWidget(m_marketProvider);
    marketInputs->addWidget(m_marketInstrument);
    marketInputs->addWidget(m_marketInterval);
    marketInputs->addWidget(marketLoad);
    marketInputs->addWidget(m_marketRefreshButton);
    marketLayout->addLayout(marketInputs);
    m_marketFilterPanel = new oqt::app::ExplorerFilterPanel(
        oqt::application::ExplorerDomain::Market, QStringLiteral("market"), marketPage);
    marketLayout->addWidget(m_marketFilterPanel);
    QObject::connect(m_marketFilterPanel->applyButton(), &QPushButton::clicked, this, [this] {
        m_marketTableOffset = 0;
        loadMarketTablePage(0);
    });
    m_marketSummary = new QLabel(
        m_marketQuery ? QStringLiteral("Enter the provider, instrument ID and interval for a stored series.")
                      : QStringLiteral("Market data module is unavailable."),
        marketPage);
    m_marketSummary->setObjectName("marketSummary");
    m_marketSummary->setWordWrap(true);
    marketLayout->addWidget(m_marketSummary);
    m_marketChart = new OqtChartWidget(marketPage);
    m_marketChart->setObjectName("marketChart");
    marketLayout->addWidget(m_marketChart);
    m_marketTable = makeTable(marketPage,
        {QStringLiteral("Timestamp (UTC)"), QStringLiteral("Open"), QStringLiteral("High"),
         QStringLiteral("Low"), QStringLiteral("Close"), QStringLiteral("Adj. Close"),
         QStringLiteral("Volume")}, QStringLiteral("marketDataTable"));
    auto* marketTableNavigation = new QHBoxLayout();
    m_marketTablePrevious = new QPushButton(QStringLiteral("Previous data"), marketPage);
    m_marketTablePrevious->setObjectName("marketTablePreviousButton");
    m_marketTablePageLabel = new QLabel(QStringLiteral("Rows 0–0"), marketPage);
    m_marketTablePageLabel->setObjectName("marketTablePageLabel");
    m_marketTableNext = new QPushButton(QStringLiteral("Next data"), marketPage);
    m_marketTableNext->setObjectName("marketTableNextButton");
    m_marketTablePrevious->setEnabled(false);
    m_marketTableNext->setEnabled(false);
    marketTableNavigation->addWidget(m_marketTablePrevious);
    marketTableNavigation->addWidget(m_marketTablePageLabel);
    marketTableNavigation->addWidget(m_marketTableNext);
    auto* marketExportButton = new QPushButton(QStringLiteral("Export CSV"), marketPage);
    marketExportButton->setObjectName("marketExportCsvButton");
    marketExportButton->setEnabled(false);
    marketTableNavigation->addWidget(marketExportButton);
    QObject::connect(marketExportButton, &QPushButton::clicked,
                     this, [this] { exportMarketCsv(); });
    marketTableNavigation->addStretch(1);
    marketLayout->addLayout(marketTableNavigation);
    marketLayout->addWidget(m_marketTable);
    QObject::connect(m_marketTablePrevious, &QPushButton::clicked, this, [this] {
        loadMarketTablePage(qMax<qint64>(0, m_marketTableOffset - kExplorerPageSize));
    });
    QObject::connect(m_marketTableNext, &QPushButton::clicked, this, [this] {
        loadMarketTablePage(m_marketTableOffset + kExplorerPageSize);
    });
    QObject::connect(m_marketProvider, &QLineEdit::textEdited, this, [this] {
        m_marketHasLoadedQuery = false;
        if (auto* button = findChild<QPushButton*>(QStringLiteral("marketExportCsvButton"))) button->setEnabled(false);
        m_marketTableOffset = 0;
        m_marketTablePrevious->setEnabled(false);
        m_marketTableNext->setEnabled(false);
    });
    QObject::connect(m_marketInstrument, &QLineEdit::textEdited, this, [this] {
        m_marketHasLoadedQuery = false;
        if (auto* button = findChild<QPushButton*>(QStringLiteral("marketExportCsvButton"))) button->setEnabled(false);
        m_marketTableOffset = 0;
        m_marketTablePrevious->setEnabled(false);
        m_marketTableNext->setEnabled(false);
        m_marketProviderSymbol.clear();
    });
    QObject::connect(m_marketInterval, &QLineEdit::textEdited, this, [this] {
        m_marketHasLoadedQuery = false;
        if (auto* button = findChild<QPushButton*>(QStringLiteral("marketExportCsvButton"))) button->setEnabled(false);
        m_marketTableOffset = 0;
        m_marketTablePrevious->setEnabled(false);
        m_marketTableNext->setEnabled(false);
    });
    QObject::connect(marketLoad, &QPushButton::clicked, this, [this] { loadMarketSeries(); });
    QObject::connect(m_marketRefreshButton, &QPushButton::clicked, this, [this] {
        if (!m_refreshController || !m_marketRequestId.isEmpty()) return;
        const QString providerSymbol = m_marketProviderSymbol.isEmpty()
            ? m_marketInstrument->text().trimmed() : m_marketProviderSymbol;
        const QString requestId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        if (!m_refreshController->startMarketRefresh(
                providerSymbol, m_marketInstrument->text().trimmed(),
                m_marketInterval->text().trimmed(), requestId)) {
            statusBar()->showMessage(QStringLiteral("Market refresh could not be started; check symbol and busy state"));
            return;
        }
        m_marketRequestId = requestId;
        m_marketCancelRequested = false;
        updateRefreshTaskUi();
    });
    tabs->addTab(marketPage, QStringLiteral("Market Explorer"));

    // Economic Explorer: FRED datasets already persisted by the ingestion pipeline.
    auto* economicPage = new QWidget(tabs);
    auto* economicLayout = new QVBoxLayout(economicPage);
    m_economicCatalogSelector = new QComboBox(economicPage);
    m_economicCatalogSelector->setObjectName("economicCatalogSelector");
    m_economicCatalogSelector->addItem(QStringLiteral("Select a stored dataset…"));
    m_economicCatalogSelector->setEnabled(m_economicCatalog != nullptr);
    economicLayout->addWidget(m_economicCatalogSelector);
    auto* economicCatalogNavigation = new QHBoxLayout();
    m_economicCatalogPrevious = new QPushButton(QStringLiteral("Previous"), economicPage);
    m_economicCatalogPrevious->setObjectName("economicCatalogPreviousButton");
    m_economicCatalogPageLabel = new QLabel(QStringLiteral("Page 1"), economicPage);
    m_economicCatalogPageLabel->setObjectName("economicCatalogPageLabel");
    m_economicCatalogNext = new QPushButton(QStringLiteral("Next"), economicPage);
    m_economicCatalogNext->setObjectName("economicCatalogNextButton");
    m_economicCatalogPrevious->setEnabled(false);
    m_economicCatalogNext->setEnabled(false);
    economicCatalogNavigation->addWidget(m_economicCatalogPrevious);
    economicCatalogNavigation->addWidget(m_economicCatalogPageLabel);
    economicCatalogNavigation->addWidget(m_economicCatalogNext);
    economicCatalogNavigation->addStretch(1);
    economicLayout->addLayout(economicCatalogNavigation);
    QObject::connect(m_economicCatalogPrevious, &QPushButton::clicked, this, [this] {
        loadEconomicCatalogPage(qMax<qint64>(0, m_economicCatalogOffset - 500));
    });
    QObject::connect(m_economicCatalogNext, &QPushButton::clicked, this, [this] {
        loadEconomicCatalogPage(m_economicCatalogOffset + 500);
    });
    QObject::connect(m_economicCatalogSelector, qOverload<int>(&QComboBox::activated),
                     this, [this](int index) { selectEconomicCatalogEntry(index); });

    auto* economicInputs = new QHBoxLayout();
    m_economicProvider = new QLineEdit(QStringLiteral("fred"), economicPage);
    m_economicProvider->setObjectName("economicProviderInput");
    m_economicProvider->setPlaceholderText("Provider ID");
    m_economicDataset = new QLineEdit(QStringLiteral("fred.gdp"), economicPage);
    m_economicDataset->setObjectName("economicDatasetInput");
    m_economicDataset->setPlaceholderText("Dataset ID");
    auto* economicLoad = new QPushButton(QStringLiteral("Load dataset"), economicPage);
    m_economicRefreshButton = new QPushButton(QStringLiteral("Refresh from FRED"), economicPage);
    m_economicRefreshButton->setObjectName("refreshEconomicButton");
    m_economicRefreshButton->setEnabled(m_refreshController != nullptr && m_economicQuery != nullptr);
    economicLoad->setObjectName("loadEconomicDatasetButton");
    economicLoad->setEnabled(m_economicQuery != nullptr);
    economicInputs->addWidget(m_economicProvider);
    economicInputs->addWidget(m_economicDataset);
    economicInputs->addWidget(economicLoad);
    economicInputs->addWidget(m_economicRefreshButton);
    economicLayout->addLayout(economicInputs);
    m_economicFilterPanel = new oqt::app::ExplorerFilterPanel(
        oqt::application::ExplorerDomain::Economic, QStringLiteral("economic"), economicPage);
    economicLayout->addWidget(m_economicFilterPanel);
    QObject::connect(m_economicFilterPanel->applyButton(), &QPushButton::clicked, this, [this] {
        m_economicTableOffset = 0;
        loadEconomicTablePage(0);
    });
    m_economicSummary = new QLabel(
        m_economicQuery ? QStringLiteral("Enter the provider and dataset ID for a stored economic dataset.")
                        : QStringLiteral("Economic data module is unavailable."),
        economicPage);
    m_economicSummary->setObjectName("economicSummary");
    m_economicSummary->setWordWrap(true);
    economicLayout->addWidget(m_economicSummary);
    m_economicChart = new OqtChartWidget(economicPage);
    m_economicChart->setObjectName("economicChart");
    economicLayout->addWidget(m_economicChart);
    m_economicTable = makeTable(economicPage,
        {QStringLiteral("Series"), QStringLiteral("Period"), QStringLiteral("Value"),
         QStringLiteral("Unit"), QStringLiteral("Frequency"), QStringLiteral("Geography")},
        QStringLiteral("economicDataTable"));
    auto* economicTableNavigation = new QHBoxLayout();
    m_economicTablePrevious = new QPushButton(QStringLiteral("Previous data"), economicPage);
    m_economicTablePrevious->setObjectName("economicTablePreviousButton");
    m_economicTablePageLabel = new QLabel(QStringLiteral("Rows 0–0"), economicPage);
    m_economicTablePageLabel->setObjectName("economicTablePageLabel");
    m_economicTableNext = new QPushButton(QStringLiteral("Next data"), economicPage);
    m_economicTableNext->setObjectName("economicTableNextButton");
    m_economicTablePrevious->setEnabled(false);
    m_economicTableNext->setEnabled(false);
    economicTableNavigation->addWidget(m_economicTablePrevious);
    economicTableNavigation->addWidget(m_economicTablePageLabel);
    economicTableNavigation->addWidget(m_economicTableNext);
    auto* economicExportButton = new QPushButton(QStringLiteral("Export CSV"), economicPage);
    economicExportButton->setObjectName("economicExportCsvButton");
    economicExportButton->setEnabled(false);
    economicTableNavigation->addWidget(economicExportButton);
    QObject::connect(economicExportButton, &QPushButton::clicked,
                     this, [this] { exportEconomicCsv(); });
    economicTableNavigation->addStretch(1);
    economicLayout->addLayout(economicTableNavigation);
    economicLayout->addWidget(m_economicTable);
    QObject::connect(m_economicTablePrevious, &QPushButton::clicked, this, [this] {
        loadEconomicTablePage(qMax<qint64>(0, m_economicTableOffset - kExplorerPageSize));
    });
    QObject::connect(m_economicTableNext, &QPushButton::clicked, this, [this] {
        loadEconomicTablePage(m_economicTableOffset + kExplorerPageSize);
    });
    QObject::connect(m_economicProvider, &QLineEdit::textEdited, this, [this] {
        m_economicHasLoadedQuery = false;
        if (auto* button = findChild<QPushButton*>(QStringLiteral("economicExportCsvButton"))) button->setEnabled(false);
        m_economicTableOffset = 0;
        m_economicTablePrevious->setEnabled(false);
        m_economicTableNext->setEnabled(false);
    });
    QObject::connect(m_economicDataset, &QLineEdit::textEdited, this, [this] {
        m_economicHasLoadedQuery = false;
        if (auto* button = findChild<QPushButton*>(QStringLiteral("economicExportCsvButton"))) button->setEnabled(false);
        m_economicTableOffset = 0;
        m_economicTablePrevious->setEnabled(false);
        m_economicTableNext->setEnabled(false);
    });
    QObject::connect(economicLoad, &QPushButton::clicked, this, [this] { loadEconomicDataset(); });
    QObject::connect(m_economicRefreshButton, &QPushButton::clicked, this, [this] {
        if (!m_refreshController || !m_economicRequestId.isEmpty()) return;
        const QString datasetId = m_economicDataset->text().trimmed();
        const QString requestId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        QString error;
        if (!m_refreshController->startEconomicRefresh(datasetId, requestId, &error)) {
            statusBar()->showMessage(QStringLiteral("Economic refresh could not start: %1").arg(error));
            m_refreshTaskLabel->setText(error);
            return;
        }
        m_economicRequestId = requestId;
        m_economicCancelRequested = false;
        updateRefreshTaskUi();
    });
    tabs->addTab(economicPage, QStringLiteral("Economic Data Explorer"));

    // Macro Calendar: read-only application query; no provider or SQLite access in UI.
    auto* calendarPage = new QWidget(tabs);
    auto* calendarLayout = new QVBoxLayout(calendarPage);
    auto* calendarFilters = new QHBoxLayout();
    m_macroCalendarFromDate = new QDateEdit(QDate::currentDate(), calendarPage);
    m_macroCalendarFromDate->setObjectName("macroCalendarFromDate");
    m_macroCalendarFromDate->setCalendarPopup(true);
    m_macroCalendarToDate = new QDateEdit(QDate::currentDate().addDays(30), calendarPage);
    m_macroCalendarToDate->setObjectName("macroCalendarToDate");
    m_macroCalendarToDate->setCalendarPopup(true);
    m_macroCalendarProvider = new QLineEdit(calendarPage);
    m_macroCalendarProvider->setObjectName("macroCalendarProviderFilter");
    m_macroCalendarProvider->setPlaceholderText("Provider");
    m_macroCalendarGeography = new QLineEdit(calendarPage);
    m_macroCalendarGeography->setObjectName("macroCalendarGeographyFilter");
    m_macroCalendarGeography->setPlaceholderText("Geography");
    m_macroCalendarEventType = new QLineEdit(calendarPage);
    m_macroCalendarEventType->setObjectName("macroCalendarEventTypeFilter");
    m_macroCalendarEventType->setPlaceholderText("Event type");
    m_macroCalendarStatusFilter = new QComboBox(calendarPage);
    m_macroCalendarStatusFilter->setObjectName("macroCalendarStatusFilter");
    m_macroCalendarStatusFilter->addItem(QStringLiteral("All statuses"), -1);
    m_macroCalendarStatusFilter->addItem(QStringLiteral("Scheduled"), 0);
    m_macroCalendarStatusFilter->addItem(QStringLiteral("Released"), 1);
    m_macroCalendarStatusFilter->addItem(QStringLiteral("Cancelled"), 2);
    m_macroCalendarStatusFilter->addItem(QStringLiteral("Delayed"), 3);
    auto* calendarApply = new QPushButton(QStringLiteral("Apply filters"), calendarPage);
    calendarApply->setObjectName("macroCalendarApplyButton");
    calendarFilters->addWidget(new QLabel(QStringLiteral("From"), calendarPage));
    calendarFilters->addWidget(m_macroCalendarFromDate);
    calendarFilters->addWidget(new QLabel(QStringLiteral("To"), calendarPage));
    calendarFilters->addWidget(m_macroCalendarToDate);
    calendarFilters->addWidget(m_macroCalendarProvider);
    calendarFilters->addWidget(m_macroCalendarGeography);
    calendarFilters->addWidget(m_macroCalendarEventType);
    calendarFilters->addWidget(m_macroCalendarStatusFilter);
    calendarFilters->addWidget(calendarApply);
    calendarLayout->addLayout(calendarFilters);

    m_macroCalendarSummary = new QLabel(
        m_macroCalendarQuery ? QStringLiteral("Loading macro events…")
                             : QStringLiteral("Macro calendar is unavailable."),
        calendarPage);
    m_macroCalendarSummary->setObjectName("macroCalendarSummary");
    m_macroCalendarSummary->setWordWrap(true);
    calendarLayout->addWidget(m_macroCalendarSummary);
    m_macroCalendarTable = makeTable(calendarPage,
        {QStringLiteral("Event"), QStringLiteral("Provider"), QStringLiteral("Geography"),
         QStringLiteral("Scheduled (local)"), QStringLiteral("Actual release"),
         QStringLiteral("Forecast"), QStringLiteral("Previous"), QStringLiteral("Actual"),
         QStringLiteral("Unit"), QStringLiteral("Status"), QStringLiteral("Revision")},
        QStringLiteral("macroCalendarTable"));
    calendarLayout->addWidget(m_macroCalendarTable, 1);
    auto* calendarNavigation = new QHBoxLayout();
    m_macroCalendarPrevious = new QPushButton(QStringLiteral("Previous"), calendarPage);
    m_macroCalendarPrevious->setObjectName("macroCalendarPreviousButton");
    m_macroCalendarPageLabel = new QLabel(QStringLiteral("Page 1"), calendarPage);
    m_macroCalendarPageLabel->setObjectName("macroCalendarPageLabel");
    m_macroCalendarNext = new QPushButton(QStringLiteral("Next"), calendarPage);
    m_macroCalendarNext->setObjectName("macroCalendarNextButton");
    m_macroCalendarPrevious->setEnabled(false);
    m_macroCalendarNext->setEnabled(false);
    calendarNavigation->addWidget(m_macroCalendarPrevious);
    calendarNavigation->addWidget(m_macroCalendarPageLabel);
    calendarNavigation->addWidget(m_macroCalendarNext);
    calendarNavigation->addStretch(1);
    calendarLayout->addLayout(calendarNavigation);
    QObject::connect(calendarApply, &QPushButton::clicked, this, [this] {
        loadMacroCalendarPage(0);
    });
    QObject::connect(m_macroCalendarPrevious, &QPushButton::clicked, this, [this] {
        loadMacroCalendarPage(qMax<qint64>(0, m_macroCalendarOffset - 100));
    });
    QObject::connect(m_macroCalendarNext, &QPushButton::clicked, this, [this] {
        loadMacroCalendarPage(m_macroCalendarOffset + 100);
    });
    tabs->addTab(calendarPage, QStringLiteral("Macro Calendar"));

    rootLayout->addWidget(title);
    rootLayout->addWidget(subtitle);
    rootLayout->addWidget(tabs, 1);
    setCentralWidget(central);
    statusBar()->showMessage("Ready");
    if (m_refreshController) {
        QObject::connect(m_refreshController,
                         &oqt::application::RefreshTaskController::marketRefreshFinished,
                         this, &MainWindow::handleMarketRefreshFinished);
        QObject::connect(m_refreshController,
                         &oqt::application::RefreshTaskController::economicRefreshFinished,
                         this, &MainWindow::handleEconomicRefreshFinished);
    }
    loadCatalogSelectors();
    if (m_macroCalendarQuery) loadMacroCalendarPage(0);
}



void MainWindow::loadMacroCalendarPage(qint64 offset) {
    if (!m_macroCalendarTable || !m_macroCalendarSummary) return;
    if (!m_macroCalendarQuery) {
        m_macroCalendarSummary->setText(QStringLiteral("Macro calendar is unavailable."));
        m_macroCalendarTable->setRowCount(0);
        m_macroCalendarPrevious->setEnabled(false);
        m_macroCalendarNext->setEnabled(false);
        return;
    }
    const QDate fromDate = m_macroCalendarFromDate->date();
    const QDate toDate = m_macroCalendarToDate->date();
    if (!fromDate.isValid() || !toDate.isValid() || fromDate > toDate) {
        m_macroCalendarSummary->setText(QStringLiteral("Invalid date range: start date must not be after end date."));
        m_macroCalendarTable->setRowCount(0);
        m_macroCalendarPrevious->setEnabled(false);
        m_macroCalendarNext->setEnabled(false);
        return;
    }

    oqt::application::MacroCalendarQuerySpecification specification;
    specification.fromUtc = QDateTime(fromDate, QTime(0, 0), Qt::UTC);
    specification.toUtc = QDateTime(toDate, QTime(23, 59, 59, 999), Qt::UTC);
    specification.providerId = m_macroCalendarProvider->text().trimmed();
    specification.geography = m_macroCalendarGeography->text().trimmed();
    specification.eventType = m_macroCalendarEventType->text().trimmed();
    const int status = m_macroCalendarStatusFilter->currentData().toInt();
    if (status >= 0)
        specification.status = static_cast<oqt::data::MacroEventStatus>(status);
    specification.pageSize = 100;
    specification.offset = offset;

    QString error;
    const auto page = m_macroCalendarQuery->execute(specification, &error);
    m_macroCalendarTable->setRowCount(0);
    if (!page) {
        m_macroCalendarSummary->setText(
            QStringLiteral("Macro calendar query failed: %1").arg(error));
        m_macroCalendarPrevious->setEnabled(false);
        m_macroCalendarNext->setEnabled(false);
        m_macroCalendarPageLabel->setText(QStringLiteral("Unavailable"));
        return;
    }

    m_macroCalendarOffset = page->offset;
    m_macroCalendarHasMore = page->hasMore;
    m_macroCalendarTable->setRowCount(static_cast<int>(page->events.size()));
    for (qsizetype i = 0; i < page->events.size(); ++i) {
        const auto& event = page->events.at(i);
        const QTimeZone zone(event.timeZoneId.toUtf8());
        const QDateTime scheduledLocal = zone.isValid()
            ? event.scheduledAt.toTimeZone(zone) : event.scheduledAt.toUTC();
        const QString scheduledText = scheduledLocal.toString(Qt::ISODateWithMs)
            + QStringLiteral(" [") + event.timeZoneId + QStringLiteral("]");
        setCell(m_macroCalendarTable, static_cast<int>(i), 0,
                event.eventType + QStringLiteral(" · ") + event.eventId);
        setCell(m_macroCalendarTable, static_cast<int>(i), 1, event.providerId);
        setCell(m_macroCalendarTable, static_cast<int>(i), 2, event.geography);
        setCell(m_macroCalendarTable, static_cast<int>(i), 3, scheduledText);
        setCell(m_macroCalendarTable, static_cast<int>(i), 4,
                event.actualReleaseAt.has_value()
                    ? event.actualReleaseAt->toUTC().toString(Qt::ISODateWithMs)
                    : QStringLiteral("—"));
        setCell(m_macroCalendarTable, static_cast<int>(i), 5, optionalNumber(event.forecastValue));
        setCell(m_macroCalendarTable, static_cast<int>(i), 6, optionalNumber(event.previousValue));
        setCell(m_macroCalendarTable, static_cast<int>(i), 7, optionalNumber(event.actualValue));
        setCell(m_macroCalendarTable, static_cast<int>(i), 8, event.unit);
        setCell(m_macroCalendarTable, static_cast<int>(i), 9, macroEventStatusText(event.status));
        setCell(m_macroCalendarTable, static_cast<int>(i), 10, event.revisionId);
        for (int column = 0; column < m_macroCalendarTable->columnCount(); ++column) {
            if (auto* cell = m_macroCalendarTable->item(static_cast<int>(i), column)) {
                cell->setToolTip(QStringLiteral("Source: %1\nRevision: %2\nRevised at: %3")
                    .arg(event.sourceUrl, event.revisionId,
                         event.revisedAt.toUTC().toString(Qt::ISODateWithMs)));
            }
        }
    }
    m_macroCalendarSummary->setText(page->events.isEmpty()
        ? QStringLiteral("No macro events match the selected range and filters.")
        : QStringLiteral("%1 macro event(s) · one effective revision per event · read-only")
              .arg(page->events.size()));
    m_macroCalendarPrevious->setEnabled(m_macroCalendarOffset > 0);
    m_macroCalendarNext->setEnabled(m_macroCalendarHasMore);
    m_macroCalendarPageLabel->setText(
        QStringLiteral("Page %1").arg(m_macroCalendarOffset / qMax<qsizetype>(1, page->pageSize) + 1));
}
\nvoid MainWindow::loadCatalogSelectors() {
    loadMarketCatalogPage(0);
    loadEconomicCatalogPage(0);
}

void MainWindow::loadMarketCatalogPage(qint64 offset) {
    if (!m_marketCatalog) return;
    QString error;
    const auto page = m_marketCatalog->execute({}, 500, offset, &error);
    m_marketCatalogSelector->clear();
    if (!page) {
        m_marketCatalogSelector->addItem(QStringLiteral("Instrument catalog unavailable"));
        m_marketCatalogSelector->setToolTip(error);
        m_marketCatalogSelector->setEnabled(false);
        m_marketCatalogPrevious->setEnabled(false);
        m_marketCatalogNext->setEnabled(false);
        m_marketCatalogPageLabel->setText(QStringLiteral("Unavailable"));
        return;
    }

    m_marketCatalogOffset = page->offset;
    m_marketCatalogHasMore = page->hasMore;
    m_marketCatalogSelector->addItem(
        page->entries.isEmpty() ? QStringLiteral("No stored instruments on this page")
                                : QStringLiteral("Select a stored instrument…"));
    for (const auto& entry : page->entries) {
        const QString label = QStringLiteral("%1 · %2 — %3 (%4 candles)")
            .arg(entry.providerSymbol, entry.interval, entry.providerId)
            .arg(entry.candleCount);
        m_marketCatalogSelector->addItem(label, QVariantList{
            entry.providerId, entry.instrumentId, entry.interval, entry.providerSymbol});
    }
    m_marketCatalogSelector->setEnabled(!page->entries.isEmpty());
    m_marketCatalogPrevious->setEnabled(m_marketCatalogOffset > 0);
    m_marketCatalogNext->setEnabled(m_marketCatalogHasMore);
    m_marketCatalogPageLabel->setText(
        QStringLiteral("Page %1").arg(m_marketCatalogOffset / page->pageSize + 1));
    m_marketCatalogSelector->setToolTip(
        QStringLiteral("%1 stored instruments on this page").arg(page->entries.size()));
}

void MainWindow::loadEconomicCatalogPage(qint64 offset) {
    if (!m_economicCatalog) return;
    QString error;
    const auto page = m_economicCatalog->execute({}, 500, offset, &error);
    m_economicCatalogSelector->clear();
    if (!page) {
        m_economicCatalogSelector->addItem(QStringLiteral("Dataset catalog unavailable"));
        m_economicCatalogSelector->setToolTip(error);
        m_economicCatalogSelector->setEnabled(false);
        m_economicCatalogPrevious->setEnabled(false);
        m_economicCatalogNext->setEnabled(false);
        m_economicCatalogPageLabel->setText(QStringLiteral("Unavailable"));
        return;
    }

    m_economicCatalogOffset = page->offset;
    m_economicCatalogHasMore = page->hasMore;
    m_economicCatalogSelector->addItem(
        page->entries.isEmpty() ? QStringLiteral("No stored datasets on this page")
                                : QStringLiteral("Select a stored dataset…"));
    for (const auto& entry : page->entries) {
        const QString label = QStringLiteral("%1 — %2 (%3 observations)")
            .arg(entry.datasetId, entry.providerId)
            .arg(entry.observationCount);
        m_economicCatalogSelector->addItem(label, QVariantList{
            entry.providerId, entry.datasetId});
    }
    m_economicCatalogSelector->setEnabled(!page->entries.isEmpty());
    m_economicCatalogPrevious->setEnabled(m_economicCatalogOffset > 0);
    m_economicCatalogNext->setEnabled(m_economicCatalogHasMore);
    m_economicCatalogPageLabel->setText(
        QStringLiteral("Page %1").arg(m_economicCatalogOffset / page->pageSize + 1));
    m_economicCatalogSelector->setToolTip(
        QStringLiteral("%1 stored datasets on this page").arg(page->entries.size()));
}

void MainWindow::selectMarketCatalogEntry(int index) {
    if (index <= 0 || !m_marketCatalogSelector) return;
    const QVariantList values = m_marketCatalogSelector->itemData(index).toList();
    if (values.size() < 3) return;
    m_marketProvider->setText(values.at(0).toString());
    m_marketInstrument->setText(values.at(1).toString());
    m_marketInterval->setText(values.at(2).toString());
    m_marketProviderSymbol = values.size() > 3 ? values.at(3).toString() : QString();
    m_marketTableOffset = 0;
    m_marketTablePrevious->setEnabled(false);
    m_marketTableNext->setEnabled(false);
    m_marketSummary->setText(QStringLiteral("Stored instrument selected. Load the series to inspect its data."));
}

void MainWindow::selectEconomicCatalogEntry(int index) {
    if (index <= 0 || !m_economicCatalogSelector) return;
    const QVariantList values = m_economicCatalogSelector->itemData(index).toList();
    if (values.size() != 2) return;
    m_economicProvider->setText(values.at(0).toString());
    m_economicDataset->setText(values.at(1).toString());
    m_economicTableOffset = 0;
    m_economicTablePrevious->setEnabled(false);
    m_economicTableNext->setEnabled(false);
    m_economicSummary->setText(QStringLiteral("Stored dataset selected. Load the dataset to inspect its observations."));
}

void MainWindow::updateRefreshTaskUi() {
    const bool marketActive = !m_marketRequestId.isEmpty();
    const bool economicActive = !m_economicRequestId.isEmpty();
    const bool active = marketActive || economicActive;
    m_refreshProgress->setRange(0, active ? 0 : 1);
    if (!active) m_refreshProgress->setValue(0);
    m_cancelRefreshButton->setEnabled(active);
    m_marketRefreshButton->setEnabled(m_refreshController && m_marketQuery && !marketActive);
    m_economicRefreshButton->setEnabled(m_refreshController && m_economicQuery && !economicActive);
    if (marketActive && economicActive) {
        m_refreshTaskLabel->setText(QStringLiteral("Market and economic refresh running…"));
    } else if (marketActive) {
        m_refreshTaskLabel->setText(m_marketCancelRequested
            ? QStringLiteral("Cancelling market refresh…")
            : QStringLiteral("Refreshing market data…"));
    } else if (economicActive) {
        m_refreshTaskLabel->setText(m_economicCancelRequested
            ? QStringLiteral("Cancelling economic refresh…")
            : QStringLiteral("Refreshing economic data…"));
    } else if (m_refreshTaskLabel->text().contains(QStringLiteral("running"))
               || m_refreshTaskLabel->text().contains(QStringLiteral("Cancelling"))
               || m_refreshTaskLabel->text().contains(QStringLiteral("Refreshing"))) {
        m_refreshTaskLabel->setText(QStringLiteral("No refresh task running"));
    }
}

void MainWindow::handleMarketRefreshFinished(
    const QString& requestId, bool persisted, const QString& errorMessage,
    const oqt::providers::AdapterResult& result) {
    Q_UNUSED(result);
    if (requestId != m_marketRequestId) return;
    const bool cancelled = m_marketCancelRequested;
    m_marketRequestId.clear();
    m_marketCancelRequested = false;
    if (persisted) {
        m_refreshTaskLabel->setText(QStringLiteral("Market refresh completed and persisted"));
        statusBar()->showMessage(QStringLiteral("Market refresh completed"));
        m_marketTableOffset = 0;
        loadMarketSeries();
        loadMarketCatalogPage(m_marketCatalogOffset);
    } else if (cancelled) {
        m_refreshTaskLabel->setText(QStringLiteral("Market refresh cancelled"));
        statusBar()->showMessage(QStringLiteral("Market refresh cancelled"));
    } else {
        const QString message = errorMessage.isEmpty()
            ? QStringLiteral("Market refresh failed; provider returned no persisted data")
            : errorMessage;
        m_refreshTaskLabel->setText(QStringLiteral("Market refresh failed: %1").arg(message));
        statusBar()->showMessage(QStringLiteral("Market refresh failed: %1").arg(message));
    }
    updateRefreshTaskUi();
}

void MainWindow::handleEconomicRefreshFinished(
    const QString& requestId, bool persisted, const QString& errorMessage,
    const oqt::providers::AdapterResult& result) {
    Q_UNUSED(result);
    if (requestId != m_economicRequestId) return;
    const bool cancelled = m_economicCancelRequested;
    m_economicRequestId.clear();
    m_economicCancelRequested = false;
    if (persisted) {
        m_refreshTaskLabel->setText(QStringLiteral("Economic refresh completed and persisted"));
        statusBar()->showMessage(QStringLiteral("Economic refresh completed"));
        m_economicTableOffset = 0;
        loadEconomicDataset();
        loadEconomicCatalogPage(m_economicCatalogOffset);
    } else if (cancelled) {
        m_refreshTaskLabel->setText(QStringLiteral("Economic refresh cancelled"));
        statusBar()->showMessage(QStringLiteral("Economic refresh cancelled"));
    } else {
        const QString message = errorMessage.isEmpty()
            ? QStringLiteral("Economic refresh failed; provider returned no persisted data")
            : errorMessage;
        m_refreshTaskLabel->setText(QStringLiteral("Economic refresh failed: %1").arg(message));
        statusBar()->showMessage(QStringLiteral("Economic refresh failed: %1").arg(message));
    }
    updateRefreshTaskUi();
}

void MainWindow::loadMarketSeries() {
    loadMarketTablePage(0);
}

void MainWindow::loadEconomicDataset() {
    loadEconomicTablePage(0);
}

void MainWindow::loadMarketTablePage(qint64 offset) {
    if (!m_marketQuery) return;
    QString error;
    if (offset == 0)
        m_marketActiveSpecification = m_marketFilterPanel->specification(kExplorerPageSize, 0);
    auto specification = m_marketActiveSpecification;
    specification.pageSize = kExplorerPageSize;
    specification.offset = offset;
    const auto result = m_marketQuery->execute(
        m_marketProvider->text(), m_marketInstrument->text(),
        m_marketInterval->text(), specification, &error);
    m_marketTable->setRowCount(0);
    if (!result) {
        m_marketHasLoadedQuery = false;
        if (auto* button = findChild<QPushButton*>(QStringLiteral("marketExportCsvButton"))) button->setEnabled(false);
        m_marketChart->clearData();
        m_marketSummary->setText(error);
        m_marketTableOffset = 0;
        m_marketTablePrevious->setEnabled(false);
        m_marketTableNext->setEnabled(false);
        m_marketTablePageLabel->setText(QStringLiteral("Unavailable"));
        statusBar()->showMessage(QStringLiteral("Market query failed: %1").arg(error));
        return;
    }

    m_marketTableOffset = offset;
    m_marketTableHasMore = result->hasMore;
    if (offset == 0) {
        m_marketActiveProvider = m_marketProvider->text().trimmed();
        m_marketActiveInstrument = m_marketInstrument->text().trimmed();
        m_marketActiveInterval = m_marketInterval->text().trimmed();
        m_marketHasLoadedQuery = true;
    }
    if (auto* button = findChild<QPushButton*>(QStringLiteral("marketExportCsvButton"))) button->setEnabled(m_marketHasLoadedQuery);
    const auto& series = result->series;
    m_marketChart->setMarketBars(series.bars);
    m_marketTable->setRowCount(static_cast<int>(series.bars.size()));
    for (qsizetype i = 0; i < series.bars.size(); ++i) {
        const auto& bar = series.bars.at(i);
        const int row = static_cast<int>(i);
        setCell(m_marketTable, row, 0, bar.timestamp.toUTC().toString(Qt::ISODateWithMs));
        setCell(m_marketTable, row, 1, QString::number(bar.open, 'g', 12));
        setCell(m_marketTable, row, 2, QString::number(bar.high, 'g', 12));
        setCell(m_marketTable, row, 3, QString::number(bar.low, 'g', 12));
        setCell(m_marketTable, row, 4, QString::number(bar.close, 'g', 12));
        setCell(m_marketTable, row, 5, optionalNumber(bar.adjustedClose));
        setCell(m_marketTable, row, 6, optionalNumber(bar.volume));
    }
    m_marketTablePrevious->setEnabled(offset > 0);
    m_marketTableNext->setEnabled(result->hasMore && !series.bars.isEmpty());
    const qint64 firstRow = series.bars.isEmpty() ? 0 : offset + 1;
    const qint64 lastRow = offset + series.bars.size();
    m_marketTablePageLabel->setText(series.bars.isEmpty()
        ? QStringLiteral("No rows")
        : QStringLiteral("Rows %1–%2").arg(firstRow).arg(lastRow));
    const QString retrieved = series.provenance.retrievedAt.isValid()
        ? series.provenance.retrievedAt.toUTC().toString(Qt::ISODateWithMs)
        : QStringLiteral("unknown");
    m_marketSummary->setText(
        QStringLiteral("%1 / %2 / %3 — %4 bars on this page; quality: %5; retrieved: %6; source: %7")
            .arg(series.providerId, series.instrumentId, series.interval)
            .arg(series.bars.size())
            .arg(qualityText(series.quality.status), retrieved, series.provenance.sourceUrl));
    statusBar()->showMessage(QStringLiteral("Market series page loaded"));
}

void MainWindow::loadEconomicTablePage(qint64 offset) {
    if (!m_economicQuery) return;
    QString error;
    if (offset == 0)
        m_economicActiveSpecification = m_economicFilterPanel->specification(kExplorerPageSize, 0);
    auto specification = m_economicActiveSpecification;
    specification.pageSize = kExplorerPageSize;
    specification.offset = offset;
    const auto result = m_economicQuery->execute(
        m_economicProvider->text(), m_economicDataset->text(),
        specification, &error);
    m_economicTable->setRowCount(0);
    if (!result) {
        m_economicHasLoadedQuery = false;
        if (auto* button = findChild<QPushButton*>(QStringLiteral("economicExportCsvButton"))) button->setEnabled(false);
        m_economicChart->clearData();
        m_economicSummary->setText(error);
        m_economicTableOffset = 0;
        m_economicTablePrevious->setEnabled(false);
        m_economicTableNext->setEnabled(false);
        m_economicTablePageLabel->setText(QStringLiteral("Unavailable"));
        statusBar()->showMessage(QStringLiteral("Economic query failed: %1").arg(error));
        return;
    }

    m_economicTableOffset = offset;
    m_economicTableHasMore = result->hasMore;
    if (offset == 0) {
        m_economicActiveProvider = m_economicProvider->text().trimmed();
        m_economicActiveDataset = m_economicDataset->text().trimmed();
        m_economicHasLoadedQuery = true;
    }
    if (auto* button = findChild<QPushButton*>(QStringLiteral("economicExportCsvButton"))) button->setEnabled(m_economicHasLoadedQuery);
    const auto& dataset = result->dataset;
    m_economicChart->setEconomicObservations(dataset.observations);
    m_economicTable->setRowCount(static_cast<int>(dataset.observations.size()));
    for (qsizetype i = 0; i < dataset.observations.size(); ++i) {
        const auto& observation = dataset.observations.at(i);
        const int row = static_cast<int>(i);
        setCell(m_economicTable, row, 0, observation.seriesId);
        setCell(m_economicTable, row, 1, observation.period.toString(Qt::ISODate));
        setCell(m_economicTable, row, 2, optionalNumber(observation.value));
        setCell(m_economicTable, row, 3, observation.unit);
        setCell(m_economicTable, row, 4, observation.frequency);
        setCell(m_economicTable, row, 5, observation.geography);
    }
    m_economicTablePrevious->setEnabled(offset > 0);
    m_economicTableNext->setEnabled(result->hasMore && !dataset.observations.isEmpty());
    const qint64 firstRow = dataset.observations.isEmpty() ? 0 : offset + 1;
    const qint64 lastRow = offset + dataset.observations.size();
    m_economicTablePageLabel->setText(dataset.observations.isEmpty()
        ? QStringLiteral("No rows")
        : QStringLiteral("Rows %1–%2").arg(firstRow).arg(lastRow));
    const QString retrieved = dataset.provenance.retrievedAt.isValid()
        ? dataset.provenance.retrievedAt.toUTC().toString(Qt::ISODateWithMs)
        : QStringLiteral("unknown");
    m_economicSummary->setText(
        QStringLiteral("%1 / %2 — %3 observations on this page; quality: %4; retrieved: %5; source: %6")
            .arg(dataset.providerId, dataset.datasetId)
            .arg(dataset.observations.size())
            .arg(qualityText(dataset.quality.status), retrieved, dataset.provenance.sourceUrl));
    statusBar()->showMessage(QStringLiteral("Economic dataset page loaded"));
}


void MainWindow::exportMarketCsv() {
    if (!m_marketQuery || !m_marketHasLoadedQuery) return;
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Export Market data"),
        QStringLiteral("market-export.csv"), QStringLiteral("CSV files (*.csv)"));
    if (path.isEmpty()) return;

    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly)) {
        statusBar()->showMessage(QStringLiteral("Market CSV export failed: %1").arg(output.errorString()));
        return;
    }
    QString error;
    const bool written = oqt::application::ExplorerCsvExporter::writeMarket(
        &output, m_marketActiveSpecification, m_marketActiveProvider,
        m_marketActiveInstrument, m_marketActiveInterval,
        [this](const oqt::application::ExplorerQuerySpecification& specification,
               QString* loaderError) {
            return m_marketQuery->execute(m_marketActiveProvider, m_marketActiveInstrument,
                                          m_marketActiveInterval, specification, loaderError);
        }, &error);
    if (!written) {
        output.cancelWriting();
        statusBar()->showMessage(QStringLiteral("Market CSV export failed: %1").arg(error));
        return;
    }
    if (!output.commit()) {
        statusBar()->showMessage(QStringLiteral("Market CSV export failed: %1").arg(output.errorString()));
        return;
    }
    statusBar()->showMessage(QStringLiteral("Market CSV exported successfully"));
}

void MainWindow::exportEconomicCsv() {
    if (!m_economicQuery || !m_economicHasLoadedQuery) return;
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("Export Economic data"),
        QStringLiteral("economic-export.csv"), QStringLiteral("CSV files (*.csv)"));
    if (path.isEmpty()) return;

    QSaveFile output(path);
    if (!output.open(QIODevice::WriteOnly)) {
        statusBar()->showMessage(QStringLiteral("Economic CSV export failed: %1").arg(output.errorString()));
        return;
    }
    QString error;
    const bool written = oqt::application::ExplorerCsvExporter::writeEconomic(
        &output, m_economicActiveSpecification, m_economicActiveProvider,
        m_economicActiveDataset,
        [this](const oqt::application::ExplorerQuerySpecification& specification,
               QString* loaderError) {
            return m_economicQuery->execute(m_economicActiveProvider, m_economicActiveDataset,
                                            specification, loaderError);
        }, &error);
    if (!written) {
        output.cancelWriting();
        statusBar()->showMessage(QStringLiteral("Economic CSV export failed: %1").arg(error));
        return;
    }
    if (!output.commit()) {
        statusBar()->showMessage(QStringLiteral("Economic CSV export failed: %1").arg(output.errorString()));
        return;
    }
    statusBar()->showMessage(QStringLiteral("Economic CSV exported successfully"));
}
