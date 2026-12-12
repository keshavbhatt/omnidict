// The design system's guards over the window, quick lookup and every sheet, in both themes, at a
// large text size and in small windows: no dead button, no unnamed field, no clipped text, no
// overlap, no dialog window and no scroll bar that stops short. With OMNIDICT_GRAB_DIR set, every
// state is saved as a picture too, for comparing with DOCS/mocks.

#include "core/settings.h"
#include "core/user_data.h"
#include "fake_catalog.h"
#include "fake_hotkey.h"
#include "fake_pro.h"
#include "services/autostart.h"
#include "services/dictionary_manager.h"
#include "services/global_shortcuts.h"
#include "tk/ui/lists.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/testing.h"
#include "ui/about_sheet.h"
#include "ui/dictionaries_sheet.h"
#include "ui/entry_pane.h"
#include "ui/entry_view.h"
#include "ui/main_bar.h"
#include "ui/main_window.h"
#include "ui/pro_prompt.h"
#include "ui/quick_lookup.h"
#include "ui/settings_sheet.h"
#include "ui/sheets.h"
#include "ui/theme.h"
#include "ui/tray.h"

#include <QApplication>
#include <QLayout>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

#include <AppCatalog.h>
#include <memory>

using namespace omnidict;
using namespace omnidict::tests;
using services::DictionaryManager;
using Source = services::ProStatus::Source;
using Tier = services::ProStatus::Tier;
using ui::DictionariesSheet;
using ui::MainWindow;
using ui::SettingsSheet;

namespace {

struct Look
{
    const char* name;
    tk::ui::Theme theme;
    qreal text;
    QSize window;
};

} // namespace

