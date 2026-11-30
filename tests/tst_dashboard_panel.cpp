#include "app/DashboardPanel.h"

#include <QAction>
#include <QApplication>
#include <QDockWidget>
#include <QFrame>
#include <QMainWindow>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QTableWidget>
#include <QtTest>

namespace oqt::application {
// The panel's unavailable-module tests do not call these methods. Minimal
// link-time stubs keep this UI test independent from SQLite infrastructure.
QVector<oqt::data::Watchlist> WatchlistWorkspace::loadWatchlists(QString* error) const {
    if (error) error->clear();
    return {};
}
QVector<oqt::data::WatchlistItem> WatchlistWorkspace::loadWatchlistItems(
    const QString&, QString* error) const {
    if (error) error->clear();
    return {};
}
QVector<oqt::data::LocalAlertRule> WatchlistWorkspace::loadAlertRules(QString* error) const {
    if (error) error->clear();
    return {};
}
} // namespace oqt::application

class DashboardPanelTest final : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QCoreApplication::setOrganizationName(QStringLiteral("OQTTests"));
        QCoreApplication::setApplicationName(QStringLiteral("DashboardPanelTest"));
        QSettings().clear();
    }

    void createsTerminalTilesAndHonestSourceStatus() {
        oqt::app::DashboardPanel panel(nullptr, nullptr, nullptr);
        QVERIFY(panel.findChild<QFrame*>(QStringLiteral("dashboardTickerBar")));
        QVERIFY(panel.findChild<QFrame*>(QStringLiteral("dashboardMarketTile")));
        QVERIFY(panel.findChild<QFrame*>(QStringLiteral("dashboardChartTile")));
        QVERIFY(panel.findChild<QFrame*>(QStringLiteral("dashboardWatchlistTile")));
        QVERIFY(panel.findChild<QFrame*>(QStringLiteral("dashboardAlertTile")));
        QVERIFY(panel.findChild<QFrame*>(QStringLiteral("dashboardOverviewTile")));
        QVERIFY(panel.findChild<QTableWidget*>(QStringLiteral("dashboardOverviewTable")));
        const auto* status = panel.findChild<QLabel*>(QStringLiteral("dashboardSourceStatus"));
        QVERIFY(status);
        QVERIFY(status->text().contains(QStringLiteral("LOCAL SQLITE")));
        QVERIFY(status->text().contains(QStringLiteral("NETWORK: NOT USED")));
    }

    void hiddenTilesAreRestoredFromSettings() {
        // Isolate this legacy-layout migration test from settings persisted by
        // earlier test cases (including dockState and layoutVersion).
        QSettings().clear();
        QSettings().setValue(QStringLiteral("dashboard/visibleTiles"),
            QStringList{QStringLiteral("market"), QStringLiteral("chart")});
        oqt::app::DashboardPanel panel(nullptr, nullptr, nullptr);
        auto* marketDock = panel.findChild<QDockWidget*>(QStringLiteral("dashboardDock_market"));
        auto* watchlistDock = panel.findChild<QDockWidget*>(QStringLiteral("dashboardDock_watchlists"));
        auto* alertDock = panel.findChild<QDockWidget*>(QStringLiteral("dashboardDock_alerts"));
        auto* overviewDock = panel.findChild<QDockWidget*>(QStringLiteral("dashboardDock_overview"));
        QVERIFY(marketDock);
        QVERIFY(watchlistDock);
        QVERIFY(alertDock);
        QVERIFY(overviewDock);
        QVERIFY(!marketDock->isHidden());
        QVERIFY(watchlistDock->isHidden());
        QVERIFY(alertDock->isHidden());
        QVERIFY(!overviewDock->isHidden());
    }


    void legacyLayoutAddsNewOverviewPanelByDefault() {
        QSettings().clear();
        QSettings().setValue(QStringLiteral("dashboard/visibleTiles"),
            QStringList{QStringLiteral("market"), QStringLiteral("chart")});
        QSettings().setValue(QStringLiteral("dashboard/tileOrder"),
            QStringList{QStringLiteral("market"), QStringLiteral("chart"),
                        QStringLiteral("watchlists"), QStringLiteral("alerts")});
        oqt::app::DashboardPanel panel(nullptr, nullptr, nullptr);
        auto* overviewDock = panel.findChild<QDockWidget*>(QStringLiteral("dashboardDock_overview"));
        QVERIFY(overviewDock);
        QVERIFY(!overviewDock->isHidden());
        QVERIFY(QSettings().value(QStringLiteral("dashboard/layoutVersion")).toInt() >= 2);
        const QStringList order = QSettings().value(QStringLiteral("dashboard/tileOrder")).toStringList();
        QVERIFY(order.contains(QStringLiteral("overview")));
    }

    void nativeDockPanelsSupportFloatingAndPersistState() {
        QSettings().clear();
        oqt::app::DashboardPanel panel(nullptr, nullptr, nullptr);
        auto* host = panel.findChild<QMainWindow*>(QStringLiteral("dashboardDockHost"));
        QVERIFY(host);
        auto* marketDock = panel.findChild<QDockWidget*>(QStringLiteral("dashboardDock_market"));
        auto* chartDock = panel.findChild<QDockWidget*>(QStringLiteral("dashboardDock_chart"));
        QVERIFY(marketDock);
        QVERIFY(chartDock);
        QVERIFY(marketDock->features().testFlag(QDockWidget::DockWidgetMovable));
        QVERIFY(marketDock->features().testFlag(QDockWidget::DockWidgetFloatable));
        QVERIFY(host->dockWidgetArea(marketDock) != Qt::NoDockWidgetArea);

        panel.show();
        QCoreApplication::processEvents();
        marketDock->setFloating(true);
        QCoreApplication::processEvents();
        QVERIFY(marketDock->isFloating());
        QVERIFY(!QSettings().value(QStringLiteral("dashboard/dockState/v1")).toByteArray().isEmpty());

        oqt::app::DashboardPanel restored(nullptr, nullptr, nullptr);
        auto* restoredMarket = restored.findChild<QDockWidget*>(QStringLiteral("dashboardDock_market"));
        QVERIFY(restoredMarket);
        QVERIFY(restoredMarket->isFloating());
    }

    void resetLayoutRestoresDockedDefault() {
        QSettings().clear();
        oqt::app::DashboardPanel panel(nullptr, nullptr, nullptr);
        auto* marketDock = panel.findChild<QDockWidget*>(QStringLiteral("dashboardDock_market"));
        QVERIFY(marketDock);
        marketDock->setFloating(true);
        QCoreApplication::processEvents();
        QVERIFY(marketDock->isFloating());

        auto* reset = panel.findChild<QPushButton*>(QStringLiteral("dashboardResetLayout"));
        QVERIFY(reset);
        reset->click();
        QCoreApplication::processEvents();
        QVERIFY(!marketDock->isFloating());
        QVERIFY(!marketDock->isHidden());
        QVERIFY(!panel.findChild<QDockWidget*>(QStringLiteral("dashboardDock_chart"))->isHidden());
        QVERIFY(!panel.findChild<QDockWidget*>(QStringLiteral("dashboardDock_watchlists"))->isHidden());
        QVERIFY(!panel.findChild<QDockWidget*>(QStringLiteral("dashboardDock_alerts"))->isHidden());
        QVERIFY(!panel.findChild<QDockWidget*>(QStringLiteral("dashboardDock_overview"))->isHidden());
        QVERIFY(!QSettings().value(QStringLiteral("dashboard/dockState/v1")).toByteArray().isEmpty());
    }

    void tileOrderCanBeChangedAndPersisted() {
        QSettings().clear();
        oqt::app::DashboardPanel panel(nullptr, nullptr, nullptr);
        auto* button = panel.findChild<QPushButton*>(QStringLiteral("dashboardPanelsButton"));
        QVERIFY(button);
        QMenu* panelMenu = button->menu();
        QVERIFY(panelMenu);
        QMenu* laterMenu = nullptr;
        for (auto* menu : panel.findChildren<QMenu*>()) {
            if (menu->title() == QStringLiteral("Move panel later")) {
                laterMenu = menu;
                break;
            }
        }
        QVERIFY(laterMenu);
        QAction* marketAction = nullptr;
        for (auto* action : laterMenu->actions())
            if (action->text() == QStringLiteral("Market Catalog")) marketAction = action;
        QVERIFY(marketAction);
        marketAction->trigger();
        const QStringList order = QSettings().value(QStringLiteral("dashboard/tileOrder")).toStringList();
        QCOMPARE(order.value(0), QStringLiteral("chart"));
        QCOMPARE(order.value(1), QStringLiteral("market"));
    }
};

QTEST_MAIN(DashboardPanelTest)
#include "tst_dashboard_panel.moc"
