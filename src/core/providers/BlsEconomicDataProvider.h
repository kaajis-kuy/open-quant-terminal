#pragma once

#include "application/EconomicDataProviderPort.h"
#include "core/providers/BlsAdapter.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QObject>
#include <QTimer>

namespace oqt::providers {

class BlsEconomicDataProvider final : public QObject,
                                      public oqt::application::EconomicDataProviderPort {
    Q_OBJECT
public:
    explicit BlsEconomicDataProvider(QObject* parent = nullptr);

    [[nodiscard]] QString providerId() const override;
    [[nodiscard]] bool isBusy() const override;
    [[nodiscard]] QString lastError() const;
    [[nodiscard]] bool discoverDatasets(
        const oqt::application::EconomicDatasetDiscoveryRequest& request,
        DiscoveryCompletion completion) override;
    [[nodiscard]] bool fetchObservations(
        const oqt::application::EconomicObservationFetchRequest& request,
        FetchCompletion completion) override;
    void cancel(const QString& requestId) override;

private:
    void finishRequest();

    QNetworkAccessManager m_network;
    QNetworkReply* m_reply = nullptr;
    QTimer m_timeout;
    BlsAdapter m_adapter;
    oqt::providers::ProviderRequestContext m_context;
    FetchCompletion m_completion;
    QString m_activeRequestId;
    QString m_lastError;
    bool m_cancelled = false;
};

} // namespace oqt::providers
