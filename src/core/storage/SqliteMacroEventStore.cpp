#include "core/storage/SqliteMacroEventStore.h"

#include <QSqlError>
#include <QSqlQuery>
#include <QUuid>

#include <utility>

namespace oqt::storage {
namespace {
void setError(QString* target, const QString& value) { if (target) *target = value; }
QString isoUtc(const QDateTime& value) { return value.toUTC().toString(Qt::ISODateWithMs); }
}

SqliteMacroEventStore::SqliteMacroEventStore(QString databasePath)
    : m_databasePath(std::move(databasePath)),
      m_connectionName(QStringLiteral("oqt-macro-events-%1")
          .arg(QUuid::createUuid().toString(QUuid::WithoutBraces))) {}
SqliteMacroEventStore::~SqliteMacroEventStore() { close(); }

void SqliteMacroEventStore::close() {
    if (!m_database.isValid()) return;
    m_database.close();
    m_database = QSqlDatabase();
    QSqlDatabase::removeDatabase(m_connectionName);
}

bool SqliteMacroEventStore::open(QString* errorMessage) {
    if (m_database.isValid() && m_database.isOpen()) return true;
    close();
    if (m_databasePath.trimmed().isEmpty()) {
        setError(errorMessage, QStringLiteral("economic database path is required"));
        return false;
    }
    m_database = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), m_connectionName);
    m_database.setDatabaseName(m_databasePath);
    if (!m_database.open()) {
        setError(errorMessage, m_database.lastError().text());
        close();
        return false;
    }
    QSqlQuery version(m_database);
    if (!version.exec(QStringLiteral("PRAGMA user_version")) || !version.next()
        || version.value(0).toInt() < 3) {
        setError(errorMessage, QStringLiteral("economic database schema v3 is required"));
        close();
        return false;
    }
    return true;
}

bool SqliteMacroEventStore::upsertRevision(
    const oqt::data::MacroEventRevision& event, QString* errorMessage) {
    if (!m_database.isValid() || !m_database.isOpen()) {
        setError(errorMessage, QStringLiteral("macro event store is not open")); return false;
    }
    const auto errors = event.validate();
    if (!errors.isEmpty()) { setError(errorMessage, errors.join(QStringLiteral("; "))); return false; }
    if (!m_database.transaction()) { setError(errorMessage, m_database.lastError().text()); return false; }

    QSqlQuery query(m_database);
    query.prepare(QStringLiteral(
        "INSERT INTO macro_event_revisions(provider_id,event_id,revision_id,source_url,event_type,"
        "geography,scheduled_at_utc,timezone_id,actual_release_at_utc,actual_value,previous_value,"
        "forecast_value,unit,status,revised_at_utc) VALUES(?,?,?,?,?,?,?,?,?,?,?,?,?,?,?) "
        "ON CONFLICT(provider_id,event_id,revision_id) DO UPDATE SET source_url=excluded.source_url,"
        "event_type=excluded.event_type,geography=excluded.geography,scheduled_at_utc=excluded.scheduled_at_utc,"
        "timezone_id=excluded.timezone_id,actual_release_at_utc=excluded.actual_release_at_utc,"
        "actual_value=excluded.actual_value,previous_value=excluded.previous_value,"
        "forecast_value=excluded.forecast_value,unit=excluded.unit,status=excluded.status,"
        "revised_at_utc=excluded.revised_at_utc"));
    query.addBindValue(event.providerId); query.addBindValue(event.eventId);
    query.addBindValue(event.revisionId); query.addBindValue(event.sourceUrl);
    query.addBindValue(event.eventType); query.addBindValue(event.geography);
    query.addBindValue(isoUtc(event.scheduledAt)); query.addBindValue(event.timeZoneId);
    query.addBindValue(event.actualReleaseAt.has_value() ? isoUtc(*event.actualReleaseAt) : QStringLiteral(""));
    const auto bindOptional = [&query](const std::optional<double>& value) {
        query.addBindValue(value.has_value() ? QVariant(*value) : QVariant());
    };
    bindOptional(event.actualValue); bindOptional(event.previousValue); bindOptional(event.forecastValue);
    query.addBindValue(event.unit); query.addBindValue(static_cast<int>(event.status));
    query.addBindValue(isoUtc(event.revisedAt));
    if (!query.exec()) {
        setError(errorMessage, query.lastError().text()); m_database.rollback(); return false;
    }
    if (!m_database.commit()) {
        setError(errorMessage, m_database.lastError().text()); m_database.rollback(); return false;
    }
    if (errorMessage) errorMessage->clear();
    return true;
}

