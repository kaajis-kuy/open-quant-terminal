#include "core/storage/SqliteMarketDataStore.h"
#include "core/storage/SqliteCanonicalDatasetStore.h"

#include <QtTest>

using namespace oqt::application;
using namespace oqt::data;
using namespace oqt::storage;

class ExplorerStoreQueryExecutionTest final : public QObject {
    Q_OBJECT

private:
    static CanonicalMarketSeries marketFixture() {
        CanonicalMarketSeries series;
        series.providerId = QStringLiteral("test_provider");
        series.instrumentId = QStringLiteral("equity.test");
        series.providerSymbol = QStringLiteral("TEST");
        series.interval = QStringLiteral("1d");
        series.currency = QStringLiteral("USD");
        series.provenance.sourceUrl = QStringLiteral("https://example.invalid/market");
        series.provenance.attributionId = QStringLiteral("fixture");
        series.provenance.retrievedAt = QDateTime::fromString(
            QStringLiteral("2026-11-28T00:00:00.000Z"), Qt::ISODateWithMs);
        for (int i = 0; i < 3; ++i) {
            CanonicalMarketBar bar;
            bar.timestamp = QDateTime::fromString(
                QStringLiteral("2026-11-2%1T00:00:00.000Z").arg(i + 5),
                Qt::ISODateWithMs);
            bar.open = 100.0 + i;
            bar.high = 103.0 + i;
            bar.low = 99.0 + i;
            bar.close = 101.0 + i;
            if (i != 1) bar.adjustedClose = 100.5 + i;
            bar.volume = 1000.0 + i;
            series.bars.append(bar);
        }
        return series;
    }

    static CanonicalDataset economicFixture() {
        CanonicalDataset dataset;
        dataset.providerId = QStringLiteral("test_provider");
        dataset.datasetId = QStringLiteral("test_dataset");
        dataset.provenance.sourceUrl = QStringLiteral("https://example.invalid/economics");
        dataset.provenance.attributionId = QStringLiteral("fixture");
        dataset.provenance.retrievedAt = QDateTime::fromString(
            QStringLiteral("2026-11-28T00:00:00.000Z"), Qt::ISODateWithMs);
        for (int i = 0; i < 3; ++i) {
            CanonicalObservation item;
            item.providerId = dataset.providerId;
            item.datasetId = dataset.datasetId;
            item.seriesId = QStringLiteral("GDP");
            item.period = QDate(2026, 1 + i, 1);
            item.value = 2.0 + i;
            item.unit = QStringLiteral("percent");
            item.frequency = QStringLiteral("monthly");
            item.geography = QStringLiteral("US");
            item.scaleMultiplier = 1.0;
            dataset.observations.append(item);
        }
        return dataset;
    }

private slots:
    void executesMarketFiltersSortsAndPagination() {
        SqliteMarketDataStore store(QStringLiteral(":memory:"));
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        const auto source = marketFixture();
        QVERIFY2(store.saveSeries(source, &error), qPrintable(error));

        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Market;
        query.filters = {{ExplorerField::Close, FilterOperator::GreaterOrEqual,
                          QStringLiteral("102")}};
        query.sorting = {{ExplorerField::Close, SortDirection::Descending}};
        query.pageSize = 1;

        const auto first = store.querySeries(source.providerId, source.instrumentId,
                                             source.interval, query, &error);
        QVERIFY2(first.has_value(), qPrintable(error));
        QCOMPARE(first->bars.size(), 1);
        QCOMPARE(first->bars.first().close, 103.0);
        QVERIFY(first->hasMore);

        query.offset = 1;
        const auto second = store.querySeries(source.providerId, source.instrumentId,
                                              source.interval, query, &error);
        QVERIFY2(second.has_value(), qPrintable(error));
        QCOMPARE(second->bars.size(), 1);
        QCOMPARE(second->bars.first().close, 102.0);
        QVERIFY(!second->hasMore);
    }

    void executesEconomicFiltersAndStableSorting() {
        SqliteCanonicalDatasetStore store(QStringLiteral(":memory:"));
        QString error;
        QVERIFY2(store.open(&error), qPrintable(error));
        const auto source = economicFixture();
        QVERIFY2(store.upsertDataset(source, nullptr, &error), qPrintable(error));

        ExplorerQuerySpecification query;
        query.domain = ExplorerDomain::Economic;
        query.filters = {{ExplorerField::Value, FilterOperator::GreaterThan,
                          QStringLiteral("2.0")}};
        query.sorting = {{ExplorerField::Period, SortDirection::Descending}};
        query.pageSize = 1;

        const auto first = store.queryDataset(source.providerId, source.datasetId,
                                              query, &error);
        QVERIFY2(first.has_value(), qPrintable(error));
        QCOMPARE(first->observations.size(), 1);
        QCOMPARE(first->observations.first().period, QDate(2026, 3, 1));
        QCOMPARE(first->observations.first().value, std::optional<double>(4.0));
        QVERIFY(first->hasMore);

        query.offset = 1;
        const auto second = store.queryDataset(source.providerId, source.datasetId,
                                               query, &error);
        QVERIFY2(second.has_value(), qPrintable(error));
        QCOMPARE(second->observations.size(), 1);
        QCOMPARE(second->observations.first().period, QDate(2026, 2, 1));
        QVERIFY(!second->hasMore);
    }


