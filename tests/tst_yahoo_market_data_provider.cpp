#include "core/providers/YahooMarketDataProvider.h"
#include <QHash>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>
namespace {
class MockServer final : public QObject {
    Q_OBJECT
public:
    MockServer() {
        connect(&server, &QTcpServer::newConnection, this, [this] {
            while (auto* socket = server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
                    buffer[socket].append(socket->readAll());
                    if (!buffer[socket].contains("\r\n\r\n")) return;
                    buffer.remove(socket);
                    const QByteArray body = R"({"chart":{"result":[{"meta":{"symbol":"TEST","currency":"USD"},"timestamp":[1704067200],"indicators":{"quote":[{"open":[10],"high":[12],"low":[9],"close":[11],"volume":[100]}]}}],"error":null}})";
                    socket->write("HTTP/1.1 200 OK\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "
                        + QByteArray::number(body.size()) + "\r\n\r\n" + body);
                    socket->disconnectFromHost();
                });
            }
        });
    }
    bool listen() { return server.listen(QHostAddress::LocalHost, 0); }
    QUrl endpoint() const { return QUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort())); }
private:
    QTcpServer server;
    QHash<QTcpSocket*, QByteArray> buffer;
};
}
class YahooMarketDataProviderTest final : public QObject {
    Q_OBJECT
private slots:
    void mapsYahooPipelineToNeutralPortResult() {
        MockServer server; QVERIFY(server.listen());
        oqt::providers::YahooClient client(nullptr, nullptr, server.endpoint());
        oqt::providers::YahooPipeline pipeline(&client);
        oqt::providers::YahooMarketDataProvider provider(pipeline);
        oqt::application::HistoricalMarketDataRequest request;
        request.providerId = provider.providerId();
        request.instrumentId = "equity.test";
        request.providerSymbol = "TEST";
        request.interval = "1d";
        request.range = "1mo";
        request.requestId = "port-yahoo-001";
        bool completed = false;
        oqt::application::MarketDataFetchResult received;
        QVERIFY(provider.fetchHistorical(request, [&](auto result) {
            received = std::move(result); completed = true;
        }));
        QTRY_VERIFY_WITH_TIMEOUT(completed, 5000);
        QVERIFY(received.validate());
        QCOMPARE(received.status, oqt::application::MarketDataFetchStatus::Success);
        QVERIFY(received.series.has_value());
        QCOMPARE(received.series->providerId, QStringLiteral("yahoo_finance"));
        QCOMPARE(received.series->instrumentId, QStringLiteral("equity.test"));
        QCOMPARE(received.series->bars.size(), qsizetype(1));
        QCOMPARE(received.series->bars.first().close, 11.0);
        QVERIFY(!provider.isBusy());
    }
};
QTEST_GUILESS_MAIN(YahooMarketDataProviderTest)
#include "tst_yahoo_market_data_provider.moc"
