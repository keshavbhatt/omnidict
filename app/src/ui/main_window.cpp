#include "ui/main_window.h"

#include "core/settings.h"
#include "models/results_model.h"
#include "services/dictionary_manager.h"
#include "tk/ui/buttons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/about_sheet.h"
#include "ui/account_sheet.h"
#include "ui/dictionaries_sheet.h"
#include "ui/entry_pane.h"
#include "ui/entry_view.h"
#include "ui/first_run_panel.h"
#include "ui/logging.h"
#include "ui/main_bar.h"
#include "ui/quick_lookup.h"
#include "ui/results_delegate.h"
#include "ui/sheets.h"
#include "ui/shortcut_list.h"
#include "ui/state_pane.h"
#include "ui/theme.h"
#include "ui/tray.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListView>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QSplitter>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {
// PLAN 7.2: results follow typing after a short pause, not on every key.
constexpr int kSearchDebounceMs = 80;
constexpr int kListWidth = 320;
constexpr int kLeastListWidth = 220;
constexpr int kListPercent = 40; ///< of the window at most, so the entry keeps its room
constexpr int kEntryWidth = 680;
constexpr int kHandleWidth = 6; ///< wide enough to grab
constexpr int kOpeningMs = 400; ///< opening says so only when it takes longer than a moment
constexpr int kMaxVisits = 50;  // mocks/main-link.html
constexpr int kPerDictionary = 20;
constexpr int kFullTextPerDictionary = 5;
constexpr int kSuggestions = 5;
constexpr int kNarrowWidth = 720;
constexpr QSize kLeastWindow(600, 480); ///< every sheet's buttons still fit
constexpr int kNarrowAtLargeText = 640; ///< times Size of text and controls

/// The result list with room at its sides for its rounded rows; its scroll bar stays at the edge.
class ResultsList : public QListView
{
public:
    ResultsList()
    {
        connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, [this] {
            inset();
            doItemsLayout();
        });
        inset();
    }

private:
    void inset()
    {
        const int side = tk::ui::pad::list();
        setViewportMargins(side, tk::ui::gap::items(), side - kHandleWidth, 0);
    }
};

/// The list and the entry side by side. The list and the grip between them show this shade; the
/// entry paints its own.
class Sides : public QSplitter
{
protected:
    void paintEvent(QPaintEvent* /*event*/) override { QPainter(this).fillRect(rect(), listShade()); }
};

/// A credit line that already ends a sentence, without its full stop (we add our own).
QString withoutFinalStop(const QString& text)
{
    const QString trimmed = text.trimmed();
    return trimmed.endsWith(u'.') ? trimmed.chopped(1) : trimmed;
}

} // namespace

MainWindow::MainWindow(core::Settings& settings, services::DictionaryManager& manager, QStringList roots,
                       const QString& userDataPath, QWidget* parent)
    : QMainWindow(parent)
    , m_settings(settings)
    , m_manager(manager)
    , m_lookup(new services::LookupService) // parentless: moved to the lookup thread below
    , m_roots(std::move(roots))
{
    services::registerLookupTypes();
    m_lookup->moveToThread(&m_lookupThread);
    connect(&m_lookupThread, &QThread::finished, m_lookup, &QObject::deleteLater);
    m_lookupThread.setObjectName(u"lookup"_s);
    m_lookupThread.start();

    setupUi();
    connectLookup();
    connectSettings();
    // Logging out closes the windows too: with the tray they would only hide, and the
    // session would wait for the app.
    if (auto* app = qobject_cast<QGuiApplication*>(QCoreApplication::instance())) {
        connect(app, &QGuiApplication::commitDataRequest, this, [this] { m_quitting = true; });
    }
    QTimer::singleShot(kOpeningMs, this, [this] {
        if (!m_libraryOpen) {
            m_wholeWidth = true;
            m_entryPane->showLoading(tr("Opening dictionaries..."));
            applyLayoutMode();
        }
    });
    QMetaObject::invokeMethod(m_lookup, &services::LookupService::openUserData, Qt::QueuedConnection,
                              userDataPath);
    QMetaObject::invokeMethod(m_lookup, &services::LookupService::openLibrary, Qt::QueuedConnection, m_roots);
}

MainWindow::~MainWindow()
{
    delete m_quick; // a window of its own (not a child), gone before the lookup thread it asks
    m_lookupThread.quit();
    m_lookupThread.wait();
}

void MainWindow::setupUi()
{
    setWindowTitle(tr("Omnidict"));
    auto* central = new QWidget;
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    m_bar = new MainBar(central);
    m_search = m_bar->search();
    m_search->installEventFilter(this);
    layout->addWidget(m_bar);
    m_topNotes = new QVBoxLayout;
    m_topNotes->setSpacing(tk::ui::gap::items());
    layout->addLayout(m_topNotes);

    m_splitter = new Sides;
    m_splitter->setHandleWidth(kHandleWidth); // part of the list's right margin
    m_results = buildResults();
    m_splitter->addWidget(m_results);
    m_entryPane = new EntryPane;
    m_entryPane->entry()->setTextPercent(m_settings.entryTextPercent());
    m_splitter->addWidget(m_entryPane);
    m_splitter->setStretchFactor(1, 1);
    m_splitter->setSizes({tk::ui::scaled(kListWidth), tk::ui::scaled(kEntryWidth)});
    m_splitter->setChildrenCollapsible(false);
    m_firstRun = new FirstRunPanel(m_manager);
    m_bodyStack = new QStackedWidget;
    m_bodyStack->addWidget(m_splitter);
    m_bodyStack->addWidget(m_firstRun);
    layout->addWidget(m_bodyStack, 1);
    setCentralWidget(central);

    connectUi();
    const auto keepLeast = [this] {
        const QSize least(tk::ui::scaled(kLeastWindow.width()), tk::ui::scaled(kLeastWindow.height()));
        setMinimumSize(least.boundedTo(screen()->availableSize()));
    };
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::scaleChanged, this, keepLeast);
    keepLeast();
    setupActions();
    buildMainMenu();
    rebuildFilterMenu();
    applyLayoutMode();
    const QByteArray geometry = m_settings.windowGeometry();
    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    }
    m_search->setFocus();
}

