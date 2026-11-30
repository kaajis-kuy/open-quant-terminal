#pragma once

#include "application/TechnicalIndicatorRegistry.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QSpinBox>
#include <QVBoxLayout>
#include <QMap>
#include <QStringList>
#include <QVariant>
#include <QWidget>
#include <QUuid>

#include <functional>
#include <utility>
#include <algorithm>

namespace oqt::app {

class TechnicalIndicatorPanel final : public QWidget {
public:
    using ConfigurationsChanged = std::function<void(
        const QVector<oqt::application::IndicatorInstanceConfig>&)>;

    explicit TechnicalIndicatorPanel(QWidget* parent = nullptr) : QWidget(parent) {
        auto* root = new QVBoxLayout(this);
        auto* selectorRow = new QHBoxLayout();
        m_selector = new QComboBox(this);
        m_selector->setObjectName(QStringLiteral("technicalIndicatorSelector"));
        for (const auto& definition : oqt::application::TechnicalIndicatorRegistry::definitions())
            m_selector->addItem(definition.name, definition.id);
        selectorRow->addWidget(new QLabel(QStringLiteral("Indicator"), this));
        selectorRow->addWidget(m_selector, 1);
        root->addLayout(selectorRow);

        m_parameterGroup = new QGroupBox(QStringLiteral("Parameters"), this);
        m_parameterGroup->setObjectName(QStringLiteral("technicalIndicatorParameters"));
        m_parameterForm = new QFormLayout(m_parameterGroup);
        root->addWidget(m_parameterGroup);

        auto* actions = new QHBoxLayout();
        m_addButton = new QPushButton(QStringLiteral("Add indicator"), this);
        m_addButton->setObjectName(QStringLiteral("addTechnicalIndicatorButton"));
        actions->addWidget(m_addButton);
        m_cancelEditButton = new QPushButton(QStringLiteral("Cancel edit"), this);
        m_cancelEditButton->setObjectName(QStringLiteral("cancelIndicatorEditButton"));
        m_cancelEditButton->hide();
        actions->addWidget(m_cancelEditButton);
        actions->addStretch(1);
        root->addLayout(actions);

        m_instancesGroup = new QGroupBox(QStringLiteral("Active indicators"), this);
        m_instancesGroup->setObjectName(QStringLiteral("activeTechnicalIndicators"));
        m_instancesLayout = new QVBoxLayout(m_instancesGroup);
        root->addWidget(m_instancesGroup);

        QObject::connect(m_selector, &QComboBox::currentIndexChanged,
                         this, [this] { rebuildParameterEditor(); });
        QObject::connect(m_addButton, &QPushButton::clicked,
                         this, [this] { addCurrentIndicator(); });
        QObject::connect(m_cancelEditButton, &QPushButton::clicked,
                         this, [this] { cancelEdit(); });
        rebuildParameterEditor();
    }

    void setConfigurationsChangedCallback(ConfigurationsChanged callback) {
        m_callback = std::move(callback);
    }

    [[nodiscard]] QVector<oqt::application::IndicatorInstanceConfig> configurations() const {
        QVector<oqt::application::IndicatorInstanceConfig> result;
        result.reserve(m_instances.size());
        for (const auto& instance : m_instances) result.append(instance.config);
        return result;
    }

    [[nodiscard]] qsizetype instanceCount() const noexcept { return m_instances.size(); }
    [[nodiscard]] QVector<QString> orderedInstanceIds() const {
        QVector<QString> ids;
        for (const auto& instance : m_instances) ids.append(instance.config.instanceId);
        return ids;
    }
    [[nodiscard]] bool paneVisible(const QString& instanceId) const {
        return m_paneVisibility.value(instanceId, true);
    }

private:
    struct ParameterEditor {
        QString id;
        oqt::application::IndicatorParameterType type;
        QWidget* editor = nullptr;
    };
    struct InstanceRow {
        oqt::application::IndicatorInstanceConfig config;
        QWidget* row = nullptr;
        QCheckBox* enabled = nullptr;
        QLabel* parameterSummary = nullptr;
        QCheckBox* paneVisible = nullptr;
    };

    QComboBox* m_selector = nullptr;
    QGroupBox* m_parameterGroup = nullptr;
    QFormLayout* m_parameterForm = nullptr;
    QPushButton* m_addButton = nullptr;
    QPushButton* m_cancelEditButton = nullptr;
    QString m_editingInstanceId;
    QGroupBox* m_instancesGroup = nullptr;
    QVBoxLayout* m_instancesLayout = nullptr;
    QVector<ParameterEditor> m_editors;
    QVector<InstanceRow> m_instances;
    QMap<QString, bool> m_paneVisibility;
    ConfigurationsChanged m_callback;

    void clearParameterEditors() {
        // Remove and destroy each row synchronously. deleteLater() leaves old
        // named editors discoverable until the event loop runs, so findChild()
        // can return a stale editor after the selected indicator changes.
        while (m_parameterForm->count() > 0) {
            auto* item = m_parameterForm->takeAt(0);
            if (!item) break;
            if (auto* widget = item->widget()) delete widget;
            delete item;
        }
        m_editors.clear();
    }

