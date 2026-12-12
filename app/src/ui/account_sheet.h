#pragma once

#include "services/pro_status.h"
#include "tk/ui/overlays.h"

#include <QDateTime>

class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;

namespace tk::ui {
class StatusLine;
}

namespace omnidict::ui {

/// Account (mocks/account.html, ADR-024), Microsoft Store build only: where things stand (trial,
/// Free, Pro Forever, Pro until a date, ending soon, plan ended), the Account ID, Ktechpit Pass,
/// and the links to the checkout and the portal. Follows a purchase as it arrives. See what Pro
/// adds is asked for with whatProAddsRequested().
class AccountSheet : public tk::ui::Sheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(AccountSheet)

public:
    enum class State
    {
        Trial,
        Free,
        Forever,
        Until,
        EndsSoon,
        Ended,
    };

    explicit AccountSheet(services::ProStatus& pro, QWidget* parent = nullptr);
    ~AccountSheet() override;

    [[nodiscard]] static State stateOf(const services::ProStatus& pro);
    /// What the main menu's Account item says at its right: "12 days left", "Free", "Forever".
    [[nodiscard]] static QString menuStatus(const services::ProStatus& pro);
    /// A plan for a time counts as ending soon in its last days.
    static constexpr int kEndsSoonDays = 14;

Q_SIGNALS:
    void whatProAddsRequested();

private:
    struct Words
    {
        QString title;
        QString text;
    };

    QWidget* buildStatus();
    QWidget* buildAccount();
    QWidget* buildPass();
    void buildFoot();
    [[nodiscard]] Words wordsFor(State state) const;
    void onCheckingChanged(bool checking);
    void refresh();
    void refreshCheck(State state);

    services::ProStatus& m_pro;
    QLabel* m_title = nullptr;
    QLabel* m_text = nullptr;
    QProgressBar* m_meter = nullptr;
    QLineEdit* m_accountId = nullptr;
    QLabel* m_why = nullptr;
    tk::ui::StatusLine* m_check = nullptr;
    QWidget* m_pass;
    QPushButton* m_close = nullptr;
    QPushButton* m_choose = nullptr;
    QPushButton* m_moreTime = nullptr;
    QPushButton* m_closeAlone = nullptr;
    QDateTime m_checkedBefore; ///< lastChecked() when the check under way began
    bool m_checkFailed = false;
};

} // namespace omnidict::ui
