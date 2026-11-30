#include "core/storage/SqliteWatchlistStore.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include <cmath>
#include <utility>

namespace oqt::storage {
namespace {
void setError(QString* target, const QString& message) {
    if (target) *target = message;
}
QString queryError(const QSqlQuery& query) { return query.lastError().text(); }
QString timestampText(const QDateTime& value) {
    return value.toUTC().toString(Qt::ISODateWithMs);
}
QDateTime parseTimestamp(const QVariant& value) {
    return QDateTime::fromString(value.toString(), Qt::ISODateWithMs).toUTC();
}
QString directionText(oqt::data::AlertDirection direction) {
    return direction == oqt::data::AlertDirection::CrossesAbove
        ? QStringLiteral("crosses_above") : QStringLiteral("crosses_below");
}
bool parseDirection(const QString& value, oqt::data::AlertDirection* direction) {
    if (value == QStringLiteral("crosses_above")) {
        *direction = oqt::data::AlertDirection::CrossesAbove;
        return true;
    }
    if (value == QStringLiteral("crosses_below")) {
        *direction = oqt::data::AlertDirection::CrossesBelow;
        return true;
    }
    return false;
}
} // namespace

SqliteWatchlistStore::SqliteWatchlistStore(QString databasePath)
    : m_databasePath(std::move(databasePath)),
      m_connectionName(QStringLiteral("oqt-watchlist-store-%1")
          .arg(QUuid::createUuid().toString(QUuid::WithoutBraces))) {}

SqliteWatchlistStore::~SqliteWatchlistStore() {
    if (m_database.isValid()) {
        m_database.close();
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_connectionName);
    }
}

bool SqliteWatchlistStore::open(QString* errorMessage) {
    if (m_database.isValid() && m_database.isOpen()) return true;
    if (m_databasePath.trimmed().isEmpty()) {
        setError(errorMessage, QStringLiteral("Market database path is required"));
        return false;
    }
    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_database.setDatabaseName(m_databasePath);
    if (!m_database.open()) {
        const QString message = m_database.lastError().text();
        setError(errorMessage, message);
        m_database = QSqlDatabase();
        QSqlDatabase::removeDatabase(m_connectionName);
        return false;
    }
    QSqlQuery busyTimeout(m_database);
    if (!busyTimeout.exec(QStringLiteral("PRAGMA busy_timeout = 5000"))) {
        setError(errorMessage, queryError(busyTimeout));
        return false;
    }
    busyTimeout.finish();
    QSqlQuery foreignKeys(m_database);
    if (!foreignKeys.exec(QStringLiteral("PRAGMA foreign_keys = ON"))) {
        setError(errorMessage, queryError(foreignKeys));
        return false;
    }
    QSqlQuery schema(m_database);
    if (!schema.exec(QStringLiteral("SELECT name FROM sqlite_master WHERE type='table' AND name='watchlists'"))
        || !schema.next()) {
        setError(errorMessage, QStringLiteral("Watchlist schema v3 is not available; open the Market store first"));
        return false;
    }
    if (errorMessage) errorMessage->clear();
    return true;
}

bool SqliteWatchlistStore::isOpen() const { return m_database.isValid() && m_database.isOpen(); }

bool SqliteWatchlistStore::createWatchlist(const oqt::data::Watchlist& watchlist, QString* errorMessage) {
    if (!isOpen()) { setError(errorMessage, QStringLiteral("database is not open")); return false; }
    const auto errors = watchlist.validate();
    if (!errors.isEmpty()) { setError(errorMessage, errors.join(QStringLiteral("; "))); return false; }
    const QDateTime now = QDateTime::currentDateTimeUtc();
    const QString created = watchlist.createdAtUtc.isValid() ? timestampText(watchlist.createdAtUtc) : timestampText(now);
    const QString updated = watchlist.updatedAtUtc.isValid() ? timestampText(watchlist.updatedAtUtc) : timestampText(now);
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("INSERT INTO watchlists(id,name,created_at,updated_at) VALUES(?,?,?,?)"));
    query.addBindValue(watchlist.id.trimmed());
    query.addBindValue(watchlist.name.trimmed());
    query.addBindValue(created);
    query.addBindValue(updated);
    if (!query.exec()) { setError(errorMessage, queryError(query)); return false; }
    if (errorMessage) errorMessage->clear();
    return true;
}

