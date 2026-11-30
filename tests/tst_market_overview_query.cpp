#include "application/MarketOverviewQuery.h"

#include <QtTest>

using namespace oqt;
using namespace oqt::application;

class MarketOverviewQueryTest final : public QObject {
    Q_OBJECT

private:
    static data::MarketInstrumentCatalogEntry entry(
        const QString& symbol, qint64 count = 2,
        data::DataStatus quality = data::DataStatus::Ok) {
        data::MarketInstrumentCatalogEntry value;
        value.providerId = QStringLiteral("provider");
        value.instrumentId = symbol;
        value.providerSymbol = symbol;
        value.interval = QStringLiteral("1d");
        value.candleCount = count;
        value.qualityStatus = quality;
        value.latestCandleAt = QDateTime::fromString(
            QStringLiteral("2026-11-30T00:00:00Z"), Qt::ISODate);
        value.retrievedAt = QDateTime::fromString(
            QStringLiteral("2026-11-30T01:00:00Z"), Qt::ISODate);
        return value;
    }

    static data::CanonicalMarketSeries series(double previous, double latest) {
        data::CanonicalMarketSeries value;
        value.providerId = QStringLiteral("provider");
        value.instrumentId = QStringLiteral("TEST");
        value.interval = QStringLiteral("1d");
        data::CanonicalMarketBar first;
        first.timestamp = QDateTime::fromString(
            QStringLiteral("2026-11-28T00:00:00Z"), Qt::ISODate);
        first.close = previous;
        data::CanonicalMarketBar second;
        second.timestamp = QDateTime::fromString(
            QStringLiteral("2026-11-29T00:00:00Z"), Qt::ISODate);
        second.close = latest;
        value.bars = {first, second};
        return value;
    }

private slots:
    void computesChangeAndPreservesProvenance() {
        MarketOverviewQuery query([](const data::MarketInstrumentCatalogEntry&, QString*) {
            return std::optional<data::CanonicalMarketSeries>(series(100.0, 105.0));
        });
        const auto result = query.execute({entry(QStringLiteral("TEST"))});
        QVERIFY(result);
        QCOMPARE(result->instruments.size(), 1);
        const auto& row = result->instruments.first();
        QCOMPARE(row.status, QStringLiteral("READY"));
        QVERIFY(row.latestClose);
        QCOMPARE(*row.latestClose, 105.0);
        QVERIFY(row.percentageChange);
        QCOMPARE(*row.percentageChange, 5.0);
        QCOMPARE(row.catalogEntry.retrievedAt,
                 entry(QStringLiteral("TEST")).retrievedAt);
        QCOMPARE(row.candleTimestamp.toUTC(),
                 QDateTime::fromString(QStringLiteral("2026-11-29T00:00:00Z"), Qt::ISODate));
    }

    void zeroPreviousCloseDoesNotProducePercentage() {
        MarketOverviewQuery query([](const data::MarketInstrumentCatalogEntry&, QString*) {
            return std::optional<data::CanonicalMarketSeries>(series(0.0, 12.0));
        });
        const auto result = query.execute({entry(QStringLiteral("ZERO"))});
        QVERIFY(result);
        QVERIFY(!result->instruments.first().percentageChange);
        QCOMPARE(result->instruments.first().changeUnavailableReason,
                 QStringLiteral("Previous close is zero"));
    }

    void missingAndUnavailableSeriesRemainExplicit() {
        MarketOverviewQuery query([](const data::MarketInstrumentCatalogEntry& value, QString* error)
            -> std::optional<data::CanonicalMarketSeries> {
            if (value.instrumentId == QStringLiteral("FAIL")) {
                if (error) *error = QStringLiteral("read failed");
                return std::nullopt;
            }
            return data::CanonicalMarketSeries{};
        });
        const auto result = query.execute({entry(QStringLiteral("EMPTY"), 0),
                                            entry(QStringLiteral("FAIL"))});
        QVERIFY(result);
        QCOMPARE(result->instruments.at(0).status, QStringLiteral("EMPTY"));
        QCOMPARE(result->instruments.at(1).status, QStringLiteral("UNAVAILABLE"));
        QCOMPARE(result->instruments.at(1).errorMessage, QStringLiteral("read failed"));
    }


    void partialQualityIsNotReportedAsReady() {
        MarketOverviewQuery query([](const data::MarketInstrumentCatalogEntry&, QString*) {
            return std::optional<data::CanonicalMarketSeries>(series(100.0, 101.0));
        });
        const auto result = query.execute({entry(QStringLiteral("PARTIAL"), 2,
                                                  data::DataStatus::Partial)});
        QVERIFY(result);
        QCOMPARE(result->instruments.first().status, QStringLiteral("PARTIAL"));
        QVERIFY(result->instruments.first().percentageChange);
    }

    void boundsAndOrderingAreDeterministic() {
        MarketOverviewQuery query([](const data::MarketInstrumentCatalogEntry&, QString*) {
            return std::optional<data::CanonicalMarketSeries>(series(10.0, 11.0));
        });
        const auto result = query.execute({entry(QStringLiteral("ZZZ")),
                                           entry(QStringLiteral("AAA")),
                                           entry(QStringLiteral("MMM"))}, 2);
        QVERIFY(result);
        QCOMPARE(result->instruments.size(), 2);
        QCOMPARE(result->instruments.at(0).catalogEntry.instrumentId, QStringLiteral("AAA"));
        QCOMPARE(result->instruments.at(1).catalogEntry.instrumentId, QStringLiteral("MMM"));
        QVERIFY(result->truncated);
        QCOMPARE(result->totalAvailable, 3);
        QString error;
        QVERIFY(!query.execute({entry(QStringLiteral("A"))}, 51, &error));
        QVERIFY(!error.isEmpty());
    }
};

QTEST_APPLESS_MAIN(MarketOverviewQueryTest)
#include "tst_market_overview_query.moc"