    void searchesPersistedCatalogsCaseInsensitivelyAndTreatsLikeTokensLiterally() {
        QString error;
        SqliteMarketDataStore market(QStringLiteral(":memory:"));
        QVERIFY2(market.open(&error), qPrintable(error));
        const auto marketSource = marketFixture();
        QVERIFY2(market.saveSeries(marketSource, &error), qPrintable(error));
        const auto marketMatch = market.loadInstrumentCatalog(QStringLiteral("tEsT"), 10, 0, &error);
        QVERIFY2(marketMatch.has_value(), qPrintable(error));
        QCOMPARE(marketMatch->entries.size(), 1);
        const auto marketPercent = market.loadInstrumentCatalog(QStringLiteral("%"), 10, 0, &error);
        QVERIFY2(marketPercent.has_value(), qPrintable(error));
        QVERIFY(marketPercent->entries.isEmpty());
        const auto marketUnderscore = market.loadInstrumentCatalog(QStringLiteral("__"), 10, 0, &error);
        QVERIFY2(marketUnderscore.has_value(), qPrintable(error));
        QVERIFY(marketUnderscore->entries.isEmpty());

        auto escapedMarketSource = marketFixture();
        escapedMarketSource.providerId = QStringLiteral("slash\\provider");
        escapedMarketSource.instrumentId = QStringLiteral("equity.backslash");
        QVERIFY2(market.saveSeries(escapedMarketSource, &error), qPrintable(error));
        const auto marketBackslash = market.loadInstrumentCatalog(QStringLiteral("\\"), 10, 0, &error);
        QVERIFY2(marketBackslash.has_value(), qPrintable(error));
        QCOMPARE(marketBackslash->entries.size(), 1);
        QCOMPARE(marketBackslash->entries.first().providerId, QStringLiteral("slash\\provider"));

        SqliteCanonicalDatasetStore economic(QStringLiteral(":memory:"));
        QVERIFY2(economic.open(&error), qPrintable(error));
        const auto economicSource = economicFixture();
        QVERIFY2(economic.upsertDataset(economicSource, nullptr, &error), qPrintable(error));
        const auto economicMatch = economic.loadDatasetCatalog(QStringLiteral("DATASET"), 10, 0, &error);
        QVERIFY2(economicMatch.has_value(), qPrintable(error));
        QCOMPARE(economicMatch->entries.size(), 1);
        const auto economicPercent = economic.loadDatasetCatalog(QStringLiteral("%"), 10, 0, &error);
        QVERIFY2(economicPercent.has_value(), qPrintable(error));
        QVERIFY(economicPercent->entries.isEmpty());
        const auto economicUnderscore = economic.loadDatasetCatalog(QStringLiteral("__"), 10, 0, &error);
        QVERIFY2(economicUnderscore.has_value(), qPrintable(error));
        QVERIFY(economicUnderscore->entries.isEmpty());

        auto escapedEconomicSource = economicFixture();
        escapedEconomicSource.providerId = QStringLiteral("slash\\provider");
        escapedEconomicSource.datasetId = QStringLiteral("dataset.backslash");
        for (auto &observation : escapedEconomicSource.observations) {
            observation.providerId = escapedEconomicSource.providerId;
            observation.datasetId = escapedEconomicSource.datasetId;
        }
        QVERIFY2(economic.upsertDataset(escapedEconomicSource, nullptr, &error), qPrintable(error));
        const auto economicBackslash = economic.loadDatasetCatalog(QStringLiteral("\\"), 10, 0, &error);
        QVERIFY2(economicBackslash.has_value(), qPrintable(error));
        QCOMPARE(economicBackslash->entries.size(), 1);
        QCOMPARE(economicBackslash->entries.first().providerId, QStringLiteral("slash\\provider"));
    }

    void rejectsWrongDomainAndMissingDataset() {
        SqliteMarketDataStore market(QStringLiteral(":memory:"));
        QString error;
        QVERIFY2(market.open(&error), qPrintable(error));
        ExplorerQuerySpecification economicQuery;
        economicQuery.domain = ExplorerDomain::Economic;
        QVERIFY(!market.querySeries(QStringLiteral("p"), QStringLiteral("i"),
                                    QStringLiteral("1d"), economicQuery, &error));
        QVERIFY(error.contains(QStringLiteral("Market store")));

        SqliteCanonicalDatasetStore economic(QStringLiteral(":memory:"));
        QVERIFY2(economic.open(&error), qPrintable(error));
        ExplorerQuerySpecification marketQuery;
        marketQuery.domain = ExplorerDomain::Market;
        QVERIFY(!economic.queryDataset(QStringLiteral("p"), QStringLiteral("d"),
                                       marketQuery, &error));
        QVERIFY(error.contains(QStringLiteral("Economic store")));
    }
};

QTEST_GUILESS_MAIN(ExplorerStoreQueryExecutionTest)
#include "tst_explorer_store_query_execution.moc"
