#include "app/AppCompositionRoot.h"
#include "app/MainWindow.h"
#include "app/WatchlistPanel.h"
#include "app/DashboardPanel.h"

#include <QApplication>
#include <QStatusBar>
#include <QTabWidget>


int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("Open Quant Terminal");
    QApplication::setOrganizationName("OpenQuantTerminal");

    // Keep the composition root alive for the entire event-loop lifetime.
    oqt::app::AppCompositionRoot composition;
    (void)composition.initialize();

    MainWindow window(composition.marketExplorerQuery(),
                       composition.economicDataExplorerQuery(),
                       composition.marketInstrumentCatalogQuery(),
                       composition.economicDatasetCatalogQuery(),
                       &composition,
                       composition.macroCalendarQuery());
    window.setProviderCatalogs(&composition.providerCatalog(),
                               &composition.economicProviderCatalog());
    if (auto* tabs = window.findChild<QTabWidget*>(QStringLiteral("workspaceTabs"))) {
        tabs->insertTab(0, new oqt::app::DashboardPanel(
            composition.marketInstrumentCatalogQuery(),
            composition.marketExplorerQuery(),
            composition.watchlistWorkspace(),
            composition.marketOverviewQuery(), tabs),
            QStringLiteral("Dashboard"));
        tabs->addTab(new oqt::app::WatchlistPanel(composition.watchlistWorkspace(), tabs),
                     QStringLiteral("Watchlists & Alerts"));
        tabs->setCurrentIndex(0);
    }
    const QString marketState = composition.marketStatus().available
        ? QStringLiteral("Market data: available")
        : QStringLiteral("Market data: disabled");
    const QString economicState = composition.economicStatus().available
        ? QStringLiteral("Economic data: available")
        : QStringLiteral("Economic data: disabled (%1)")
              .arg(composition.economicStatus().errorMessage);
    const QString marketMessage = composition.marketStatus().available
        ? marketState
        : QStringLiteral("Market data: disabled (%1)")
              .arg(composition.marketStatus().errorMessage);
    window.statusBar()->showMessage(marketMessage + QStringLiteral(" | ") + economicState);
    window.show();

    return app.exec();
}
