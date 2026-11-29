#include "core/providers/YahooClient.h"

#include <QDateTime>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QNetworkRequest>
#include <QRandomGenerator>

#include <algorithm>
#include <utility>

namespace oqt::providers {

YahooClient::YahooClient(QNetworkAccessManager* manager, QObject* parent,
                         QUrl endpointOverride, int timeoutMs)
    : QObject(parent),
      m_manager(manager ? manager : new QNetworkAccessManager(this)),
      m_endpointOverride(std::move(endpointOverride)),
      m_timeoutMs(timeoutMs > 0 ? timeoutMs : 15000) {
    m_retryPolicy.perAttemptTimeoutMs = m_timeoutMs;
    m_retryTimer.setSingleShot(true);
    m_attemptTimer.setSingleShot(true);
    m_deadlineTimer.setSingleShot(true);
    connect(&m_attemptTimer, &QTimer::timeout, this, &YahooClient::handleAttemptTimeout);
    connect(&m_deadlineTimer, &QTimer::timeout, this, [this] {
        if (m_busy) complete({}, 0, QStringLiteral("Yahoo Finance total request deadline exceeded"),
                             QStringLiteral("deadline_exceeded"));
    });
    connect(&m_retryTimer, &QTimer::timeout, this, [this] {
        if (m_busy && !m_reply) {
            if (remainingDeadlineMs() <= 0) {
                complete({}, 0, QStringLiteral("Yahoo Finance total request deadline exceeded"),
                         QStringLiteral("deadline_exceeded"));
                return;
            }
            startAttempt();
        }
    });
    qRegisterMetaType<YahooRequestDiagnostics>();
    qRegisterMetaType<YahooAttemptInfo>();
}

bool YahooClient::isBusy() const {
    return m_busy;
}

void YahooClient::setRetryPolicy(YahooRetryPolicy policy) {
    if (m_busy) return;
    policy.maxAttempts = std::clamp(policy.maxAttempts, 1, 8);
    policy.baseBackoffMs = std::clamp(policy.baseBackoffMs, 0, 60000);
    policy.maxBackoffMs = std::clamp(policy.maxBackoffMs, policy.baseBackoffMs, 60000);
    policy.retryAfterCapMs = std::clamp(policy.retryAfterCapMs, 0, 60000);
    policy.totalDeadlineMs = std::clamp(policy.totalDeadlineMs, 1, 600000);
    policy.perAttemptTimeoutMs = std::clamp(policy.perAttemptTimeoutMs, 1, 120000);
    m_retryPolicy = std::move(policy);
}

YahooRetryPolicy YahooClient::retryPolicy() const {
    return m_retryPolicy;
}

bool YahooClient::fetchChart(YahooChartRequest request, QString requestId) {
    if (m_busy || requestId.trimmed().isEmpty()) return false;
    const YahooBuiltRequest built = YahooRequestBuilder::chart(request, m_endpointOverride);
    if (!built.isValid()) return false;

    m_request = std::move(request);
    m_requestId = std::move(requestId);
    m_attemptNumber = 0;
    m_diagnostics = {};
    m_diagnostics.requestId = m_requestId;
    m_busy = true;
    m_totalClock.start();
    m_deadlineTimer.start(m_retryPolicy.totalDeadlineMs);
    startAttempt();
    return true;
}

void YahooClient::startAttempt() {
    if (!m_busy) return;
    const int remaining = remainingDeadlineMs();
    if (remaining <= 0) {
        complete({}, 0, QStringLiteral("Yahoo Finance total request deadline exceeded"),
                 QStringLiteral("deadline_exceeded"));
        return;
    }

    const YahooBuiltRequest built = YahooRequestBuilder::chart(m_request, m_endpointOverride);
    if (!built.isValid()) {
        complete({}, 0, QStringLiteral("Yahoo Finance request became invalid"),
                 QStringLiteral("invalid_request"));
        return;
    }

    ++m_attemptNumber;
    m_attemptClock.restart();
    QNetworkRequest request(built.url);
    request.setHeader(QNetworkRequest::UserAgentHeader,
                      QStringLiteral("OpenQuantTerminal/0.1"));
    request.setRawHeader("Accept", "application/json");
    const int attemptTimeout = std::min(m_retryPolicy.perAttemptTimeoutMs, remaining);
    request.setTransferTimeout(attemptTimeout);

    QPointer<QNetworkReply> reply = m_manager->get(request);
    m_reply = reply;
    m_attemptTimer.start(attemptTimeout);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        if (reply) handleReply(reply.data());
    });
}

int YahooClient::remainingDeadlineMs() const {
    if (!m_totalClock.isValid()) return m_retryPolicy.totalDeadlineMs;
    return std::max(0, m_retryPolicy.totalDeadlineMs
                       - static_cast<int>(m_totalClock.elapsed()));
}

