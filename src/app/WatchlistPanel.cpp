#include "app/WatchlistPanel.h"

#include <QComboBox>
#include <QDateTime>
#include <QDoubleValidator>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>
#include <QUuid>

namespace oqt::app {

WatchlistPanel::WatchlistPanel(oqt::application::WatchlistWorkspace* workspace, QWidget* parent)
    : QWidget(parent), m_workspace(workspace) {
    setObjectName(QStringLiteral("watchlistPanel"));
    auto* root = new QVBoxLayout(this);
    auto* watchlistForm = new QHBoxLayout();
    m_watchlists = new QComboBox(this);
    m_watchlists->setObjectName(QStringLiteral("watchlistSelector"));
    m_watchlistName = new QLineEdit(this);
    m_watchlistName->setObjectName(QStringLiteral("watchlistNameInput"));
    m_watchlistName->setPlaceholderText(QStringLiteral("Watchlist name"));
    auto* create = new QPushButton(QStringLiteral("Create"), this);
    create->setObjectName(QStringLiteral("createWatchlistButton"));
    auto* rename = new QPushButton(QStringLiteral("Rename"), this);
    rename->setObjectName(QStringLiteral("renameWatchlistButton"));
    auto* remove = new QPushButton(QStringLiteral("Delete"), this);
    remove->setObjectName(QStringLiteral("deleteWatchlistButton"));
    watchlistForm->addWidget(m_watchlists, 1);
    watchlistForm->addWidget(m_watchlistName, 1);
    watchlistForm->addWidget(create);
    watchlistForm->addWidget(rename);
    watchlistForm->addWidget(remove);
    root->addLayout(watchlistForm);

    auto* membershipForm = new QHBoxLayout();
    m_memberInstrumentId = new QLineEdit(this);
    m_memberInstrumentId->setObjectName(QStringLiteral("watchlistInstrumentIdInput"));
    m_memberInstrumentId->setPlaceholderText(QStringLiteral("Canonical instrument ID"));
    auto* addMember = new QPushButton(QStringLiteral("Add instrument"), this);
    addMember->setObjectName(QStringLiteral("addWatchlistInstrumentButton"));
    auto* removeMember = new QPushButton(QStringLiteral("Remove selected"), this);
    removeMember->setObjectName(QStringLiteral("removeWatchlistInstrumentButton"));
    membershipForm->addWidget(m_memberInstrumentId, 1);
    membershipForm->addWidget(addMember);
    membershipForm->addWidget(removeMember);
    root->addLayout(membershipForm);
    m_members = new QListWidget(this);
    m_members->setObjectName(QStringLiteral("watchlistMembers"));
    m_members->setMaximumHeight(120);
    root->addWidget(m_members);

    auto* alertTitle = new QLabel(QStringLiteral("Local price alerts — persisted data only"), this);
    root->addWidget(alertTitle);
    auto* alertForm = new QHBoxLayout();
    m_alertInstrumentId = new QLineEdit(this);
    m_alertInstrumentId->setObjectName(QStringLiteral("alertInstrumentIdInput"));
    m_alertInstrumentId->setPlaceholderText(QStringLiteral("Canonical instrument ID"));
    m_alertProviderId = new QLineEdit(this);
    m_alertProviderId->setObjectName(QStringLiteral("alertProviderIdInput"));
    m_alertProviderId->setPlaceholderText(QStringLiteral("Provider ID"));
    m_alertInterval = new QLineEdit(this);
    m_alertInterval->setObjectName(QStringLiteral("alertIntervalInput"));
    m_alertInterval->setPlaceholderText(QStringLiteral("Interval"));
    m_alertThreshold = new QLineEdit(this);
    m_alertThreshold->setObjectName(QStringLiteral("alertThresholdInput"));
    m_alertThreshold->setPlaceholderText(QStringLiteral("Threshold"));
    m_alertThreshold->setValidator(new QDoubleValidator(0.000000001, 1.0e15, 10, m_alertThreshold));
    m_alertDirection = new QComboBox(this);
    m_alertDirection->setObjectName(QStringLiteral("alertDirectionSelector"));
    m_alertDirection->addItem(QStringLiteral("Crosses above"), QStringLiteral("crosses_above"));
    m_alertDirection->addItem(QStringLiteral("Crosses below"), QStringLiteral("crosses_below"));
    auto* createRule = new QPushButton(QStringLiteral("Create rule"), this);
    createRule->setObjectName(QStringLiteral("createAlertRuleButton"));
    alertForm->addWidget(m_alertInstrumentId, 2);
    alertForm->addWidget(m_alertProviderId, 1);
    alertForm->addWidget(m_alertInterval, 1);
    alertForm->addWidget(m_alertThreshold, 1);
    alertForm->addWidget(m_alertDirection);
    alertForm->addWidget(createRule);
    root->addLayout(alertForm);

    auto* ruleActions = new QHBoxLayout();
    auto* toggleRule = new QPushButton(QStringLiteral("Enable / disable selected"), this);
    toggleRule->setObjectName(QStringLiteral("toggleAlertRuleButton"));
    auto* deleteRule = new QPushButton(QStringLiteral("Delete rule"), this);
    deleteRule->setObjectName(QStringLiteral("deleteAlertRuleButton"));
    auto* evaluate = new QPushButton(QStringLiteral("Evaluate saved data"), this);
    evaluate->setObjectName(QStringLiteral("evaluateSavedAlertsButton"));
    ruleActions->addWidget(toggleRule);
    ruleActions->addWidget(deleteRule);
    ruleActions->addStretch(1);
    ruleActions->addWidget(evaluate);
    root->addLayout(ruleActions);
    m_rules = new QListWidget(this);
    m_rules->setObjectName(QStringLiteral("localAlertRules"));
    m_rules->setMaximumHeight(130);
    root->addWidget(m_rules);

    root->addWidget(new QLabel(QStringLiteral("Local alert history"), this));
    m_events = new QListWidget(this);
    m_events->setObjectName(QStringLiteral("localAlertEvents"));
    root->addWidget(m_events, 1);
    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("watchlistStatus"));
    m_status->setWordWrap(true);
    root->addWidget(m_status);

