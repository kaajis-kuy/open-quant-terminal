#include "application/WatchlistWorkspace.h"
#include "core/storage/SqliteMarketDataStore.h"
#include "core/storage/SqliteWatchlistStore.h"
#include "core/data/CanonicalInstrument.h"

#include <QTemporaryDir>
#include <QtTest>

class WatchlistWorkspaceTest final : public QObject {
    Q_OBJECT
private slots:
    void explicitEvaluationReadsOnlyPersistedBarsAndIsIdempotent() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString path = directory.filePath(QStringLiteral("market.sqlite"));
        oqt::storage::SqliteMarketDataStore market(path);
        QString error;
        QVERIFY2(market.open(&error), qPrintable(error));

        oqt::data::CanonicalInstrument instrument;
        instrument.instrumentId = QStringLiteral("instrument-1");
        instrument.assetClass = QStringLiteral("equity");
        instrument.symbol = QStringLiteral("ABC");
        instrument.name = QStringLiteral("Example Corp");
        QVERIFY2(market.saveInstrument(instrument, &error), qPrintable(error));

        oqt::data::CanonicalMarketSeries series;
        series.providerId = QStringLiteral("fixture");
        series.instrumentId = instrument.instrumentId;
        series.providerSymbol = QStringLiteral("ABC");
        series.interval = QStringLiteral("1d");
        const auto timestamp = [](int day) {
            return QDateTime(QDate(2026, 1, day), QTime(0, 0), Qt::UTC);
        };
        series.bars.append({timestamp(1), 9.0, 10.0, 8.0, 9.0, std::nullopt, std::nullopt});
        series.bars.append({timestamp(2), 11.0, 12.0, 10.0, 11.0, std::nullopt, std::nullopt});
        QVERIFY2(market.saveSeries(series, &error), qPrintable(error));

        oqt::storage::SqliteWatchlistStore persistence(path);
        QVERIFY2(persistence.open(&error), qPrintable(error));
        oqt::application::WatchlistWorkspace workspace(persistence, market);
        oqt::data::LocalAlertRule rule;
        rule.id = QStringLiteral("rule-1");
        rule.instrumentId = instrument.instrumentId;
        rule.providerId = series.providerId;
        rule.interval = series.interval;
        rule.threshold = 10.0;
        auto missingSeriesRule = rule;
        missingSeriesRule.id = QStringLiteral("missing-series-rule");
        missingSeriesRule.providerId = QStringLiteral("not-persisted");
        QVERIFY(!workspace.saveAlertRule(missingSeriesRule, &error));
        QVERIFY2(workspace.saveAlertRule(rule, &error), qPrintable(error));

        const auto catalog = market.loadInstrumentCatalog(instrument.instrumentId, 500, 0, &error);
        QVERIFY2(catalog.has_value(), qPrintable(error));
        QCOMPARE(catalog->entries.size(), qsizetype(1));
        QCOMPARE(catalog->entries.first().candleCount, qint64(2));
        const auto savedPage = market.loadSeriesPage(series.providerId, series.instrumentId,
                                                     series.interval, 5000, 0, &error);
        QVERIFY2(savedPage.has_value(), qPrintable(error));
        QCOMPARE(savedPage->series.bars.size(), qsizetype(2));
        QCOMPARE(savedPage->series.bars.at(0).close, 9.0);
        QCOMPARE(savedPage->series.bars.at(1).close, 11.0);
        QCOMPARE(oqt::data::evaluateLocalAlert(rule, savedPage->series.bars,
                    QDateTime::currentDateTimeUtc()).size(), qsizetype(1));

        qsizetype matches = 0;
        QVERIFY2(workspace.evaluateSavedData(&matches, &error), qPrintable(error));
        QCOMPARE(matches, qsizetype(1));
        QCOMPARE(workspace.loadAlertEvents(10, &error).size(), qsizetype(1));

        matches = 0;
        QVERIFY2(workspace.evaluateSavedData(&matches, &error), qPrintable(error));
        QCOMPARE(matches, qsizetype(1));
        QCOMPARE(workspace.loadAlertEvents(10, &error).size(), qsizetype(1));
    }
};

QTEST_GUILESS_MAIN(WatchlistWorkspaceTest)
#include "tst_watchlist_workspace.moc"