void MainWindow::connectUi()
{
    m_debounce = new QTimer(this);
    m_debounce->setSingleShot(true);
    m_debounce->setInterval(kSearchDebounceMs);
    connect(m_search, &QLineEdit::textChanged, m_debounce, qOverload<>(&QTimer::start));
    connect(m_debounce, &QTimer::timeout, this, &MainWindow::requestSearch);
    connect(m_results->selectionModel(), &QItemSelectionModel::currentChanged, this,
            &MainWindow::onCurrentResultChanged);
    connect(m_results, &QListView::activated, this, [this] {
        recordShownEntry();
        showEntryColumn(true);
    });
    // In one column a click or Enter opens the entry; moving with the keys keeps the list.
    connect(m_results, &QListView::clicked, this, [this] { showEntryColumn(true); });
    connect(m_search, &QLineEdit::textEdited, this, [this] { showEntryColumn(false); });
    connect(m_entryPane->entry(), &EntryView::headwordActivated, this, &MainWindow::followHeadword);
    connect(m_entryPane, &EntryPane::backRequested, this, &MainWindow::goBack);
    connect(m_entryPane, &EntryPane::forwardRequested, this, &MainWindow::goForward);
    connect(m_entryPane, &EntryPane::copyRequested, this, &MainWindow::copyEntry);
    connect(m_entryPane, &EntryPane::favouriteToggled, this, &MainWindow::onFavouriteToggled);
    // While something downloads the button opens where the downloads are.
    connect(m_bar, &MainBar::dictionariesRequested, this,
            [this] { showDictionaries(activeDownloads() > 0); });
}

QListView* MainWindow::buildResults()
{
    m_model = new models::ResultsModel(this);
    auto* results = new ResultsList;
    results->setObjectName(u"results"_s);
    results->setAccessibleName(tr("Results"));
    results->setModel(m_model);
    results->setFrameShape(QFrame::NoFrame);
    results->viewport()->setAutoFillBackground(false); // on the page's own shade
    auto* delegate = new ResultsDelegate(results);
    results->setItemDelegate(delegate);
    results->setUniformItemSizes(false);
    results->setResizeMode(QListView::Adjust);
    results->setSelectionMode(QAbstractItemView::SingleSelection);
    results->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    results->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    results->setMouseTracking(true); // hover rows
    results->installEventFilter(this);
    qApp->installEventFilter(this); // the mouse's Back and Forward buttons (handleMouseNavigation)
    connect(delegate, &ResultsDelegate::actionActivated, this, &MainWindow::onResultAction);
    return results;
}

void MainWindow::setupActions()
{
    // The keys come from the list the Keyboard shortcuts sheet shows. Under a sheet they rest.
    const auto add = [this](const QList<QKeySequence>& keys, bool underSheets, auto slot) {
        auto* action = new QAction(this);
        action->setShortcuts(keys);
        action->setShortcutContext(Qt::WindowShortcut);
        connect(action, &QAction::triggered, this, [this, underSheets, slot] {
            if (underSheets || openedSheet(this) == nullptr) {
                slot();
            }
        });
        addAction(action);
    };
    const auto key = [](const QString& id, int which) { return shortcutSequences(id).mid(which, 1); };
    add(shortcutSequences(u"search"_s), false, [this] {
        m_search->setFocus();
        m_search->selectAll();
    });
    add(shortcutSequences(u"filter"_s), false, [this] { m_bar->openFilterMenu(); });
    add(shortcutSequences(u"menu"_s), false, [this] { m_bar->openMainMenu(); });
    add(key(u"history"_s, 0), false, [this] {
        if (!m_backStack.isEmpty() || (m_narrow && m_entryColumn)) {
            goBack();
        }
    });
    add(key(u"history"_s, 1), false, [this] { goForward(); });
    add(shortcutSequences(u"favourite"_s), false, [this] {
        if (m_entryPane->showsEntry()) {
            m_entryPane->setFavourite(!m_entryPane->isFavourite());
            onFavouriteToggled(m_entryPane->isFavourite());
        }
    });
    add(shortcutSequences(u"copy"_s), false, [this] { copyEntry(); });
    QList<QKeySequence> larger = key(u"text"_s, 0);
    larger << QKeySequence(Qt::CTRL | Qt::Key_Equal); // the same key without Shift
    add(larger, true, [this] { m_settings.stepEntryText(1); });
    add(key(u"text"_s, 1), true, [this] { m_settings.stepEntryText(-1); });
    add(shortcutSequences(u"reset-text"_s), true,
        [this] { m_settings.setEntryTextPercent(core::Settings::kDefaultEntryTextPercent); });
}

