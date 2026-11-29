#pragma once

#include <QHash>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <utility>

namespace oqt::application {

enum class EconomicProviderAvailability {
    Enabled,
    Disabled,
    RequiresConfiguration,
    TermsReview
};

enum class EconomicProviderAuthentication {
    None,
    ApiKey,
    OAuth
};

struct EconomicProviderCapabilities {
    QStringList operations;
    QStringList frequencies;
    bool supportsDateRanges = false;
    bool supportsVintages = false;
    bool supportsDatasetDiscovery = false;

    [[nodiscard]] bool supportsOperation(const QString& operation) const {
        const QString value = operation.trimmed();
        return !value.isEmpty()
            && std::any_of(operations.cbegin(), operations.cend(),
                [&value](const QString& item) { return item.trimmed() == value; });
    }
};

struct EconomicProviderDescriptor {
    QString providerId;
    QString displayName;
    QString attribution;
    QString termsUrl;
    EconomicProviderAuthentication authentication = EconomicProviderAuthentication::None;
    EconomicProviderAvailability availability = EconomicProviderAvailability::Enabled;
    EconomicProviderCapabilities capabilities;

    [[nodiscard]] QStringList validate() const {
        QStringList errors;
        if (providerId.trimmed().isEmpty())
            errors.append(QStringLiteral("Economic provider ID is required"));
        if (displayName.trimmed().isEmpty())
            errors.append(QStringLiteral("Economic provider display name is required"));
        if (capabilities.operations.isEmpty())
            errors.append(QStringLiteral("At least one economic provider operation is required"));
        const auto invalidValues = [](const QStringList& values) {
            QStringList seen;
            for (const QString& raw : values) {
                const QString value = raw.trimmed();
                if (value.isEmpty() || seen.contains(value)) return true;
                seen.append(value);
            }
            return false;
        };
        if (invalidValues(capabilities.operations))
            errors.append(QStringLiteral("Economic provider operations must be non-empty and unique"));
        if (invalidValues(capabilities.frequencies))
            errors.append(QStringLiteral("Economic provider frequencies must be non-empty and unique"));
        return errors;
    }

    [[nodiscard]] bool isAvailable() const {
        return availability == EconomicProviderAvailability::Enabled;
    }
};

// Economic discovery metadata is deliberately independent of market providers
// and of ProviderAdapterRegistry, which is only a response normalizer registry.
class EconomicProviderCatalog final {
public:
    [[nodiscard]] bool registerProvider(EconomicProviderDescriptor descriptor,
                                        QString* errorMessage = nullptr) {
        const QString id = descriptor.providerId.trimmed();
        const QStringList errors = descriptor.validate();
        if (!errors.isEmpty()) {
            if (errorMessage) *errorMessage = errors.join(QStringLiteral("; "));
            return false;
        }
        if (m_providers.contains(id)) {
            if (errorMessage)
                *errorMessage = QStringLiteral("Economic provider is already registered: %1").arg(id);
            return false;
        }
        descriptor.providerId = id;
        descriptor.displayName = descriptor.displayName.trimmed();
        m_providers.insert(id, std::move(descriptor));
        if (errorMessage) errorMessage->clear();
        return true;
    }

    [[nodiscard]] const EconomicProviderDescriptor* provider(const QString& providerId) const {
        const auto it = m_providers.constFind(providerId.trimmed());
        return it == m_providers.cend() ? nullptr : &it.value();
    }

    [[nodiscard]] QStringList providersForOperation(const QString& operation,
                                                     bool availableOnly = true) const {
        QStringList result;
        for (auto it = m_providers.cbegin(); it != m_providers.cend(); ++it) {
            if ((!availableOnly || it->isAvailable())
                && it->capabilities.supportsOperation(operation))
                result.append(it.key());
        }
        result.sort(Qt::CaseSensitive);
        return result;
    }

    [[nodiscard]] qsizetype size() const { return m_providers.size(); }

private:
    QHash<QString, EconomicProviderDescriptor> m_providers;
};

} // namespace oqt::application