    const bool available = m_workspace != nullptr;
    for (auto* control : {static_cast<QWidget*>(m_watchlists), m_watchlistName, create, rename, remove,
                          m_memberInstrumentId, addMember, removeMember, m_alertInstrumentId,
                          m_alertProviderId, m_alertInterval, m_alertThreshold, m_alertDirection,
                          createRule, toggleRule, deleteRule, evaluate}) {
        control->setEnabled(available);
    }
    QObject::connect(m_watchlists, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                     [this](int) { reloadMembers(); });
    QObject::connect(create, &QPushButton::clicked, this, [this] {
        if (!m_workspace) return;
        oqt::data::Watchlist value;
        value.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        value.name = m_watchlistName->text().trimmed();
        QString error;
        if (!m_workspace->createWatchlist(value, &error)) { showResult(error, false); return; }
        reloadWatchlists(value.id);
        showResult(QStringLiteral("Watchlist created."), true);
    });
    QObject::connect(rename, &QPushButton::clicked, this, [this] {
        if (!m_workspace) return;
        QString error;
        if (!m_workspace->renameWatchlist(selectedWatchlistId(), m_watchlistName->text(), &error)) {
            showResult(error, false); return;
        }
        reloadWatchlists(selectedWatchlistId());
        showResult(QStringLiteral("Watchlist renamed."), true);
    });
    QObject::connect(remove, &QPushButton::clicked, this, [this] {
        if (!m_workspace) return;
        const QString id = selectedWatchlistId();
        QString error;
        if (!m_workspace->deleteWatchlist(id, &error)) { showResult(error, false); return; }
        reloadWatchlists();
        showResult(QStringLiteral("Watchlist deleted."), true);
    });
    QObject::connect(addMember, &QPushButton::clicked, this, [this] {
        if (!m_workspace) return;
        QString error;
        if (!m_workspace->addInstrument(selectedWatchlistId(), m_memberInstrumentId->text().trimmed(), &error)) {
            showResult(error, false); return;
        }
        reloadMembers();
        showResult(QStringLiteral("Instrument added."), true);
    });
    QObject::connect(removeMember, &QPushButton::clicked, this, [this] {
        if (!m_workspace || !m_members->currentItem()) return;
        QString error;
        if (!m_workspace->removeInstrument(selectedWatchlistId(),
                m_members->currentItem()->data(Qt::UserRole).toString(), &error)) {
            showResult(error, false); return;
        }
        reloadMembers();
        showResult(QStringLiteral("Instrument removed."), true);
    });
    QObject::connect(createRule, &QPushButton::clicked, this, [this] {
        if (!m_workspace) return;
        bool ok = false;
        const double threshold = m_alertThreshold->text().toDouble(&ok);
        if (!ok) { showResult(QStringLiteral("Enter a valid positive threshold."), false); return; }
        oqt::data::LocalAlertRule rule;
        rule.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        rule.instrumentId = m_alertInstrumentId->text().trimmed();
        rule.providerId = m_alertProviderId->text().trimmed();
        rule.interval = m_alertInterval->text().trimmed();
        rule.threshold = threshold;
        rule.direction = m_alertDirection->currentData().toString() == QStringLiteral("crosses_below")
            ? oqt::data::AlertDirection::CrossesBelow : oqt::data::AlertDirection::CrossesAbove;
        QString error;
        if (!m_workspace->saveAlertRule(rule, &error)) { showResult(error, false); return; }
        reloadRules();
        showResult(QStringLiteral("Local alert rule saved."), true);
    });
    QObject::connect(toggleRule, &QPushButton::clicked, this, [this] {
        if (!m_workspace || !m_rules->currentItem()) return;
        const int index = m_rules->currentRow();
        QString error;
        const auto rules = m_workspace->loadAlertRules(&error);
        if (!error.isEmpty() || index < 0 || index >= rules.size()) { showResult(error, false); return; }
        const auto& rule = rules.at(index);
        if (!m_workspace->setAlertRuleEnabled(rule.id, !rule.enabled, &error)) {
            showResult(error, false); return;
        }
        reloadRules();
        showResult(QStringLiteral("Alert rule state updated."), true);
    });
    QObject::connect(deleteRule, &QPushButton::clicked, this, [this] {
        if (!m_workspace || !m_rules->currentItem()) return;
        QString error;
        if (!m_workspace->deleteAlertRule(m_rules->currentItem()->data(Qt::UserRole).toString(), &error)) {
            showResult(error, false); return;
        }
        reloadRules(); reloadEvents();
        showResult(QStringLiteral("Alert rule deleted."), true);
    });
    QObject::connect(evaluate, &QPushButton::clicked, this, [this] {
        if (!m_workspace) return;
        qsizetype count = 0;
        QString error;
        if (!m_workspace->evaluateSavedData(&count, &error)) { showResult(error, false); return; }
        reloadEvents();
        showResult(QStringLiteral("Evaluation complete. %1 threshold crossing(s) found in saved data. No provider request was made.")
                       .arg(count), true);
    });