bool SqliteWatchlistStore::renameWatchlist(const QString& watchlistId, const QString& name, QString* errorMessage) {
    if (!isOpen()) { setError(errorMessage, QStringLiteral("database is not open")); return false; }
    if (watchlistId.trimmed().isEmpty() || name.trimmed().isEmpty() || name.trimmed().size() > 100) {
        setError(errorMessage, QStringLiteral("watchlist id and a name of 1..100 characters are required"));
        return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE watchlists SET name=?,updated_at=? WHERE id=?"));
    query.addBindValue(name.trimmed());
    query.addBindValue(timestampText(QDateTime::currentDateTimeUtc()));
    query.addBindValue(watchlistId.trimmed());
    if (!query.exec()) { setError(errorMessage, queryError(query)); return false; }
    if (query.numRowsAffected() != 1) { setError(errorMessage, QStringLiteral("watchlist was not found")); return false; }
    if (errorMessage) errorMessage->clear();
    return true;
}

bool SqliteWatchlistStore::deleteWatchlist(const QString& watchlistId, QString* errorMessage) {
    if (!isOpen()) { setError(errorMessage, QStringLiteral("database is not open")); return false; }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM watchlists WHERE id=?"));
    query.addBindValue(watchlistId.trimmed());
    if (!query.exec()) { setError(errorMessage, queryError(query)); return false; }
    if (query.numRowsAffected() != 1) { setError(errorMessage, QStringLiteral("watchlist was not found")); return false; }
    if (errorMessage) errorMessage->clear();
    return true;
}

QVector<oqt::data::Watchlist> SqliteWatchlistStore::loadWatchlists(QString* errorMessage) const {
    QVector<oqt::data::Watchlist> result;
    if (!isOpen()) { setError(errorMessage, QStringLiteral("database is not open")); return result; }
    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral("SELECT id,name,created_at,updated_at FROM watchlists ORDER BY name COLLATE NOCASE,id"))) {
        setError(errorMessage, queryError(query)); return {};
    }
    while (query.next()) {
        result.append({query.value(0).toString(), query.value(1).toString(),
                       parseTimestamp(query.value(2)), parseTimestamp(query.value(3))});
    }
    if (errorMessage) errorMessage->clear();
    return result;
}

QVector<oqt::data::WatchlistItem> SqliteWatchlistStore::loadWatchlistItems(
    const QString& watchlistId, QString* errorMessage) const {
    QVector<oqt::data::WatchlistItem> result;
    if (!isOpen()) { setError(errorMessage, QStringLiteral("database is not open")); return result; }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT watchlist_id,instrument_id,added_at FROM watchlist_items WHERE watchlist_id=? ORDER BY instrument_id"));
    query.addBindValue(watchlistId);
    if (!query.exec()) { setError(errorMessage, queryError(query)); return {}; }
    while (query.next()) result.append({query.value(0).toString(), query.value(1).toString(), parseTimestamp(query.value(2))});
    if (errorMessage) errorMessage->clear();
    return result;
}

bool SqliteWatchlistStore::addInstrument(const QString& watchlistId, const QString& instrumentId, QString* errorMessage) {
    if (!isOpen()) { setError(errorMessage, QStringLiteral("database is not open")); return false; }
    if (watchlistId.trimmed().isEmpty() || instrumentId.trimmed().isEmpty()) {
        setError(errorMessage, QStringLiteral("watchlist and instrument ids are required")); return false;
    }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("INSERT OR IGNORE INTO watchlist_items(watchlist_id,instrument_id,added_at) VALUES(?,?,?)"));
    query.addBindValue(watchlistId);
    query.addBindValue(instrumentId);
    query.addBindValue(timestampText(QDateTime::currentDateTimeUtc()));
    if (!query.exec()) { setError(errorMessage, queryError(query)); return false; }
    QSqlQuery exists(m_database);
    exists.prepare(QStringLiteral("SELECT 1 FROM watchlist_items WHERE watchlist_id=? AND instrument_id=?"));
    exists.addBindValue(watchlistId); exists.addBindValue(instrumentId);
    if (!exists.exec() || !exists.next()) { setError(errorMessage, QStringLiteral("watchlist or canonical instrument was not found")); return false; }
    if (errorMessage) errorMessage->clear();
    return true;
}

