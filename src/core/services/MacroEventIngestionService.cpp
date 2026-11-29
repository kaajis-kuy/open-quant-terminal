#include "core/services/MacroEventIngestionService.h"

namespace oqt::services {
MacroEventIngestionService::MacroEventIngestionService(oqt::storage::SqliteMacroEventStore& store)
    : m_store(store) {}
bool MacroEventIngestionService::persist(const oqt::data::MacroEventRevision& event,
                                          QString* errorMessage) const {
    const auto errors = event.validate();
    if (!errors.isEmpty()) {
        if (errorMessage) *errorMessage = errors.join(QStringLiteral("; "));
        return false;
    }
    return m_store.upsertRevision(event, errorMessage);
}
}
