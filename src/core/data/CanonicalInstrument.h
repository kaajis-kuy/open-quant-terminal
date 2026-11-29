#pragma once

#include <QString>
#include <QStringList>
#include <QVector>

namespace oqt::data {

struct ProviderInstrumentIdentifier {
    QString providerId;
    QString identifierType = QStringLiteral("symbol");
    QString identifierValue;
    QString exchangeCode;
    QString market;

    [[nodiscard]] QStringList validate() const;
};

struct CanonicalInstrument {
    QString instrumentId;
    QString assetClass;
    QString symbol;
    QString name;
    QString exchangeMic;
    QString currency;
    QString country;
    bool active = true;
    QString metadataJson;
    QVector<ProviderInstrumentIdentifier> providerIdentifiers;

    [[nodiscard]] QStringList validate() const;
};

} // namespace oqt::data
