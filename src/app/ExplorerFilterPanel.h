#pragma once

#include "application/ExplorerQuerySpecification.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

#include <algorithm>

namespace oqt::app {

// Compact, reusable query editor. Each Explorer owns an instance, so filter,
// logic, and sort state never leaks between Market and Economic tabs.
class ExplorerFilterPanel final : public QWidget {
public:
    ExplorerFilterPanel(oqt::application::ExplorerDomain domain,
                        const QString& objectPrefix,
                        QWidget* parent = nullptr)
        : QWidget(parent), m_domain(domain), m_prefix(objectPrefix) {
        setObjectName(m_prefix + QStringLiteral("ExplorerFilterPanel"));
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(0, 4, 0, 4);
        root->setSpacing(4);

        auto* filterHeader = new QHBoxLayout();
        filterHeader->addWidget(new QLabel(QStringLiteral("Filters"), this));
        m_logic = new QComboBox(this);
        m_logic->setObjectName(m_prefix + QStringLiteral("FilterLogic"));
        m_logic->addItem(QStringLiteral("Match ALL (AND)"),
                         static_cast<int>(oqt::application::FilterLogic::All));
        m_logic->addItem(QStringLiteral("Match ANY (OR)"),
                         static_cast<int>(oqt::application::FilterLogic::Any));
        filterHeader->addWidget(m_logic);
        m_addFilter = new QPushButton(QStringLiteral("Add filter"), this);
        m_addFilter->setObjectName(m_prefix + QStringLiteral("AddFilterButton"));
        filterHeader->addWidget(m_addFilter);
        filterHeader->addStretch(1);
        root->addLayout(filterHeader);

        m_filterRows = new QVBoxLayout();
        m_filterRows->setContentsMargins(0, 0, 0, 0);
        m_filterRows->setSpacing(2);
        root->addLayout(m_filterRows);

        auto* sortHeader = new QHBoxLayout();
        sortHeader->addWidget(new QLabel(QStringLiteral("Sort"), this));
        m_addSort = new QPushButton(QStringLiteral("Add sort"), this);
        m_addSort->setObjectName(m_prefix + QStringLiteral("AddSortButton"));
        sortHeader->addWidget(m_addSort);
        sortHeader->addStretch(1);
        root->addLayout(sortHeader);

        m_sortRows = new QVBoxLayout();
        m_sortRows->setContentsMargins(0, 0, 0, 0);
        m_sortRows->setSpacing(2);
        root->addLayout(m_sortRows);

        m_apply = new QPushButton(QStringLiteral("Apply query"), this);
        m_apply->setObjectName(m_prefix + QStringLiteral("ApplyQueryButton"));
        root->addWidget(m_apply, 0, Qt::AlignLeft);

        connect(m_addFilter, &QPushButton::clicked, this, [this] { addFilterRow(); });
        connect(m_addSort, &QPushButton::clicked, this, [this] { addSortRow(); });
        addFilterRow();
    }

    [[nodiscard]] QPushButton* applyButton() const { return m_apply; }

    [[nodiscard]] oqt::application::ExplorerQuerySpecification specification(
        qsizetype pageSize, qint64 offset) const {
        oqt::application::ExplorerQuerySpecification result;
        result.domain = m_domain;
        result.pageSize = pageSize;
        result.offset = offset;
        result.filterLogic = static_cast<oqt::application::FilterLogic>(
            m_logic->currentData().toInt());

        for (const auto* row : m_filterRowWidgets) {
            const auto operation = static_cast<oqt::application::FilterOperator>(
                row->operation->currentData().toInt());
            const QString value = row->value->text().trimmed();
            const bool nullCheck = operation == oqt::application::FilterOperator::IsNull
                || operation == oqt::application::FilterOperator::IsNotNull;
            // Empty editor rows are intentionally ignored; null predicates do
            // not need a value and are always included.
            if (!nullCheck && value.isEmpty()) continue;
            result.filters.append({
                static_cast<oqt::application::ExplorerField>(row->field->currentData().toInt()),
                operation,
                nullCheck ? QString() : value
            });
        }

        for (const auto* row : m_sortRowWidgets) {
            result.sorting.append({
                static_cast<oqt::application::ExplorerField>(row->field->currentData().toInt()),
                static_cast<oqt::application::SortDirection>(row->direction->currentData().toInt())
            });
        }
        return result;
    }

private:
    struct FilterRow final : QWidget {
        QComboBox* field = nullptr;
        QComboBox* operation = nullptr;
        QLineEdit* value = nullptr;

        FilterRow(oqt::application::ExplorerDomain domain, const QString& prefix,
                  QWidget* parent)
            : QWidget(parent) {
            auto* layout = new QHBoxLayout(this);
            layout->setContentsMargins(0, 0, 0, 0);
            field = new QComboBox(this);
            field->setObjectName(prefix + QStringLiteral("FilterField"));
            operation = new QComboBox(this);
            operation->setObjectName(prefix + QStringLiteral("FilterOperator"));
            value = new QLineEdit(this);
            value->setObjectName(prefix + QStringLiteral("FilterValue"));
            value->setPlaceholderText(QStringLiteral("Value (ISO date/time or number where applicable)"));
            populateFields(field, domain);
            populateOperators(operation);
            auto* remove = new QPushButton(QStringLiteral("Remove"), this);
            remove->setObjectName(prefix + QStringLiteral("RemoveFilterButton"));
            layout->addWidget(field, 2);
            layout->addWidget(operation, 2);
            layout->addWidget(value, 3);
            layout->addWidget(remove);
            connect(operation, qOverload<int>(&QComboBox::currentIndexChanged), this,
                    [this](int) {
                const auto op = static_cast<oqt::application::FilterOperator>(
                    operation->currentData().toInt());
                value->setEnabled(op != oqt::application::FilterOperator::IsNull
                                  && op != oqt::application::FilterOperator::IsNotNull);
            });
        }

