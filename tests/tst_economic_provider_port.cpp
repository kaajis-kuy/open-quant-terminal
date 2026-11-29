#include "application/EconomicProviderCatalog.h"
#include "application/EconomicDataProviderPort.h"

#include <QtTest>

using namespace oqt::application;

namespace {

EconomicProviderDescriptor fredDescriptor() {
    EconomicProviderDescriptor value;
    value.providerId = QStringLiteral("fred");
    value.displayName = QStringLiteral("Federal Reserve Economic Data");
    value.attribution = QStringLiteral("Federal Reserve Bank of St. Louis");
    value.termsUrl = QStringLiteral("https://fred.stlouisfed.org/docs/api/terms_of_use.html");
    value.authentication = EconomicProviderAuthentication::ApiKey;
    value.availability = EconomicProviderAvailability::RequiresConfiguration;
    value.capabilities.operations = {QStringLiteral("observations.fetch")};
    value.capabilities.frequencies = {
        QStringLiteral("daily"), QStringLiteral("weekly"),
        QStringLiteral("monthly"), QStringLiteral("quarterly"), QStringLiteral("annual")};
    value.capabilities.supportsDateRanges = true;
    value.capabilities.supportsVintages = true;
    value.capabilities.supportsDatasetDiscovery = false;
    return value;
}

class FakeEconomicProvider final : public EconomicDataProviderPort {
public:
    QString providerId() const override { return QStringLiteral("fake_economic"); }
    bool isBusy() const override { return busy; }

    bool discoverDatasets(const EconomicDatasetDiscoveryRequest& request,
                          DiscoveryCompletion completion) override {
        if (busy || !completion || !request.validate().isEmpty()
            || request.providerId != providerId()) return false;
        busy = true;
        lastDiscovery = request;
        EconomicDatasetDiscoveryResult result;
        result.requestId = request.requestId;
        result.status = EconomicDiscoveryStatus::Success;
        result.datasets.append({providerId(), QStringLiteral("macro.gdp"),
            QStringLiteral("Gross Domestic Product"), QStringLiteral("Fixture dataset"),
            QStringLiteral("quarterly"), QStringLiteral("USD"), QStringLiteral("US"), {}});
        busy = false;
        completion(std::move(result));
        return true;
    }

    bool fetchObservations(const EconomicObservationFetchRequest& request,
                           FetchCompletion completion) override {
        if (busy || !completion || !request.validate().isEmpty()
            || request.providerId != providerId()) return false;
        busy = true;
        lastFetch = request;
        EconomicObservationFetchResult result;
        result.requestId = request.requestId;
        result.status = EconomicFetchStatus::Failed;
        result.errors = {QStringLiteral("deterministic fixture failure")};
        busy = false;
        completion(std::move(result));
        return true;
    }

    void cancel(const QString& requestId) override { cancelledRequest = requestId; }

    bool busy = false;
    EconomicDatasetDiscoveryRequest lastDiscovery;
    EconomicObservationFetchRequest lastFetch;
    QString cancelledRequest;
};

} // namespace

class EconomicProviderPortTest final : public QObject {
    Q_OBJECT
private slots:
    void registersAndFiltersEconomicProviders() {
        EconomicProviderCatalog catalog;
        QString error;
        QVERIFY2(catalog.registerProvider(fredDescriptor(), &error), qPrintable(error));
        QCOMPARE(catalog.size(), qsizetype(1));
        QVERIFY(catalog.provider(QStringLiteral("fred")));
        QVERIFY(catalog.providersForOperation(QStringLiteral("observations.fetch")).isEmpty());
        QCOMPARE(catalog.providersForOperation(QStringLiteral("observations.fetch"), false),
                 QStringList{QStringLiteral("fred")});
    }

    void rejectsInvalidAndDuplicateDescriptors() {
        EconomicProviderCatalog catalog;
        QString error;
        QVERIFY(!catalog.registerProvider({}, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(catalog.registerProvider(fredDescriptor(), &error));
        QVERIFY(!catalog.registerProvider(fredDescriptor(), &error));
        QVERIFY(error.contains(QStringLiteral("already registered")));
    }

    void validatesDiscoveryAndFetchRequests() {
        EconomicDatasetDiscoveryRequest discovery;
        discovery.providerId = QStringLiteral("fred");
        discovery.query = QStringLiteral("gross domestic product");
        discovery.requestId = QStringLiteral("discover-1");
        QVERIFY(discovery.validate().isEmpty());
        discovery.pageSize = 501;
        QVERIFY(!discovery.validate().isEmpty());

        EconomicObservationFetchRequest fetch;
        fetch.providerId = QStringLiteral("fred");
        fetch.datasetId = QStringLiteral("fred.gdp");
        fetch.seriesId = QStringLiteral("GDP");
        fetch.requestId = QStringLiteral("fetch-1");
        fetch.startDate = QDate(2025, 2, 1);
        fetch.endDate = QDate(2025, 1, 1);
        QVERIFY(!fetch.validate().isEmpty());
        fetch.endDate = QDate(2025, 3, 1);
        QVERIFY(fetch.validate().isEmpty());
    }

    void validatesDiscoveryResultAndDatasetIdentity() {
        EconomicDatasetDiscoveryResult result;
        result.requestId = QStringLiteral("discover-2");
        result.status = EconomicDiscoveryStatus::Success;
        result.datasets.append({QStringLiteral("fred"), QStringLiteral("fred.gdp"),
            QStringLiteral("GDP"), {}, QStringLiteral("quarterly"), QStringLiteral("USD"),
            QStringLiteral("US"), {}});
        QVERIFY(result.validate());
        result.datasets.first().providerId.clear();
        QVERIFY(!result.validate());
    }

    void fakeProviderConformsToDiscoveryAndFetchPort() {
        FakeEconomicProvider provider;
        EconomicDatasetDiscoveryRequest discovery;
        discovery.providerId = provider.providerId();
        discovery.query = QStringLiteral("GDP");
        discovery.requestId = QStringLiteral("discover-fake");
        bool discovered = false;
        QVERIFY(provider.discoverDatasets(discovery,
            [&discovered](EconomicDatasetDiscoveryResult result) {
                discovered = true;
                QVERIFY(result.validate());
                QCOMPARE(result.datasets.size(), 1);
                QCOMPARE(result.datasets.first().datasetId, QStringLiteral("macro.gdp"));
            }));
        QVERIFY(discovered);
        QVERIFY(!provider.isBusy());

        EconomicObservationFetchRequest fetch;
        fetch.providerId = provider.providerId();
        fetch.datasetId = QStringLiteral("macro.gdp");
        fetch.seriesId = QStringLiteral("GDP");
        fetch.requestId = QStringLiteral("fetch-fake");
        bool fetched = false;
        QVERIFY(provider.fetchObservations(fetch,
            [&fetched](EconomicObservationFetchResult result) {
                fetched = true;
                QVERIFY(result.validate());
                QCOMPARE(result.status, EconomicFetchStatus::Failed);
                QCOMPARE(result.errors.size(), 1);
            }));
        QVERIFY(fetched);
        QCOMPARE(provider.lastFetch.seriesId, QStringLiteral("GDP"));
        provider.cancel(QStringLiteral("fetch-fake"));
        QCOMPARE(provider.cancelledRequest, QStringLiteral("fetch-fake"));
    }
};

QTEST_GUILESS_MAIN(EconomicProviderPortTest)
#include "tst_economic_provider_port.moc"
