#include "core/providers/YahooClient.h"

#include <QDateTime>
#include <QHash>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QtTest>

using namespace oqt::providers;

namespace {
class MockYahooServer final : public QObject {
    Q_OBJECT
public:
    struct Reply {
        int status = 200;
        QByteArray body = R"({"chart":{"result":[],"error":null}})";
        int delayMs = 0;
        QByteArray retryAfter;
    };
    explicit MockYahooServer(QObject* parent = nullptr) : QObject(parent) {
        connect(&server, &QTcpServer::newConnection, this, [this] {
            while (QTcpSocket* socket = server.nextPendingConnection()) {
                connect(socket, &QTcpSocket::readyRead, this, [this, socket] {
                    buffers[socket].append(socket->readAll());
                    if (!buffers.value(socket).contains("\r\n\r\n")) return;
                    buffers.remove(socket);
                    ++requests;
                    const Reply reply = replies.isEmpty() ? Reply{} : replies.takeFirst();
                    QPointer<QTcpSocket> guarded(socket);
                    QTimer::singleShot(reply.delayMs, this, [guarded, reply] {
                        if (!guarded) return;
                        const QByteArray reason = reply.status == 200 ? "OK" : "Mock Error";
                        QByteArray response = "HTTP/1.1 " + QByteArray::number(reply.status)
                            + " " + reason + "\r\nContent-Type: application/json\r\nConnection: close\r\n";
                        if (!reply.retryAfter.isEmpty())
                            response += "Retry-After: " + reply.retryAfter + "\r\n";
                        response += "Content-Length: " + QByteArray::number(reply.body.size())
                            + "\r\n\r\n" + reply.body;
                        guarded->write(response);
                        guarded->disconnectFromHost();
                    });
                });
            }
        });
    }
    bool listen() { return server.listen(QHostAddress::LocalHost, 0); }
    QUrl endpoint() const {
        return QUrl(QStringLiteral("http://127.0.0.1:%1/v8/finance/chart").arg(server.serverPort()));
    }
    void enqueue(Reply reply) { replies.append(std::move(reply)); }
    int requests = 0;
private:
    QTcpServer server;
    QList<Reply> replies;
    QHash<QTcpSocket*, QByteArray> buffers;
};

YahooChartRequest chartRequest() {
    YahooChartRequest request;
    request.symbol = QStringLiteral("AAPL");
    request.range = QStringLiteral("1mo");
    return request;
}

YahooRetryPolicy immediateRetryPolicy(int attempts) {
    YahooRetryPolicy policy;
    policy.maxAttempts = attempts;
    policy.baseBackoffMs = 0;
    policy.maxBackoffMs = 0;
    policy.retryAfterCapMs = 0;
    policy.totalDeadlineMs = 5000;
    policy.perAttemptTimeoutMs = 1000;
    policy.jitterSource = [](int) { return 0; };
    return policy;
}
}

class YahooClientTest final : public QObject {
    Q_OBJECT
private slots:
    void rejectsInvalidRequestAndEmptyId() {
        YahooClient client;
        QVERIFY(!client.fetchChart(chartRequest(), {}));
        auto invalid = chartRequest();
        invalid.symbol.clear();
        QVERIFY(!client.fetchChart(invalid, QStringLiteral("invalid")));
        QVERIFY(!client.isBusy());
    }

