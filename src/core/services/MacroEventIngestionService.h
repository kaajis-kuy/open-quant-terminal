#pragma once

#include "core/data/MacroEvent.h"
#include "core/storage/SqliteMacroEventStore.h"

namespace oqt::services {
class MacroEventIngestionService final {
public:
    explicit MacroEventIngestionService(oqt::storage::SqliteMacroEventStore& store);
    [[nodiscard]] bool persist(const oqt::data::MacroEventRevision& event,
                               QString* errorMessage = nullptr) const;
private:
    oqt::storage::SqliteMacroEventStore& m_store;
};
}
