#include "application/ExplorerCsvExporter.h"

#include <QBuffer>
#include <QTimeZone>
#include <QtTest>

using namespace oqt::application;
using namespace oqt::data;

class ExplorerCsvExporterTest final : public QObject {
    Q_OBJECT

private:
    static MarketSeriesReadModel marketPage(qint64 offset, bool hasMore) {
        MarketSeriesReadModel model;
        model.hasMore = hasMore;
        model.pageSize = ExplorerCsvExporter::kExportPageSize;
        model.nextOffset = offset + 1;
        model.series.providerId = QStringLiteral("provider");
        model.series.instrumentId = QStringLiteral("instrument");
        model.series.interval = QStringLiteral("1d");
        model.series.provenance.sourceUrl = QStringLiteral("https://example.test/a,b");
        model.series.provenance.attributionId = QStringLiteral("Vendor \"A\"");
        model.series.provenance.retrievedAt =
            QDateTime::fromString(QStringLiteral("2026-11-29T00:00:00.000Z"), Qt::ISODateWithMs);
        model.series.quality.status = DataStatus::Partial;
        model.series.quality.isPartial = true;

        CanonicalMarketBar bar;
        bar.timestamp = QDateTime::fromMSecsSinceEpoch(1764374400000, QTimeZone::UTC);
        bar.open = 1.25;
        bar.high = 2.0;
        bar.low = 1.0;
        bar.close = 1.75;
        if (offset == 0) bar.volume = 10.0;
        model.series.bars.append(bar);
        return model;
    }

    static EconomicDatasetReadModel economicPage(qint64 offset, bool hasMore) {
        EconomicDatasetReadModel model;
        model.hasMore = hasMore;
        model.pageSize = ExplorerCsvExporter::kExportPageSize;
        model.nextOffset = offset + 1;
        model.dataset.providerId = QStringLiteral("fred");
        model.dataset.datasetId = QStringLiteral("gdp");
        model.dataset.provenance.sourceUrl = QStringLiteral("https://example.test/economic");
        model.dataset.provenance.attributionId = QStringLiteral("FRED");
        model.dataset.quality.status = DataStatus::Ok;

        CanonicalObservation item;
        item.providerId = QStringLiteral("fred");
        item.datasetId = QStringLiteral("gdp");
        item.seriesId = offset == 0 ? QStringLiteral("GDP, nominal") : QStringLiteral("GDP real");
        item.period = QDate(2026, offset == 0 ? 1 : 2, 1);
        if (offset != 0) item.value = 123.5;
        item.unit = QStringLiteral("USD, billions");
        item.frequency = QStringLiteral("Quarterly");
        item.geography = QStringLiteral("US");
        model.dataset.observations.append(item);
        return model;
    }

private slots:
    void marketExportStreamsEveryPageAndEscapesCsv() {
        QBuffer output;
        QVERIFY(output.open(QIODevice::WriteOnly));
        ExplorerQuerySpecification spec;
        spec.domain = ExplorerDomain::Market;
        spec.filters.append({ExplorerField::Close, FilterOperator::GreaterThan, QStringLiteral("1.5")});
        spec.sorting.append({ExplorerField::Timestamp, SortDirection::Descending});
        QVector<qint64> offsets;
        QVector<QString> filterValues;

        const bool ok = ExplorerCsvExporter::writeMarket(
            &output, spec, QStringLiteral("provider"), QStringLiteral("instrument"),
            QStringLiteral("1d"),
            [&offsets, &filterValues](const ExplorerQuerySpecification& pageSpec, QString*) {
                offsets.append(pageSpec.offset);
                filterValues.append(pageSpec.filters.first().value);
                return std::optional<MarketSeriesReadModel>(
                    marketPage(pageSpec.offset, pageSpec.offset == 0));
            });
        QVERIFY(ok);
        QCOMPARE(offsets, QVector<qint64>({0, 1}));
        QCOMPARE(filterValues, QVector<QString>({QStringLiteral("1.5"), QStringLiteral("1.5")}));
        QCOMPARE(spec.offset, qint64(0)); // exporter takes a copy; caller's page state is unchanged
        QCOMPARE(spec.pageSize, qsizetype(200));

        const QByteArray csv = output.data();
        const QList<QByteArray> lines = csv.trimmed().split('\n');
        QCOMPARE(lines.size(), 3);
        QVERIFY(lines.at(0).contains("timestamp_utc"));
        QVERIFY(lines.at(1).contains("\"https://example.test/a,b\""));
        QVERIFY(lines.at(1).contains("\"Vendor \"\"A\"\"\""));
        QVERIFY(lines.at(1).endsWith(",true,false"));
        QVERIFY(lines.at(2).contains(",1.25,2,1,1.75,,"));
    }

    void economicExportStreamsAllPagesAndPreservesMissingValues() {
        QBuffer output;
        QVERIFY(output.open(QIODevice::WriteOnly));
        ExplorerQuerySpecification spec;
        spec.domain = ExplorerDomain::Economic;
        spec.filterLogic = FilterLogic::Any;
        spec.filters.append({ExplorerField::SeriesId, FilterOperator::Contains, QStringLiteral("GDP")});
        QVector<qint64> offsets;

        const bool ok = ExplorerCsvExporter::writeEconomic(
            &output, spec, QStringLiteral("fred"), QStringLiteral("gdp"),
            [&offsets](const ExplorerQuerySpecification& pageSpec, QString*) {
                offsets.append(pageSpec.offset);
                return std::optional<EconomicDatasetReadModel>(
                    economicPage(pageSpec.offset, pageSpec.offset == 0));
            });
        QVERIFY(ok);
        QCOMPARE(offsets, QVector<qint64>({0, 1}));
        QCOMPARE(spec.offset, qint64(0));
        const QList<QByteArray> lines = output.data().trimmed().split('\n');
        QCOMPARE(lines.size(), 3);
        QVERIFY(lines.at(1).contains("\"GDP, nominal\""));
        QVERIFY(lines.at(1).contains("GDP, nominal"));
        QVERIFY(lines.at(1).contains("USD, billions"));
        QVERIFY(lines.at(2).contains(",123.5,\"USD, billions\","));
        QVERIFY(lines.at(1).contains("GDP, nominal"));
    }

    void exportRejectsWrongDomainAndEmptyPageWithMoreRows() {
        QBuffer output;
        QVERIFY(output.open(QIODevice::WriteOnly));
        ExplorerQuerySpecification wrong;
        wrong.domain = ExplorerDomain::Economic;
        QString error;
        QVERIFY(!ExplorerCsvExporter::writeMarket(
            &output, wrong, QStringLiteral("p"), QStringLiteral("i"), QStringLiteral("1d"),
            [](const ExplorerQuerySpecification&, QString*) {
                return std::optional<MarketSeriesReadModel>(marketPage(0, false));
            }, &error));
        QVERIFY(error.contains(QStringLiteral("wrong Explorer domain")));

        output.buffer().clear();
        output.seek(0);
        ExplorerQuerySpecification market;
        market.domain = ExplorerDomain::Market;
        QVERIFY(!ExplorerCsvExporter::writeMarket(
            &output, market, QStringLiteral("p"), QStringLiteral("i"), QStringLiteral("1d"),
            [](const ExplorerQuerySpecification&, QString*) {
                MarketSeriesReadModel empty;
                empty.hasMore = true;
                return std::optional<MarketSeriesReadModel>(empty);
            }, &error));
        QVERIFY(error.contains(QStringLiteral("empty page")));
    }
};

QTEST_GUILESS_MAIN(ExplorerCsvExporterTest)
#include "tst_explorer_csv_exporter.moc"