void YahooClient::cancel() {
    if (!m_busy) return;
    m_retryTimer.stop();
    m_attemptTimer.stop();
    m_deadlineTimer.stop();
    QPointer<QNetworkReply> reply = m_reply;
    m_reply = nullptr;
    if (reply) {
        YahooAttemptInfo info;
        info.attempt = m_attemptNumber;
        info.errorClass = QStringLiteral("cancelled");
        info.errorMessage = QStringLiteral("Yahoo Finance request cancelled");
        info.elapsedMs = m_attemptClock.elapsed();
        m_diagnostics.attempts.append(info);
        reply->abort();
        reply->deleteLater();
    }
    complete({}, 0, QStringLiteral("Yahoo Finance request cancelled"),
             QStringLiteral("cancelled"));
}

bool YahooClient::isRetryableNetworkError(QNetworkReply::NetworkError error) {
    switch (error) {
    case QNetworkReply::RemoteHostClosedError:
    case QNetworkReply::HostNotFoundError:
    case QNetworkReply::TimeoutError:
    case QNetworkReply::TemporaryNetworkFailureError:
    case QNetworkReply::ConnectionRefusedError:
    case QNetworkReply::NetworkSessionFailedError:
    case QNetworkReply::ProxyConnectionRefusedError:
    case QNetworkReply::ProxyConnectionClosedError:
    case QNetworkReply::ProxyTimeoutError:
        return true;
    default:
        return false;
    }
}

bool YahooClient::isRetryableHttpStatus(int status) {
    return status == 429 || status == 500 || status == 502
        || status == 503 || status == 504;
}

int YahooClient::parseRetryAfter(const QByteArray& value) {
    const QByteArray trimmed = value.trimmed();
    bool ok = false;
    const qlonglong seconds = trimmed.toLongLong(&ok);
    if (ok) {
        if (seconds < 0) return -1;
        constexpr qlonglong maxMs = 24LL * 60 * 60 * 1000;
        return static_cast<int>(seconds > maxMs / 1000 ? maxMs : seconds * 1000);
    }
    const QDateTime date = QDateTime::fromString(QString::fromLatin1(trimmed),
                                                 Qt::RFC2822Date).toUTC();
    if (!date.isValid()) return -1;
    return static_cast<int>(std::clamp<qint64>(
        QDateTime::currentDateTimeUtc().msecsTo(date), 0, 24LL * 60 * 60 * 1000));
}

QString YahooClient::safeNetworkError(QNetworkReply::NetworkError error) {
    switch (error) {
    case QNetworkReply::RemoteHostClosedError: return QStringLiteral("remote_host_closed");
    case QNetworkReply::HostNotFoundError: return QStringLiteral("host_not_found");
    case QNetworkReply::TimeoutError: return QStringLiteral("timeout");
    case QNetworkReply::TemporaryNetworkFailureError: return QStringLiteral("temporary_network");
    case QNetworkReply::ConnectionRefusedError: return QStringLiteral("connection_refused");
    case QNetworkReply::NetworkSessionFailedError: return QStringLiteral("network_session");
    case QNetworkReply::ProxyConnectionRefusedError: return QStringLiteral("proxy_refused");
    case QNetworkReply::ProxyConnectionClosedError: return QStringLiteral("proxy_closed");
    case QNetworkReply::ProxyTimeoutError: return QStringLiteral("proxy_timeout");
    case QNetworkReply::SslHandshakeFailedError: return QStringLiteral("ssl_failure");
    default: return QStringLiteral("network_error");
    }
}

void YahooClient::handleAttemptTimeout() {
    if (!m_busy || !m_reply) return;
    QPointer<QNetworkReply> reply = m_reply;
    m_reply = nullptr;
    if (reply) {
        reply->abort();
        reply->deleteLater();
    }
    const QString message = QStringLiteral("Yahoo Finance per-attempt timeout");
    if (m_attemptNumber < m_retryPolicy.maxAttempts) {
        scheduleRetry(0, message, QStringLiteral("timeout"), -1, {});
        return;
    }
    YahooAttemptInfo info;
    info.attempt = m_attemptNumber;
    info.errorClass = QStringLiteral("timeout");
    info.errorMessage = message;
    info.elapsedMs = m_attemptClock.elapsed();
    m_diagnostics.attempts.append(info);
    complete({}, 0, message, QStringLiteral("retry_exhausted"));
}

