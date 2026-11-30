#include "app/MainWindow.h"
#include "app/ExplorerFilterPanel.h"
#include "app/ResearchChartWidget.h"
#include "app/TechnicalIndicatorPanel.h"

#include "application/DataExplorerQueries.h"
#include "application/MarketMovingAverages.h"
#include "application/MarketTechnicalIndicators.h"
#include "application/ExplorerCsvExporter.h"
#include "application/CatalogQueries.h"
#include "application/RefreshTaskController.h"
#include "application/MacroCalendarQuery.h"
#include "application/ProviderCatalog.h"
#include "application/EconomicProviderCatalog.h"

#include <QHeaderView>
#include <QCheckBox>
#include <QSpinBox>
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
#include <QStringList>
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


QString marketAvailabilityText(oqt::application::ProviderAvailability value) {
    using A = oqt::application::ProviderAvailability;
    switch (value) {
    case A::Enabled: return QStringLiteral("Enabled");
    case A::Disabled: return QStringLiteral("Disabled");
    case A::RequiresConfiguration: return QStringLiteral("Requires configuration");
    case A::TermsReview: return QStringLiteral("Terms review required");
    }
    return QStringLiteral("Unknown");
}
QString marketAuthenticationText(oqt::application::ProviderAuthentication value) {
    using A = oqt::application::ProviderAuthentication;
    switch (value) {
    case A::None: return QStringLiteral("None");
    case A::ApiKey: return QStringLiteral("API key");
    case A::OAuth: return QStringLiteral("OAuth");
    case A::Session: return QStringLiteral("Session");
    }
    return QStringLiteral("Unknown");
}
QString economicAvailabilityText(oqt::application::EconomicProviderAvailability value) {
    using A = oqt::application::EconomicProviderAvailability;
    switch (value) {
    case A::Enabled: return QStringLiteral("Enabled");
    case A::Disabled: return QStringLiteral("Disabled");
    case A::RequiresConfiguration: return QStringLiteral("Requires configuration");
    case A::TermsReview: return QStringLiteral("Terms review required");
    }
    return QStringLiteral("Unknown");
}
QString economicAuthenticationText(oqt::application::EconomicProviderAuthentication value) {
    using A = oqt::application::EconomicProviderAuthentication;
    switch (value) {
    case A::None: return QStringLiteral("None");
    case A::ApiKey: return QStringLiteral("API key");
    case A::OAuth: return QStringLiteral("OAuth");
    }
    return QStringLiteral("Unknown");
}
QString marketCapabilityText(const oqt::application::ProviderDescriptor* descriptor) {
    if (!descriptor) return QStringLiteral("Provider capabilities: unknown (no application descriptor)");
    const auto& caps = descriptor->capabilities;
    return QStringList{
        QStringLiteral("Provider: %1").arg(descriptor->displayName),
        QStringLiteral("Availability: %1").arg(marketAvailabilityText(descriptor->availability)),
        QStringLiteral("Authentication: %1").arg(marketAuthenticationText(descriptor->authentication)),
        QStringLiteral("Operations: %1").arg(caps.operations.join(", ")),
        QStringLiteral("Asset classes: %1").arg(caps.assetClasses.join(", ")),
        QStringLiteral("Intervals: %1").arg(caps.intervals.join(", ")),
        QStringLiteral("Historical ranges: %1").arg(caps.supportsHistoricalRanges ? QStringLiteral("Yes") : QStringLiteral("No")),
        QStringLiteral("Attribution: %1").arg(descriptor->attribution.isEmpty() ? QStringLiteral("Not declared") : descriptor->attribution),
        QStringLiteral("Terms: %1").arg(descriptor->termsUrl.isEmpty() ? QStringLiteral("Not declared") : descriptor->termsUrl)
    }.join(QLatin1Char('\n'));
}
QString economicCapabilityText(const oqt::application::EconomicProviderDescriptor* descriptor) {
    if (!descriptor) return QStringLiteral("Provider capabilities: unknown (no application descriptor)");
    const auto& caps = descriptor->capabilities;
    return QStringList{
        QStringLiteral("Provider: %1").arg(descriptor->displayName),
        QStringLiteral("Availability: %1").arg(economicAvailabilityText(descriptor->availability)),
        QStringLiteral("Authentication: %1").arg(economicAuthenticationText(descriptor->authentication)),
        QStringLiteral("Operations: %1").arg(caps.operations.join(", ")),
        QStringLiteral("Frequencies: %1").arg(caps.frequencies.join(", ")),
        QStringLiteral("Date ranges: %1").arg(caps.supportsDateRanges ? QStringLiteral("Yes") : QStringLiteral("No")),
        QStringLiteral("Vintages: %1").arg(caps.supportsVintages ? QStringLiteral("Yes") : QStringLiteral("No")),
        QStringLiteral("Remote dataset discovery: %1").arg(caps.supportsDatasetDiscovery ? QStringLiteral("Declared") : QStringLiteral("Not supported")),
        QStringLiteral("Attribution: %1").arg(descriptor->attribution.isEmpty() ? QStringLiteral("Not declared") : descriptor->attribution),
        QStringLiteral("Terms: %1").arg(descriptor->termsUrl.isEmpty() ? QStringLiteral("Not declared") : descriptor->termsUrl)
    }.join(QLatin1Char('\n'));
}
} // namespace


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
    auto* marketCatalogSearchRow = new QHBoxLayout();
    m_marketCatalogSearch = new QLineEdit(marketPage);
    m_marketCatalogSearch->setObjectName("marketCatalogSearchInput");
    m_marketCatalogSearch->setPlaceholderText("Search stored instruments (provider, ID, symbol, interval)");
    m_marketCatalogSearchButton = new QPushButton(QStringLiteral("Search"), marketPage);
    m_marketCatalogSearchButton->setObjectName("marketCatalogSearchButton");
    m_marketCatalogClearButton = new QPushButton(QStringLiteral("Clear"), marketPage);
    m_marketCatalogClearButton->setObjectName("marketCatalogClearButton");
    m_marketCatalogSearch->setEnabled(m_marketCatalog != nullptr);
    m_marketCatalogSearchButton->setEnabled(m_marketCatalog != nullptr);
    m_marketCatalogClearButton->setEnabled(m_marketCatalog != nullptr);
    marketCatalogSearchRow->addWidget(m_marketCatalogSearch, 1);
    marketCatalogSearchRow->addWidget(m_marketCatalogSearchButton);
    marketCatalogSearchRow->addWidget(m_marketCatalogClearButton);
    marketLayout->addLayout(marketCatalogSearchRow);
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
    m_marketCatalogDetails = new QLabel(QStringLiteral("Select a stored instrument to inspect provenance and provider capabilities."), marketPage);
    m_marketCatalogDetails->setObjectName("marketCatalogDetails");
    m_marketCatalogDetails->setWordWrap(true);
    marketLayout->addWidget(m_marketCatalogDetails);
    const auto searchMarketCatalog = [this] { loadMarketCatalogPage(0); };
    QObject::connect(m_marketCatalogSearchButton, &QPushButton::clicked, this, searchMarketCatalog);
    QObject::connect(m_marketCatalogSearch, &QLineEdit::returnPressed, this, searchMarketCatalog);
    QObject::connect(m_marketCatalogClearButton, &QPushButton::clicked, this, [this] {
        m_marketCatalogSearch->clear();
        loadMarketCatalogPage(0);
    });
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
    m_marketChart = new oqt::app::ResearchChartWidget(marketPage);
    m_marketChart->setObjectName("marketChart");
    auto* marketChartControls = new QHBoxLayout();
    m_marketChartFromDate = new QDateEdit(QDate::currentDate().addYears(-1), marketPage);
    m_marketChartFromDate->setObjectName("marketChartFromDate");
    m_marketChartFromDate->setCalendarPopup(true);
    m_marketChartToDate = new QDateEdit(QDate::currentDate(), marketPage);
    m_marketChartToDate->setObjectName("marketChartToDate");
    m_marketChartToDate->setCalendarPopup(true);
    m_marketChartApply = new QPushButton(QStringLiteral("Apply chart range"), marketPage);
    m_marketChartApply->setObjectName("marketChartApplyButton");
    m_marketChartStatus = new QLabel(QStringLiteral("Chart range: last 1 year · up to 5,000 bars"), marketPage);
    m_marketChartStatus->setObjectName("marketChartStatus");
    marketChartControls->addWidget(new QLabel(QStringLiteral("From"), marketPage));
    marketChartControls->addWidget(m_marketChartFromDate);
    marketChartControls->addWidget(new QLabel(QStringLiteral("To"), marketPage));
    marketChartControls->addWidget(m_marketChartToDate);
    marketChartControls->addWidget(m_marketChartApply);
    m_marketSmaEnabled = new QCheckBox(QStringLiteral("SMA"), marketPage);
    m_marketSmaEnabled->setObjectName("marketSmaEnabled");
    m_marketSmaPeriod = new QSpinBox(marketPage);
    m_marketSmaPeriod->setObjectName("marketSmaPeriod");
    m_marketSmaPeriod->setRange(1, 5000);
    m_marketSmaPeriod->setValue(20);
    m_marketEmaEnabled = new QCheckBox(QStringLiteral("EMA"), marketPage);
    m_marketEmaEnabled->setObjectName("marketEmaEnabled");
    m_marketEmaPeriod = new QSpinBox(marketPage);
    m_marketEmaPeriod->setObjectName("marketEmaPeriod");
    m_marketEmaPeriod->setRange(1, 5000);
    m_marketEmaPeriod->setValue(50);
    marketChartControls->addWidget(m_marketSmaEnabled);
    marketChartControls->addWidget(m_marketSmaPeriod);
    marketChartControls->addWidget(m_marketEmaEnabled);
    marketChartControls->addWidget(m_marketEmaPeriod);
    marketChartControls->addWidget(m_marketChartStatus, 1);
    marketLayout->addLayout(marketChartControls);
    QObject::connect(m_marketChartApply, &QPushButton::clicked, this,
                     [this] { loadMarketChart(); });
    QObject::connect(m_marketSmaEnabled, &QCheckBox::toggled, this,
                     [this] { loadMarketChart(); });
    QObject::connect(m_marketEmaEnabled, &QCheckBox::toggled, this,
                     [this] { loadMarketChart(); });
    QObject::connect(m_marketSmaPeriod, QOverload<int>::of(&QSpinBox::valueChanged), this,
                     [this] { if (m_marketSmaEnabled->isChecked()) loadMarketChart(); });
    QObject::connect(m_marketEmaPeriod, QOverload<int>::of(&QSpinBox::valueChanged), this,
                     [this] { if (m_marketEmaEnabled->isChecked()) loadMarketChart(); });
    m_technicalIndicatorPanel = new oqt::app::TechnicalIndicatorPanel(marketPage);
    m_technicalIndicatorPanel->setObjectName(QStringLiteral("technicalIndicatorPanel"));
    m_technicalIndicatorPanel->setMaximumHeight(230);
    m_technicalIndicatorPanel->setConfigurationsChangedCallback(
        [this](const QVector<oqt::application::IndicatorInstanceConfig>&) {
            loadMarketChart();
        });
    marketLayout->addWidget(m_technicalIndicatorPanel);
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
    auto* economicCatalogSearchRow = new QHBoxLayout();
    m_economicCatalogSearch = new QLineEdit(economicPage);
    m_economicCatalogSearch->setObjectName("economicCatalogSearchInput");
    m_economicCatalogSearch->setPlaceholderText("Search stored datasets (provider or dataset ID)");
    m_economicCatalogSearchButton = new QPushButton(QStringLiteral("Search"), economicPage);
    m_economicCatalogSearchButton->setObjectName("economicCatalogSearchButton");
    m_economicCatalogClearButton = new QPushButton(QStringLiteral("Clear"), economicPage);
    m_economicCatalogClearButton->setObjectName("economicCatalogClearButton");
    m_economicCatalogSearch->setEnabled(m_economicCatalog != nullptr);
    m_economicCatalogSearchButton->setEnabled(m_economicCatalog != nullptr);
    m_economicCatalogClearButton->setEnabled(m_economicCatalog != nullptr);
    economicCatalogSearchRow->addWidget(m_economicCatalogSearch, 1);
    economicCatalogSearchRow->addWidget(m_economicCatalogSearchButton);
    economicCatalogSearchRow->addWidget(m_economicCatalogClearButton);
    economicLayout->addLayout(economicCatalogSearchRow);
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
    m_economicCatalogDetails = new QLabel(QStringLiteral("Select a stored dataset to inspect provenance and provider capabilities."), economicPage);
    m_economicCatalogDetails->setObjectName("economicCatalogDetails");
    m_economicCatalogDetails->setWordWrap(true);
    economicLayout->addWidget(m_economicCatalogDetails);
    const auto searchEconomicCatalog = [this] { loadEconomicCatalogPage(0); };
    QObject::connect(m_economicCatalogSearchButton, &QPushButton::clicked, this, searchEconomicCatalog);
    QObject::connect(m_economicCatalogSearch, &QLineEdit::returnPressed, this, searchEconomicCatalog);
    QObject::connect(m_economicCatalogClearButton, &QPushButton::clicked, this, [this] {
        m_economicCatalogSearch->clear();
        loadEconomicCatalogPage(0);
    });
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
    m_economicChart = new oqt::app::ResearchChartWidget(economicPage);
    m_economicChart->setObjectName("economicChart");
    auto* economicChartControls = new QHBoxLayout();
    m_economicChartFromDate = new QDateEdit(QDate::currentDate().addYears(-10), economicPage);
    m_economicChartFromDate->setObjectName("economicChartFromDate");
    m_economicChartFromDate->setCalendarPopup(true);
    m_economicChartToDate = new QDateEdit(QDate::currentDate(), economicPage);
    m_economicChartToDate->setObjectName("economicChartToDate");
    m_economicChartToDate->setCalendarPopup(true);
    m_economicChartApply = new QPushButton(QStringLiteral("Apply chart range"), economicPage);
    m_economicChartApply->setObjectName("economicChartApplyButton");
    m_economicChartStatus = new QLabel(QStringLiteral("Chart range: last 10 years · up to 5,000 observations"), economicPage);
    m_economicChartStatus->setObjectName("economicChartStatus");
    economicChartControls->addWidget(new QLabel(QStringLiteral("From"), economicPage));
    economicChartControls->addWidget(m_economicChartFromDate);
    economicChartControls->addWidget(new QLabel(QStringLiteral("To"), economicPage));
    economicChartControls->addWidget(m_economicChartToDate);
    economicChartControls->addWidget(m_economicChartApply);
    economicChartControls->addWidget(m_economicChartStatus, 1);
    economicLayout->addLayout(economicChartControls);
    QObject::connect(m_economicChartApply, &QPushButton::clicked, this,
                     [this] { loadEconomicChart(); });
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