    void rebuildParameterEditor() {
        clearParameterEditors();
        const auto definition = oqt::application::TechnicalIndicatorRegistry::find(
            m_selector->currentData().toString());
        if (!definition) return;
        for (const auto& parameter : definition->parameters) {
            QWidget* editor = nullptr;
            if (parameter.type == oqt::application::IndicatorParameterType::Integer) {
                auto* spin = new QSpinBox(m_parameterGroup);
                spin->setRange(static_cast<int>(parameter.minimum.value_or(0.0)),
                               static_cast<int>(parameter.maximum.value_or(100000.0)));
                spin->setValue(parameter.defaultValue.toInt());
                spin->setObjectName(QStringLiteral("indicatorParameter_%1").arg(parameter.id));
                editor = spin;
            } else if (parameter.type == oqt::application::IndicatorParameterType::Number) {
                auto* spin = new QDoubleSpinBox(m_parameterGroup);
                spin->setRange(parameter.minimum.value_or(-1.0e9), parameter.maximum.value_or(1.0e9));
                spin->setDecimals(6);
                spin->setValue(parameter.defaultValue.toDouble());
                spin->setObjectName(QStringLiteral("indicatorParameter_%1").arg(parameter.id));
                editor = spin;
            } else if (parameter.type == oqt::application::IndicatorParameterType::Boolean) {
                auto* check = new QCheckBox(m_parameterGroup);
                check->setChecked(parameter.defaultValue.toBool());
                check->setObjectName(QStringLiteral("indicatorParameter_%1").arg(parameter.id));
                editor = check;
            } else {
                auto* combo = new QComboBox(m_parameterGroup);
                combo->addItems(parameter.choices);
                combo->setCurrentText(parameter.defaultValue.toString());
                combo->setObjectName(QStringLiteral("indicatorParameter_%1").arg(parameter.id));
                editor = combo;
            }
            if (!m_editingInstanceId.isEmpty()) {
                for (const auto& instance : m_instances) {
                    if (instance.config.instanceId != m_editingInstanceId) continue;
                    const QVariant current = instance.config.parameters.value(
                        parameter.id, parameter.defaultValue);
                    if (parameter.type == oqt::application::IndicatorParameterType::Integer)
                        static_cast<QSpinBox*>(editor)->setValue(current.toInt());
                    else if (parameter.type == oqt::application::IndicatorParameterType::Number)
                        static_cast<QDoubleSpinBox*>(editor)->setValue(current.toDouble());
                    else if (parameter.type == oqt::application::IndicatorParameterType::Boolean)
                        static_cast<QCheckBox*>(editor)->setChecked(current.toBool());
                    else
                        static_cast<QComboBox*>(editor)->setCurrentText(current.toString());
                    break;
                }
            }
            m_parameterForm->addRow(parameter.label, editor);
            m_editors.append({parameter.id, parameter.type, editor});
        }
    }

    void beginEdit(const QString& instanceId) {
        const auto it = std::find_if(m_instances.cbegin(), m_instances.cend(),
            [&instanceId](const InstanceRow& row) { return row.config.instanceId == instanceId; });
        if (it == m_instances.cend()) return;
        m_editingInstanceId = instanceId;
        const int index = m_selector->findData(it->config.indicatorId);
        if (index < 0) { m_editingInstanceId.clear(); return; }
        m_selector->setCurrentIndex(index);
        rebuildParameterEditor();
        m_selector->setEnabled(false);
        m_addButton->setText(QStringLiteral("Apply changes"));
        m_cancelEditButton->show();
    }

    void cancelEdit() {
        m_editingInstanceId.clear();
        m_selector->setEnabled(true);
        m_addButton->setText(QStringLiteral("Add indicator"));
        m_cancelEditButton->hide();
        rebuildParameterEditor();
    }

    void moveInstance(const QString& instanceId, int direction) {
        for (qsizetype i = 0; i < m_instances.size(); ++i) {
            if (m_instances.at(i).config.instanceId != instanceId) continue;
            const qsizetype target = i + direction;
            if (target < 0 || target >= m_instances.size()) return;
            m_instances.swapItemsAt(i, target);
            while (auto* item = m_instancesLayout->takeAt(0)) delete item;
            for (const auto& instance : m_instances)
                m_instancesLayout->addWidget(instance.row);
            notifyChanged();
            return;
        }
    }