void MainWindow::buildMainMenu()
{
    QMenu* menu = m_bar->mainMenu();
    // Items that also have a key keep working with the menu closed: they are the window's
    // actions too, but rest while a sheet is open.
    const auto add = [this, menu](const QString& icon, const QString& text, const QString& keys, auto slot) {
        QAction* action = tk::ui::addMenuItem(menu, icon, text);
        if (!keys.isEmpty()) {
            action->setShortcuts(shortcutSequences(keys));
            action->setShortcutContext(Qt::WindowShortcut);
            addAction(action);
        }
        connect(action, &QAction::triggered, this, [this, slot] {
            if (openedSheet(this) == nullptr) {
                slot();
            }
        });
        return action;
    };
    add(u"library"_s, tr("Dictionaries..."), u"dictionaries"_s, [this] { showDictionaries(); });
    add(u"settings"_s, tr("Settings"), u"settings"_s, [this] { showSettings(); });
    // mocks/account.html: the Microsoft Store build only (setProStatus).
    QAction* account = add(u"user"_s, tr("Account"), {}, [this] { showAccount(); });
    account->setObjectName(u"proAction"_s);
    account->setVisible(false);
    connect(menu, &QMenu::aboutToShow, account, [this, account] {
        account->setVisible(m_pro != nullptr);
        if (m_pro != nullptr) {
            // After a tab, the text goes in the menu's right-hand column.
            account->setText(tr("Account") + u'\t' + AccountSheet::menuStatus(*m_pro));
        }
    });
    menu->addSeparator();
    add(u"keyboard"_s, tr("Keyboard shortcuts"), u"shortcuts"_s, [this] { showShortcuts(); });
    add(u"sparkles"_s, tr("What's new"), {}, [this] { showWhatsNew(); });
    add(u"bug"_s, tr("Report a problem"), {}, [this] { showReport(); });
    // mocks/menu.html note 3: the donation page, in the browser.
    add(u"heart"_s, tr("Donate"), {}, [] {
        QDesktopServices::openUrl(donateUrl());
    })->setObjectName(u"donateAction"_s);
    add(u"info"_s, tr("About Omnidict"), {}, [this] { showAbout(); })->setObjectName(u"aboutAction"_s);
    // mocks/menu.html note 4: the developer's other apps.
    add(u"layout-grid"_s, tr("More apps from Ktechpit"), {}, [this] {
        showMoreApps(u"menu"_s);
    })->setObjectName(u"moreAppsAction"_s);
    menu->addSeparator();
    QAction* quitItem = tk::ui::addMenuItem(menu, u"power"_s, tr("Quit"));
    quitItem->setObjectName(u"quitAction"_s);
    quitItem->setShortcuts(shortcutSequences(u"quit"_s));
    quitItem->setShortcutContext(Qt::WindowShortcut);
    addAction(quitItem);
    connect(quitItem, &QAction::triggered, this, &MainWindow::quit);
}

QList<const services::DictionaryInfo*> MainWindow::switchedOn() const
{
    const QStringList disabled = m_settings.disabledDictionaries();
    const QStringList order = m_settings.dictionaryOrder();
    QList<const services::DictionaryInfo*> on;
    for (const services::DictionaryInfo& info : m_dictionaries) {
        if (!disabled.contains(info.dictId)) {
            on.append(&info);
        }
    }
    std::ranges::stable_sort(on, {}, [&order](const services::DictionaryInfo* info) {
        const qsizetype at = order.indexOf(info->dictId);
        return at < 0 ? order.size() : at;
    });
    return on;
}

void MainWindow::rebuildFilterMenu()
{
    QMenu* menu = m_bar->filterMenu();
    menu->clear();
    auto* group = new QActionGroup(menu);
    const QList<const services::DictionaryInfo*> on = switchedOn();
    const bool free = isFree();
    // On Free the one that is on is the one searched, whatever the filter says.
    const QString selected = free && !on.isEmpty() ? on.constFirst()->dictId : currentDictId();
    const auto addChoice = [&](const QString& icon, const QString& text, const QString& dictId) {
        const bool chosen = dictId == selected;
        QAction* action = tk::ui::addMenuItem(menu, chosen ? QString() : icon, text);
        action->setCheckable(true);
        action->setChecked(chosen);
        action->setData(dictId);
        group->addAction(action);
        return action;
    };
    QAction* all = addChoice(u"library"_s, tr("All dictionaries"), QString());
    tk::ui::setProMark(all, free);
    connect(all, &QAction::triggered, this, [this, free] {
        if (free) {
            rebuildFilterMenu(); // the tick stays where it was
            askForPro({});
        } else {
            setFilter({});
        }
    });
    if (!m_dictionaries.isEmpty()) {
        menu->addSeparator();
    }
    const QLocale locale;
    QList<const services::DictionaryInfo*> offered = on;
    if (free) {
        for (const services::DictionaryInfo& info : std::as_const(m_dictionaries)) {
            if (!offered.contains(&info)) {
                offered.append(&info); // picking one switches to it
            }
        }
    }
    for (const services::DictionaryInfo* info : std::as_const(offered)) {
        // After a tab, the text goes in the menu's right-hand column.
        const QString text =
            shortName(info->name) + u'\t' +
            tr("%1, %2").arg(providerOf(info->name, info->publisher), locale.toString(info->entryCount));
        const QAction* action = addChoice(u"book-open"_s, text, info->dictId);
        connect(action, &QAction::triggered, this, [this, free, dictId = info->dictId] {
            if (free) {
                useOnly(dictId);
            }
            setFilter(dictId);
        });
    }
    menu->addSeparator();
    const QAction* manage =
        tk::ui::addMenuItem(menu, u"library"_s,
                            tr("Manage dictionaries...") + u'\t' +
                                tk::ui::keyText(shortcutSequences(u"dictionaries"_s).value(0)));
    connect(manage, &QAction::triggered, this, [this] { showDictionaries(); });
    m_bar->setFilterName(dictionary(selected) != nullptr ? nameOf(selected) : tr("All dictionaries"));
    refreshPlaceholder();
}

