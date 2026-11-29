#include "application/ProviderCatalog.h"
#include "application/MarketDataProviderPort.h"

#include <QtTest>

using namespace oqt::application;

namespace {

ProviderDescriptor yahooDescriptor() {
    ProviderDescriptor descriptor;
    descriptor.providerId = QStringLiteral("yahoo_finance");
    descriptor.displayName = QStringLiteral("Yahoo Finance");
    descriptor.attribution = QStringLiteral("Yahoo Finance");
    descriptor.termsUrl = QStringLiteral("https://legal.yahoo.com/");
    descriptor.capabilities.operations = {QStringLiteral("historical_ohlcv")};
    descriptor.capabilities.assetClasses = {QStringLiteral("equity"), QStringLiteral("etf"), QStringLiteral("index")};
    descriptor.capabilities.intervals = {QStringLiteral("1d"), QStringLiteral("1wk"), QStringLiteral("1mo")};
    descriptor.capabilities.supportsHistoricalRanges = true;
    return descriptor;
}

class FakeMarketDataProvider final : public MarketDataProviderPort {
public:
    QString providerId() const override { return QStringLiteral("fake_market"); }
    bool isBusy() const override { return busy; }
    bool fetchHistorical(const HistoricalMarketDataRequest& request,
                         Completion completion) override {
        if (busy || !completion || !request.validate().isEmpty()
            || request.providerId != providerId()) return false;
        busy = true;
        lastRequest = request;
        MarketDataFetchResult result;
        result.requestId = request.requestId;
        result.status = MarketDataFetchStatus::Failed;
        result.errors = {QStringLiteral("deterministic fake response")};
        busy = false;
        completion(std::move(result));
        return true;
    }
    void cancel(const QString& requestId) override { cancelledRequest = requestId; }

    bool busy = false;
    HistoricalMarketDataRequest lastRequest;
    QString cancelledRequest;
};

} // namespace

class ProviderCatalogAndPortTest final : public QObject {
    Q_OBJECT

private slots:
    void registersAndQueriesProviderCapabilities() {
        ProviderCatalog catalog;
        QString error;
        QVERIFY2(catalog.registerProvider(yahooDescriptor(), &error), qPrintable(error));
        QCOMPARE(catalog.size(), qsizetype(1));
        const auto* descriptor = catalog.provider(QStringLiteral("yahoo_finance"));
        QVERIFY(descriptor);
        QVERIFY(descriptor->isAvailable());
        QVERIFY(descriptor->capabilities.supportsOperation(QStringLiteral("historical_ohlcv")));
        QVERIFY(descriptor->capabilities.supportsInterval(QStringLiteral("1d")));
        QCOMPARE(catalog.providersForOperation(QStringLiteral("historical_ohlcv")),
                 QStringList{QStringLiteral("yahoo_finance")});
    }

    void rejectsInvalidAndDuplicateDescriptors() {
        ProviderCatalog catalog;
        QString error;
        ProviderDescriptor invalid;
        QVERIFY(!catalog.registerProvider(invalid, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(catalog.registerProvider(yahooDescriptor(), &error));
        QVERIFY(!catalog.registerProvider(yahooDescriptor(), &error));
        QVERIFY(error.contains(QStringLiteral("already registered")));
        QCOMPARE(catalog.size(), qsizetype(1));
    }

    void excludesUnavailableProvidersFromDefaultDiscovery() {
        ProviderCatalog catalog;
        auto descriptor = yahooDescriptor();
        descriptor.availability = ProviderAvailability::TermsReview;
        QVERIFY(catalog.registerProvider(descriptor));
        QVERIFY(catalog.providersForOperation(QStringLiteral("historical_ohlcv")).isEmpty());
        QCOMPARE(catalog.providersForOperation(QStringLiteral("historical_ohlcv"), false).size(),
                 qsizetype(1));
    }

    void validatesProviderNeutralHistoricalRequest() {
        HistoricalMarketDataRequest request;
        request.providerId = QStringLiteral("fake_market");
        request.instrumentId = QStringLiteral("equity.test");
        request.providerSymbol = QStringLiteral("TEST");
        request.interval = QStringLiteral("1d");
        request.requestId = QStringLiteral("req-001");
        request.range = QStringLiteral("1y");
        QVERIFY(request.validate().isEmpty());
        request.startUtc = QDateTime::fromString(QStringLiteral("2026-01-01T00:00:00Z"), Qt::ISODate);
        request.endUtc = QDateTime::fromString(QStringLiteral("2025-01-01T00:00:00Z"), Qt::ISODate);
        QVERIFY(!request.validate().isEmpty());
    }

    void fakeProviderImplementsApplicationPortWithoutProviderSpecificTypes() {
        FakeMarketDataProvider provider;
        HistoricalMarketDataRequest request;
        request.providerId = provider.providerId();
        request.instrumentId = QStringLiteral("equity.test");
        request.providerSymbol = QStringLiteral("TEST");
        request.interval = QStringLiteral("1d");
        request.requestId = QStringLiteral("req-fake-001");
        request.range = QStringLiteral("1mo");
        bool completed = false;
        QVERIFY(provider.fetchHistorical(request, [&completed](MarketDataFetchResult result) {
            completed = true;
            QCOMPARE(result.requestId, QStringLiteral("req-fake-001"));
            QCOMPARE(result.status, MarketDataFetchStatus::Failed);
            QVERIFY(result.validate());
        }));
        QVERIFY(completed);
        QCOMPARE(provider.lastRequest.providerSymbol, QStringLiteral("TEST"));
        QVERIFY(!provider.isBusy());
        provider.cancel(QStringLiteral("req-fake-001"));
        QCOMPARE(provider.cancelledRequest, QStringLiteral("req-fake-001"));
    }
};

QTEST_GUILESS_MAIN(ProviderCatalogAndPortTest)
#include "tst_provider_catalog_and_port.moc"