    if (!available) showResult(QStringLiteral("Watchlists are unavailable because the Market module is unavailable."), false);
    else {
        reloadWatchlists();
        reloadRules();
        reloadEvents();
    }
}

QString WatchlistPanel::selectedWatchlistId() const {
    return m_watchlists->currentData().toString();
}

void WatchlistPanel::reloadWatchlists(const QString& preferredId) {
    if (!m_workspace) return;
    QString error;
    const auto values = m_workspace->loadWatchlists(&error);
    m_watchlists->clear();
    for (const auto& value : values) m_watchlists->addItem(value.name, value.id);
    const int index = m_watchlists->findData(preferredId);
    if (index >= 0) m_watchlists->setCurrentIndex(index);
    else if (m_watchlists->count() > 0) m_watchlists->setCurrentIndex(0);
    if (!error.isEmpty()) showResult(error, false);
    reloadMembers();
}

void WatchlistPanel::reloadMembers() {
    m_members->clear();
    if (!m_workspace || selectedWatchlistId().isEmpty()) return;
    QString error;
    const auto items = m_workspace->loadWatchlistItems(selectedWatchlistId(), &error);
    for (const auto& item : items) {
        auto* row = new QListWidgetItem(item.instrumentId, m_members);
        row->setData(Qt::UserRole, item.instrumentId);
    }
    if (!error.isEmpty()) showResult(error, false);
}

void WatchlistPanel::reloadRules() {
    m_rules->clear();
    if (!m_workspace) return;
    QString error;
    const auto rules = m_workspace->loadAlertRules(&error);
    for (const auto& rule : rules) {
        const QString direction = rule.direction == oqt::data::AlertDirection::CrossesAbove
            ? QStringLiteral("crosses above") : QStringLiteral("crosses below");
        auto* row = new QListWidgetItem(
            QStringLiteral("%1 | %2 %3 %4 | %5")
                .arg(rule.enabled ? QStringLiteral("Enabled") : QStringLiteral("Disabled"),
                     rule.instrumentId, direction, QString::number(rule.threshold, 'g', 12),
                     rule.providerId + QLatin1Char('/') + rule.interval), m_rules);
        row->setData(Qt::UserRole, rule.id);
    }
    if (!error.isEmpty()) showResult(error, false);
}

void WatchlistPanel::reloadEvents() {
    m_events->clear();
    if (!m_workspace) return;
    QString error;
    const auto events = m_workspace->loadAlertEvents(200, &error);
    for (const auto& event : events) {
        const QString direction = event.direction == oqt::data::AlertDirection::CrossesAbove
            ? QStringLiteral("crosses above") : QStringLiteral("crosses below");
        m_events->addItem(QStringLiteral("%1 | %2 %3 %4 | close %5 | candle %6")
            .arg(event.instrumentId, direction, QString::number(event.threshold, 'g', 12),
                 event.ruleId, QString::number(event.observedClose, 'g', 12),
                 event.candleTimestampUtc.toString(Qt::ISODate)));
    }
    if (!error.isEmpty()) showResult(error, false);
}

void WatchlistPanel::showResult(const QString& message, bool success) {
    m_status->setText(message);
    m_status->setProperty("success", success);
}

} // namespace oqt::app
