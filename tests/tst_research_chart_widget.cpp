#include "app/ResearchChartWidget.h"

#include <QDate>
#include <QDateTime>
#include <QTimeZone>
#include <QtTest>

class ResearchChartWidgetTest final : public QObject {
    Q_OBJECT

private slots:
    void startsEmptyAndClears() {
        oqt::app::ResearchChartWidget widget;
        QVERIFY(!widget.hasData());
        QCOMPARE(widget.dataPointCount(), qsizetype(0));

        oqt::data::CanonicalMarketBar bar;
        bar.timestamp = QDateTime::fromString(QStringLiteral("2026-01-02T00:00:00Z"), Qt::ISODate);
        bar.open = 10.0;
        bar.high = 12.0;
        bar.low = 9.0;
        bar.close = 11.0;
        widget.setMarketBars({bar});
        QVERIFY(widget.hasData());
        QCOMPARE(widget.dataPointCount(), qsizetype(1));

        widget.clearData();
        QVERIFY(!widget.hasData());
        QCOMPARE(widget.dataPointCount(), qsizetype(0));
    }

    void marketBarsAreCountedAsChartPoints() {
        oqt::app::ResearchChartWidget widget;
        QVector<oqt::data::CanonicalMarketBar> bars;
        for (int i = 0; i < 3; ++i) {
            oqt::data::CanonicalMarketBar bar;
            bar.timestamp = QDateTime::fromSecsSinceEpoch(i + 1, QTimeZone::UTC);
            bar.open = 10.0 + i;
            bar.high = 12.0 + i;
            bar.low = 9.0 + i;
            bar.close = 11.0 + i;
            bars.append(bar);
        }

        widget.setMarketBars(bars);
        QVERIFY(widget.hasData());
        QCOMPARE(widget.dataPointCount(), qsizetype(3));
    }

    void economicChartIgnoresMissingOrInvalidPoints() {
        oqt::app::ResearchChartWidget widget;
        QVector<oqt::data::CanonicalObservation> observations;

        oqt::data::CanonicalObservation valid;
        valid.seriesId = QStringLiteral("GDP");
        valid.period = QDate(2026, 1, 1);
        valid.value = 123.4;
        observations.append(valid);

        oqt::data::CanonicalObservation missingValue;
        missingValue.seriesId = QStringLiteral("GDP");
        missingValue.period = QDate(2026, 2, 1);
        observations.append(missingValue);

        oqt::data::CanonicalObservation invalidPeriod;
        invalidPeriod.seriesId = QStringLiteral("GDP");
        invalidPeriod.value = 125.0;
        observations.append(invalidPeriod);

        widget.setEconomicObservations(observations);
        QVERIFY(widget.hasData());
        QCOMPARE(widget.dataPointCount(), qsizetype(1));

        observations.removeFirst();
        widget.setEconomicObservations(observations);
        QVERIFY(!widget.hasData());
        QCOMPARE(widget.dataPointCount(), qsizetype(0));
    }

    void marketOverlaysAreStoredAndClearedWithChartData() {
        oqt::app::ResearchChartWidget widget;
        oqt::data::CanonicalMarketBar bar;
        bar.timestamp = QDateTime::fromSecsSinceEpoch(1, QTimeZone::UTC);
        bar.open = 1.0; bar.high = 2.0; bar.low = 0.5; bar.close = 1.5;
        widget.setMarketBars({bar});
        auto sma = oqt::application::MarketMovingAverages::sma({bar}, 1);
        QVERIFY(sma);
        widget.setMarketOverlays({*sma});
        QCOMPARE(widget.overlayCount(), qsizetype(1));
        widget.setEconomicObservations({});
        QCOMPARE(widget.overlayCount(), qsizetype(0));
    }

    void switchingChartModesReplacesPreviousData() {
        oqt::app::ResearchChartWidget widget;
        oqt::data::CanonicalMarketBar bar;
        bar.timestamp = QDateTime::fromSecsSinceEpoch(1, QTimeZone::UTC);
        bar.open = 1.0;
        bar.high = 2.0;
        bar.low = 0.5;
        bar.close = 1.5;
        widget.setMarketBars({bar});
        QCOMPARE(widget.dataPointCount(), qsizetype(1));

        oqt::data::CanonicalObservation observation;
        observation.period = QDate(2026, 1, 1);
        observation.value = 7.0;
        widget.setEconomicObservations({observation});
        QCOMPARE(widget.dataPointCount(), qsizetype(1));

        widget.clearData();
        QVERIFY(!widget.hasData());
    }
};

QTEST_MAIN(ResearchChartWidgetTest)

#include "tst_research_chart_widget.moc"