void YahooClient::handleReply(QNetworkReply* reply) {
    if (!reply || !m_busy || reply != m_reply.data()) {
        if (reply) reply->deleteLater();
        return;
    }

    m_attemptTimer.stop();
    m_reply = nullptr;
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray payload = reply->readAll();
    const auto networkError = reply->error();
    const QString networkErrorText = safeNetworkError(networkError);
    const int retryAfterMs = parseRetryAfter(reply->rawHeader("Retry-After"));
    const bool hasRetryAfter = !reply->rawHeader("Retry-After").isEmpty();
    reply->deleteLater();

    QString error;
    QString errorClass = QStringLiteral("none");
    bool retryable = false;
    if (status == 429 || isRetryableHttpStatus(status)) {
        error = QStringLiteral("Yahoo Finance HTTP %1").arg(status);
        errorClass = QStringLiteral("http_%1").arg(status);
        retryable = true;
    } else if (status >= 400 && status < 500) {
        error = QStringLiteral("Yahoo Finance HTTP %1").arg(status);
        errorClass = QStringLiteral("http_permanent");
    } else if (networkError != QNetworkReply::NoError) {
        error = QStringLiteral("Yahoo Finance transport failure (%1)").arg(networkErrorText);
        errorClass = networkErrorText;
        retryable = isRetryableNetworkError(networkError);
    } else if (status < 200 || status >= 300) {
        error = status == 0 ? QStringLiteral("Yahoo Finance returned no HTTP status")
                            : QStringLiteral("Yahoo Finance HTTP %1").arg(status);
        errorClass = QStringLiteral("http_non_retryable");
    } else if (payload.trimmed().isEmpty()) {
        error = QStringLiteral("Yahoo Finance returned an empty response");
        errorClass = QStringLiteral("empty_payload");
    } else {
        QJsonParseError parseError;
        const QJsonDocument document = QJsonDocument::fromJson(payload, &parseError);
        if (parseError.error != QJsonParseError::NoError
            || (!document.isObject() && !document.isArray())) {
            error = QStringLiteral("Yahoo Finance returned malformed JSON");
            errorClass = QStringLiteral("malformed_payload");
        }
    }

    if (retryable && m_attemptNumber < m_retryPolicy.maxAttempts) {
        scheduleRetry(status, error, errorClass,
                      hasRetryAfter ? retryAfterMs : -1,
                      hasRetryAfter ? QStringLiteral("header") : QString());
        return;
    }

    YahooAttemptInfo info;
    info.attempt = m_attemptNumber;
    info.httpStatus = status;
    info.errorClass = errorClass;
    info.errorMessage = error;
    info.elapsedMs = m_attemptClock.elapsed();
    m_diagnostics.attempts.append(info);
    if (retryable && m_attemptNumber >= m_retryPolicy.maxAttempts) {
        complete(payload, status, error, QStringLiteral("retry_exhausted"));
    } else if (!error.isEmpty()) {
        complete(payload, status, error, QStringLiteral("failed"));
    } else {
        complete(payload, status, {}, QStringLiteral("success"));
    }
}

void YahooClient::scheduleRetry(int httpStatus, const QString& errorMessage,
                                const QString& errorClass, int retryAfterMs,
                                const QString& retryAfterSource) {
    const int exponent = std::min(m_attemptNumber - 1, 10);
    const qint64 exponential = static_cast<qint64>(m_retryPolicy.baseBackoffMs)
                               * (1LL << exponent);
    const int cap = static_cast<int>(std::min<qint64>(
        exponential, m_retryPolicy.maxBackoffMs));
    const int jitter = m_retryPolicy.jitterSource
        ? std::clamp(m_retryPolicy.jitterSource(cap), 0, cap)
        : (cap > 0 ? QRandomGenerator::global()->bounded(cap + 1) : 0);
    int delay = jitter;
    QString source = QStringLiteral("jitter");
    if (retryAfterMs >= 0) {
        const int boundedRetryAfter = std::min(retryAfterMs, m_retryPolicy.retryAfterCapMs);
        if (boundedRetryAfter > delay) {
            delay = boundedRetryAfter;
            source = retryAfterSource;
        }
    }

    YahooAttemptInfo info;
    info.attempt = m_attemptNumber;
    info.httpStatus = httpStatus;
    info.errorClass = errorClass;
    info.errorMessage = errorMessage;
    info.elapsedMs = m_attemptClock.elapsed();
    info.retryDelayMs = delay;
    info.retryAfterSource = source;
    m_diagnostics.attempts.append(info);

    const int remaining = remainingDeadlineMs();
    if (remaining <= 0 || delay >= remaining) {
        complete({}, httpStatus,
                 QStringLiteral("Yahoo Finance total request deadline exceeded"),
                 QStringLiteral("deadline_exceeded"));
        return;
    }
    emit retryScheduled(m_requestId, delay);
    m_retryTimer.start(delay);
}

void YahooClient::complete(const QByteArray& payload, int httpStatus,
                           const QString& errorMessage, const QString& outcome) {
    if (!m_busy) return;
    m_retryTimer.stop();
    m_attemptTimer.stop();
    m_deadlineTimer.stop();
    QPointer<QNetworkReply> reply = m_reply;
    m_reply = nullptr;
    if (reply && outcome == QStringLiteral("deadline_exceeded")) {
        YahooAttemptInfo info;
        info.attempt = m_attemptNumber;
        info.errorClass = QStringLiteral("deadline_exceeded");
        info.errorMessage = errorMessage;
        info.elapsedMs = m_attemptClock.elapsed();
        m_diagnostics.attempts.append(info);
    }
    m_busy = false;
    const QString requestId = m_requestId;
    m_requestId.clear();
    if (reply) {
        reply->abort();
        reply->deleteLater();
    }
    m_diagnostics.outcome = outcome;
    m_diagnostics.totalElapsedMs = m_totalClock.isValid() ? m_totalClock.elapsed() : 0;
    const YahooRequestDiagnostics diagnostics = m_diagnostics;
    emit diagnosticsFinished(diagnostics);
    emit finished(requestId, payload, httpStatus, errorMessage);
}

} // namespace oqt::providers
