#pragma once

#include "application/WatchlistWorkspace.h"

#include <QWidget>

class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;

namespace oqt::app {

class WatchlistPanel final : public QWidget {
public:
    explicit WatchlistPanel(oqt::application::WatchlistWorkspace* workspace,
                            QWidget* parent = nullptr);

private:
    void reloadWatchlists(const QString& preferredId = {});
    void reloadMembers();
    void reloadRules();
    void reloadEvents();
    void showResult(const QString& message, bool success);
    QString selectedWatchlistId() const;

    oqt::application::WatchlistWorkspace* m_workspace = nullptr;
    QComboBox* m_watchlists = nullptr;
    QLineEdit* m_watchlistName = nullptr;
    QLineEdit* m_memberInstrumentId = nullptr;
    QListWidget* m_members = nullptr;
    QLineEdit* m_alertInstrumentId = nullptr;
    QLineEdit* m_alertProviderId = nullptr;
    QLineEdit* m_alertInterval = nullptr;
    QLineEdit* m_alertThreshold = nullptr;
    QComboBox* m_alertDirection = nullptr;
    QListWidget* m_rules = nullptr;
    QListWidget* m_events = nullptr;
    QLabel* m_status = nullptr;
};

} // namespace oqt::app
