#pragma once

#include "services/lookup_service.h"
#include "services/pro_status.h"

#include <QMainWindow>
#include <QPointer>
#include <QThread>

#include <functional>

class QLineEdit;
class QListView;
class QPushButton;
class QSplitter;
class QStackedWidget;
class QTimer;
class QVBoxLayout;

namespace tk::ui {
class NoteBox;
class Sheet;
} // namespace tk::ui

namespace omnidict::core {
class Settings;
}

namespace omnidict::services {
class DictionaryManager;
class GlobalShortcuts;
struct DownloadStatus;
} // namespace omnidict::services

namespace omnidict::models {
class ResultsModel;
}

namespace omnidict::ui {

class DictionariesSheet;
class EntryPane;
class FirstRunPanel;
class MainBar;
class QuickLookup;
class Tray;

/// The dictionary window (mocks/main.html): the bar with the search, the dictionary filter and
/// the main menu; the result list; the entry, or a message in its place. Every lookup runs on
/// the lookup thread; this class only sends requests and shows answers. Its sheets open inside
/// the window, one at a time (main_window_sheets.cpp).
class MainWindow : public QMainWindow
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(MainWindow)

public:
    /// `roots`: the directories dictionaries are found in (core::Library::discover);
    /// `userDataPath`: the history and favourites database.
    /// `manager` downloads and installs into the last of `roots`.
    MainWindow(core::Settings& settings, services::DictionaryManager& manager, QStringList roots,
               const QString& userDataPath, QWidget* parent = nullptr);
    ~MainWindow() override; // stops the lookup thread