    void fetchesChartFromMockServer() {
        MockYahooServer server;
        QVERIFY(server.listen());
        server.enqueue({200, R"({"chart":{"result":[{"meta":{"symbol":"AAPL"}}],"error":null}})"});
        YahooClient client(nullptr, nullptr, server.endpoint());
        QSignalSpy spy(&client, &YahooClient::finished);
        QVERIFY(client.fetchChart(chartRequest(), QStringLiteral("success")));
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 1, 3000);
        QCOMPARE(server.requests, 1);
        const auto args = spy.takeFirst();
        QCOMPARE(args.at(0).toString(), QStringLiteral("success"));
        QCOMPARE(args.at(2).toInt(), 200);
        QVERIFY(args.at(3).toString().isEmpty());
        QVERIFY(args.at(1).toByteArray().contains("AAPL"));
        QVERIFY(!client.isBusy());
    }

    void retriesRateLimitAndPreservesRequestId() {
        MockYahooServer server;
        QVERIFY(server.listen());
        server.enqueue({429, R"({"error":"rate limited"})", 0, "0"});
        server.enqueue({200, R"({"chart":{"result":[],"error":null}})"});
        YahooClient client(nullptr, nullptr, server.endpoint());
        client.setRetryPolicy(immediateRetryPolicy(2));
        QSignalSpy finishedSpy(&client, &YahooClient::finished);
        QSignalSpy diagnosticsSpy(&client, &YahooClient::diagnosticsFinished);

        QVERIFY(client.fetchChart(chartRequest(), QStringLiteral("stable-id")));
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.size(), 1, 3000);
        QCOMPARE(server.requests, 2);
        QCOMPARE(finishedSpy.first().at(0).toString(), QStringLiteral("stable-id"));
        QCOMPARE(finishedSpy.first().at(2).toInt(), 200);
        QCOMPARE(diagnosticsSpy.size(), 1);
        const auto diagnostics = qvariant_cast<YahooRequestDiagnostics>(
            diagnosticsSpy.first().at(0));
        QCOMPARE(diagnostics.requestId, QStringLiteral("stable-id"));
        QCOMPARE(diagnostics.attempts.size(), 2);
        QCOMPARE(diagnostics.attempts.first().httpStatus, 429);
        QCOMPARE(diagnostics.outcome, QStringLiteral("success"));
    }

    void retriesServiceUnavailableOnlyWithinAttemptLimit() {
        MockYahooServer server;
        QVERIFY(server.listen());
        server.enqueue({503, R"({"error":"unavailable"})"});
        server.enqueue({503, R"({"error":"unavailable"})"});
        server.enqueue({200, R"({"chart":{"result":[],"error":null}})"});
        YahooClient client(nullptr, nullptr, server.endpoint());
        client.setRetryPolicy(immediateRetryPolicy(2));
        QSignalSpy finishedSpy(&client, &YahooClient::finished);
        QSignalSpy diagnosticsSpy(&client, &YahooClient::diagnosticsFinished);

        QVERIFY(client.fetchChart(chartRequest(), QStringLiteral("exhaust")));
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.size(), 1, 3000);
        QCOMPARE(server.requests, 2);
        QVERIFY(!finishedSpy.first().at(3).toString().isEmpty());
        const auto diagnostics = qvariant_cast<YahooRequestDiagnostics>(
            diagnosticsSpy.first().at(0));
        QCOMPARE(diagnostics.attempts.size(), 2);
        QCOMPARE(diagnostics.outcome, QStringLiteral("retry_exhausted"));
    }

    void doesNotRetryPermanentHttpError() {
        MockYahooServer server;
        QVERIFY(server.listen());
        server.enqueue({403, R"({"error":"forbidden"})"});
        YahooClient client(nullptr, nullptr, server.endpoint());
        client.setRetryPolicy(immediateRetryPolicy(4));
        QSignalSpy spy(&client, &YahooClient::finished);
        QVERIFY(client.fetchChart(chartRequest(), QStringLiteral("http-error")));
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 1, 3000);
        QCOMPARE(server.requests, 1);
        QCOMPARE(spy.first().at(2).toInt(), 403);
        QVERIFY(spy.first().at(3).toString().contains(QStringLiteral("403")));
    }

    void doesNotRetryMalformedJson() {
        MockYahooServer server;
        QVERIFY(server.listen());
        server.enqueue({200, QByteArrayLiteral("{not-json")});
        YahooClient client(nullptr, nullptr, server.endpoint());
        client.setRetryPolicy(immediateRetryPolicy(4));
        QSignalSpy spy(&client, &YahooClient::finished);
        QVERIFY(client.fetchChart(chartRequest(), QStringLiteral("bad-json")));
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 1, 3000);
        QCOMPARE(server.requests, 1);
        QVERIFY(spy.first().at(3).toString().contains(QStringLiteral("malformed JSON")));
    }

    void reportsTimeoutWithoutRetryWhenConfiguredForOneAttempt() {
        MockYahooServer server;
        QVERIFY(server.listen());
        server.enqueue({200, R"({"chart":{"result":[],"error":null}})", 300});
        YahooClient client(nullptr, nullptr, server.endpoint(), 50);
        auto policy = immediateRetryPolicy(1);
        policy.perAttemptTimeoutMs = 50;
        client.setRetryPolicy(policy);
        QSignalSpy spy(&client, &YahooClient::finished);
        QVERIFY(client.fetchChart(chartRequest(), QStringLiteral("timeout")));
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 1, 2000);
        QVERIFY(!spy.takeFirst().at(3).toString().isEmpty());
        QCOMPARE(server.requests, 1);
    }

    void retriesTransientAttemptTimeout() {
        MockYahooServer server;
        QVERIFY(server.listen());
        server.enqueue({200, R"({"chart":{"result":[],"error":null}})", 250});
        server.enqueue({200, R"({"chart":{"result":[],"error":null}})"});
        YahooClient client(nullptr, nullptr, server.endpoint());
        auto policy = immediateRetryPolicy(2);
        policy.perAttemptTimeoutMs = 40;
        policy.totalDeadlineMs = 2000;
        client.setRetryPolicy(policy);
        QSignalSpy spy(&client, &YahooClient::finished);
        QSignalSpy diagnosticsSpy(&client, &YahooClient::diagnosticsFinished);
        QVERIFY(client.fetchChart(chartRequest(), QStringLiteral("transient-timeout")));
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 1, 3000);
        QCOMPARE(server.requests, 2);
        QVERIFY(spy.first().at(3).toString().isEmpty());
        const auto diagnostics = qvariant_cast<YahooRequestDiagnostics>(
            diagnosticsSpy.first().at(0));
        QCOMPARE(diagnostics.attempts.size(), 2);
        QCOMPARE(diagnostics.attempts.first().errorClass, QStringLiteral("timeout"));
        QCOMPARE(diagnostics.outcome, QStringLiteral("success"));
    }

    void honorsRetryAfterHttpDate() {
        MockYahooServer server;
        QVERIFY(server.listen());
        const QByteArray retryDate = QDateTime::currentDateTimeUtc().addSecs(2)
                                         .toString(Qt::RFC2822Date).toLatin1();
        server.enqueue({429, R"({"error":"rate limited"})", 0, retryDate});
        server.enqueue({200, R"({"chart":{"result":[],"error":null}})"});
        YahooClient client(nullptr, nullptr, server.endpoint());
        auto policy = immediateRetryPolicy(2);
        policy.retryAfterCapMs = 3000;
        policy.totalDeadlineMs = 5000;
        client.setRetryPolicy(policy);
        QSignalSpy retrySpy(&client, &YahooClient::retryScheduled);
        QSignalSpy finishedSpy(&client, &YahooClient::finished);
        QVERIFY(client.fetchChart(chartRequest(), QStringLiteral("retry-date")));
        QTRY_COMPARE_WITH_TIMEOUT(retrySpy.size(), 1, 2500);
        QVERIFY(retrySpy.first().at(1).toInt() > 0);
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.size(), 1, 5000);
        QCOMPARE(server.requests, 2);
    }

    void enforcesTotalDeadlineDuringActiveAttempt() {
        MockYahooServer server;
        QVERIFY(server.listen());
        server.enqueue({200, R"({"chart":{"result":[],"error":null}})", 300});
        YahooClient client(nullptr, nullptr, server.endpoint());
        auto policy = immediateRetryPolicy(3);
        policy.totalDeadlineMs = 60;
        policy.perAttemptTimeoutMs = 1000;
        client.setRetryPolicy(policy);
        QSignalSpy finishedSpy(&client, &YahooClient::finished);
        QSignalSpy diagnosticsSpy(&client, &YahooClient::diagnosticsFinished);
        QVERIFY(client.fetchChart(chartRequest(), QStringLiteral("active-deadline")));
        QTRY_COMPARE_WITH_TIMEOUT(finishedSpy.size(), 1, 1000);
        QCOMPARE(server.requests, 1);
        QCOMPARE(qvariant_cast<YahooRequestDiagnostics>(diagnosticsSpy.first().first())
                     .outcome, QStringLiteral("deadline_exceeded"));
        QCOMPARE(qvariant_cast<YahooRequestDiagnostics>(diagnosticsSpy.first().first())
                     .attempts.size(), 1);
    }

    void enforcesTotalDeadlineAcrossRetryDelay() {
        MockYahooServer server;
        QVERIFY(server.listen());
        server.enqueue({429, R"({"error":"rate limited"})", 0, "2"});
        YahooClient client(nullptr, nullptr, server.endpoint());
        auto policy = immediateRetryPolicy(3);
        policy.retryAfterCapMs = 3000;
        policy.totalDeadlineMs = 100;
        client.setRetryPolicy(policy);
        QSignalSpy spy(&client, &YahooClient::finished);
        QSignalSpy diagnosticsSpy(&client, &YahooClient::diagnosticsFinished);
        QVERIFY(client.fetchChart(chartRequest(), QStringLiteral("deadline")));
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 1, 1000);
        QCOMPARE(server.requests, 1);
        QVERIFY(spy.first().at(3).toString().contains(QStringLiteral("deadline")));
        QCOMPARE(qvariant_cast<YahooRequestDiagnostics>(diagnosticsSpy.first().first())
                     .outcome, QStringLiteral("deadline_exceeded"));
    }

    void cancellationDuringBackoffCompletesOnce() {
        MockYahooServer server;
        QVERIFY(server.listen());
        server.enqueue({429, R"({"error":"rate limited"})", 0, "2"});
        YahooClient client(nullptr, nullptr, server.endpoint());
        auto policy = immediateRetryPolicy(3);
        policy.retryAfterCapMs = 3000;
        client.setRetryPolicy(policy);
        QSignalSpy spy(&client, &YahooClient::finished);
        QSignalSpy diagnosticsSpy(&client, &YahooClient::diagnosticsFinished);
        QSignalSpy retrySpy(&client, &YahooClient::retryScheduled);
        QVERIFY(client.fetchChart(chartRequest(), QStringLiteral("cancel-backoff")));
        QTRY_COMPARE_WITH_TIMEOUT(retrySpy.size(), 1, 1000);
        QCOMPARE(retrySpy.first().at(0).toString(), QStringLiteral("cancel-backoff"));
        QVERIFY(retrySpy.first().at(1).toInt() >= 1000);
        client.cancel();
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 1, 1000);
        QCOMPARE(spy.first().at(3).toString(), QStringLiteral("Yahoo Finance request cancelled"));
        QTest::qWait(2200);
        QCOMPARE(server.requests, 1);
        QCOMPARE(spy.size(), 1);
        QCOMPARE(diagnosticsSpy.size(), 1);
        QCOMPARE(qvariant_cast<YahooRequestDiagnostics>(diagnosticsSpy.first().first())
                     .outcome, QStringLiteral("cancelled"));
    }

    void cancellationDuringActiveRequestCompletesOnce() {
        MockYahooServer server;
        QVERIFY(server.listen());
        server.enqueue({200, R"({"chart":{"result":[],"error":null}})", 500});
        YahooClient client(nullptr, nullptr, server.endpoint());
        QSignalSpy spy(&client, &YahooClient::finished);
        QVERIFY(client.fetchChart(chartRequest(), QStringLiteral("cancel")));
        QTRY_COMPARE_WITH_TIMEOUT(server.requests, 1, 1000);
        client.cancel();
        QTRY_COMPARE_WITH_TIMEOUT(spy.size(), 1, 1000);
        QCOMPARE(spy.first().at(3).toString(), QStringLiteral("Yahoo Finance request cancelled"));
        QTest::qWait(600);
        QCOMPARE(spy.size(), 1);
    }
};

QTEST_GUILESS_MAIN(YahooClientTest)
#include "tst_yahoo_client.moc"
