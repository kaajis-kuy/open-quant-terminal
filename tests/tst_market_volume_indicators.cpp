#include "application/MarketVolumeIndicators.h"

#include <QtTest>
#include <QTimeZone>

class MarketVolumeIndicatorsTest final : public QObject {
    Q_OBJECT
private:
    static QVector<oqt::data::CanonicalMarketBar> sampleBars() {
        QVector<oqt::data::CanonicalMarketBar> bars;
        const double closes[] = {10.0, 12.0, 12.0, 9.0, 11.0, 10.0};
        const double volumes[] = {100.0, 200.0, 150.0, 300.0, 250.0, 100.0};
        for (int i = 0; i < 6; ++i) {
            oqt::data::CanonicalMarketBar bar;
            bar.timestamp = QDateTime::fromSecsSinceEpoch(1700000000 + i * 60, QTimeZone::UTC);
            bar.open = closes[i]; bar.close = closes[i];
            bar.high = closes[i] + 1.0; bar.low = closes[i] - 1.0;
            bar.volume = volumes[i];
            bars.append(bar);
        }
        return bars;
    }
    static oqt::application::IndicatorResult calculate(
        const QVector<oqt::data::CanonicalMarketBar>& bars, const QString& id, int period = 2) {
        oqt::application::IndicatorInstanceConfig config;
        config.instanceId = id + QStringLiteral("-instance");
        config.indicatorId = id;
        if (id != QStringLiteral("obv"))
            config.parameters.insert(QStringLiteral("period"), period);
        return oqt::application::MarketVolumeIndicators::calculate(bars, config);
    }
private slots:
    void registryDefinesThreeVolumeIndicators() {
        const auto obv = oqt::application::TechnicalIndicatorRegistry::find(QStringLiteral("obv"));
        const auto sma = oqt::application::TechnicalIndicatorRegistry::find(QStringLiteral("volume_sma"));
        const auto mfi = oqt::application::TechnicalIndicatorRegistry::find(QStringLiteral("mfi"));
        QVERIFY(obv && sma && mfi);
        QCOMPARE(obv->category, oqt::application::IndicatorCategory::Volume);
        QCOMPARE(obv->defaultPane, oqt::application::IndicatorPaneKind::Volume);
        QCOMPARE(sma->scale, oqt::application::IndicatorScaleKind::Volume);
        QCOMPARE(mfi->scale, oqt::application::IndicatorScaleKind::FixedRange);
    }

    void obvTracksRisingFallingAndEqualCloses() {
        auto bars = sampleBars();
        const auto result = calculate(bars, QStringLiteral("obv"));
        QCOMPARE(result.status, oqt::application::IndicatorResultStatus::Ready);
        const auto& points = result.outputs.first().points;
        QCOMPARE(*points.at(0).value, 0.0);
        QCOMPARE(*points.at(1).value, 200.0);
        QCOMPARE(*points.at(2).value, 200.0);
        QCOMPARE(*points.at(3).value, -100.0);
        QCOMPARE(*points.at(4).value, 150.0);
        QCOMPARE(*points.at(5).value, 50.0);
    }

    void obvResetsAtMissingOrNegativeVolume() {
        auto bars = sampleBars();
        bars[2].volume.reset();
        auto result = calculate(bars, QStringLiteral("obv"));
        QVERIFY(!result.outputs.first().points.at(2).value);
        QCOMPARE(*result.outputs.first().points.at(3).value, 0.0);
        bars[4].volume = -1.0;
        result = calculate(bars, QStringLiteral("obv"));
        QVERIFY(!result.outputs.first().points.at(4).value);
        QCOMPARE(*result.outputs.first().points.at(5).value, 0.0);
    }

    void volumeSmaUsesContiguousWindowsAndWarmup() {
        auto bars = sampleBars();
        const auto result = calculate(bars, QStringLiteral("volume_sma"), 3);
        const auto& points = result.outputs.first().points;
        QVERIFY(!points.at(0).value);
        QVERIFY(!points.at(1).value);
        QCOMPARE(*points.at(2).value, 150.0);
        QCOMPARE(*points.at(3).value, 216.66666666666666);
        bars[4].volume = std::numeric_limits<double>::quiet_NaN();
        const auto gapResult = calculate(bars, QStringLiteral("volume_sma"), 2);
        QVERIFY(!gapResult.outputs.first().points.at(4).value);
        QVERIFY(!gapResult.outputs.first().points.at(5).value);
    }

    void mfiHandlesNoPositiveNoNegativeAndFlatFlow() {
        auto bars = sampleBars();
        for (qsizetype i = 0; i < bars.size(); ++i) {
            bars[i].open = bars[i].close = bars[i].high = bars[i].low = 10.0 + i;
            bars[i].volume = 100.0;
        }
        auto rising = calculate(bars, QStringLiteral("mfi"), 2);
        QCOMPARE(*rising.outputs.first().points.at(2).value, 100.0);
        for (qsizetype i = 0; i < bars.size(); ++i)
            bars[i].open = bars[i].close = bars[i].high = bars[i].low = 10.0 - i;
        auto falling = calculate(bars, QStringLiteral("mfi"), 2);
        QCOMPARE(*falling.outputs.first().points.at(2).value, 0.0);
        for (auto& bar : bars)
            bar.open = bar.close = bar.high = bar.low = 10.0;
        auto flat = calculate(bars, QStringLiteral("mfi"), 2);
        QCOMPARE(*flat.outputs.first().points.at(2).value, 50.0);
    }

    void mfiRejectsInvalidOhlcvAndBreaksWindow() {
        auto bars = sampleBars();
        bars[2].high = bars[2].low - 1.0;
        const auto result = calculate(bars, QStringLiteral("mfi"), 2);
        QVERIFY(!result.outputs.first().points.at(2).value);
        QVERIFY(!result.outputs.first().points.at(3).value);
        QVERIFY(!result.outputs.first().points.at(4).value);
        QVERIFY(result.outputs.first().points.at(5).value.has_value());
    }

    void outputsPreserveExactTimestampsAndValidatePeriod() {
        auto bars = sampleBars();
        const auto result = calculate(bars, QStringLiteral("volume_sma"), 2);
        for (qsizetype i = 0; i < bars.size(); ++i)
            QCOMPARE(result.outputs.first().points.at(i).timestamp, bars.at(i).timestamp);
        const auto invalid = calculate(bars, QStringLiteral("mfi"), 0);
        QCOMPARE(invalid.status, oqt::application::IndicatorResultStatus::InvalidParameters);
    }
};

QTEST_APPLESS_MAIN(MarketVolumeIndicatorsTest)
#include "tst_market_volume_indicators.moc"
