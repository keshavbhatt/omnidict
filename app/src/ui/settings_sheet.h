#pragma once

#include "services/global_shortcuts.h"
#include "tk/ui/shared.h"

#include <QHBoxLayout>
#include <QPointer>

class QLabel;
class QPushButton;
class QToolButton;
class QVBoxLayout;

namespace omnidict::core {
class Settings;
}

namespace omnidict::services {
class ProStatus;
}

namespace omnidict::ui {

class Tray;

/// Settings (mocks/settings.html, settings-quick-lookup.html): General, Quick lookup and the
/// shared Appearance page with Omnidict's Text size in entries. Every control applies at once.
/// Clear history and its Undo only ask: the caller, who has the history, does it.
class SettingsSheet : public tk::ui::SettingsSheet
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(SettingsSheet)

public:
    enum Page
    {
        General,
        QuickLookup,
        Appearance,
    };

    struct Parts
    {
        QString dictionaryFolder;
        /// The quick lookup key; none (tests) shows the custom-shortcut route.
        services::GlobalShortcuts* shortcuts = nullptr;
        /// Whose availability the Background section shows; none (tests, a desktop without one)
        /// greys that section out with the reason.
        Tray* tray = nullptr;
        /// Microsoft Store build: on Free the quick lookup row carries a Pro mark.
        const services::ProStatus* pro = nullptr;
    };

    SettingsSheet(core::Settings& settings, const Parts& parts, QWidget* parent = nullptr);
    ~SettingsSheet() override;

Q_SIGNALS:
    void clearHistoryRequested();
    void undoClearHistoryRequested();

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    using State = services::GlobalShortcuts::State;

    void buildGeneral(const QString& dictionaryFolder);
    void buildQuickLookup(Tray* tray);
    void buildBackground(tk::ui::SettingsPage* page, Tray* tray);
    void buildEntries(tk::ui::SettingsPage* page);
    void showHistoryCleared(bool cleared);
    void refreshEntryText();
    /// In a narrow window the larger controls go under their words, so that none is cut off.
    void foldRows();
    void refreshStartAtLogin();

    /// Draws the shortcut row for the state of the key, or the listening field while recording.
    void refreshShortcut();
    void addShortcutWords(QVBoxLayout* words, State state);
    void addShortcutControls(QHBoxLayout* row, State state);
    void addRecorder(QHBoxLayout* row);
    void addCommand();
    [[nodiscard]] QString shortcutHint(State state) const;
    [[nodiscard]] bool recordsKey() const;
    /// The shortcut in words; the key the user recorded, or what the desktop says.
    [[nodiscard]] QString shownKey() const;

    core::Settings& m_settings;
    QPointer<services::GlobalShortcuts> m_shortcuts;
    QPointer<Tray> m_tray;
    bool m_free = false;
    bool m_recording = false;

    QLabel* m_historyTitle = nullptr;
    QPushButton* m_clearHistory = nullptr;
    QPushButton* m_undoClear = nullptr;

    QWidget* m_shortcutBox = nullptr; ///< holds the shortcut row, drawn again for each state
    QWidget* m_shortcutRow = nullptr;
    QPointer<QHBoxLayout> m_shortcutLine; ///< gone with its row

    tk::ui::Switch* m_login = nullptr;
    QPushButton* m_startupSettings = nullptr;

    QLabel* m_entryText = nullptr;
    QPointer<QHBoxLayout> m_entryLine; ///< its words, then its buttons
    QToolButton* m_smaller = nullptr;
    QToolButton* m_larger = nullptr;
    QPushButton* m_resetText = nullptr;
};

} // namespace omnidict::ui
