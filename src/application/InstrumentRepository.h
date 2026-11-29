#pragma once

#include "core/data/CanonicalInstrument.h"

#include <QString>

#include <optional>

namespace oqt::application {

// Application-owned persistence contract; consumers do not depend on SQLite.
class InstrumentRepository {
public:
    virtual ~InstrumentRepository() = default;

    [[nodiscard]] virtual bool saveInstrument(
        const oqt::data::CanonicalInstrument& instrument,
        QString* errorMessage = nullptr) = 0;
    [[nodiscard]] virtual std::optional<oqt::data::CanonicalInstrument> loadInstrument(
        const QString& instrumentId, QString* errorMessage = nullptr) const = 0;
    [[nodiscard]] virtual std::optional<oqt::data::CanonicalInstrument> resolveProviderIdentifier(
        const oqt::data::ProviderInstrumentIdentifier& identifier,
        QString* errorMessage = nullptr) const = 0;
};

} // namespace oqt::application
