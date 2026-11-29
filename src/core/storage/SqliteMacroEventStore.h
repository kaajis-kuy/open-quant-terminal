#pragma once

#include "core/data/MacroEvent.h"

#include <QSqlDatabase>
#include <QString>

namespace oqt::storage {

class SqliteMacroEventStore final {
public:
    explicit SqliteMacroEventStore(QString databasePath);
    ~SqliteMacroEventStore();
    SqliteMacroEventStore(const SqliteMacroEventStore&) = delete;
    SqliteMacroEventStore& operator=(const SqliteMacroEventStore&) = delete;

    [[nodiscard]] bool open(QString* errorMessage = nullptr);
    [[nodiscard]] bool upsertRevision(const oqt::data::MacroEventRevision& event,
                                      QString* errorMessage = nullptr);
    [[nodiscard]] std::optional<oqt::data::MacroEventPage> query(
        const oqt::data::MacroEventQuery& query, QString* errorMessage = nullptr) const;
    // Returns one effective revision per provider/event identity. The as-of
    // cutoff is applied before revision ranking; calendar filters are applied
    // after ranking so an older matching revision cannot resurrect an event.
    [[nodiscard]] std::optional<oqt::data::MacroEventPage> queryLatestEvents(
        const oqt::data::MacroEventQuery& query, QString* errorMessage = nullptr) const;

private:
    void close();
    QString m_databasePath;
    QString m_connectionName;
    QSqlDatabase m_database;
};

} // namespace oqt::storage