        static void populateFields(QComboBox* combo,
                                   oqt::application::ExplorerDomain domain) {
            using F = oqt::application::ExplorerField;
            const auto add = [combo](const QString& label, F field) {
                combo->addItem(label, static_cast<int>(field));
            };
            if (domain == oqt::application::ExplorerDomain::Market) {
                add(QStringLiteral("Timestamp"), F::Timestamp);
                add(QStringLiteral("Open"), F::Open);
                add(QStringLiteral("High"), F::High);
                add(QStringLiteral("Low"), F::Low);
                add(QStringLiteral("Close"), F::Close);
                add(QStringLiteral("Adjusted close"), F::AdjustedClose);
                add(QStringLiteral("Volume"), F::Volume);
            } else {
                add(QStringLiteral("Series ID"), F::SeriesId);
                add(QStringLiteral("Period"), F::Period);
                add(QStringLiteral("Value"), F::Value);
                add(QStringLiteral("Unit"), F::Unit);
                add(QStringLiteral("Frequency"), F::Frequency);
                add(QStringLiteral("Geography"), F::Geography);
                add(QStringLiteral("Seasonal adjustment"), F::SeasonalAdjustment);
                add(QStringLiteral("Measure type"), F::MeasureType);
                add(QStringLiteral("Currency"), F::Currency);
                add(QStringLiteral("Base currency"), F::BaseCurrency);
                add(QStringLiteral("Quote currency"), F::QuoteCurrency);
                add(QStringLiteral("Scale multiplier"), F::ScaleMultiplier);
                add(QStringLiteral("Denominator"), F::Denominator);
            }
        }

        static void populateOperators(QComboBox* combo) {
            using O = oqt::application::FilterOperator;
            combo->addItem(QStringLiteral("Equals"), static_cast<int>(O::Equal));
            combo->addItem(QStringLiteral("Not equal"), static_cast<int>(O::NotEqual));
            combo->addItem(QStringLiteral("Less than"), static_cast<int>(O::LessThan));
            combo->addItem(QStringLiteral("Less or equal"), static_cast<int>(O::LessOrEqual));
            combo->addItem(QStringLiteral("Greater than"), static_cast<int>(O::GreaterThan));
            combo->addItem(QStringLiteral("Greater or equal"), static_cast<int>(O::GreaterOrEqual));
            combo->addItem(QStringLiteral("Contains"), static_cast<int>(O::Contains));
            combo->addItem(QStringLiteral("Starts with"), static_cast<int>(O::StartsWith));
            combo->addItem(QStringLiteral("Is null"), static_cast<int>(O::IsNull));
            combo->addItem(QStringLiteral("Is not null"), static_cast<int>(O::IsNotNull));
        }
    };

    struct SortRow final : QWidget {
        QComboBox* field = nullptr;
        QComboBox* direction = nullptr;

        SortRow(oqt::application::ExplorerDomain domain, const QString& prefix,
                QWidget* parent)
            : QWidget(parent) {
            auto* layout = new QHBoxLayout(this);
            layout->setContentsMargins(0, 0, 0, 0);
            field = new QComboBox(this);
            field->setObjectName(prefix + QStringLiteral("SortField"));
            FilterRow::populateFields(field, domain);
            direction = new QComboBox(this);
            direction->setObjectName(prefix + QStringLiteral("SortDirection"));
            direction->addItem(QStringLiteral("Ascending"),
                static_cast<int>(oqt::application::SortDirection::Ascending));
            direction->addItem(QStringLiteral("Descending"),
                static_cast<int>(oqt::application::SortDirection::Descending));
            auto* remove = new QPushButton(QStringLiteral("Remove"), this);
            remove->setObjectName(prefix + QStringLiteral("RemoveSortButton"));
            layout->addWidget(field, 2);
            layout->addWidget(direction, 1);
            layout->addWidget(remove);
        }
    };

    oqt::application::ExplorerDomain m_domain;
    QString m_prefix;
    QComboBox* m_logic = nullptr;
    QPushButton* m_addFilter = nullptr;
    QPushButton* m_addSort = nullptr;
    QPushButton* m_apply = nullptr;
    QVBoxLayout* m_filterRows = nullptr;
    QVBoxLayout* m_sortRows = nullptr;
    QVector<FilterRow*> m_filterRowWidgets;
    QVector<SortRow*> m_sortRowWidgets;

    void addFilterRow() {
        auto* row = new FilterRow(m_domain, m_prefix, this);
        m_filterRowWidgets.append(row);
        m_filterRows->addWidget(row);
        const auto buttons = row->findChildren<QPushButton*>();
        if (!buttons.isEmpty()) {
            connect(buttons.first(), &QPushButton::clicked, this, [this, row] {
                m_filterRowWidgets.removeAll(row);
                m_filterRows->removeWidget(row);
                row->deleteLater();
            });
        }
    }

    void addSortRow() {
        auto* row = new SortRow(m_domain, m_prefix, this);
        m_sortRowWidgets.append(row);
        m_sortRows->addWidget(row);
        const auto buttons = row->findChildren<QPushButton*>();
        if (!buttons.isEmpty()) {
            connect(buttons.first(), &QPushButton::clicked, this, [this, row] {
                m_sortRowWidgets.removeAll(row);
                m_sortRows->removeWidget(row);
                row->deleteLater();
            });
        }
    }
};

} // namespace oqt::app
