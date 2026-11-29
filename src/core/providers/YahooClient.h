#pragma once

#include "core/providers/YahooRequestBuilder.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QMetaType>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QVector>

#include <functional>

namespace oqt::providers {

struct YahooAttemptInfo {
    int attempt = 0;
    int httpStatus = 0;
    QString errorClass;
    QString errorMessage;
    qint64 elapsedMs = 0;
    int retryDelayMs = 0;
    QString retryAfterSource;
};

struct YahooRequestDiagnostics {
    QString requestId;
    QVector<YahooAttemptInfo> attempts;
    QString outcome;
    qint64 totalElapsedMs = 0;
};

struct YahooRetryPolicy {
    int maxAttempts = 3;             // Includes the initial attempt.
    int baseBackoffMs = 250;
    int maxBackoffMs = 4000;
    int retryAfterCapMs = 5000;
    int totalDeadlineMs = 20000;
    int perAttemptTimeoutMs = 15000;
    // Tests may inject deterministic jitter. Return a value in [0, upperBound].
    std::function<int(int upperBound)> jitterSource;
};

class YahooClient final : public QObject {
    Q_OBJECT

public:
    explicit YahooClient(QNetworkAccessManager* manager = nullptr,
                         QObject* parent = nullptr,
                         QUrl endpointOverride = {},
                         int timeoutMs = 15000);

    [[nodiscard]] bool isBusy() const;
    [[nodiscard]] bool fetchChart(YahooChartRequest request, QString requestId);
    void cancel();

    void setRetryPolicy(YahooRetryPolicy policy);
    [[nodiscard]] YahooRetryPolicy retryPolicy() const;

signals:
    // Backward-compatible completion signal.
    void finished(const QString& requestId, const QByteArray& payload,
                  int httpStatus, const QString& errorMessage);
    void diagnosticsFinished(const oqt::providers::YahooRequestDiagnostics& diagnostics);
    void retryScheduled(const QString& requestId, int delayMs);

private:
    void startAttempt();
    void handleReply(QNetworkReply* reply);
    void handleAttemptTimeout();
    void scheduleRetry(int httpStatus, const QString& errorMessage,
                       const QString& errorClass, int retryAfterMs,
                       const QString& retryAfterSource);
    void complete(const QByteArray& payload, int httpStatus,
                  const QString& errorMessage, const QString& outcome);
    [[nodiscard]] int remainingDeadlineMs() const;
    [[nodiscard]] static bool isRetryableNetworkError(QNetworkReply::NetworkError error);
    [[nodiscard]] static bool isRetryableHttpStatus(int status);
    [[nodiscard]] static int parseRetryAfter(const QByteArray& value);
    [[nodiscard]] static QString safeNetworkError(QNetworkReply::NetworkError error);

    QNetworkAccessManager* m_manager = nullptr;
    QUrl m_endpointOverride;
    QPointer<QNetworkReply> m_reply;
    QTimer m_retryTimer;
    QTimer m_attemptTimer;
    QTimer m_deadlineTimer;
    QString m_requestId;
    YahooChartRequest m_request;
    YahooRetryPolicy m_retryPolicy;
    YahooRequestDiagnostics m_diagnostics;
    QElapsedTimer m_totalClock;
    QElapsedTimer m_attemptClock;
    int m_timeoutMs = 15000;
    int m_attemptNumber = 0;
    bool m_busy = false;
};

} // namespace oqt::providers

Q_DECLARE_METATYPE(oqt::providers::YahooAttemptInfo)
Q_DECLARE_METATYPE(oqt::providers::YahooRequestDiagnostics)