bool SqliteWatchlistStore::removeInstrument(const QString& watchlistId, const QString& instrumentId, QString* errorMessage) {
    if (!isOpen()) { setError(errorMessage, QStringLiteral("database is not open")); return false; }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM watchlist_items WHERE watchlist_id=? AND instrument_id=?"));
    query.addBindValue(watchlistId); query.addBindValue(instrumentId);
    if (!query.exec()) { setError(errorMessage, queryError(query)); return false; }
    if (query.numRowsAffected() != 1) { setError(errorMessage, QStringLiteral("watchlist membership was not found")); return false; }
    if (errorMessage) errorMessage->clear();
    return true;
}

bool SqliteWatchlistStore::saveAlertRule(const oqt::data::LocalAlertRule& rule, QString* errorMessage) {
    if (!isOpen()) { setError(errorMessage, QStringLiteral("database is not open")); return false; }
    const auto errors = rule.validate();
    if (!errors.isEmpty()) { setError(errorMessage, errors.join(QStringLiteral("; "))); return false; }
    const QDateTime now = QDateTime::currentDateTimeUtc();
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "INSERT INTO local_alert_rules(id,instrument_id,provider_id,interval,direction,threshold,enabled,created_at,updated_at) "
        "VALUES(?,?,?,?,?,?,?,?,?) ON CONFLICT(id) DO UPDATE SET instrument_id=excluded.instrument_id,"
        "provider_id=excluded.provider_id,interval=excluded.interval,direction=excluded.direction,"
        "threshold=excluded.threshold,enabled=excluded.enabled,updated_at=excluded.updated_at"));
    query.addBindValue(rule.id); query.addBindValue(rule.instrumentId); query.addBindValue(rule.providerId);
    query.addBindValue(rule.interval); query.addBindValue(directionText(rule.direction)); query.addBindValue(rule.threshold);
    query.addBindValue(rule.enabled ? 1 : 0);
    query.addBindValue(timestampText(rule.createdAtUtc.isValid() ? rule.createdAtUtc : now));
    query.addBindValue(timestampText(now));
    if (!query.exec()) { setError(errorMessage, queryError(query)); return false; }
    if (errorMessage) errorMessage->clear();
    return true;
}

bool SqliteWatchlistStore::setAlertRuleEnabled(const QString& ruleId, bool enabled, QString* errorMessage) {
    if (!isOpen()) { setError(errorMessage, QStringLiteral("database is not open")); return false; }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("UPDATE local_alert_rules SET enabled=?,updated_at=? WHERE id=?"));
    query.addBindValue(enabled ? 1 : 0); query.addBindValue(timestampText(QDateTime::currentDateTimeUtc())); query.addBindValue(ruleId);
    if (!query.exec()) { setError(errorMessage, queryError(query)); return false; }
    if (query.numRowsAffected() != 1) { setError(errorMessage, QStringLiteral("alert rule was not found")); return false; }
    if (errorMessage) errorMessage->clear();
    return true;
}

bool SqliteWatchlistStore::deleteAlertRule(const QString& ruleId, QString* errorMessage) {
    if (!isOpen()) { setError(errorMessage, QStringLiteral("database is not open")); return false; }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("DELETE FROM local_alert_rules WHERE id=?"));
    query.addBindValue(ruleId);
    if (!query.exec()) { setError(errorMessage, queryError(query)); return false; }
    if (query.numRowsAffected() != 1) { setError(errorMessage, QStringLiteral("alert rule was not found")); return false; }
    if (errorMessage) errorMessage->clear();
    return true;
}