    void addCurrentIndicator() {
        const QString indicatorId = m_selector->currentData().toString();
        const auto definition = oqt::application::TechnicalIndicatorRegistry::find(indicatorId);
        if (!definition) return;
        oqt::application::IndicatorInstanceConfig config;
        const bool editing = !m_editingInstanceId.isEmpty();
        if (editing) {
            const auto it = std::find_if(m_instances.cbegin(), m_instances.cend(),
                [this](const InstanceRow& row) { return row.config.instanceId == m_editingInstanceId; });
            if (it == m_instances.cend() || it->config.indicatorId != indicatorId) return;
            config = it->config;
        } else {
            config.instanceId = QUuid::createUuid().toString(QUuid::WithoutBraces);
            config.indicatorId = indicatorId;
            config.enabled = true;
        }
        for (const auto& parameter : m_editors) {
            QVariant value;
            if (parameter.type == oqt::application::IndicatorParameterType::Integer)
                value = static_cast<QSpinBox*>(parameter.editor)->value();
            else if (parameter.type == oqt::application::IndicatorParameterType::Number)
                value = static_cast<QDoubleSpinBox*>(parameter.editor)->value();
            else if (parameter.type == oqt::application::IndicatorParameterType::Boolean)
                value = static_cast<QCheckBox*>(parameter.editor)->isChecked();
            else
                value = static_cast<QComboBox*>(parameter.editor)->currentText();
            config.parameters.insert(parameter.id, value);
        }

        if (editing) {
            const auto errors = oqt::application::TechnicalIndicatorContracts::validateConfig(*definition, config);
            if (!errors.isEmpty()) return;
            for (auto& instance : m_instances) {
                if (instance.config.instanceId != config.instanceId) continue;
                instance.config = config;
                instance.parameterSummary->setText(parameterText(config.parameters));
                notifyChanged();
                cancelEdit();
                return;
            }
            return;
        }

        auto* row = new QWidget(m_instancesGroup);
        auto* layout = new QHBoxLayout(row);
        layout->setContentsMargins(0, 0, 0, 0);
        auto* enabled = new QCheckBox(definition->name, row);
        enabled->setChecked(true);
        enabled->setObjectName(QStringLiteral("indicatorEnabled_%1").arg(config.instanceId));
        auto* parameterSummary = new QLabel(parameterText(config.parameters), row);
        auto* edit = new QPushButton(QStringLiteral("Edit"), row);
        edit->setObjectName(QStringLiteral("editIndicator_%1").arg(config.instanceId));
        auto* paneVisible = new QCheckBox(QStringLiteral("Pane visible"), row);
        paneVisible->setChecked(true);
        paneVisible->setVisible(definition->defaultPane != oqt::application::IndicatorPaneKind::Price);
        paneVisible->setObjectName(QStringLiteral("indicatorPaneVisible_%1").arg(config.instanceId));
        auto* up = new QPushButton(QStringLiteral("↑"), row);
        up->setObjectName(QStringLiteral("moveIndicatorUp_%1").arg(config.instanceId));
        auto* down = new QPushButton(QStringLiteral("↓"), row);
        down->setObjectName(QStringLiteral("moveIndicatorDown_%1").arg(config.instanceId));
        auto* remove = new QPushButton(QStringLiteral("Remove"), row);
        layout->addWidget(enabled);
        layout->addWidget(parameterSummary, 1);
        layout->addWidget(paneVisible);
        layout->addWidget(up);
        layout->addWidget(down);
        layout->addWidget(edit);
        layout->addWidget(remove);
        m_instancesLayout->addWidget(row);
        const QString instanceId = config.instanceId;
        m_instances.append({config, row, enabled, parameterSummary, paneVisible});
        QObject::connect(edit, &QPushButton::clicked, this, [this, instanceId] {
            beginEdit(instanceId);
        });
        QObject::connect(paneVisible, &QCheckBox::toggled, this, [this, instanceId](bool visible) {
            m_paneVisibility.insert(instanceId, visible);
            notifyChanged();
        });
        QObject::connect(up, &QPushButton::clicked, this, [this, instanceId] {
            moveInstance(instanceId, -1);
        });
        QObject::connect(down, &QPushButton::clicked, this, [this, instanceId] {
            moveInstance(instanceId, 1);
        });
        QObject::connect(enabled, &QCheckBox::toggled, this, [this, instanceId](bool value) {
            for (auto& instance : m_instances) {
                if (instance.config.instanceId == instanceId) {
                    instance.config.enabled = value;
                    notifyChanged();
                    return;
                }
            }
        });
        QObject::connect(remove, &QPushButton::clicked, this, [this, row, instanceId] {
            for (qsizetype i = 0; i < m_instances.size(); ++i) {
                if (m_instances.at(i).row == row) {
                    m_instances.removeAt(i);
                    break;
                }
            }
            m_instancesLayout->removeWidget(row);
            m_paneVisibility.remove(instanceId);
            row->deleteLater();
            notifyChanged();
        });
        notifyChanged();
    }

    static QString parameterText(const QMap<QString, QVariant>& parameters) {
        QStringList parts;
        for (auto it = parameters.cbegin(); it != parameters.cend(); ++it)
            parts.append(QStringLiteral("%1=%2").arg(it.key(), it.value().toString()));
        return parts.join(QStringLiteral(", "));
    }

    void notifyChanged() {
        if (m_callback) m_callback(configurations());
    }
};

} // namespace oqt::app