void MainWindow::refreshPlaceholder()
{
    // It names what a search covers: switched-off dictionaries do not count.
    // Plurals by hand: without a translation loaded, %n forms render literally.
    const qsizetype on = switchedOn().size();
    const QString chosen = currentDictId();
    QString words = tr("Search");
    if (m_libraryOpen && m_dictionaries.isEmpty()) {
        words = tr("Add a dictionary to start");
    } else if (m_libraryOpen && on == 0) {
        words = tr("Switch on a dictionary to search");
    } else if (m_libraryOpen && !chosen.isEmpty()) {
        words = tr("Search %1").arg(nameOf(chosen));
    } else if (m_libraryOpen && on == 1) {
        words = tr("Search %1").arg(nameOf(switchedOn().constFirst()->dictId));
    } else if (m_libraryOpen) {
        words = tr("Search %1 dictionaries").arg(on);
    }
    m_search->setPlaceholderText(words);
    m_search->setAccessibleName(words);
}

void MainWindow::resizeEvent(QResizeEvent* event)
{
    QMainWindow::resizeEvent(event);
    const bool narrow = width() < std::max(kNarrowWidth, tk::ui::scaled(kNarrowAtLargeText));
    if (narrow != m_narrow) {
        m_narrow = narrow;
    }
    applyLayoutMode();
}

void MainWindow::applyLayoutMode()
{
    m_results->setVisible(!m_wholeWidth && (!m_narrow || !m_entryColumn));
    m_entryPane->setVisible(m_wholeWidth || !m_narrow || m_entryColumn);
    const int most = std::max(width() * kListPercent / 100, 1);
    m_results->setMinimumWidth(m_narrow ? 0 : std::min(tk::ui::scaled(kLeastListWidth), most));
    m_results->setMaximumWidth(m_narrow ? QWIDGETSIZE_MAX : std::max(most, m_results->minimumWidth()));
    updateNavigation();
}