QVector<oqt::data::LocalAlertRule> SqliteWatchlistStore::loadAlertRules(QString* errorMessage) const {
    QVector<oqt::data::LocalAlertRule> result;
    if (!isOpen()) { setError(errorMessage, QStringLiteral("database is not open")); return result; }
    QSqlQuery query(m_database);
    if (!query.exec(QStringLiteral("SELECT id,instrument_id,provider_id,interval,direction,threshold,enabled,created_at,updated_at FROM local_alert_rules ORDER BY created_at,id"))) {
        setError(errorMessage, queryError(query)); return {};
    }
    while (query.next()) {
        oqt::data::LocalAlertRule rule;
        rule.id=query.value(0).toString(); rule.instrumentId=query.value(1).toString();
        rule.providerId=query.value(2).toString(); rule.interval=query.value(3).toString();
        if (!parseDirection(query.value(4).toString(), &rule.direction)) {
            setError(errorMessage, QStringLiteral("stored alert rule has an unknown direction")); return {};
        }
        rule.threshold=query.value(5).toDouble(); rule.enabled=query.value(6).toInt()!=0;
        rule.createdAtUtc=parseTimestamp(query.value(7)); rule.updatedAtUtc=parseTimestamp(query.value(8));
        result.append(rule);
    }
    if (errorMessage) errorMessage->clear();
    return result;
}

bool SqliteWatchlistStore::insertAlertEvents(const QVector<oqt::data::LocalAlertEvent>& events, QString* errorMessage) {
    if (!isOpen()) { setError(errorMessage, QStringLiteral("database is not open")); return false; }
    if (!m_database.transaction()) { setError(errorMessage, m_database.lastError().text()); return false; }
    for (const auto& event : events) {
        if (event.ruleId.trimmed().isEmpty() || event.instrumentId.trimmed().isEmpty()
            || !std::isfinite(event.threshold) || event.threshold <= 0.0
            || !event.candleTimestampUtc.isValid()
            || !std::isfinite(event.observedClose) || !event.evaluatedAtUtc.isValid()) {
            setError(errorMessage, QStringLiteral("alert event is invalid")); m_database.rollback(); return false;
        }
        QSqlQuery query(m_database);
        query.prepare(QStringLiteral("INSERT OR IGNORE INTO local_alert_events(rule_id,instrument_id,direction,threshold,candle_timestamp_ms,observed_close,evaluated_at) VALUES(?,?,?,?,?,?,?)"));
        query.addBindValue(event.ruleId);
        query.addBindValue(event.instrumentId);
        query.addBindValue(directionText(event.direction));
        query.addBindValue(event.threshold);
        query.addBindValue(event.candleTimestampUtc.toUTC().toMSecsSinceEpoch());
        query.addBindValue(event.observedClose);
        query.addBindValue(timestampText(event.evaluatedAtUtc));
        if (!query.exec()) { setError(errorMessage, queryError(query)); m_database.rollback(); return false; }
    }
    if (!m_database.commit()) { setError(errorMessage, m_database.lastError().text()); m_database.rollback(); return false; }
    if (errorMessage) errorMessage->clear();
    return true;
}

QVector<oqt::data::LocalAlertEvent> SqliteWatchlistStore::loadAlertEvents(qsizetype limit, QString* errorMessage) const {
    QVector<oqt::data::LocalAlertEvent> result;
    if (!isOpen()) { setError(errorMessage, QStringLiteral("database is not open")); return result; }
    if (limit <= 0 || limit > 1000) { setError(errorMessage, QStringLiteral("alert event limit must be 1..1000")); return result; }
    QSqlQuery query(m_database);
    query.prepare(QStringLiteral("SELECT rule_id,candle_timestamp_ms,observed_close,evaluated_at,instrument_id,direction,threshold FROM local_alert_events ORDER BY candle_timestamp_ms DESC,rule_id LIMIT ?"));
    query.addBindValue(limit);
    if (!query.exec()) { setError(errorMessage, queryError(query)); return {}; }
    while (query.next()) {
        oqt::data::LocalAlertEvent event;
        event.ruleId = query.value(0).toString();
        event.candleTimestampUtc = QDateTime::fromMSecsSinceEpoch(query.value(1).toLongLong(), Qt::UTC);
        event.observedClose = query.value(2).toDouble();
        event.evaluatedAtUtc = parseTimestamp(query.value(3));
        event.instrumentId = query.value(4).toString();
        if (!parseDirection(query.value(5).toString(), &event.direction)) {
            setError(errorMessage, QStringLiteral("stored alert event has an unknown direction"));
            return {};
        }
        event.threshold = query.value(6).toDouble();
        result.append(std::move(event));
    }
    if (errorMessage) errorMessage->clear();
    return result;
}

} // namespace oqt::storage
