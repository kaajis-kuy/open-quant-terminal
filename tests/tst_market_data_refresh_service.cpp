#include "core/services/MarketDataRefreshService.h"
#include "core/storage/SqliteMarketDataStore.h"
#include <QTemporaryDir>
#include <QTimeZone>
#include <utility>
#include <QtTest>
using namespace oqt::application;
using namespace oqt::services;
namespace {
class FakeProvider final : public MarketDataProviderPort {
public:
    QString providerId() const override { return QStringLiteral("fake_market"); }
    bool isBusy() const override { return busy; }
    bool fetchHistorical(const HistoricalMarketDataRequest& request, Completion completion) override {
        if (busy || !completion || !request.validate().isEmpty() || request.providerId != providerId()) return false;
        busy = true;
        MarketDataFetchResult result;
        result.requestId = request.requestId;
        if (fail) {
            result.status = MarketDataFetchStatus::Failed;
            result.errors = {QStringLiteral("deterministic provider failure")};
        } else {
            result.status = MarketDataFetchStatus::Success;
            oqt::data::CanonicalMarketSeries series;
            series.providerId = providerId(); series.instrumentId = request.instrumentId;
            series.providerSymbol = request.providerSymbol; series.interval = request.interval;
            oqt::data::CanonicalMarketBar bar;
            bar.timestamp = QDateTime::fromSecsSinceEpoch(1704067200, QTimeZone::UTC);
            bar.open = 10.0; bar.high = 12.0; bar.low = 9.0; bar.close = 11.0;
            series.bars.append(bar); result.series = series;
        }
        busy = false; completion(std::move(result)); return true;
    }
    void cancel(const QString&) override {}
    bool busy = false; bool fail = false;
};
HistoricalMarketDataRequest validRequest(const QString& id) {
    HistoricalMarketDataRequest r;
    r.providerId = "fake_market"; r.instrumentId = "equity.test";
    r.providerSymbol = "TEST"; r.interval = "1d"; r.range = "1y"; r.requestId = id;
    return r;
}
}
class MarketDataRefreshServiceTest final : public QObject {
    Q_OBJECT
private slots:
    void persistsProviderNeutralResult() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        oqt::storage::SqliteMarketDataStore store(dir.filePath("market.sqlite"));
        QString error; QVERIFY2(store.open(&error), qPrintable(error));
        MarketDataIngestionService ingestion(store); FakeProvider provider;
        MarketDataRefreshService service(provider, ingestion);
        QSignalSpy spy(&service, &MarketDataRefreshService::finished);
        QVERIFY(service.refresh(validRequest("fake-001"))); QCOMPARE(spy.size(), 1);
        const auto args = spy.takeFirst(); QCOMPARE(args.at(0).toString(), QStringLiteral("fake-001"));
        QVERIFY(args.at(1).toBool());
        const auto result = qvariant_cast<MarketDataFetchResult>(args.at(3)); QVERIFY(result.validate());
        const auto stored = store.loadSeries("fake_market", "equity.test", "1d", &error);
        QVERIFY2(stored.has_value(), qPrintable(error)); QCOMPARE(stored->bars.size(), qsizetype(1));
        QCOMPARE(stored->bars.first().close, 11.0);
    }
    void providerFailureDoesNotPersist() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        oqt::storage::SqliteMarketDataStore store(dir.filePath("market.sqlite"));
        QString error; QVERIFY2(store.open(&error), qPrintable(error));
        MarketDataIngestionService ingestion(store); FakeProvider provider; provider.fail = true;
        MarketDataRefreshService service(provider, ingestion);
        QSignalSpy spy(&service, &MarketDataRefreshService::finished);
        QVERIFY(service.refresh(validRequest("fake-fail"))); QCOMPARE(spy.size(), 1);
        const auto args = spy.takeFirst(); QVERIFY(!args.at(1).toBool());
        QVERIFY(args.at(2).toString().contains(QStringLiteral("deterministic")));
        QVERIFY(!store.loadSeries("fake_market", "equity.test", "1d", &error));
    }
    void rejectsProviderMismatchAndInvalidRequest() {
        QTemporaryDir dir; QVERIFY(dir.isValid());
        oqt::storage::SqliteMarketDataStore store(dir.filePath("market.sqlite"));
        QString error; QVERIFY2(store.open(&error), qPrintable(error));
        MarketDataIngestionService ingestion(store); FakeProvider provider;
        MarketDataRefreshService service(provider, ingestion);
        auto request = validRequest("bad"); request.providerId = "other";
        QVERIFY(!service.refresh(request));
        request = validRequest("bad"); request.interval.clear();
        QVERIFY(!service.refresh(request)); QVERIFY(!service.isBusy());
    }
};
QTEST_GUILESS_MAIN(MarketDataRefreshServiceTest)
#include "tst_market_data_refresh_service.moc"
