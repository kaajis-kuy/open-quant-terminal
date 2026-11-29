#include "core/providers/BlsEconomicDataProvider.h"

#include <QtTest>

class BlsEconomicDataProviderTest final : public QObject {
    Q_OBJECT
private slots:
    void rejectsUnknownSeriesWithoutNetwork();
    void rejectsUnsupportedVintage();
    void rejectsRangesOverTenCalendarYears();
    void discoveryIsExplicitlyUnsupported();
};

void BlsEconomicDataProviderTest::rejectsUnknownSeriesWithoutNetwork() {
    oqt::providers::BlsEconomicDataProvider provider;
    oqt::application::EconomicObservationFetchRequest request;
    request.providerId = QStringLiteral("bls");
    request.datasetId = QStringLiteral("bls.unknown");
    request.seriesId = QStringLiteral("UNKNOWN");
    request.requestId = QStringLiteral("unknown-series");
    request.startDate = QDate(2020, 1, 1);
    request.endDate = QDate(2024, 1, 1);
    QVERIFY(!provider.fetchObservations(request, [](auto) {}));
    QVERIFY(provider.lastError().contains(QStringLiteral("curated BLS series")));
    QVERIFY(!provider.isBusy());
}

void BlsEconomicDataProviderTest::rejectsUnsupportedVintage() {
    oqt::providers::BlsEconomicDataProvider provider;
    oqt::application::EconomicObservationFetchRequest request;
    request.providerId = QStringLiteral("bls");
    request.datasetId = QStringLiteral("bls.LNS14000000");
    request.seriesId = QStringLiteral("LNS14000000");
    request.requestId = QStringLiteral("vintage");
    request.startDate = QDate(2020, 1, 1);
    request.endDate = QDate(2024, 1, 1);
    request.asOfDate = QDate(2022, 1, 1);
    QVERIFY(!provider.fetchObservations(request, [](auto) {}));
    QVERIFY(provider.lastError().contains(QStringLiteral("vintage")));
}

void BlsEconomicDataProviderTest::rejectsRangesOverTenCalendarYears() {
    oqt::providers::BlsEconomicDataProvider provider;
    oqt::application::EconomicObservationFetchRequest request;
    request.providerId = QStringLiteral("bls");
    request.datasetId = QStringLiteral("bls.LNS14000000");
    request.seriesId = QStringLiteral("LNS14000000");
    request.requestId = QStringLiteral("range");
    request.startDate = QDate(2010, 1, 1);
    request.endDate = QDate(2020, 1, 1);
    QVERIFY(!provider.fetchObservations(request, [](auto) {}));
    QVERIFY(provider.lastError().contains(QStringLiteral("ten calendar years")));
}

void BlsEconomicDataProviderTest::discoveryIsExplicitlyUnsupported() {
    oqt::providers::BlsEconomicDataProvider provider;
    oqt::application::EconomicDatasetDiscoveryRequest request;
    request.providerId = QStringLiteral("bls");
    request.query = QStringLiteral("unemployment");
    request.requestId = QStringLiteral("discovery");
    QVERIFY(!provider.discoverDatasets(request, [](auto) {}));
    QVERIFY(provider.lastError().contains(QStringLiteral("discovery is unavailable")));
}

QTEST_GUILESS_MAIN(BlsEconomicDataProviderTest)
#include "tst_bls_economic_data_provider.moc"
