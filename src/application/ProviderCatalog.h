#pragma once

#include <QHash>
#include <QString>
#include <QStringList>

#include <algorithm>
#include <utility>

namespace oqt::application {

enum class ProviderAvailability {
    Enabled,
    Disabled,
    RequiresConfiguration,
    TermsReview
};

enum class ProviderAuthentication {
    None,
    ApiKey,
    OAuth,
    Session
};

struct ProviderCapabilities {
    QStringList operations;
    QStringList assetClasses;
    QStringList intervals;
    bool supportsHistoricalRanges = false;

    [[nodiscard]] bool supportsOperation(const QString& value) const {
        const QString normalized = value.trimmed();
        return !normalized.isEmpty()
            && std::any_of(operations.cbegin(), operations.cend(),
                [&normalized](const QString& item) { return item.trimmed() == normalized; });
    }

    [[nodiscard]] bool supportsInterval(const QString& value) const {
        const QString normalized = value.trimmed();
        return !normalized.isEmpty()
            && std::any_of(intervals.cbegin(), intervals.cend(),
                [&normalized](const QString& item) { return item.trimmed() == normalized; });
    }
};

struct ProviderDescriptor {
    QString providerId;
    QString displayName;
    QString attribution;
    QString termsUrl;
    ProviderAuthentication authentication = ProviderAuthentication::None;
    ProviderAvailability availability = ProviderAvailability::Enabled;
    ProviderCapabilities capabilities;

    [[nodiscard]] QStringList validate() const {
        QStringList errors;
        if (providerId.trimmed().isEmpty())
            errors.append(QStringLiteral("Provider ID is required"));
        if (displayName.trimmed().isEmpty())
            errors.append(QStringLiteral("Provider display name is required"));
        if (capabilities.operations.isEmpty())
            errors.append(QStringLiteral("At least one provider operation is required"));
        const auto hasBlankOrDuplicate = [](const QStringList& values) {
            QStringList normalized;
            for (const QString& value : values) {
                const QString item = value.trimmed();
                if (item.isEmpty() || normalized.contains(item))
                    return true;
                normalized.append(item);
            }
            return false;
        };
        if (hasBlankOrDuplicate(capabilities.operations))
            errors.append(QStringLiteral("Provider operations must be non-empty and unique"));
        if (hasBlankOrDuplicate(capabilities.assetClasses))
            errors.append(QStringLiteral("Provider asset classes must be non-empty and unique"));
        if (hasBlankOrDuplicate(capabilities.intervals))
            errors.append(QStringLiteral("Provider intervals must be non-empty and unique"));
        return errors;
    }

    [[nodiscard]] bool isAvailable() const {
        return availability == ProviderAvailability::Enabled;
    }
};

// Discovery metadata is deliberately separate from ProviderAdapterRegistry,
// which only maps provider IDs to response-normalization adapters.
class ProviderCatalog final {
public:
    [[nodiscard]] bool registerProvider(ProviderDescriptor descriptor,
                                        QString* errorMessage = nullptr) {
        const QString id = descriptor.providerId.trimmed();
        const QStringList errors = descriptor.validate();
        if (!errors.isEmpty()) {
            if (errorMessage) *errorMessage = errors.join(QStringLiteral("; "));
            return false;
        }
        if (m_providers.contains(id)) {
            if (errorMessage) *errorMessage = QStringLiteral("Provider is already registered: %1").arg(id);
            return false;
        }
        descriptor.providerId = id;
        descriptor.displayName = descriptor.displayName.trimmed();
        m_providers.insert(id, std::move(descriptor));
        if (errorMessage) errorMessage->clear();
        return true;
    }

    [[nodiscard]] const ProviderDescriptor* provider(const QString& providerId) const {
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
    QHash<QString, ProviderDescriptor> m_providers;
};

} // namespace oqt::application