    /// Types a query as if the user had.
    void setQuery(const QString& text);
    /// The sheets, as the main menu opens them. `available` opens Dictionaries on its
    /// Available tab.
    void showAbout();
    void showDictionaries(bool available = false);
    void showSettings(int page = 0);
    void showShortcuts();
    void showWhatsNew();
    void showReport();
    /// More apps from Ktechpit (more-apps.html), opened from `place` ("menu", "about").
    void showMoreApps(const QString& place);
    /// Microsoft Store build: the account, and Free beside Pro; nothing without a ProStatus.
    void showAccount();
    void showWhatProAdds(services::ProStatus::Source source);
    /// After an update, shows What's new once; always remembers the running version.
    void showWhatsNewIfUpdated();
    /// Opens the Quick Lookup popup (DOCS/quick-lookup.md) with `word`, or with the
    /// selected text when empty (an empty field when `pickSelection` is false);
    /// `activationToken` brings it to the front on Wayland.
    void showQuickLookup(const QString& word, const QByteArray& activationToken = {},
                         bool pickSelection = true);
    /// Shows the window, restored and in front.
    void bringToFront();
    /// Ends the app, past the tray: closing the window would only hide it. Asks first while a
    /// dictionary downloads.
    void quit();
    /// The tray (owned by the caller): while it keeps the app running, closing the window
    /// hides it (mocks/tray.html note 3).
    void setTray(Tray* tray);
    /// The Quick Lookup popup, created on first use.
    [[nodiscard]] QuickLookup* quickLookup();
    /// The global shortcut, for Settings to show its state (owned by the caller). When the
    /// desktop binds it without a key, says so once (mocks/quick-lookup-no-key.html).
    void setGlobalShortcuts(services::GlobalShortcuts* shortcuts);
    /// Omnidict Pro, Microsoft Store build only (ADR-024): the main menu entry, the
    /// one-dictionary limit on Free, quick lookup's Pro prompt and the one-time lines. Never
    /// set elsewhere: then everything is included.
    void setProStatus(services::ProStatus* pro);

Q_SIGNALS:
    /// The dictionaries are open (or found to be missing).
    void libraryReady();
    /// An entry is on screen.
    void entryShown(const QString& dictId, const QString& headword);
    /// The result list shows the answer to a search, or the saved entries.
    void resultsShown();

protected:
    void closeEvent(QCloseEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    /// An entry by dictionary and headword: what Back and Forward walk.
    struct Visit
    {
        QString dictId;
        QString headword;
    };

    void setupUi();
    void connectUi();
    [[nodiscard]] QListView* buildResults();
    void setupActions();
    void buildMainMenu();
    void rebuildFilterMenu();
    void refreshPlaceholder();
    void connectLookup();
    void connectSettings();

    void onLibraryOpened(const QList<services::DictionaryInfo>& dictionaries, const QStringList& problems);
    void requestSearch();
    void onSearchFinished(quint64 requestId, const core::SearchResults& results,
                          const QStringList& favorites);
    void onCurrentResultChanged(const QModelIndex& current);
    void onResultAction(const QModelIndex& index);
    void onEntryLoaded(quint64 requestId, const QString& dictId, const core::Entry& entry,
                       const QString& html, bool favorite);
    void onSavedEntries(const QList<core::SavedEntry>& recent, const QList<core::SavedEntry>& favorites);
    void onFavouriteToggled(bool favourite);
    void onEntryNotFound(quint64 requestId, const QString& text);
    void recordShownEntry();
    void followHeadword(const QString& headword);
    void openVisit(const Visit& visit);
    void goBack();
    void goForward();
    /// The mouse's Back and Forward buttons: true when `event` was one of them.
    bool handleMouseNavigation(QObject* watched, QEvent* event);
    void updateNavigation();
    void copyEntry();
    void setFilter(const QString& dictId);
    void showWelcome();
    /// A saved word whose dictionary is gone or switched off: why, and the way on.
    void showSavedElsewhere(const Visit& visit, bool favourite);
    QPushButton* showAllSwitchedOff();
    void reopenLibrary();
    void onDownloadChanged();
    /// Downloads waiting, running or installing (failed ones do not count).
    [[nodiscard]] int activeDownloads() const;
    void showNoMatch(const core::SearchResults& results);
    /// "None of your 3 dictionaries has this word."
    [[nodiscard]] QString notInDictionaries() const;
    void clearEntry();
    void clearHistory();
    void undoClearHistory();
    /// Below kNarrowWidth the list and the entry share one column (DOCS/DESIGN.md).
    void applyLayoutMode();
    void showEntryColumn(bool entry);
    void onShortcutStateChanged();
    /// On Free, leaves one dictionary switched on, and shows the trial's or a plan's one-time
    /// line once (mocks/pro-prompts.html notes 3 and 5).
    void applyProStatus();
    [[nodiscard]] bool isFree() const;
    /// Leaves `dictId` the only dictionary that is on (Free searches one at a time).
    void useOnly(const QString& dictId);
    /// Switches `dictId` on, with the Pro question first where Free has another one on.
    void switchOn(const QString& dictId);
    /// The Pro question for `dictId`, or for all dictionaries when empty.
    void askForPro(const QString& dictId);
    /// A line over the window's content, until it is dismissed or its button is used.
    tk::ui::NoteBox* addTopNote(const QString& text, const QString& action, std::function<void()> onAction);
    /// Quit while a dictionary downloads? Quits when the answer is yes.
    void askToQuit();
    void quitNow();

    [[nodiscard]] QString currentDictId() const;
    [[nodiscard]] const services::DictionaryInfo* dictionary(const QString& dictId) const;
    /// The installed dictionaries that are switched on, in the user's order.
    [[nodiscard]] QList<const services::DictionaryInfo*> switchedOn() const;
    /// The name without its provider, from the catalogue when it is not installed.
    [[nodiscard]] QString nameOf(const QString& dictId) const;

    core::Settings& m_settings;
    services::DictionaryManager& m_manager;
    QThread m_lookupThread;
    services::LookupService* m_lookup = nullptr; ///< lives on m_lookupThread, deleted when it finishes
    QStringList m_roots;
    QList<services::DictionaryInfo> m_dictionaries;
    QuickLookup* m_quick = nullptr;
    services::GlobalShortcuts* m_shortcuts = nullptr;
    Tray* m_tray = nullptr;
    QPointer<services::ProStatus> m_pro;
    bool m_quitting = false;                 ///< quitting or the session ending: the window closes for real
    QPointer<tk::ui::NoteBox> m_noKeyNotice; ///< while shown: gone once the desktop has a key
    QPointer<tk::ui::NoteBox> m_proNote;
    bool m_libraryOpen = false;

    MainBar* m_bar = nullptr;
    QLineEdit* m_search = nullptr; ///< the bar's
    QVBoxLayout* m_topNotes = nullptr;
    QStackedWidget* m_bodyStack = nullptr; ///< the list and entry, or the first-run panel
    FirstRunPanel* m_firstRun = nullptr;
    QPointer<DictionariesSheet> m_dictionariesSheet; ///< while open: follows installs and removals
    QSplitter* m_splitter = nullptr;
    QListView* m_results = nullptr;
    models::ResultsModel* m_model = nullptr;
    EntryPane* m_entryPane = nullptr;
    QTimer* m_debounce = nullptr;

    quint64 m_nextRequest = 1;
    quint64 m_searchRequest = 0;        ///< the search whose answer is wanted
    quint64 m_entryRequest = 0;         ///< the entry whose answer is wanted
    Visit m_current;                    ///< the entry on screen; empty when none
    QList<Visit> m_backStack;           ///< entries left by following links, most recent last
    QList<Visit> m_forwardStack;        ///< entries left by going back, most recent last
    bool m_autoSelecting = false;       ///< selecting the best match as a preview, not a user choice
    bool m_recordNext = false;          ///< the entry being loaded goes into the history
    Visit m_openAfter;                  ///< a saved word to open once its dictionary is back
    bool m_forceDefinitions = false;    ///< the next search looks inside definitions whatever the setting
    bool m_searchedDefinitions = false; ///< the last search looked inside definitions
    bool m_wholeWidth = false;          ///< a message over the whole width: nothing to list
    bool m_narrow = false;              ///< one column: the list or the entry
    bool m_entryColumn = false;         ///< in one column, the entry is the one shown
};

} // namespace omnidict::ui
