#include "app/AppCompositionRoot.h"

#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QTimeZone>
#include <QtTest>

class AppCompositionRootTest final : public QObject {
    Q_OBJECT

private slots:
    void marketExplorerQueryBoundsDisplayRows() {
        oqt::application::MarketExplorerQuery query(
            [](const QString& provider, const QString& instrument, const QString& interval,
               qsizetype pageSize, qint64 offset, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>> {
                oqt::data::CanonicalMarketSeries series;
                series.providerId = provider;
                series.instrumentId = instrument;
                series.interval = interval;
                for (int i = 0; i < 3; ++i) {
                    oqt::data::CanonicalMarketBar bar;
                    bar.timestamp = QDateTime::fromSecsSinceEpoch(i + 1, QTimeZone::UTC);
                    bar.open = 1.0; bar.high = 2.0; bar.low = 0.5; bar.close = 1.5;
                    series.bars.append(bar);
                }
                series.bars.remove(0, static_cast<qsizetype>(offset));
                if (series.bars.size() > pageSize) series.bars.removeLast();
                return oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>{
                    std::move(series), offset == 0, offset, pageSize};
            });
        QString error;
        const auto result = query.execute("yahoo_finance", "AAPL", "1d", &error, 2);
        QVERIFY2(result.has_value(), qPrintable(error));
        QCOMPARE(result->series.bars.size(), 2);
        QVERIFY(result->displayTruncated);
        QCOMPARE(result->series.bars.first().timestamp.toSecsSinceEpoch(), qint64(1));
        QVERIFY(result->hasMore);
        QCOMPARE(result->nextOffset, qint64(2));
        QCOMPARE(result->pageSize, qsizetype(2));
    }

    void marketSpecificationIsForwardedToApplicationLoader() {
        bool called = false;
        bool argumentsMatch = false;
        oqt::application::MarketExplorerQuery query(
            [&called, &argumentsMatch](const QString& provider, const QString& instrument,
                      const QString& interval,
                      const oqt::application::ExplorerQuerySpecification& specification,
                      QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>> {
                called = true;
                argumentsMatch = provider == QStringLiteral("yahoo_finance")
                    && instrument == QStringLiteral("AAPL")
                    && interval == QStringLiteral("1d")
                    && specification.domain == oqt::application::ExplorerDomain::Market
                    && specification.pageSize == 25 && specification.offset == 50
                    && specification.filters.size() == 1
                    && specification.filters.first().field == oqt::application::ExplorerField::Close
                    && specification.filters.first().value == QStringLiteral("100");
                oqt::data::CanonicalMarketSeries series;
                series.providerId = provider;
                series.instrumentId = instrument;
                series.interval = interval;
                return oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>{
                    std::move(series), true, specification.offset, specification.pageSize};
            });
        oqt::application::ExplorerQuerySpecification specification;
        specification.domain = oqt::application::ExplorerDomain::Market;
        specification.pageSize = 25;
        specification.offset = 50;
        specification.filters.append({oqt::application::ExplorerField::Close,
                                      oqt::application::FilterOperator::GreaterThan,
                                      QStringLiteral("100")});
        QString error;
        const auto result = query.execute("yahoo_finance", "AAPL", "1d", specification, &error);
        QVERIFY2(result.has_value(), qPrintable(error));
        QVERIFY(called);
        QVERIFY(argumentsMatch);
        QVERIFY(result->hasMore);
        QCOMPARE(result->nextOffset, qint64(50));
    }

    void marketSpecificationRejectsWrongDomainAndInvalidFilterBeforeLoader() {
        bool called = false;
        oqt::application::MarketExplorerQuery query(
            [&called](const QString&, const QString&, const QString&,
                      const oqt::application::ExplorerQuerySpecification&, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalMarketSeries>> {
                called = true;
                return std::nullopt;
            });
        oqt::application::ExplorerQuerySpecification specification;
        specification.domain = oqt::application::ExplorerDomain::Economic;
        QString error;
        QVERIFY(!query.execute("provider", "instrument", "1d", specification, &error));
        QVERIFY(error.contains("Market"));
        QVERIFY(!called);

        specification.domain = oqt::application::ExplorerDomain::Market;
        specification.filters.append({oqt::application::ExplorerField::Close,
                                      oqt::application::FilterOperator::Equal,
                                      QStringLiteral("not-numeric")});
        QVERIFY(!query.execute("provider", "instrument", "1d", specification, &error));
        QVERIFY(error.contains("finite numeric"));
        QVERIFY(!called);
    }

    void economicSpecificationIsForwardedToApplicationLoader() {
        bool called = false;
        bool argumentsMatch = false;
        oqt::application::EconomicDataExplorerQuery query(
            [&called, &argumentsMatch](const QString& provider, const QString& dataset,
                      const oqt::application::ExplorerQuerySpecification& specification,
                      QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalDataset>> {
                called = true;
                argumentsMatch = provider == QStringLiteral("fred")
                    && dataset == QStringLiteral("fred.gdp")
                    && specification.domain == oqt::application::ExplorerDomain::Economic
                    && specification.pageSize == 40 && specification.offset == 80
                    && specification.filterLogic == oqt::application::FilterLogic::Any
                    && specification.filters.size() == 1;
                oqt::data::CanonicalDataset data;
                data.providerId = provider;
                data.datasetId = dataset;
                return oqt::application::QueryPage<oqt::data::CanonicalDataset>{
                    std::move(data), false, specification.offset, specification.pageSize};
            });
        oqt::application::ExplorerQuerySpecification specification;
        specification.domain = oqt::application::ExplorerDomain::Economic;
        specification.pageSize = 40;
        specification.offset = 80;
        specification.filterLogic = oqt::application::FilterLogic::Any;
        specification.filters.append({oqt::application::ExplorerField::SeriesId,
                                      oqt::application::FilterOperator::Contains,
                                      QStringLiteral("GDP")});
        QString error;
        const auto result = query.execute("fred", "fred.gdp", specification, &error);
        QVERIFY2(result.has_value(), qPrintable(error));
        QVERIFY(called);
        QVERIFY(argumentsMatch);
        QVERIFY(!result->hasMore);
        QCOMPARE(result->nextOffset, qint64(80));
    }

    void economicSpecificationRejectsWrongDomain() {
        bool called = false;
        oqt::application::EconomicDataExplorerQuery query(
            [&called](const QString&, const QString&,
                      const oqt::application::ExplorerQuerySpecification&, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalDataset>> {
                called = true;
                return std::nullopt;
            });
        oqt::application::ExplorerQuerySpecification specification;
        specification.domain = oqt::application::ExplorerDomain::Market;
        QString error;
        QVERIFY(!query.execute("fred", "fred.gdp", specification, &error));
        QVERIFY(error.contains("Economic"));
        QVERIFY(!called);
    }

    void economicExplorerQueryValidatesRequiredIdentifiers() {
        oqt::application::EconomicDataExplorerQuery query(
            [](const QString&, const QString&, qsizetype, qint64, QString*)
                -> std::optional<oqt::application::QueryPage<oqt::data::CanonicalDataset>> {
                return oqt::application::QueryPage<oqt::data::CanonicalDataset>{};
            });
        QString error;
        QVERIFY(!query.execute("fred", "", &error).has_value());
        QVERIFY(error.contains("dataset"));
    }

    void initializesSeparatePersistentDatabases() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        oqt::app::AppCompositionRoot composition;
        oqt::app::AppCompositionConfig config;
        config.appDataDirectory = directory.path();
        QString error;
        QVERIFY2(composition.initialize(config, &error), qPrintable(error));
        QVERIFY(composition.marketStatus().available);
        QVERIFY(composition.watchlistWorkspace() != nullptr);
        QVERIFY(composition.economicStatus().available);
        QVERIFY(QFile::exists(composition.marketDatabasePath()));
        QVERIFY(QFile::exists(composition.economicDatabasePath()));
        QVERIFY(composition.marketDatabasePath() != composition.economicDatabasePath());
        QVERIFY(composition.marketRefreshService() != nullptr);
        QVERIFY(composition.economicRefreshService() != nullptr);
        const auto* bls = composition.economicProviderCatalog().provider(QStringLiteral("bls"));
        QVERIFY(bls != nullptr);
        QCOMPARE(bls->authentication, oqt::application::EconomicProviderAuthentication::None);
        QVERIFY(!bls->capabilities.supportsVintages);
        QVERIFY(!bls->capabilities.supportsDatasetDiscovery);
        QVERIFY(composition.marketExplorerQuery() != nullptr);
        QVERIFY(composition.economicDataExplorerQuery() != nullptr);
        QVERIFY(composition.marketInstrumentCatalogQuery() != nullptr);
        QVERIFY(composition.economicDatasetCatalogQuery() != nullptr);
        QVERIFY(composition.macroCalendarQuery() != nullptr);
        const auto marketCatalog = composition.marketInstrumentCatalogQuery()->execute({}, 10, 0, &error);
        QVERIFY2(marketCatalog.has_value(), qPrintable(error));
        QVERIFY(marketCatalog->entries.isEmpty());
        const auto economicCatalog = composition.economicDatasetCatalogQuery()->execute({}, 10, 0, &error);
        QVERIFY2(economicCatalog.has_value(), qPrintable(error));
        QVERIFY(economicCatalog->entries.isEmpty());

        oqt::data::MacroEventRevision event;
        event.providerId = QStringLiteral("fixture");
        event.eventId = QStringLiteral("us.cpi.2026-11");
        event.revisionId = QStringLiteral("r1");
        event.sourceUrl = QStringLiteral("https://example.invalid/calendar");
        event.eventType = QStringLiteral("inflation");
        event.geography = QStringLiteral("US");
        event.scheduledAt = QDateTime::fromString(
            QStringLiteral("2026-12-10T08:30:00-05:00"), Qt::ISODate);
        event.timeZoneId = QStringLiteral("America/New_York");
        event.forecastValue = 3.2;
        event.unit = QStringLiteral("percent");
        event.status = oqt::data::MacroEventStatus::Scheduled;
        event.revisedAt = QDateTime::fromString(
            QStringLiteral("2026-11-29T12:00:00Z"), Qt::ISODate);
        QVERIFY2(composition.persistMacroEventRevision(event, &error), qPrintable(error));

        oqt::data::MacroEventQuery eventQuery;
        eventQuery.fromUtc = QDateTime::fromString(
            QStringLiteral("2026-12-01T00:00:00Z"), Qt::ISODate);
        eventQuery.toUtc = QDateTime::fromString(
            QStringLiteral("2026-12-31T23:59:59Z"), Qt::ISODate);
        const auto events = composition.queryMacroEvents(eventQuery, &error);
        QVERIFY2(events.has_value(), qPrintable(error));
        QCOMPARE(events->events.size(), qsizetype(1));
        QCOMPARE(events->events.first().eventId, event.eventId);
        oqt::application::MacroCalendarQuerySpecification calendarSpec;
        calendarSpec.fromUtc = eventQuery.fromUtc;
        calendarSpec.toUtc = eventQuery.toUtc;
        const auto calendarPage = composition.macroCalendarQuery()->execute(calendarSpec, &error);
        QVERIFY2(calendarPage.has_value(), qPrintable(error));
        QCOMPARE(calendarPage->events.size(), qsizetype(1));
        QCOMPARE(calendarPage->events.first().eventId, event.eventId);
    }

    void economicDatabaseFailureDoesNotDisableMarketModule() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString blockedPath = QDir(directory.path()).filePath("economic.sqlite");
        QVERIFY(QDir().mkpath(blockedPath));
        oqt::app::AppCompositionConfig config;
        config.appDataDirectory = directory.path();
        config.marketDatabasePath = QDir(directory.path()).filePath("market.sqlite");
        config.economicDatabasePath = blockedPath;
        oqt::app::AppCompositionRoot composition;
        QString error;
        QVERIFY(composition.initialize(config, &error));
        QVERIFY(composition.marketStatus().available);
        QVERIFY(!composition.economicStatus().available);
        QVERIFY(!composition.economicStatus().errorMessage.isEmpty());
        QVERIFY(QFile::exists(composition.marketDatabasePath()));
        QVERIFY(composition.marketRefreshService() != nullptr);
        QVERIFY(composition.economicRefreshService() == nullptr);
        QVERIFY(composition.economicDataExplorerQuery() == nullptr);
        QVERIFY(composition.economicDatasetCatalogQuery() == nullptr);
        const auto marketCatalog = composition.marketInstrumentCatalogQuery()->execute({}, 10, 0, &error);
        QVERIFY2(marketCatalog.has_value(), qPrintable(error));
        QVERIFY(marketCatalog->entries.isEmpty());
    }

    void marketDatabaseFailureDoesNotDisableEconomicModule() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString blockedPath = QDir(directory.path()).filePath("market.sqlite");
        QVERIFY(QDir().mkpath(blockedPath));
        oqt::app::AppCompositionConfig config;
        config.appDataDirectory = directory.path();
        config.marketDatabasePath = blockedPath;
        config.economicDatabasePath = QDir(directory.path()).filePath("economic.sqlite");
        oqt::app::AppCompositionRoot composition;
        QString error;
        QVERIFY(composition.initialize(config, &error));
        QVERIFY(!composition.marketStatus().available);
        QVERIFY(composition.watchlistWorkspace() == nullptr);
        QVERIFY(composition.economicStatus().available);
        QVERIFY(!composition.marketStatus().errorMessage.isEmpty());
        QVERIFY(QFile::exists(composition.economicDatabasePath()));
        QVERIFY(composition.marketRefreshService() == nullptr);
        QVERIFY(composition.marketExplorerQuery() == nullptr);
        QVERIFY(composition.marketInstrumentCatalogQuery() == nullptr);
        QVERIFY(composition.economicRefreshService() != nullptr);
        const auto economicCatalog = composition.economicDatasetCatalogQuery()->execute({}, 10, 0, &error);
        QVERIFY2(economicCatalog.has_value(), qPrintable(error));
        QVERIFY(economicCatalog->entries.isEmpty());
    }

    void rejectsDatabasePathCollision() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const QString sharedPath = QDir(directory.path()).filePath("shared.sqlite");
        oqt::app::AppCompositionConfig config;
        config.appDataDirectory = directory.path();
        config.marketDatabasePath = sharedPath;
        config.economicDatabasePath = sharedPath;
        oqt::app::AppCompositionRoot composition;
        QString error;
        QVERIFY(!composition.initialize(config, &error));
        QVERIFY(error.contains("different files"));
        QVERIFY(!composition.marketStatus().available);
        QVERIFY(!composition.economicStatus().available);
    }

    void missingFredKeyIsReportedWithoutStartingRequest() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        oqt::app::AppCompositionConfig config;
        config.appDataDirectory = directory.path();
        oqt::app::AppCompositionRoot composition;
        QString error;
        QVERIFY(composition.initialize(config, &error));
        QVERIFY(composition.economicStatus().available);
        qunsetenv("OQT_FRED_API_KEY");
        oqt::providers::FredObservationRequest request;
        request.seriesId = QStringLiteral("GDP");
        QVERIFY(!composition.refreshEconomicData(request, QStringLiteral("fred.gdp"),
                                                 QStringLiteral("no-key"), &error));
        QVERIFY(error.contains("OQT_FRED_API_KEY"));
    }
};

QTEST_GUILESS_MAIN(AppCompositionRootTest)

#include "tst_app_composition_root.moc"