std::optional<oqt::data::MacroEventPage> SqliteMacroEventStore::query(
    const oqt::data::MacroEventQuery& specification, QString* errorMessage) const {
    if (!m_database.isValid() || !m_database.isOpen()) {
        setError(errorMessage, QStringLiteral("macro event store is not open")); return std::nullopt;
    }
    const auto errors = specification.validate();
    if (!errors.isEmpty()) { setError(errorMessage, errors.join(QStringLiteral("; "))); return std::nullopt; }
    QSqlQuery query(m_database);
    QString sql = QStringLiteral(
        "SELECT provider_id,event_id,revision_id,source_url,event_type,geography,scheduled_at_utc,"
        "timezone_id,actual_release_at_utc,actual_value,previous_value,forecast_value,unit,status,revised_at_utc "
        "FROM macro_event_revisions WHERE scheduled_at_utc>=? AND scheduled_at_utc<=?");
    if (!specification.providerId.trimmed().isEmpty()) sql += QStringLiteral(" AND provider_id=?");
    sql += QStringLiteral(" ORDER BY scheduled_at_utc ASC,provider_id ASC,event_id ASC,revised_at_utc DESC,revision_id ASC LIMIT ? OFFSET ?");
    if (!query.prepare(sql)) { setError(errorMessage, query.lastError().text()); return std::nullopt; }
    query.addBindValue(isoUtc(specification.fromUtc)); query.addBindValue(isoUtc(specification.toUtc));
    if (!specification.providerId.trimmed().isEmpty()) query.addBindValue(specification.providerId.trimmed());
    query.addBindValue(specification.pageSize + 1); query.addBindValue(specification.offset);
    if (!query.exec()) { setError(errorMessage, query.lastError().text()); return std::nullopt; }

    oqt::data::MacroEventPage page;
    page.offset = specification.offset; page.pageSize = specification.pageSize;
    while (query.next()) {
        if (page.events.size() == specification.pageSize) { page.hasMore = true; break; }
        oqt::data::MacroEventRevision event;
        event.providerId = query.value(0).toString(); event.eventId = query.value(1).toString();
        event.revisionId = query.value(2).toString(); event.sourceUrl = query.value(3).toString();
        event.eventType = query.value(4).toString(); event.geography = query.value(5).toString();
        event.scheduledAt = QDateTime::fromString(query.value(6).toString(), Qt::ISODateWithMs);
        event.timeZoneId = query.value(7).toString();
        const QString actualAt = query.value(8).toString();
        if (!actualAt.isEmpty()) event.actualReleaseAt = QDateTime::fromString(actualAt, Qt::ISODateWithMs);
        if (!query.value(9).isNull()) event.actualValue = query.value(9).toDouble();
        if (!query.value(10).isNull()) event.previousValue = query.value(10).toDouble();
        if (!query.value(11).isNull()) event.forecastValue = query.value(11).toDouble();
        event.unit = query.value(12).toString();
        event.status = static_cast<oqt::data::MacroEventStatus>(query.value(13).toInt());
        event.revisedAt = QDateTime::fromString(query.value(14).toString(), Qt::ISODateWithMs);
        page.events.append(std::move(event));
    }
    if (errorMessage) errorMessage->clear();
    return page;
}


