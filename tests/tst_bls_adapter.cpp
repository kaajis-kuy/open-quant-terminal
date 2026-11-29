#include "core/providers/BlsAdapter.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QtTest>

class BlsAdapterTest final : public QObject {
    Q_OBJECT
private slots:
    void normalizesMonthlySeries();
    void rejectsApiFailure();
    void skipsAnnualAverageWithoutMislabeling();
};

void BlsAdapterTest::normalizesMonthlySeries() {
    const QByteArray json = R"({
      "status":"REQUEST_SUCCEEDED",
      "Results":{"series":[{"seriesID":"LNS14000000","data":[
        {"year":"2024","period":"M03","value":"3.8","footnotes":[{"code":"","text":""}]},
        {"year":"2024","period":"M01","value":"3.7","footnotes":[{"code":"","text":""}]},
        {"year":"2024","period":"M02","value":"-","footnotes":[{"code":"P","text":"Preliminary"}]}
      ]}]}
    })";
    oqt::providers::ProviderRequestContext context;
    context.providerId = QStringLiteral("bls");
    context.operationId = QStringLiteral("observations");
    context.datasetId = QStringLiteral("bls.LNS14000000");
    context.requestId = QStringLiteral("test-1");
    context.redactedParameters.insert(QStringLiteral("series_id"), QStringLiteral("LNS14000000"));

    const auto response = oqt::providers::ProviderResponse::decode(json);
    const auto result = oqt::providers::BlsAdapter{}.normalize(response, context);
    QVERIFY2(result.isValid(), qPrintable(result.errors.join("; ")));
    QCOMPARE(result.dataset->observations.size(), 3);
    QCOMPARE(result.dataset->observations.at(0).period, QDate(2024, 1, 1));
    QCOMPARE(result.dataset->observations.at(1).period, QDate(2024, 2, 1));
    QCOMPARE(result.dataset->observations.at(2).period, QDate(2024, 3, 1));
    QCOMPARE(result.dataset->observations.at(0).value.value(), 3.7);
    QVERIFY(!result.dataset->observations.at(1).value.has_value());
    QCOMPARE(result.dataset->observations.at(0).seasonalAdjustment,
             QStringLiteral("seasonally_adjusted"));
    QCOMPARE(result.dataset->observations.at(0).unit, QStringLiteral("percent"));
    QCOMPARE(result.dataset->observations.at(0).frequency, QStringLiteral("monthly"));
    QCOMPARE(result.dataset->observations.at(0).geography, QStringLiteral("US"));
    QCOMPARE(result.dataset->observations.at(0).measureType,
             QStringLiteral("unemployment_rate"));
    QVERIFY(result.dataset->quality.isPartial);
    QVERIFY(result.dataset->provenance.providerVintage.isEmpty());
}

void BlsAdapterTest::rejectsApiFailure() {
    const QByteArray json = R"({"status":"REQUEST_FAILED","message":["Invalid series"]})";
    oqt::providers::ProviderRequestContext context;
    context.providerId = QStringLiteral("bls");
    context.operationId = QStringLiteral("observations");
    context.datasetId = QStringLiteral("bls.LNS14000000");
    context.requestId = QStringLiteral("test-2");
    context.redactedParameters.insert(QStringLiteral("series_id"), QStringLiteral("LNS14000000"));
    const auto result = oqt::providers::BlsAdapter{}.normalize(
        oqt::providers::ProviderResponse::decode(json), context);
    QCOMPARE(result.responseStatus, oqt::providers::ResponseStatus::Failed);
    QVERIFY(!result.errors.isEmpty());
    QVERIFY(result.errors.join("; ").contains(QStringLiteral("Invalid series")));
}

void BlsAdapterTest::skipsAnnualAverageWithoutMislabeling() {
    const QByteArray json = R"({"status":"REQUEST_SUCCEEDED","Results":{"series":[
      {"seriesID":"LNS14000000","data":[
        {"year":"2024","period":"M13","value":"3.9","footnotes":[]}
      ]}
    ]}})";
    oqt::providers::ProviderRequestContext context;
    context.providerId = QStringLiteral("bls");
    context.operationId = QStringLiteral("observations");
    context.datasetId = QStringLiteral("bls.LNS14000000");
    context.requestId = QStringLiteral("test-3");
    context.redactedParameters.insert(QStringLiteral("series_id"), QStringLiteral("LNS14000000"));
    const auto result = oqt::providers::BlsAdapter{}.normalize(
        oqt::providers::ProviderResponse::decode(json), context);
    QVERIFY(result.isValid());
    QCOMPARE(result.responseStatus, oqt::providers::ResponseStatus::Empty);
    QVERIFY(result.dataset->quality.isPartial);
    QCOMPARE(result.dataset->quality.warnings.size(), 1);
}

QTEST_APPLESS_MAIN(BlsAdapterTest)
#include "tst_bls_adapter.moc"
