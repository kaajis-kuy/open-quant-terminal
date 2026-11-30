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

    void genericPricePaneSeriesRequireExactTimestampAlignment() {
        oqt::app::ResearchChartWidget widget;
        oqt::data::CanonicalMarketBar first;
        first.timestamp = QDateTime::fromSecsSinceEpoch(100, QTimeZone::UTC);
        first.open = 10.0; first.high = 12.0; first.low = 9.0; first.close = 11.0;
        auto second = first;
        second.timestamp = QDateTime::fromSecsSinceEpoch(200, QTimeZone::UTC);
        widget.setMarketBars({first, second});

        oqt::application::IndicatorOutputSeries output;
        output.outputId = QStringLiteral("sma");
        output.label = QStringLiteral("SMA 2");
        output.points = {{first.timestamp, 10.0}, {second.timestamp, 11.0}};
        QVERIFY(widget.setPricePaneSeries({output}));
        QCOMPARE(widget.overlayCount(), qsizetype(1));

        output.points[1].timestamp = first.timestamp;
        QVERIFY(!widget.setPricePaneSeries({output}));
        QCOMPARE(widget.overlayCount(), qsizetype(1));
    }
    void oscillatorPanesValidateAlignmentAndStoreIndependentSeries() {
        oqt::app::ResearchChartWidget widget;
        oqt::data::CanonicalMarketBar first;
        first.timestamp = QDateTime::fromSecsSinceEpoch(100, QTimeZone::UTC);
        first.open = 10.0; first.high = 12.0; first.low = 9.0; first.close = 11.0;
        auto second = first;
        second.timestamp = QDateTime::fromSecsSinceEpoch(200, QTimeZone::UTC);
        widget.setMarketBars({first, second});

        oqt::application::ChartPane pane;
        pane.id = QStringLiteral("rsi-instance");
        pane.title = QStringLiteral("RSI 14");
        pane.kind = oqt::application::IndicatorPaneKind::Oscillator;
        pane.scale = oqt::application::IndicatorScaleKind::FixedRange;
        oqt::application::IndicatorOutputSeries output;
        output.outputId = QStringLiteral("rsi");
        output.label = QStringLiteral("RSI");
        output.points = {{first.timestamp, 45.0}, {second.timestamp, 60.0}};
        pane.series.append(output);
        QVERIFY(widget.setIndicatorPanes({pane}));
        QCOMPARE(widget.indicatorPaneCount(), qsizetype(1));

        pane.series[0].points[1].timestamp = first.timestamp;
        QVERIFY(!widget.setIndicatorPanes({pane}));
        QCOMPARE(widget.indicatorPaneCount(), qsizetype(1));

        oqt::application::ChartPane invalidPane;
        invalidPane.kind = oqt::application::IndicatorPaneKind::Price;
        QVERIFY(!widget.setIndicatorPanes({invalidPane}));
        QCOMPARE(widget.indicatorPaneCount(), qsizetype(1));

        widget.clearData();
        QCOMPARE(widget.indicatorPaneCount(), qsizetype(0));
    }

    void paneVisibilityOrderingAndDuplicateIdentityAreValidated() {
        oqt::app::ResearchChartWidget widget;
        oqt::data::CanonicalMarketBar first;
        first.timestamp = QDateTime::fromSecsSinceEpoch(100, QTimeZone::UTC);
        first.open = 10.0; first.high = 12.0; first.low = 9.0; first.close = 11.0;
        widget.setMarketBars({first});

        oqt::application::ChartPane rsi;
        rsi.id = QStringLiteral("rsi-instance");
        rsi.title = QStringLiteral("RSI");
        rsi.kind = oqt::application::IndicatorPaneKind::Oscillator;
        rsi.visible = false;
        oqt::application::IndicatorOutputSeries rsiSeries;
        rsiSeries.outputId = QStringLiteral("rsi");
        rsiSeries.points = {{first.timestamp, 50.0}};
        rsi.series.append(rsiSeries);

        auto macd = rsi;
        macd.id = QStringLiteral("macd-instance");
        macd.title = QStringLiteral("MACD");
        macd.visible = true;
        macd.series[0].outputId = QStringLiteral("macd");
        macd.series[0].points[0].value = 1.5;

        QVERIFY(widget.setIndicatorPanes({rsi, macd}));
        QCOMPARE(widget.indicatorPaneCount(), qsizetype(1));
        QCOMPARE(widget.visibleIndicatorPaneIds(), QVector<QString>({QStringLiteral("macd-instance")}));

        rsi.visible = true;
        QVERIFY(widget.setIndicatorPanes({rsi, macd}));
        QCOMPARE(widget.visibleIndicatorPaneIds(),
                 QVector<QString>({QStringLiteral("rsi-instance"), QStringLiteral("macd-instance")}));
        QVERIFY(widget.setIndicatorPanes({macd, rsi}));
        QCOMPARE(widget.visibleIndicatorPaneIds(),
                 QVector<QString>({QStringLiteral("macd-instance"), QStringLiteral("rsi-instance")}));

        auto duplicate = macd;
        duplicate.id = macd.id;
        QVERIFY(!widget.setIndicatorPanes({macd, duplicate}));
        QCOMPARE(widget.indicatorPaneCount(), qsizetype(2));
        QCOMPARE(widget.visibleIndicatorPaneIds(),
                 QVector<QString>({QStringLiteral("macd-instance"), QStringLiteral("rsi-instance")}));

        auto blank = rsi;
        blank.id = QStringLiteral("  ");
        QVERIFY(!widget.setIndicatorPanes({blank}));
        QCOMPARE(widget.indicatorPaneCount(), qsizetype(2));
    }


    void volumePaneSeriesValidateAlignmentAndPreservePreviousState() {
        oqt::app::ResearchChartWidget widget;
        oqt::data::CanonicalMarketBar first;
        first.timestamp = QDateTime::fromSecsSinceEpoch(100, QTimeZone::UTC);
        first.open = 10.0; first.high = 12.0; first.low = 9.0; first.close = 11.0;
        first.volume = 100.0;
        auto second = first;
        second.timestamp = QDateTime::fromSecsSinceEpoch(200, QTimeZone::UTC);
        second.volume = 200.0;
        widget.setMarketBars({first, second});

        oqt::application::IndicatorOutputSeries obv;
        obv.outputId = QStringLiteral("obv");
        obv.label = QStringLiteral("OBV");
        obv.points = {{first.timestamp, 0.0}, {second.timestamp, 200.0}};
        QVERIFY(widget.setVolumePaneSeries({obv}));

        obv.points[1].timestamp = first.timestamp;
        QVERIFY(!widget.setVolumePaneSeries({obv}));
        obv.points[1].timestamp = second.timestamp;
        obv.points[1].value = std::numeric_limits<double>::infinity();
        QVERIFY(!widget.setVolumePaneSeries({obv}));

        widget.setEconomicObservations({});
        QVERIFY(widget.setVolumePaneSeries({}));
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