void MainWindow::loadCatalogSelectors() {
    loadMarketCatalogPage(0);
    loadEconomicCatalogPage(0);
}

void MainWindow::loadMarketCatalogPage(qint64 offset) {
    if (!m_marketCatalog) return;
    QString error;
    const auto page = m_marketCatalog->execute(m_marketCatalogSearch->text(), 500, offset, &error);
    m_marketCatalogSelector->clear();
    if (!page) {
        m_marketCatalogSelector->addItem(QStringLiteral("Instrument catalog unavailable"));
        m_marketCatalogSelector->setToolTip(error);
        m_marketCatalogDetails->setText(QStringLiteral("Catalog unavailable: %1").arg(error));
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
        const QString retrieved = entry.retrievedAt.isValid()
            ? entry.retrievedAt.toUTC().toString(Qt::ISODateWithMs) : QStringLiteral("Unknown");
        const QString latest = entry.latestCandleAt.isValid()
            ? entry.latestCandleAt.toUTC().toString(Qt::ISODateWithMs) : QStringLiteral("Unknown");
        const QString metadata = QStringLiteral("Instrument: %1 | Currency: %2 | Candles: %3 | Latest candle: %4 | Retrieved: %5 | Quality: %6 | Partial: %7 | Truncated: %8 | Source: %9")
            .arg(entry.instrumentId)
            .arg(entry.currency.isEmpty() ? QStringLiteral("Unknown") : entry.currency)
            .arg(entry.candleCount).arg(latest).arg(retrieved).arg(qualityText(entry.qualityStatus))
            .arg(entry.isPartial ? QStringLiteral("Yes") : QStringLiteral("No"))
            .arg(entry.isTruncated ? QStringLiteral("Yes") : QStringLiteral("No"))
            .arg(entry.sourceUrl.isEmpty() ? QStringLiteral("Not declared") : entry.sourceUrl);
        const int itemIndex = m_marketCatalogSelector->count();
        m_marketCatalogSelector->addItem(label, QVariantList{
            entry.providerId, entry.instrumentId, entry.interval, entry.providerSymbol});
        m_marketCatalogSelector->setItemData(itemIndex, metadata, Qt::ToolTipRole);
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
    const auto page = m_economicCatalog->execute(m_economicCatalogSearch->text(), 500, offset, &error);
    m_economicCatalogSelector->clear();
    if (!page) {
        m_economicCatalogSelector->addItem(QStringLiteral("Dataset catalog unavailable"));
        m_economicCatalogSelector->setToolTip(error);
        m_economicCatalogDetails->setText(QStringLiteral("Catalog unavailable: %1").arg(error));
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
        const QString retrieved = entry.retrievedAt.isValid()
            ? entry.retrievedAt.toUTC().toString(Qt::ISODateWithMs) : QStringLiteral("Unknown");
        const QString periodRange = entry.earliestPeriod.isValid() && entry.latestPeriod.isValid()
            ? QStringLiteral("%1 – %2").arg(entry.earliestPeriod.toString(Qt::ISODate), entry.latestPeriod.toString(Qt::ISODate))
            : QStringLiteral("Unknown");
        const QString metadata = QStringLiteral("Schema: %1 | Observations: %2 | Period range: %3 | Retrieved: %4 | Quality: %5 | Partial: %6 | Truncated: %7 | Attribution ID: %8 | Source: %9")
            .arg(entry.schemaVersion.isEmpty() ? QStringLiteral("Unknown") : entry.schemaVersion)
            .arg(entry.observationCount).arg(periodRange).arg(retrieved).arg(qualityText(entry.qualityStatus))
            .arg(entry.isPartial ? QStringLiteral("Yes") : QStringLiteral("No"))
            .arg(entry.isTruncated ? QStringLiteral("Yes") : QStringLiteral("No"))
            .arg(entry.attributionId.isEmpty() ? QStringLiteral("Not declared") : entry.attributionId)
            .arg(entry.sourceUrl.isEmpty() ? QStringLiteral("Not declared") : entry.sourceUrl);
        const int itemIndex = m_economicCatalogSelector->count();
        m_economicCatalogSelector->addItem(label, QVariantList{entry.providerId, entry.datasetId});
        m_economicCatalogSelector->setItemData(itemIndex, metadata, Qt::ToolTipRole);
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
    const auto* descriptor = m_providerCatalog ? m_providerCatalog->provider(values.at(0).toString()) : nullptr;
    m_marketCatalogDetails->setText(m_marketCatalogSelector->itemData(index, Qt::ToolTipRole).toString()
        + QStringLiteral("\n") + marketCapabilityText(descriptor));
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
    const auto* descriptor = m_economicProviderCatalog
        ? m_economicProviderCatalog->provider(values.at(0).toString()) : nullptr;
    m_economicCatalogDetails->setText(m_economicCatalogSelector->itemData(index, Qt::ToolTipRole).toString()
        + QStringLiteral("\n") + economicCapabilityText(descriptor));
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


void MainWindow::setProviderCatalogs(
    const oqt::application::ProviderCatalog* market,
    const oqt::application::EconomicProviderCatalog* economic) {
    m_providerCatalog = market;
    m_economicProviderCatalog = economic;
}

void MainWindow::loadMarketSeries() {
    loadMarketTablePage(0);
    loadMarketChart();
}

void MainWindow::loadEconomicDataset() {
    loadEconomicTablePage(0);
    loadEconomicChart();
}

void MainWindow::loadMarketChart() {
    if (!m_marketQuery || !m_marketChart || !m_marketChartStatus) return;
    const QDate fromDate = m_marketChartFromDate->date();
    const QDate toDate = m_marketChartToDate->date();
    if (!fromDate.isValid() || !toDate.isValid() || fromDate > toDate) {
        m_marketChart->clearData();
        m_marketChartStatus->setText(QStringLiteral("Invalid chart range: start date must not be after end date."));
        return;
    }

    // Build a fresh chart query: table filters, sorting and pagination must not leak in.
    oqt::application::ExplorerQuerySpecification specification;
    specification.domain = oqt::application::ExplorerDomain::Market;
    specification.pageSize = 5000;
    specification.offset = 0;
    specification.sorting = {
        {oqt::application::ExplorerField::Timestamp,
         oqt::application::SortDirection::Ascending}
    };
    const QDate endExclusiveDate = toDate.addDays(1);
    if (!endExclusiveDate.isValid()) {
        m_marketChart->clearData();
        m_marketChartStatus->setText(QStringLiteral("Invalid chart range: end date is outside the supported calendar range."));
        return;
    }
    const QDateTime startUtc(fromDate, QTime(0, 0), Qt::UTC);
    const QDateTime endExclusiveUtc(endExclusiveDate, QTime(0, 0), Qt::UTC);
    specification.filters.append({
        oqt::application::ExplorerField::Timestamp,
        oqt::application::FilterOperator::GreaterOrEqual,
        startUtc.toString(Qt::ISODateWithMs)
    });
    specification.filters.append({
        oqt::application::ExplorerField::Timestamp,
        oqt::application::FilterOperator::LessThan,
        endExclusiveUtc.toString(Qt::ISODateWithMs)
    });

    QString error;
    const auto result = m_marketQuery->execute(
        m_marketProvider->text(), m_marketInstrument->text(),
        m_marketInterval->text(), specification, &error);
    if (!result) {
        m_marketChart->clearData();
        m_marketChartStatus->setText(QStringLiteral("Chart unavailable: %1").arg(error));
        return;
    }

    m_marketChart->setMarketBars(result->series.bars);
    QVector<oqt::application::IndicatorInstanceConfig> indicatorConfigs;
    if (m_marketSmaEnabled && m_marketSmaEnabled->isChecked()) {
        oqt::application::IndicatorInstanceConfig config;
        config.instanceId = QStringLiteral("legacy-sma-control");
        config.indicatorId = QStringLiteral("sma");
        config.parameters.insert(QStringLiteral("period"), m_marketSmaPeriod->value());
        indicatorConfigs.append(config);
    }
    if (m_marketEmaEnabled && m_marketEmaEnabled->isChecked()) {
        oqt::application::IndicatorInstanceConfig config;
        config.instanceId = QStringLiteral("legacy-ema-control");
        config.indicatorId = QStringLiteral("ema");
        config.parameters.insert(QStringLiteral("period"), m_marketEmaPeriod->value());
        indicatorConfigs.append(config);
    }
    if (m_technicalIndicatorPanel)
        indicatorConfigs += m_technicalIndicatorPanel->configurations();

    const auto indicatorResults = oqt::application::MarketTechnicalIndicators::calculateMany(
        result->series.bars, indicatorConfigs);
    QVector<oqt::application::IndicatorOutputSeries> priceSeries;
    QVector<oqt::application::IndicatorOutputSeries> volumeSeries;
    QVector<oqt::application::ChartPane> indicatorPanes;
    QStringList overlayNames;
    QStringList indicatorWarnings;
    for (const auto& indicatorResult : indicatorResults) {
        const auto definition = oqt::application::TechnicalIndicatorRegistry::find(
            indicatorResult.indicatorId);
        if (!definition) continue;
        if (indicatorResult.status == oqt::application::IndicatorResultStatus::InvalidParameters ||
            indicatorResult.status == oqt::application::IndicatorResultStatus::InvalidInput ||
            indicatorResult.status == oqt::application::IndicatorResultStatus::CalculationFailed) {
            indicatorWarnings.append(QStringLiteral("%1: %2")
                .arg(definition->name, indicatorResult.message));
            continue;
        }
        if (indicatorResult.status == oqt::application::IndicatorResultStatus::InsufficientHistory)
            indicatorWarnings.append(QStringLiteral("%1: insufficient history").arg(definition->name));
        if (definition->defaultPane == oqt::application::IndicatorPaneKind::Price) {
            for (const auto& output : indicatorResult.outputs) {
                priceSeries.append(output);
                overlayNames.append(output.label);
            }
        } else if (definition->defaultPane == oqt::application::IndicatorPaneKind::Volume) {
            for (const auto& output : indicatorResult.outputs) {
                volumeSeries.append(output);
                overlayNames.append(output.label);
            }
        } else {
            oqt::application::ChartPane pane;
            pane.id = indicatorResult.instanceId;
            pane.title = definition->name;
            pane.kind = definition->defaultPane;
            pane.scale = definition->scale;
            pane.visible = !m_technicalIndicatorPanel ||
                m_technicalIndicatorPanel->paneVisible(indicatorResult.instanceId);
            pane.series = indicatorResult.outputs;
            indicatorPanes.append(pane);
            overlayNames.append(definition->name);
        }
    }
    if (!m_marketChart->setPricePaneSeries(priceSeries) ||
        !m_marketChart->setVolumePaneSeries(volumeSeries) ||
        !m_marketChart->setIndicatorPanes(indicatorPanes)) {
        m_marketChart->clearData();
        m_marketChartStatus->setText(QStringLiteral("Indicator chart data rejected: timestamp alignment or pane contract invalid."));
        return;
    }
    const auto& series = result->series;
    const QString state = series.bars.isEmpty()
        ? QStringLiteral("Empty")
        : (result->hasMore || series.quality.isTruncated
            ? QStringLiteral("Truncated") : qualityText(series.quality.status));
    const QString first = series.bars.isEmpty() ? QStringLiteral("—")
        : series.bars.first().timestamp.toUTC().toString(Qt::ISODate);
    const QString last = series.bars.isEmpty() ? QStringLiteral("—")
        : series.bars.last().timestamp.toUTC().toString(Qt::ISODate);
    QString overlaySummary = overlayNames.isEmpty()
        ? QStringLiteral("no indicators")
        : overlayNames.join(QStringLiteral(", "));
    if (!indicatorWarnings.isEmpty())
        overlaySummary += QStringLiteral(" · warnings: ") + indicatorWarnings.join(QStringLiteral("; "));
    m_marketChartStatus->setText(
        QStringLiteral("%1 · %2 bars · %3 → %4 · %5 · retrieved: %6 · source: %7")
            .arg(state).arg(series.bars.size()).arg(first, last, overlaySummary,
                series.provenance.retrievedAt.isValid()
                    ? series.provenance.retrievedAt.toUTC().toString(Qt::ISODate)
                    : QStringLiteral("unknown"),
                series.provenance.sourceUrl.isEmpty()
                    ? QStringLiteral("not declared") : series.provenance.sourceUrl));
}

void MainWindow::loadEconomicChart() {
    if (!m_economicQuery || !m_economicChart || !m_economicChartStatus) return;
    const QDate fromDate = m_economicChartFromDate->date();
    const QDate toDate = m_economicChartToDate->date();
    if (!fromDate.isValid() || !toDate.isValid() || fromDate > toDate) {
        m_economicChart->clearData();
        m_economicChartStatus->setText(QStringLiteral("Invalid chart range: start date must not be after end date."));
        return;
    }

    // Build a fresh chart query: table filters, sorting and pagination must not leak in.
    oqt::application::ExplorerQuerySpecification specification;
    specification.domain = oqt::application::ExplorerDomain::Economic;
    specification.pageSize = 5000;
    specification.offset = 0;
    specification.sorting = {
        {oqt::application::ExplorerField::Period,
         oqt::application::SortDirection::Ascending}
    };
    specification.filters.append({
        oqt::application::ExplorerField::Period,
        oqt::application::FilterOperator::GreaterOrEqual,
        fromDate.toString(Qt::ISODate)
    });
    specification.filters.append({
        oqt::application::ExplorerField::Period,
        oqt::application::FilterOperator::LessOrEqual,
        toDate.toString(Qt::ISODate)
    });

    QString error;
    const auto result = m_economicQuery->execute(
        m_economicProvider->text(), m_economicDataset->text(),
        specification, &error);
    if (!result) {
        m_economicChart->clearData();
        m_economicChartStatus->setText(QStringLiteral("Chart unavailable: %1").arg(error));
        return;
    }

    m_economicChart->setEconomicObservations(result->dataset.observations);
    const auto& dataset = result->dataset;
    const QString state = dataset.observations.isEmpty()
        ? QStringLiteral("Empty")
        : (result->hasMore || dataset.quality.isTruncated
            ? QStringLiteral("Truncated") : qualityText(dataset.quality.status));
    m_economicChartStatus->setText(
        QStringLiteral("%1 · %2 observations · %3 → %4 · retrieved: %5 · source: %6")
            .arg(state).arg(dataset.observations.size())
            .arg(dataset.observations.isEmpty() ? QStringLiteral("—")
                 : dataset.observations.first().period.toString(Qt::ISODate))
            .arg(dataset.observations.isEmpty() ? QStringLiteral("—")
                 : dataset.observations.last().period.toString(Qt::ISODate))
            .arg(dataset.provenance.retrievedAt.isValid()
                ? dataset.provenance.retrievedAt.toUTC().toString(Qt::ISODate)
                : QStringLiteral("unknown"))
            .arg(dataset.provenance.sourceUrl.isEmpty()
                ? QStringLiteral("not declared") : dataset.provenance.sourceUrl));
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