void MainWindow::showEntryColumn(bool entry)
{
    if (entry != m_entryColumn) {
        m_entryColumn = entry;
        applyLayoutMode();
    }
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    m_settings.setWindowGeometry(saveGeometry());
    if (!m_quitting && m_tray != nullptr && m_tray->keepsRunning()) {
        // The app stays in the tray, so the quick lookup key keeps working.
        event->ignore();
        hide();
        m_tray->showFirstCloseNotice();
        return;
    }
    if (!m_quitting && activeDownloads() > 0) {
        event->ignore();
        askToQuit();
        return;
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::bringToFront()
{
    showNormal();
    raise();
    activateWindow();
}

void MainWindow::setTray(Tray* tray)
{
    m_tray = tray;
}

void MainWindow::connectLookup()
{
    connect(m_lookup, &services::LookupService::libraryOpened, this, &MainWindow::onLibraryOpened);
    connect(m_lookup, &services::LookupService::searchFinished, this, &MainWindow::onSearchFinished);
    connect(m_lookup, &services::LookupService::entryLoaded, this, &MainWindow::onEntryLoaded);
    connect(m_lookup, &services::LookupService::entryNotFound, this, &MainWindow::onEntryNotFound);
    connect(m_lookup, &services::LookupService::savedEntries, this, &MainWindow::onSavedEntries);
}

void MainWindow::connectSettings()
{
    const auto preferencesChanged = [this] {
        rebuildFilterMenu(); // also the search placeholder
        requestSearch();
    };
    connect(&m_settings, &core::Settings::dictionaryPreferencesChanged, this, preferencesChanged);
    connect(&m_settings, &core::Settings::dictionaryFilterChanged, this, preferencesChanged);
    connect(&m_manager, &services::DictionaryManager::installed, this, &MainWindow::reopenLibrary);
    connect(&m_manager, &services::DictionaryManager::removed, this, &MainWindow::reopenLibrary);
    // Waits until the lookup thread has let go of the files.
    connect(&m_manager, &services::DictionaryManager::aboutToRemove, m_lookup,
            &services::LookupService::closeLibrary, Qt::BlockingQueuedConnection);
    connect(&m_manager, &services::DictionaryManager::removeFailed, this, [this](const QString& dictId) {
        const services::DictionaryInfo* info = dictionary(dictId);
        tk::ui::showToast(this,
                          tr("%1 could not be removed. Close other programs that use its folder and try "
                             "again.")
                              .arg(info != nullptr ? shortName(info->name) : dictId),
                          {}, {}, tk::ui::State::Error);
        reopenLibrary();
    });
    connect(&m_manager, &services::DictionaryManager::downloadChanged, this, &MainWindow::onDownloadChanged);
    connect(&m_manager, &services::DictionaryManager::downloadsChanged, this, &MainWindow::onDownloadChanged);
    connect(m_firstRun, &FirstRunPanel::browseRequested, this, [this] { showDictionaries(true); });
    connect(&m_settings, &core::Settings::entryTextPercentChanged, m_entryPane->entry(),
            &EntryView::setTextPercent);
    connect(&m_settings, &core::Settings::searchOptionsChanged, this, &MainWindow::requestSearch);
}

void MainWindow::setQuery(const QString& text)
{
    m_search->setText(text);
}

void MainWindow::onLibraryOpened(const QList<services::DictionaryInfo>& dictionaries,
                                 const QStringList& problems)
{
    if (isFree() && !switchedOn().isEmpty()) {
        // On Free a dictionary that was just added arrives switched off.
        QStringList disabled = m_settings.disabledDictionaries();
        for (const services::DictionaryInfo& info : dictionaries) {
            if (dictionary(info.dictId) == nullptr && !disabled.contains(info.dictId)) {
                disabled << info.dictId;
            }
        }
        m_settings.setDisabledDictionaries(disabled);
    }
    m_dictionaries = dictionaries;
    m_libraryOpen = true;
    if (m_quick != nullptr) {
        m_quick->setDictionaries(dictionaries);
    }
    QHash<QString, QString> names;
    for (const core::CatalogEntry& entry : m_manager.catalog().dictionaries) {
        names.insert(entry.dictId, entry.name); // saved words of a dictionary that is gone
    }
    for (const services::DictionaryInfo& info : dictionaries) {
        names.insert(info.dictId, info.name);
        m_manager.removeOlderVersions(info.path);
    }
    m_model->setDictionaryNames(names);
    for (const QString& problem : problems) {
        qCWarning(lcUi) << "dictionary not usable:" << problem;
    }
    applyProStatus();
    rebuildFilterMenu(); // also the search placeholder
    if (m_dictionariesSheet != nullptr) {
        m_dictionariesSheet->setInstalled(dictionaries);
    }
    // With nothing installed the window offers dictionaries instead of a search.
    const bool none = dictionaries.isEmpty();
    m_bodyStack->setCurrentWidget(none ? static_cast<QWidget*>(m_firstRun) : m_splitter);
    if (none) {
        if (m_search->hasFocus()) {
            m_firstRun->setFocus(); // before the search is greyed: Tab goes on from here
        }
        m_bar->setSearchable(false);
        qCInfo(lcUi) << "no dictionaries in" << m_roots;
    }
    Q_EMIT libraryReady();
    requestSearch();
    if (dictionary(m_openAfter.dictId) != nullptr && m_search->text().trimmed().isEmpty()) {
        openVisit(std::exchange(m_openAfter, {}));
    }
}

QString MainWindow::currentDictId() const
{
    const QString dictId = m_settings.dictionaryFilter();
    // A filter for a dictionary that is gone or switched off searches everything.
    const bool usable = dictionary(dictId) != nullptr && !m_settings.disabledDictionaries().contains(dictId);
    return m_libraryOpen && !usable ? QString() : dictId;
}

const services::DictionaryInfo* MainWindow::dictionary(const QString& dictId) const
{
    for (const services::DictionaryInfo& info : m_dictionaries) {
        if (info.dictId == dictId) {
            return &info;
        }
    }
    return nullptr;
}

QString MainWindow::nameOf(const QString& dictId) const
{
    if (const services::DictionaryInfo* info = dictionary(dictId); info != nullptr) {
        return shortName(info->name);
    }
    for (const core::CatalogEntry& entry : m_manager.catalog().dictionaries) {
        if (entry.dictId == dictId) {
            return shortName(entry.name);
        }
    }
    return tr("This dictionary");
}

void MainWindow::setFilter(const QString& dictId)
{
    m_settings.setDictionaryFilter(dictId); // dictionaryFilterChanged does the rest
}

void MainWindow::requestSearch()
{
    m_debounce->stop();
    const QString text = m_search->text();
    m_searchRequest = m_nextRequest++;
    if (m_libraryOpen && !m_dictionaries.isEmpty()) {
        if (switchedOn().isEmpty()) {
            const bool searching = m_search->hasFocus();
            QPushButton* open = showAllSwitchedOff();
            if (searching) {
                open->setFocus(); // the search is about to be greyed
            }
            m_bar->setSearchable(false);
            return;
        }
        m_bar->setSearchable(true);
    }
    if (text.trimmed().isEmpty()) {
        // An empty search shows favourites and recent entries (PLAN 7.2).
        m_forceDefinitions = false;
        QMetaObject::invokeMethod(m_lookup, &services::LookupService::requestSaved, Qt::QueuedConnection);
        if (m_libraryOpen && !m_dictionaries.isEmpty()) {
            showWelcome();
        }
        return;
    }
    const bool definitions = m_forceDefinitions || m_settings.searchDefinitions();
    m_forceDefinitions = false;
    m_searchedDefinitions = definitions;
    const core::SearchQuery query{.text = text,
                                  .dictId = currentDictId(),
                                  .perDictionary = kPerDictionary,
                                  .fullTextPerDictionary = definitions ? kFullTextPerDictionary : 0,
                                  .suggestions = m_settings.suggestSpellings() ? kSuggestions : 0,
                                  .order = m_settings.dictionaryOrder(),
                                  .excluded = m_settings.disabledDictionaries()};
    QMetaObject::invokeMethod(m_lookup, &services::LookupService::search, Qt::QueuedConnection,
                              m_searchRequest, query);
}

void MainWindow::onSearchFinished(quint64 requestId, const core::SearchResults& results,
                                  const QStringList& favorites)
{
    if (requestId != m_searchRequest) {
        return; // the user has typed on since
    }
    const int searched = currentDictId().isEmpty() ? static_cast<int>(switchedOn().size()) : 1;
    m_model->setResults(results, favorites, searched);
    m_results->scrollToTop();
    Q_EMIT resultsShown();
    if (results.headwords.isEmpty()) {
        showNoMatch(results);
        return;
    }
    if (m_wholeWidth) {
        m_wholeWidth = false;
        applyLayoutMode();
    }
    if (m_settings.showBestMatch()) {
        // Show the best match straight away; the focus stays in the search field.
        // A preview, not a choice: it does not go into the history.
        m_autoSelecting = true;
        m_results->setCurrentIndex(m_model->index(m_model->firstEntryRow()));
        m_autoSelecting = false;
    }
}

void MainWindow::onCurrentResultChanged(const QModelIndex& current)
{
    if (!current.isValid() ||
        current.data(models::ResultsModel::KindRole).value<models::ResultsModel::RowKind>() !=
            models::ResultsModel::RowKind::Entry) {
        return;
    }
    const QString dictId = current.data(models::ResultsModel::DictIdRole).toString();
    const qint64 entryId = current.data(models::ResultsModel::EntryIdRole).toLongLong();
    m_recordNext = !m_autoSelecting;
    m_entryRequest = m_nextRequest++;
    if (entryId == 0) {
        const Visit saved{.dictId = dictId,
                          .headword = current.data(models::ResultsModel::HeadwordRole).toString()};
        if (dictionary(dictId) == nullptr || m_settings.disabledDictionaries().contains(dictId)) {
            showSavedElsewhere(saved, current.data(models::ResultsModel::FavoriteRole).toBool());
            return;
        }
        // Found again by headword, since entry ids change between versions.
        QMetaObject::invokeMethod(m_lookup, &services::LookupService::resolveHeadword, Qt::QueuedConnection,
                                  m_entryRequest, saved.headword, dictId);
        return;
    }
    QMetaObject::invokeMethod(m_lookup, &services::LookupService::loadEntry, Qt::QueuedConnection,
                              m_entryRequest, dictId, entryId);
}

void MainWindow::onResultAction(const QModelIndex& index)
{
    switch (index.data(models::ResultsModel::ActionRole).value<models::ResultsModel::Action>()) {
    case models::ResultsModel::Action::ClearHistory:
        clearHistory();
        tk::ui::showToast(this, tr("History cleared"), tr("Undo"), [this] { undoClearHistory(); });
        break;
    case models::ResultsModel::Action::ShowAllDefinitions:
        m_model->showAllDefinitions();
        break;
    case models::ResultsModel::Action::None:
        break;
    }
}

void MainWindow::onEntryLoaded(quint64 requestId, const QString& dictId, const core::Entry& entry,
                               const QString& html, bool favorite)
{
    if (requestId != m_entryRequest) {
        return;
    }
    m_current = {.dictId = dictId, .headword = entry.headword};
    const services::DictionaryInfo* info = dictionary(dictId);
    const QString credit =
        info != nullptr
            ? tr("%1. %2, version %3.").arg(withoutFinalStop(info->attribution), info->name, info->version)
            : QString();
    m_entryPane->showEntry(html, credit, info != nullptr ? info->name : QString(), favorite);
    updateNavigation();
    if (m_recordNext) {
        recordShownEntry();
    }
    Q_EMIT entryShown(dictId, entry.headword);
}

void MainWindow::recordShownEntry()
{
    m_recordNext = false;
    if (m_current.headword.isEmpty() || !m_settings.rememberHistory()) {
        return;
    }
    QMetaObject::invokeMethod(m_lookup, &services::LookupService::recordView, Qt::QueuedConnection,
                              m_current.dictId, m_current.headword);
}

void MainWindow::onSavedEntries(const QList<core::SavedEntry>& recent,
                                const QList<core::SavedEntry>& favorites)
{
    if (!m_search->text().trimmed().isEmpty()) {
        return; // the user has started typing since
    }
    m_model->setSaved(recent, favorites);
    Q_EMIT resultsShown();
}

void MainWindow::onFavouriteToggled(bool favourite)
{
    if (m_current.headword.isEmpty()) {
        return;
    }
    m_model->setFavorite(m_current.dictId, m_current.headword, favourite);
    QMetaObject::invokeMethod(m_lookup, &services::LookupService::setFavorite, Qt::QueuedConnection,
                              m_current.dictId, m_current.headword, favourite);
    if (m_search->text().trimmed().isEmpty()) {
        QMetaObject::invokeMethod(m_lookup, &services::LookupService::requestSaved, Qt::QueuedConnection);
    }
}

void MainWindow::onEntryNotFound(quint64 requestId, const QString& text)
{
    if (requestId != m_entryRequest) {
        return;
    }
    clearEntry();
    tk::ui::EmptyState* message = m_entryPane->showMessage(u"search"_s, tr("No entry for \"%1\"").arg(text),
                                                           notInDictionaries(), /*withBar=*/true);
    if (!m_backStack.isEmpty()) {
        QPushButton* back =
            tk::ui::button(tk::ui::buttonText(tr("Back to %1").arg(m_backStack.constLast().headword)),
                           tk::ui::Kind::Default, tk::ui::Size::Default, u"arrow-left"_s, message);
        back->setObjectName(u"backToEntry"_s);
        connect(back, &QPushButton::clicked, this, &MainWindow::goBack);
        message->addAction(back);
    }
}

QString MainWindow::notInDictionaries() const
{
    const QString chosen = currentDictId();
    const QList<const services::DictionaryInfo*> on = switchedOn();
    if (!chosen.isEmpty() || on.size() == 1) {
        return tr("%1 does not have this word.")
            .arg(nameOf(chosen.isEmpty() ? on.constFirst()->dictId : chosen));
    }
    return tr("None of your %1 dictionaries has this word.").arg(on.size());
}

void MainWindow::followHeadword(const QString& headword)
{
    if (!m_current.headword.isEmpty()) {
        m_backStack.append(m_current);
        if (m_backStack.size() > kMaxVisits) {
            m_backStack.removeFirst();
        }
    }
    m_forwardStack.clear();
    openVisit({.dictId = m_current.dictId, .headword = headword});
    m_recordNext = true;
    showEntryColumn(true);
}

void MainWindow::openVisit(const Visit& visit)
{
    m_recordNext = false;
    m_results->clearSelection();
    m_entryRequest = m_nextRequest++;
    QMetaObject::invokeMethod(m_lookup, &services::LookupService::resolveHeadword, Qt::QueuedConnection,
                              m_entryRequest, visit.headword, visit.dictId);
}

void MainWindow::goBack()
{
    if (m_backStack.isEmpty()) {
        showEntryColumn(false); // one column: Back returns to the list
        return;
    }
    if (!m_current.headword.isEmpty()) { // empty after a link that led nowhere
        m_forwardStack.append(m_current);
    }
    openVisit(m_backStack.takeLast());
}

void MainWindow::goForward()
{
    if (m_forwardStack.isEmpty()) {
        return;
    }
    if (!m_current.headword.isEmpty()) {
        m_backStack.append(m_current);
    }
    openVisit(m_forwardStack.takeLast());
}

bool MainWindow::handleMouseNavigation(QObject* watched, QEvent* event)
{
    // The mouse's side buttons go Back and Forward anywhere in this window, as in a
    // browser. Filtered for the whole application because the list and the entry
    // accept every press themselves; other windows (sheets) are left alone.
    if (event->type() != QEvent::MouseButtonPress && event->type() != QEvent::MouseButtonRelease &&
        event->type() != QEvent::MouseButtonDblClick) {
        return false;
    }
    const auto* mouse = static_cast<QMouseEvent*>(event);
    if (mouse->button() != Qt::BackButton && mouse->button() != Qt::ForwardButton) {
        return false;
    }
    const auto* widget = qobject_cast<QWidget*>(watched);
    if (widget == nullptr || widget->window() != this) {
        return false;
    }
    if (openedSheet(this) != nullptr) {
        return true; // a sheet is over it
    }
    // Act once, on release (as browsers do); swallow the press so nothing else reacts.
    if (event->type() == QEvent::MouseButtonRelease) {
        if (mouse->button() == Qt::BackButton && (!m_backStack.isEmpty() || (m_narrow && m_entryColumn))) {
            goBack();
        } else if (mouse->button() == Qt::ForwardButton) {
            goForward();
        }
    }
    return true;
}

void MainWindow::updateNavigation()
{
    const bool toList = m_backStack.isEmpty() && m_narrow && m_entryColumn;
    m_entryPane->setNavigation(!m_backStack.isEmpty() || toList, !m_forwardStack.isEmpty(), toList);
    m_entryPane->setAlone(m_narrow && m_entryColumn && !m_wholeWidth);
}

void MainWindow::copyEntry()
{
    if (m_entryPane->showsEntry() && !m_current.headword.isEmpty()) {
        QGuiApplication::clipboard()->setText(m_entryPane->entry()->plainText());
        tk::ui::showToast(this, tr("Entry copied"));
    }
}

void MainWindow::clearEntry()
{
    m_current = {};
    updateNavigation();
}

void MainWindow::reopenLibrary()
{
    m_libraryOpen = false;
    QMetaObject::invokeMethod(m_lookup, &services::LookupService::openLibrary, Qt::QueuedConnection, m_roots);
}

int MainWindow::activeDownloads() const
{
    int active = 0;
    for (const services::DownloadStatus& status : m_manager.downloads()) {
        if (status.state != services::DownloadStatus::Failed) {
            ++active;
        }
    }
    return active;
}

void MainWindow::onDownloadChanged()
{
    m_bar->setDownloads(activeDownloads());
}

void MainWindow::showWelcome()
{
    clearEntry();
    m_wholeWidth = false;
    m_entryPane->showMessage(u"book-open"_s, tr("Type a word to look it up"),
                             tr("Use ? for one letter and * for any run, as in c?t or bio*. Accents are "
                                "optional."));
    auto* tips = new QWidget;
    auto* row = new QHBoxLayout(tips);
    row->addStretch(1);
    row->setContentsMargins(0, tk::ui::gap::groups(), 0, tk::ui::pad::page());
    row->setSpacing(tk::ui::gap::small());
    const auto add = [row, tips](const QString& id, const QString& words) {
        row->addWidget(tk::ui::keyCaps(tk::ui::keyText(shortcutSequences(id).value(0)), tips));
        row->addWidget(tk::ui::label(words, tk::ui::Role::Small, tk::ui::Tone::Muted, tips));
    };
    add(u"filter"_s, tr("picks one dictionary,"));
    add(u"shortcuts"_s, tr("lists every shortcut"));
    row->addStretch(1);
    m_entryPane->message()->setExtra(tips);
    applyLayoutMode();
}

void MainWindow::showSavedElsewhere(const Visit& visit, bool favourite)
{
    clearEntry();
    const bool installed = dictionary(visit.dictId) != nullptr;
    const QString name = nameOf(visit.dictId);
    tk::ui::EmptyState* message = m_entryPane->showMessage(
        u"library"_s, installed ? tr("%1 is switched off").arg(name) : tr("%1 is not installed").arg(name),
        tr("\"%1\" was saved from it.").arg(visit.headword) + u' ' +
            (favourite ? tr("The word stays in your favourites.")
                       : tr("The word stays in your recent words.")));
    if (installed) {
        QPushButton* on =
            tk::ui::button(tr("Switch it on"), tk::ui::Kind::Default, tk::ui::Size::Default, {}, message);
        on->setObjectName(u"switchItOn"_s);
        connect(on, &QPushButton::clicked, this, [this, visit] {
            m_openAfter = visit;
            switchOn(visit.dictId);
        });
        message->addAction(on);
        return;
    }
    const QList<core::CatalogEntry>& offered = m_manager.catalog().dictionaries;
    const auto it = std::ranges::find_if(
        offered, [&](const core::CatalogEntry& entry) { return entry.dictId == visit.dictId; });
    if (it == offered.end()) {
        return;
    }
    QPushButton* again = tk::ui::button(tr("Download it again"), tk::ui::Kind::Default, tk::ui::Size::Default,
                                        u"download"_s, message);
    again->setObjectName(u"downloadItAgain"_s);
    again->setToolTip(
        tr("%1, about %2 on disk").arg(sizeText(it->sizeCompressed), sizeText(it->sizeInstalled)));
    tk::ui::setBusyWords(again, tr("Downloading..."));
    connect(again, &QPushButton::clicked, this, [this, again, visit] {
        // Looked up now: the catalogue may have been read again since the word was opened.
        for (const core::CatalogEntry& entry : m_manager.catalog().dictionaries) {
            if (entry.dictId == visit.dictId) {
                m_openAfter = visit;
                tk::ui::setBusy(again, tr("Downloading..."));
                m_manager.install(entry);
                return;
            }
        }
    });
    // Stopped in Dictionaries: it can be asked for again here.
    connect(&m_manager, &services::DictionaryManager::cancelled, again,
            [this, again, dictId = visit.dictId](const QString& stopped) {
                if (stopped == dictId) {
                    tk::ui::setBusy(again, {});
                    m_openAfter = {};
                }
            });
    connect(&m_manager, &services::DictionaryManager::downloadChanged, again,
            [this, again, dictId = visit.dictId](const services::DownloadStatus& status) {
                if (status.dictId == dictId && status.state == services::DownloadStatus::Failed) {
                    tk::ui::setBusy(again, {});
                    tk::ui::showToast(this, status.error, {}, {}, tk::ui::State::Error);
                }
            });
    message->addAction(again);
}

QPushButton* MainWindow::showAllSwitchedOff()
{
    clearEntry();
    m_wholeWidth = true;
    tk::ui::EmptyState* message =
        m_entryPane->showMessage(u"library"_s, tr("All your dictionaries are switched off"),
                                 tr("Switch one on to search it. They are still on this computer."));
    QPushButton* open = tk::ui::button(tr("Open Dictionaries"), tk::ui::Kind::Primary, tk::ui::Size::Default,
                                       u"library"_s, message);
    open->setObjectName(u"openDictionaries"_s);
    open->setToolTip(tk::ui::tipWithKey(tr("Dictionaries"), shortcutSequences(u"dictionaries"_s).value(0)));
    connect(open, &QPushButton::clicked, this, [this] { showDictionaries(); });
    message->addAction(open);
    applyLayoutMode();
    return open;
}

void MainWindow::showNoMatch(const core::SearchResults& results)
{
    clearEntry();
    m_wholeWidth = m_model->foundNothing();
    const bool canSearchDefinitions = !m_searchedDefinitions;
    QString text;
    if (m_wholeWidth) {
        text = tr("Check the spelling, or use a wildcard such as bio*.");
    } else if (results.suggestions.isEmpty()) {
        text = notInDictionaries() + u' ' + tr("The entries on the left mention it.");
    } else {
        text = notInDictionaries() + u' ' +
               (canSearchDefinitions ? tr("Pick a suggestion on the left, or search inside definitions.")
                                     : tr("Pick a suggestion on the left."));
    }
    tk::ui::EmptyState* message =
        m_entryPane->showMessage(u"search"_s, tr("No entry for \"%1\"").arg(results.text.trimmed()), text);
    if (m_wholeWidth) {
        QPushButton* clear =
            tk::ui::button(tr("Clear search"), tk::ui::Kind::Default, tk::ui::Size::Default, {}, message);
        clear->setObjectName(u"clearSearch"_s);
        clear->setToolTip(tk::ui::tipWithKey(tr("Clear search"), shortcutSequences(u"clear"_s).value(0)));
        connect(clear, &QPushButton::clicked, this, [this] {
            m_search->clear();
            m_search->setFocus();
        });
        message->addAction(clear);
    }
    if (canSearchDefinitions) {
        QPushButton* definitions = tk::ui::button(tr("Search definitions"), tk::ui::Kind::Default,
                                                  tk::ui::Size::Default, u"search"_s, message);
        definitions->setObjectName(u"searchDefinitions"_s);
        definitions->setToolTip(tr("Looks for the word inside the entries of your dictionaries, this once"));
        connect(definitions, &QPushButton::clicked, this, [this] {
            m_forceDefinitions = true;
            requestSearch();
        });
        message->addAction(definitions);
    }
    applyLayoutMode();
}

void MainWindow::clearHistory()
{
    QMetaObject::invokeMethod(m_lookup, &services::LookupService::clearHistory, Qt::QueuedConnection);
}

void MainWindow::undoClearHistory()
{
    QMetaObject::invokeMethod(m_lookup, &services::LookupService::undoClearHistory, Qt::QueuedConnection);
}

bool MainWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (handleMouseNavigation(watched, event)) {
        return true;
    }
    if (event->type() != QEvent::KeyPress) {
        return QMainWindow::eventFilter(watched, event);
    }
    const auto* key = static_cast<QKeyEvent*>(event);
    if (watched == m_search) {
        if (key->key() == Qt::Key_Down && m_model->firstEntryRow() >= 0) {
            m_results->setFocus();
            if (!m_results->currentIndex().isValid()) {
                m_results->setCurrentIndex(m_model->index(m_model->firstEntryRow()));
            }
            return true;
        }
        if ((key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) && !m_current.headword.isEmpty()) {
            recordShownEntry(); // Enter confirms the entry on screen as the one wanted
            return true;
        }
        if (key->key() == Qt::Key_Escape && !m_search->text().isEmpty()) {
            m_search->clear();
            return true;
        }
    } else if (watched == m_results) {
        const bool atTop = m_results->currentIndex().row() <= m_model->firstEntryRow();
        if (key->key() == Qt::Key_Escape || (key->key() == Qt::Key_Up && atTop)) {
            m_search->setFocus();
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}

} // namespace omnidict::ui