std::optional<oqt::data::MacroEventPage> SqliteMacroEventStore::queryLatestEvents(
    const oqt::data::MacroEventQuery& specification, QString* errorMessage) const {
    if (!m_database.isValid() || !m_database.isOpen()) {
        setError(errorMessage, QStringLiteral("macro event store is not open"));
        return std::nullopt;
    }
    const auto errors = specification.validate();
    if (!errors.isEmpty()) {
        setError(errorMessage, errors.join(QStringLiteral("; ")));
        return std::nullopt;
    }

    QSqlQuery query(m_database);
    const QString sql = QStringLiteral(
        "WITH ranked_events AS ("
        " SELECT provider_id,event_id,revision_id,source_url,event_type,geography,"
        " scheduled_at_utc,timezone_id,actual_release_at_utc,actual_value,previous_value,"
        " forecast_value,unit,status,revised_at_utc,"
        " ROW_NUMBER() OVER (PARTITION BY provider_id,event_id"
        " ORDER BY revised_at_utc DESC,revision_id DESC) AS revision_rank"
        " FROM macro_event_revisions"
        " WHERE (? = '' OR provider_id = ?)"
        " AND (? = '' OR revised_at_utc <= ?)"
        ")"
        " SELECT provider_id,event_id,revision_id,source_url,event_type,geography,"
        " scheduled_at_utc,timezone_id,actual_release_at_utc,actual_value,previous_value,"
        " forecast_value,unit,status,revised_at_utc"
        " FROM ranked_events WHERE revision_rank=1"
        " AND scheduled_at_utc>=? AND scheduled_at_utc<=?"
        " AND (? = '' OR geography = ?)"
        " AND (? = '' OR event_type = ?)"
        " AND (? < 0 OR status = ?)"
        " ORDER BY scheduled_at_utc ASC,provider_id ASC,event_id ASC"
        " LIMIT ? OFFSET ?");
    if (!query.prepare(sql)) {
        setError(errorMessage, query.lastError().text());
        return std::nullopt;
    }
    QString provider = specification.providerId.trimmed();
    QString geography = specification.geography.trimmed();
    QString eventType = specification.eventType.trimmed();
    const QString asOf = specification.asOfUtc.has_value()
        ? isoUtc(*specification.asOfUtc) : QStringLiteral("");
    // A default-constructed QString is SQL NULL when bound. Optional filters
    // must bind a non-null empty string because the query tests (? = '').
    if (provider.isEmpty()) provider = QStringLiteral("");
    if (geography.isEmpty()) geography = QStringLiteral("");
    if (eventType.isEmpty()) eventType = QStringLiteral("");
    const int status = specification.status.has_value()
        ? static_cast<int>(*specification.status) : -1;
    query.addBindValue(provider); query.addBindValue(provider);
    query.addBindValue(asOf); query.addBindValue(asOf);
    query.addBindValue(isoUtc(specification.fromUtc));
    query.addBindValue(isoUtc(specification.toUtc));
    query.addBindValue(geography); query.addBindValue(geography);
    query.addBindValue(eventType); query.addBindValue(eventType);
    query.addBindValue(status); query.addBindValue(status);
    query.addBindValue(specification.pageSize + 1);
    query.addBindValue(specification.offset);
    if (!query.exec()) {
        setError(errorMessage, query.lastError().text());
        return std::nullopt;
    }

    oqt::data::MacroEventPage page;
    page.offset = specification.offset;
    page.pageSize = specification.pageSize;
    while (query.next()) {
        if (page.events.size() == specification.pageSize) {
            page.hasMore = true;
            break;
        }
        oqt::data::MacroEventRevision event;
        event.providerId = query.value(0).toString();
        event.eventId = query.value(1).toString();
        event.revisionId = query.value(2).toString();
        event.sourceUrl = query.value(3).toString();
        event.eventType = query.value(4).toString();
        event.geography = query.value(5).toString();
        event.scheduledAt = QDateTime::fromString(query.value(6).toString(), Qt::ISODateWithMs);
        event.timeZoneId = query.value(7).toString();
        const QString actualAt = query.value(8).toString();
        if (!actualAt.isEmpty())
            event.actualReleaseAt = QDateTime::fromString(actualAt, Qt::ISODateWithMs);
        if (!query.value(9).isNull()) event.actualValue = query.value(9).toDouble();
        if (!query.value(10).isNull()) event.previousValue = query.value(10).toDouble();
        if (!query.value(11).isNull()) event.forecastValue = query.value(11).toDouble();
        event.unit = query.value(12).toString();
        event.status = static_cast<oqt::data::MacroEventStatus>(query.value(13).toInt());
        event.revisedAt = QDateTime::fromString(query.value(14).toString(), Qt::ISODateWithMs);
        page.events.append(std::move(event));
    }
    if (errorMessage) errorMessage->clear();
    return page;
}

} // namespace oqt::storage
