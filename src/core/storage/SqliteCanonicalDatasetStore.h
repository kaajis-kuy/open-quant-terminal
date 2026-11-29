#pragma once

#include "core/data/CanonicalData.h"
#include "core/data/CatalogData.h"
#include "application/ExplorerQuerySpecification.h"

#include <QSqlDatabase>
#include <QString>

#include <optional>
#include <QVector>

namespace oqt::storage {

struct ExplorerEconomicQueryPage {
    QVector<oqt::data::CanonicalObservation> observations;
    bool hasMore = false;
    qint64 offset = 0;
    qsizetype pageSize = 0;
};

struct CanonicalDatasetPage {
    oqt::data::CanonicalDataset dataset;
    bool hasMore = false;
    qint64 offset = 0;
    qsizetype pageSize = 0;
};

// SQLite persistence boundary for canonical economic observations.
// Dataset metadata and observations are committed atomically.
class SqliteCanonicalDatasetStore final {
public:
    explicit SqliteCanonicalDatasetStore(QString databasePath);
    ~SqliteCanonicalDatasetStore();

    SqliteCanonicalDatasetStore(const SqliteCanonicalDatasetStore&) = delete;
    SqliteCanonicalDatasetStore& operator=(const SqliteCanonicalDatasetStore&) = delete;

    [[nodiscard]] bool open(QString* errorMessage = nullptr);
    [[nodiscard]] bool isOpen() const;
    // Checks SQLite page integrity and declared foreign-key relationships.
    [[nodiscard]] bool verifyIntegrity(QString* errorMessage = nullptr) const;
    // Creates a consistent, compact SQLite snapshot at a new destination path.
    [[nodiscard]] bool backupTo(const QString& destinationPath,
                                QString* errorMessage = nullptr) const;

    // Upserts dataset metadata and observations without deleting older periods.
    [[nodiscard]] bool upsertDataset(
        const oqt::data::CanonicalDataset& dataset,
        const oqt::data::ProviderRawResult* rawResult = nullptr,
        QString* errorMessage = nullptr);

    [[nodiscard]] std::optional<oqt::data::CanonicalDataset> loadDataset(
        const QString& providerId,
        const QString& datasetId,
        QString* errorMessage = nullptr) const;
    // Selects the revision whose inclusive real-time interval contains asOf.
    // Unknown-vintage legacy rows are fallback candidates only.
    [[nodiscard]] std::optional<oqt::data::CanonicalDataset> loadDatasetAsOf(
        const QString& providerId, const QString& datasetId, const QDate& asOf,
        QString* errorMessage = nullptr) const;
    // Returns one deterministic SQL page ordered by series, period and key fields.
    [[nodiscard]] std::optional<CanonicalDatasetPage> loadDatasetPage(
        const QString& providerId, const QString& datasetId,
        qsizetype pageSize, qint64 offset = 0, QString* errorMessage = nullptr) const;

    // Executes typed filters/sorts against one persisted economic dataset.
    [[nodiscard]] std::optional<ExplorerEconomicQueryPage> queryDataset(
        const QString& providerId, const QString& datasetId,
        const oqt::application::ExplorerQuerySpecification& specification,
        QString* errorMessage = nullptr) const;

    // Lists locally persisted economic datasets; never contacts providers.
    [[nodiscard]] std::optional<oqt::data::EconomicDatasetCatalogPage> loadDatasetCatalog(
        const QString& searchText = {}, qsizetype pageSize = 100, qint64 offset = 0,
        QString* errorMessage = nullptr) const;

private:
    void closeConnection();
    [[nodiscard]] std::optional<oqt::data::CanonicalDataset> loadDatasetImpl(
        const QString& providerId, const QString& datasetId, qsizetype pageSize,
        qint64 offset, QString* errorMessage, bool* hasMore) const;
    [[nodiscard]] bool initializeSchema(QString* errorMessage);

    QString m_databasePath;
    QString m_connectionName;
    QSqlDatabase m_database;
};

} // namespace oqt::storage
