#pragma once

#include "application/ExplorerQuerySpecification.h"

#include <QVariant>
#include <QVector>

#include <optional>

namespace oqt::storage {

// SQL identifiers are selected exclusively from this fixed mapping. User input
// is represented only by positional bind values in the compiled plan.
struct ExplorerSqlQueryPlan {
    QString whereClause;
    QString orderByClause;
    QVector<QVariant> bindings;
    qint64 limit = 0;
    qint64 offset = 0;
};

class ExplorerSqlQueryBuilder final {
public:
    [[nodiscard]] static std::optional<ExplorerSqlQueryPlan> build(
        const oqt::application::ExplorerQuerySpecification& specification,
        QString* errorMessage = nullptr);
};

} // namespace oqt::storage
