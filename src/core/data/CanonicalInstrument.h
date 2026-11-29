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

    [[nodiscard]] QStringList validate() const {
        QStringList errors;
        if (providerId.trimmed().isEmpty()) errors.append(QStringLiteral("providerId is required"));
        if (identifierType.trimmed().isEmpty()) errors.append(QStringLiteral("identifierType is required"));
        if (identifierValue.trimmed().isEmpty()) errors.append(QStringLiteral("identifierValue is required"));
        return errors;
    }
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

    [[nodiscard]] QStringList validate() const {
        QStringList errors;
        if (instrumentId.trimmed().isEmpty()) errors.append(QStringLiteral("instrumentId is required"));
        if (assetClass.trimmed().isEmpty()) errors.append(QStringLiteral("assetClass is required"));
        if (symbol.trimmed().isEmpty()) errors.append(QStringLiteral("symbol is required"));
        if (name.trimmed().isEmpty()) errors.append(QStringLiteral("name is required"));
        for (qsizetype i = 0; i < providerIdentifiers.size(); ++i) {
            const QStringList nested = providerIdentifiers.at(i).validate();
            for (const QString& error : nested)
                errors.append(QStringLiteral("providerIdentifiers[%1]: %2").arg(i).arg(error));
        }
        return errors;
    }
};

} // namespace oqt::data