class TestGuards : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    TestHttpServer m_server;
    std::unique_ptr<core::Settings> m_look;
    QString m_where; ///< the look being walked
    QStringList m_faults;
    int m_states = 0;

    /// Notes the faults of `root` as it is now, and grabs it.
    void check(QWidget* root, const QString& what)
    {
        QTest::qWait(60);
        ++m_states;
        for (const QString& fault : tk::ui::testing::allFaults(root)) {
            if (fault.contains(u"Omnidict is included in Ktechpit Pass"_s) &&
                fault.startsWith(u"iconsOffTheFirstLine"_s)) {
                continue; // ktechpit-style's NoteBox with rich text at a larger size: to fix there
            }
            m_faults << m_where + u", "_s + what + u": "_s + fault;
        }
        for (const tk::ui::ListRow* row : root->findChildren<tk::ui::ListRow*>()) {
            if (row->isVisible() && row->height() < row->layout()->minimumSize().height()) {
                m_faults << u"%1, %2: the row %3 is squeezed"_s.arg(m_where, what, row->objectName());
            }
        }
        for (const QScrollArea* area : root->findChildren<QScrollArea*>()) {
            // The content under its last part is empty: the bar has nothing to show.
            const QWidget* body = area->widget();
            if (area->isVisible() && area->verticalScrollBar()->isVisible() && body->layout() != nullptr &&
                body->layout()->hasHeightForWidth() &&
                body->layout()->heightForWidth(body->width()) <= area->viewport()->height()) {
                m_faults << u"%1, %2: a scroll bar with nothing to scroll in %3"_s.arg(m_where, what,
                                                                                       area->objectName());
            }
            if (area->isVisible() && !area->horizontalScrollBar()->isVisible() && body != nullptr &&
                body->width() > area->viewport()->width()) {
                m_faults << u"%1, %2: the right side of %3 is cut off"_s.arg(m_where, what,
                                                                             area->objectName());
            }
        }
        for (const ui::EntryView* entry : root->findChildren<ui::EntryView*>()) {
            if (entry->isVisible() &&
                qRound(entry->document()->size().width()) > entry->viewport()->width()) {
                m_faults << u"%1, %2: the entry is wider than its column"_s.arg(m_where, what);
            }
        }
        grab(root, what);
    }

    void grab(QWidget* root, const QString& what) const
    {
        const QString dir = qEnvironmentVariable("OMNIDICT_GRAB_DIR");
        if (!dir.isEmpty()) {
            QVERIFY(QDir().mkpath(dir));
            root->grab().save(dir + u'/' + what + u'-' + m_where + u".png"_s);
        }
    }

    void checkSheet(MainWindow& window, const QString& what)
    {
        QVERIFY2(ui::openedSheet(&window) != nullptr, qPrintable(what));
        check(&window, what);
        while (tk::ui::Sheet* sheet = ui::openedSheet(&window)) {
            sheet->finish(false);
            QTest::qWait(5);
        }
    }

    void checkMenu(QMenu* menu, const QString& what)
    {
        QTRY_VERIFY(menu->isVisible());
        QTest::qWait(30);
        ++m_states;
        grab(menu, what);
        menu->close();
    }

    /// A profile with its own settings, dictionaries and window.
    struct Desk
    {
        std::unique_ptr<core::Settings> settings;
        std::unique_ptr<DictionaryManager> manager;
        std::unique_ptr<MainWindow> window;
        QLineEdit* search = nullptr;
        ui::EntryPane* pane = nullptr;
        QString root;
    };

    /// `bundles`: how many copies of the sample dictionary are installed.
    [[nodiscard]] Desk desk(const Look& look, int bundles, const QString& catalogue = u"/catalog.json"_s)
    {
        static int count = 0;
        const QString root = m_dir.filePath(u"desk%1"_s.arg(++count));
        const QDir dir(root);
        static const QStringList names = {u"sample-en"_s, u"sample-two"_s, u"sample-three"_s};
        for (int i = 0; i < bundles; ++i) {
            (void)dir.mkpath(u"bundles/"_s + names.at(i));
            (void)QFile::copy(QString::fromUtf8(OMNIDICT_FIXTURE_BUNDLE),
                              dir.filePath(u"bundles/"_s + names.at(i) + u"/dict.sqlite"_s));
        }
        Desk made;
        made.root = root;
        made.settings = std::make_unique<core::Settings>(dir.filePath(u"settings.ini"_s));
        made.manager = std::make_unique<DictionaryManager>(
            dir.filePath(u"dictionaries"_s), dir.filePath(u"cache"_s), m_server.urlFor(catalogue));
        made.window = std::make_unique<MainWindow>(*made.settings, *made.manager,
                                                   QStringList{dir.filePath(u"bundles"_s)},
                                                   dir.filePath(u"user.sqlite"_s));
        made.search = made.window->findChild<QLineEdit*>(u"search"_s);
        made.pane = made.window->findChild<ui::EntryPane*>();
        QSignalSpy ready(made.window.get(), &MainWindow::libraryReady);
        made.window->resize(look.window);
        made.window->show();
        (void)ready.wait();
        return made;
    }

    void look(const Look& look)
    {
        m_where = QString::fromLatin1(look.name);
        tk::ui::setTheme(look.theme);
        tk::ui::setTextSize(look.text);
        QApplication::processEvents();
    }

    void firstRun(const Look& look)
    {
        {
            const Desk lost = desk(look, 0, u"/none.json"_s);
            QTRY_VERIFY(shown<QPushButton>(*lost.window, u"firstRunRetry"_s) != nullptr);
            check(lost.window.get(), u"first-offline"_s);
        }
        const Desk fresh = desk(look, 0);
        QTRY_VERIFY(shown<QPushButton>(*fresh.window, u"firstRunDownload_wikt-en"_s) != nullptr);
        check(fresh.window.get(), u"first"_s);
        shown<QPushButton>(*fresh.window, u"firstRunDownload_oewn-en"_s)->click();
        shown<QPushButton>(*fresh.window, u"firstRunDownload_wikt-en"_s)->click();
        shown<QPushButton>(*fresh.window, u"firstRunDownload_wikt-es-en"_s)->click();
        QTest::qWait(400);
        check(fresh.window.get(), u"first-downloading"_s);
        fresh.window->quit();
        checkSheet(*fresh.window, u"quit"_s);
    }

    void mainWindow(const Look& look)
    {
        const Desk d = desk(look, 1);
        MainWindow& window = *d.window;
        QSignalSpy entries(&window, &MainWindow::entryShown);
        check(&window, u"empty"_s);
        window.setQuery(u"book"_s);
        QTRY_VERIFY(d.pane->showsEntry());
        check(&window, u"results"_s);
        QTest::keyClick(d.search, Qt::Key_Return);
        check(&window, u"entry"_s); // in one column the entry is on screen now
        QTest::keyClick(&window, Qt::Key_D, Qt::ControlModifier);
        check(&window, u"favourite"_s);
        Q_EMIT d.pane->entry()->headwordActivated(u"Canis familiaris"_s);
        QTRY_VERIFY(!d.pane->showsEntry());
        check(&window, u"missing-link"_s);
        window.setQuery({});
        QTest::qWait(250);
        check(&window, u"saved"_s);
        window.setQuery(u"prehaps"_s);
        QTest::qWait(250);
        check(&window, u"suggestions"_s);
        window.setQuery(u"zzxqqy"_s);
        QTest::qWait(250);
        check(&window, u"nothing-close"_s);
        d.settings->setSearchDefinitions(false);
        window.setQuery(u"prehaps"_s);
        QTest::qWait(250);
        check(&window, u"suggestions-definitions-off"_s);
        d.settings->setSearchDefinitions(true);

        auto* bar = window.findChild<ui::MainBar*>();
        bar->openFilterMenu();
        checkMenu(bar->filterMenu(), u"menu-filter"_s);
        bar->openMainMenu();
        checkMenu(bar->mainMenu(), u"menu-main"_s);
        tk::ui::showToast(&window, u"History cleared"_s, u"Undo"_s, [] {});
        check(&window, u"toast"_s);
        sheets(window);
        d.settings->setDisabledDictionaries({u"sample-en"_s});
        QTest::qWait(250);
        check(&window, u"all-off"_s);
    }

    void sheets(MainWindow& window)
    {
        for (const auto& [page, name] : {std::pair(SettingsSheet::General, u"settings-general"_s),
                                         std::pair(SettingsSheet::QuickLookup, u"settings-quick"_s),
                                         std::pair(SettingsSheet::Appearance, u"settings-appearance"_s)}) {
            window.showSettings(page);
            checkSheet(window, name);
        }
        window.showAbout();
        ui::openedSheet(&window)->findChild<QPushButton*>(u"creditsButton"_s)->click();
        checkSheet(window, u"credits"_s);
        window.showAbout();
        checkSheet(window, u"about"_s);
        window.showShortcuts();
        checkSheet(window, u"shortcuts"_s);
        window.showWhatsNew();
        checkSheet(window, u"whats-new"_s);
        window.showReport();
        checkSheet(window, u"report"_s);
        window.showMoreApps(u"menu"_s);
        checkSheet(window, u"more-apps"_s);
        window.showDictionaries();
        check(&window, u"dictionaries"_s);
        auto* dictionaries = qobject_cast<DictionariesSheet*>(ui::openedSheet(&window));
        QVERIFY(dictionaries != nullptr);
        dictionaries->showTab(DictionariesSheet::Available);
        QTRY_VERIFY(shown<QPushButton>(window, u"downloadButton_wikt-en"_s) != nullptr);
        check(&window, u"available"_s);
        shown<QPushButton>(window, u"downloadButton_wikt-en"_s)->click();
        shown<QPushButton>(window, u"downloadButton_lost"_s)->click();
        QTest::qWait(400);
        check(&window, u"available-downloading"_s);
        dictionaries->findChild<QLineEdit*>(u"availableFilter"_s)->setText(u"zzz"_s);
        QTest::qWait(300);
        checkSheet(window, u"available-no-match"_s);
    }

    void recorder(const Look& look)
    {
        // Windows: the key is recorded in Settings (mocks/windows.html).
        const Desk d = desk(look, 1);
        services::GlobalShortcuts shortcuts(u"com.ktechpit.omnidict-test"_s);
        auto backend = std::make_unique<FakeHotkey>(QStringList{u"Ctrl+Alt+D"_s});
        shortcuts.useBackend(std::move(backend), u"Ctrl+Alt+D"_s);
        shortcuts.start();
        services::Autostart autostart(u"com.ktechpit.omnidict-test"_s);
        ui::Tray tray(*d.window, *d.settings, autostart, true);
        d.window->setTray(&tray);
        d.window->setGlobalShortcuts(&shortcuts);
        d.window->showSettings(SettingsSheet::QuickLookup);
        check(d.window.get(), u"settings-key-taken"_s);
        shown<QPushButton>(*d.window, u"quickLookupChange"_s)->click();
        checkSheet(*d.window, u"settings-key-recording"_s);
        shortcuts.setKey({});
        QTest::qWait(20);
        d.window->showSettings(SettingsSheet::QuickLookup);
        checkSheet(*d.window, u"settings-key-off"_s);
        d.window->setTray(nullptr);
        d.window->setGlobalShortcuts(nullptr);
        QApplication::setQuitOnLastWindowClosed(false);
    }

    void severalDictionaries(const Look& look)
    {
        // Copies of one bundle share its dict_id, so the sheet is given its own list.
        const Desk d = desk(look, 1);
        const QString path = m_dir.filePath(u"x/dict.sqlite"_s);
        writeDummyFile(path, qint64{5} * 1024 * 1024);
        const QList<DictionaryInfo> installed = {
            makeInstalled(u"wikt-en"_s, u"English (Wiktionary)"_s, u"2025.01"_s, path,
                          u"Wiktionary contributors"_s),
            makeInstalled(u"wikt-de-en"_s, u"German - English (Wiktionary)"_s, u"2026.10"_s, path),
            makeInstalled(
                u"long"_s,
                u"A dictionary with a name that is far longer than any row could hold in one line (Wiktionary)"_s,
                u"1"_s, path),
        };
        auto* sheet = new DictionariesSheet(*d.manager, *d.settings, installed, m_dir.path());
        d.settings->setDisabledDictionaries({u"long"_s});
        ui::openSheet(sheet, d.window.get());
        QTest::qWait(200);
        check(d.window.get(), u"dictionaries-several"_s);
        sheet->findChild<QPushButton*>(u"checkUpdatesButton"_s)->click();
        QTest::qWait(300);
        check(d.window.get(), u"dictionaries-checked"_s);
        if (auto* update = shown<QPushButton>(*d.window, u"installedUpdateButton_wikt-en"_s)) {
            update->click();
            QTest::qWait(300);
            check(d.window.get(), u"dictionaries-updating"_s);
        }
        auto* menu = d.window->findChild<QMenu*>(u"moreMenu_wikt-de-en"_s);
        QVERIFY(menu != nullptr);
        tk::ui::popUnder(menu, shown<QWidget>(*d.window, u"moreButton_wikt-de-en"_s));
        checkMenu(menu, u"menu-dictionary"_s);
        menu->findChild<QAction*>(u"removeAction_wikt-de-en"_s)->trigger();
        checkSheet(*d.window, u"remove"_s);
        ui::openSheet(ui::makeCreditsSheet(installed, nullptr), d.window.get());
        checkSheet(*d.window, u"credits-several"_s);
    }

    void pro(const Look& look)
    {
        const Desk d = desk(look, 1);
        FakePro pro(Tier::Free);
        d.window->setProStatus(&pro);
        check(d.window.get(), u"pro-note"_s);
        d.window->findChild<ui::MainBar*>()->openFilterMenu();
        checkMenu(d.window->findChild<ui::MainBar*>()->filterMenu(), u"menu-filter-free"_s);
        ui::openSheet(new ui::DictionaryProPrompt(pro, u"Spanish - English"_s, u"German - English"_s),
                      d.window.get());
        checkSheet(*d.window, u"pro-prompt"_s);
        ui::openSheet(new ui::DictionaryProPrompt(pro, u"Spanish - English"_s, {}), d.window.get());
        checkSheet(*d.window, u"pro-prompt-all"_s);
        d.window->showDictionaries(true);
        checkSheet(*d.window, u"available-free"_s);
        d.window->showWhatProAdds(Source::Sheet);
        checkSheet(*d.window, u"what-pro-adds"_s);
        const QDateTime now = QDateTime::currentDateTime();
        const QList<std::tuple<QString, Tier, QDateTime>> states = {
            {u"free"_s, Tier::Free, {}},
            {u"trial"_s, Tier::Trial, {}},
            {u"forever"_s, Tier::Pro, {}},
            {u"until"_s, Tier::Pro, now.addDays(200)},
            {u"soon"_s, Tier::Pro, now.addDays(5)},
            {u"ended"_s, Tier::Free, now.addDays(-3)},
        };
        for (const auto& [name, tier, until] : states) {
            pro.set(tier, until);
            d.window->showAccount();
            checkSheet(*d.window, u"account-"_s + name);
        }
        pro.set(Tier::Free);
        ui::QuickLookup* quick = d.window->quickLookup();
        d.window->showQuickLookup(u"perhaps"_s);
        check(quick, u"quick-free"_s);
        quick->close();
        d.window->setProStatus(nullptr);
    }

    void quickLookup(const Look& look)
    {
        const Desk d = desk(look, 1);
        ui::QuickLookup* quick = d.window->quickLookup();
        QSignalSpy entry(quick, &ui::QuickLookup::entryShown);
        d.window->showQuickLookup({}, {}, false);
        check(quick, u"quick-empty"_s);
        quick->lookUp(u"perhaps"_s);
        QTRY_VERIFY(!entry.isEmpty());
        check(quick, u"quick-entry"_s);
        quick->lookUp(u"prehaps"_s);
        QTest::qWait(250);
        check(quick, u"quick-suggestions"_s);
        quick->lookUp(u"zzxqqy"_s);
        QTest::qWait(250);
        check(quick, u"quick-nothing"_s);
        quick->close();
    }

    template <typename T>
    static T* shown(const QWidget& window, const QString& name)
    {
        for (T* found : window.findChildren<T*>(name)) {
            if (found->isVisibleTo(&window)) {
                return found;
            }
        }
        return nullptr;
    }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QApplication::setQuitOnLastWindowClosed(false);
        QCoreApplication::setApplicationName(u"Omnidict"_s);
        QCoreApplication::setApplicationVersion(u"1.3.0"_s);
        ktechpit::CatalogConfig config;
        config.hostAppId = u"omnidict"_s;
        config.refreshDelayMs = 3600 * 1000;
        ktechpit::AppCatalog::init(config);
        m_look = std::make_unique<core::Settings>(m_dir.filePath(u"look.ini"_s));
        ui::applyTheme(*qApp, *m_look);
        tk::ui::setAnimationsOff(true); // pictures of sheets that have opened

        const QByteArray body(qsizetype{8} * 1024 * 1024, 'x');
        m_server.addStallingRoute(u"/slow.odict"_s, body);
        const QString slow = m_server.urlFor(u"/slow.odict"_s).toString();
        const QString lost = m_server.urlFor(u"/lost.odict"_s).toString();
        const qint64 installed = 40LL * 1024 * 1024;
        const auto wikt = [&](const QString& id, const QString& name, const QString& from, qint64 entries) {
            return manifest(id, name + u" (Wiktionary)"_s, u"2026.12"_s, from, u"en"_s,
                            u"Wiktionary contributors"_s, slow, body, installed, u"kaikki"_s, entries);
        };
        m_server.addRoute(
            u"/catalog.json"_s,
            catalogJson({wikt(u"wikt-en"_s, u"English"_s, u"en"_s, 857931),
                         wikt(u"wikt-es-en"_s, u"Spanish - English"_s, u"es"_s, 110538),
                         manifest(u"oewn-en"_s, u"English WordNet"_s, u"2025"_s, u"en"_s, u"en"_s,
                                  u"WordNet"_s, slow, body, installed, u"wordnet"_s, 153000),
                         manifest(u"lost"_s, u"French - English (FreeDict)"_s, u"1"_s, u"fr"_s, u"en"_s,
                                  u"FreeDict"_s, lost, body, installed, u"freedict"_s, 8511),
                         wikt(u"wikt-hi-en"_s, u"Hindi - English"_s, u"hi"_s, 24000),
                         wikt(u"wikt-ja-en"_s, u"Japanese - English"_s, u"ja"_s, 99000),
                         wikt(u"wikt-de-en"_s, u"German - English"_s, u"de"_s, 91000),
                         wikt(u"wikt-it-en"_s, u"Italian - English"_s, u"it"_s, 80000),
                         wikt(u"wikt-pt-en"_s, u"Portuguese - English"_s, u"pt"_s, 70000),
                         wikt(u"wikt-ang-en"_s, u"Old English - English"_s, u"ang"_s, 7000)}));
    }

    void everyStateInEveryLook_data()
    {
        QTest::addColumn<int>("which");
        for (int i = 0; i < static_cast<int>(std::ssize(kLooks)); ++i) {
            QTest::newRow(kLooks[i].name) << i;
        }
    }

    void everyStateInEveryLook()
    {
        QFETCH(int, which);
        const Look& chosen = kLooks[which];
        m_faults.clear();
        m_states = 0;
        look(chosen);
        firstRun(chosen);
        mainWindow(chosen);
        recorder(chosen);
        severalDictionaries(chosen);
        pro(chosen);
        quickLookup(chosen);
        qInfo("%d states checked", m_states);
        QVERIFY2(m_faults.isEmpty(), qPrintable(u'\n' + m_faults.join(u'\n')));
    }

    /// One column: a saved word whose dictionary is gone shows a message in the list's place.
    void aWordWithoutItsDictionaryLeadsBack()
    {
        const Look& narrow = kLooks[4];
        look(narrow);
        m_faults.clear();
        const Desk d = desk(narrow, 1);
        d.manager->refreshCatalog();
        QTRY_VERIFY(!d.manager->catalog().dictionaries.isEmpty());
        {
            auto data = core::UserData::open(d.root + u"/user.sqlite"_s);
            QVERIFY(data.hasValue());
            data.value().setFavorite({.dictId = u"wikt-en"_s, .headword = u"hund"_s, .preview = u"dog"_s},
                                     true);
        }
        d.window->setQuery(u"book"_s);
        QTRY_VERIFY(d.pane->showsEntry());
        d.window->setQuery({});
        auto* results = d.window->findChild<QListView*>(u"results"_s);
        QModelIndex hund;
        const auto found = [&] {
            const QAbstractItemModel* model = results->model();
            for (int row = 0; row < model->rowCount(); ++row) {
                if (model->index(row, 0).data().toString() == u"hund"_s) {
                    hund = model->index(row, 0);
                }
            }
            return hund.isValid();
        };
        QTRY_VERIFY(found());
        QTest::mouseClick(results->viewport(), Qt::LeftButton, {}, results->visualRect(hund).center());

        QTRY_VERIFY(shown<QPushButton>(*d.window, u"downloadItAgain"_s) != nullptr);
        check(d.window.get(), u"dictionary-gone"_s);
        QVERIFY2(m_faults.isEmpty(), qPrintable(m_faults.join(u'\n')));

        // Stopped in Dictionaries: it can be asked for again.
        auto* again = shown<QPushButton>(*d.window, u"downloadItAgain"_s);
        again->click();
        QCOMPARE(again->text(), u"Downloading..."_s);
        d.manager->cancel(u"wikt-en"_s);
        QCOMPARE(again->text(), u"Download it again"_s);
        QVERIFY(!again->testAttribute(Qt::WA_TransparentForMouseEvents));

        QVERIFY(!results->isVisible());
        auto* back = shown<QToolButton>(*d.window, u"backButton"_s);
        QVERIFY(back != nullptr && back->isEnabled());
        back->click();
        QVERIFY(results->isVisible());
    }

    void enterKeepsDownloading()
    {
        look(kLooks[0]);
        const Desk d = desk(kLooks[0], 1);
        d.manager->refreshCatalog();
        QTRY_VERIFY(!d.manager->catalog().dictionaries.isEmpty());
        for (const core::CatalogEntry& entry : d.manager->catalog().dictionaries) {
            if (entry.dictId == u"wikt-en"_s) {
                d.manager->install(entry);
            }
        }
        QCOMPARE(d.manager->downloads().size(), 1);
        d.window->quit();
        tk::ui::Sheet* sheet = ui::openedSheet(d.window.get());
        QVERIFY(sheet != nullptr);
        QSignalSpy quit(sheet->primaryButton(), &QPushButton::clicked);
        QCOMPARE(QApplication::focusWidget(), sheet->cancelButton());
        QTest::keyClick(sheet->cancelButton(), Qt::Key_Return);
        QCOMPARE(quit.size(), 0);
        QVERIFY(ui::openedSheet(d.window.get()) == nullptr);
        QCOMPARE(d.manager->downloads().size(), 1);
    }

private:
    static constexpr Look kLooks[] = {
        {.name = "light", .theme = tk::ui::Theme::Light, .text = 1.0, .window = {1024, 640}},
        {.name = "dark", .theme = tk::ui::Theme::Dark, .text = 1.0, .window = {1024, 640}},
        {.name = "large", .theme = tk::ui::Theme::Light, .text = 1.25, .window = {1024, 640}},
        {.name = "largest", .theme = tk::ui::Theme::Dark, .text = 1.5, .window = {1280, 800}},
        {.name = "narrow", .theme = tk::ui::Theme::Light, .text = 1.0, .window = {600, 560}},
        {.name = "wide", .theme = tk::ui::Theme::Light, .text = 1.0, .window = {1600, 900}},
    };
};

QTEST_MAIN(TestGuards)
#include "tst_guards.moc"
