#include "core/settings.h"
#include "fake_portal.h"
#include "fake_pro.h"
#include "models/results_model.h"
#include "services/autostart.h"
#include "services/dictionary_manager.h"
#include "services/global_shortcuts.h"
#include "tk/ui/choices.h"
#include "tk/ui/shared.h"
#include "tk/ui/text.h"
#include "ui/about_sheet.h"
#include "ui/entry_pane.h"
#include "ui/entry_view.h"
#include "ui/first_run_panel.h"
#include "ui/main_window.h"
#include "ui/pro_prompt.h"
#include "ui/quick_lookup.h"
#include "ui/settings_sheet.h"
#include "ui/sheets.h"
#include "ui/state_pane.h"
#include "ui/theme.h"
#include "ui/tray.h"
#include "ui/what_pro_adds_sheet.h"

#include <QAbstractItemModel>
#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QMenu>
#include <QPushButton>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>
#include <QWheelEvent>

#include <AppCatalog.h>
#include <memory>

using namespace Qt::StringLiterals;
using omnidict::models::ResultsModel;
using omnidict::ui::MainWindow;

namespace {

/// The model's rows as "headword" for entries and "# heading" for headings.
QStringList rows(const QAbstractItemModel* model)
{
    QStringList out;
    for (int row = 0; row < model->rowCount(); ++row) {
        const QModelIndex index = model->index(row, 0);
        const auto kind = index.data(ResultsModel::KindRole).value<ResultsModel::RowKind>();
        out << (kind == ResultsModel::RowKind::Entry ? QString() : u"# "_s) + index.data().toString();
    }
    return out;
}

/// The lines at the top of the window that are there now.
QList<tk::ui::NoteBox*> topNotes(const QWidget& window)
{
    QList<tk::ui::NoteBox*> notes = window.findChildren<tk::ui::NoteBox*>(u"topNote"_s);
    erase_if(notes, [&window](const tk::ui::NoteBox* note) { return !note->isVisibleTo(&window); });
    return notes;
}

/// What the message in the entry's place says, title and text.
QString messageIn(const MainWindow& window)
{
    const auto* pane = window.findChild<omnidict::ui::EntryPane*>();
    QStringList words;
    for (const QLabel* label : pane->message()->findChildren<QLabel*>()) {
        if (label->isVisibleTo(pane)) {
            words << label->text();
        }
    }
    return words.join(u'\n');
}

/// A button that is on screen now; a replaced message is hidden first and deleted later.
QPushButton* shownButton(const QWidget& window, const QString& name)
{
    for (QPushButton* button : window.findChildren<QPushButton*>(name)) {
        if (button->isVisibleTo(&window)) {
            return button;
        }
    }
    return nullptr;
}

/// Stands in for the browser: QDesktopServices hands it the URLs it would open.
class UrlCatcher : public QObject
{
    Q_OBJECT

public:
    QList<QUrl> urls;

public Q_SLOTS:
    void open(const QUrl& url) { urls.append(url); }
};

} // namespace

/// Builds the whole window against the fixture dictionary and a scratch
/// profile, and walks the main path: search, open, star, see it remembered.
class TestSmoke : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_profile;
    QTemporaryDir m_bundles;
    std::unique_ptr<omnidict::core::Settings> m_look;

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        m_look = std::make_unique<omnidict::core::Settings>(m_profile.filePath(u"look.ini"_s));
        omnidict::ui::applyTheme(*qApp, *m_look);
        // More apps from Ktechpit from the bundled catalog only, with no refresh during the tests.
        ktechpit::CatalogConfig config;
        config.hostAppId = u"omnidict"_s;
        config.refreshDelayMs = 3600 * 1000;
        ktechpit::AppCatalog::init(config);
        const QString fixture = QString::fromUtf8(OMNIDICT_FIXTURE_BUNDLE);
        QVERIFY2(QFile::exists(fixture), "run `make fixture` first");
        QVERIFY(QDir().mkpath(m_bundles.filePath(u"sample-en"_s)));
        QVERIFY(QFile::copy(fixture, m_bundles.filePath(u"sample-en/dict.sqlite"_s)));
    }

    /// The open dictionary is let go of first: Windows does not remove an open file.
    void removesADictionaryThatIsOpen()
    {
        const QString root = m_profile.filePath(u"remove-dicts"_s);
        const QString older = root + u"/sample-en/2000.01.1/dict.sqlite"_s;
        const QString newer = root + u"/sample-en/2000.02.1/dict.sqlite"_s;
        for (const QString& path : {older, newer}) {
            QVERIFY(QDir().mkpath(QFileInfo(path).path()));
            QVERIFY(QFile::copy(QString::fromUtf8(OMNIDICT_FIXTURE_BUNDLE), path));
        }
        omnidict::core::Settings settings(m_profile.filePath(u"remove.ini"_s));
        omnidict::services::DictionaryManager manager(root, m_profile.filePath(u"remove-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {root}, m_profile.filePath(u"remove.sqlite"_s));
        QSignalSpy ready(&window, &MainWindow::libraryReady);
        QSignalSpy shown(&window, &MainWindow::entryShown);
        window.show();
        QVERIFY(ready.wait());
        QVERIFY(!QFile::exists(older)); // left by an update while it was open
        QVERIFY(QFile::exists(newer));
        window.setQuery(u"book"_s);
        QVERIFY(shown.wait());

        QSignalSpy failed(&manager, &omnidict::services::DictionaryManager::removeFailed);
        manager.remove(u"sample-en"_s);
        QCOMPARE(failed.size(), 0);
        QVERIFY(!QFile::exists(root + u"/sample-en"_s));
        QVERIFY(ready.wait());
        QVERIFY(window.findChild<omnidict::ui::FirstRunPanel*>()->isVisible());
    }

#ifndef Q_OS_WIN
    void saysWhenADictionaryCannotBeRemoved()
    {
        const QString root = m_profile.filePath(u"kept-dicts"_s);
        const QString folder = root + u"/sample-en/2000.01.1"_s;
        QVERIFY(QDir().mkpath(folder));
        QVERIFY(QFile::copy(QString::fromUtf8(OMNIDICT_FIXTURE_BUNDLE), folder + u"/dict.sqlite"_s));
        omnidict::core::Settings settings(m_profile.filePath(u"kept.ini"_s));
        omnidict::services::DictionaryManager manager(root, m_profile.filePath(u"kept-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {root}, m_profile.filePath(u"kept.sqlite"_s));
        QSignalSpy ready(&window, &MainWindow::libraryReady);
        QSignalSpy shown(&window, &MainWindow::entryShown);
        window.show();
        QVERIFY(ready.wait());

        QVERIFY(QFile::setPermissions(folder, QFile::ReadOwner | QFile::ExeOwner));
        const auto writable = qScopeGuard([&folder] {
            QFile::setPermissions(folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        });
        if (QFileInfo(folder).isWritable()) {
            QSKIP("running as root");
        }
        manager.remove(u"sample-en"_s);
        QStringList said;
        for (const QLabel* label : window.findChildren<QLabel*>()) {
            said << label->text();
        }
        QVERIFY(said.join(u'\n').contains(u"could not be removed"_s));
        QVERIFY(ready.wait());
        window.setQuery(u"book"_s); // it still works
        QVERIFY(shown.wait());
    }
#endif

    void searchOpenStarAndRemember()
    {
        omnidict::core::Settings settings(m_profile.filePath(u"settings.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"settings-dicts"_s),
                                                      m_profile.filePath(u"settings-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"userdata.sqlite"_s));
        QSignalSpy ready(&window, &MainWindow::libraryReady);
        QSignalSpy shown(&window, &MainWindow::entryShown);
        window.resize(1024, 640); // wide enough for the list and the entry side by side
        window.show();
        QVERIFY(ready.wait());

        auto* search = window.findChild<QLineEdit*>(u"search"_s);
        auto* results = window.findChild<QListView*>(u"results"_s);
        auto* star = window.findChild<QToolButton*>(u"favoriteButton"_s);
        QVERIFY(search && results && star);

        // Typing shows grouped results and previews the best match.
        QTest::keyClicks(search, u"book"_s);
        QVERIFY(shown.wait());
        QCOMPARE(shown.last().at(1).toString(), u"book"_s);
        const QStringList found = rows(results->model());
        // One dictionary: no heading with its name (mocks/main.html).
        QCOMPARE(found.mid(0, 3), (QStringList{u"book"_s, u"bookmark"_s, u"bookshelf"_s}));
        QCOMPARE(found.value(3), u"# Also found in definitions"_s);
        const auto* pane = window.findChild<omnidict::ui::EntryPane*>();
        QTRY_VERIFY(star->isVisible());
        QVERIFY(!pane->isFavourite());

        // Enter confirms it (history), Ctrl+D stars it (favourites).
        QTest::keyClick(search, Qt::Key_Return);
        QTest::keyClick(&window, Qt::Key_D, Qt::ControlModifier);
        QVERIFY(pane->isFavourite());
        QCOMPARE(star->accessibleName(), u"Remove from favourites"_s);

        // An empty search shows what was kept.
        search->clear();
        QTRY_COMPARE(rows(results->model()),
                     (QStringList{u"# Favourites"_s, u"book"_s, u"# Recent"_s, u"book"_s}));

        // A preview while typing is not a visit: "serendipity" stays out of Recent.
        QTest::keyClicks(search, u"serendipity"_s);
        QVERIFY(shown.wait());
        search->clear();
        QTRY_COMPARE(rows(results->model()),
                     (QStringList{u"# Favourites"_s, u"book"_s, u"# Recent"_s, u"book"_s}));

        // Opening a saved entry finds it again by headword.
        results->setCurrentIndex(results->model()->index(1, 0));
        QVERIFY(shown.wait());
        QCOMPARE(shown.last().at(1).toString(), u"book"_s);
        QVERIFY(pane->isFavourite());
        star->click();
        QVERIFY(!pane->isFavourite());
        QTRY_COMPARE(rows(results->model()), (QStringList{u"# Recent"_s, u"book"_s}));
    }

    void theMainWindowSaysOnceThatTheShortcutHasNoKey()
    {
        // mocks/quick-lookup-no-key.html note 1; issue #1.
        omnidict::tests::PrivateBus bus;
        if (bus.address().isEmpty()) {
            QSKIP("no private D-Bus daemon for the fake portal");
        }
        omnidict::tests::FakePortal portal(bus.address());
        QVERIFY(portal.isRegistered());
        const QByteArray address = qgetenv("DBUS_SESSION_BUS_ADDRESS");
        qputenv("DBUS_SESSION_BUS_ADDRESS", bus.address().toUtf8());
        qunsetenv("SNAP");
        qunsetenv("FLATPAK_ID");

        omnidict::core::Settings settings(m_profile.filePath(u"no-key.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"no-key-dicts"_s),
                                                      m_profile.filePath(u"no-key-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        {
            MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"no-key.sqlite"_s));
            omnidict::services::GlobalShortcuts shortcuts(u"com.ktechpit.omnidict"_s);
            window.setGlobalShortcuts(&shortcuts);
            window.show();
            shortcuts.start();
            QTRY_COMPARE(topNotes(window).size(), 1);
            QVERIFY(settings.quickLookupNoKeyNoticeShown());

            // A key chosen in the desktop's settings closes it.
            portal.changeTrigger(u"Meta+Shift+O"_s);
            QTRY_VERIFY(topNotes(window).isEmpty());
            window.setGlobalShortcuts(nullptr);
        }
        {
            // Said once: the next start with no key stays quiet.
            portal.setTrigger({});
            MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"no-key.sqlite"_s));
            omnidict::services::GlobalShortcuts shortcuts(u"com.ktechpit.omnidict"_s);
            window.setGlobalShortcuts(&shortcuts);
            window.show();
            shortcuts.start();
            QTRY_COMPARE(shortcuts.state(), omnidict::services::GlobalShortcuts::State::NoKey);
            QCoreApplication::processEvents();
            QVERIFY(topNotes(window).isEmpty());
            window.setGlobalShortcuts(nullptr);
        }
        qputenv("DBUS_SESSION_BUS_ADDRESS", address);
    }

    void quickLookupShowsTheBestMatchAndOpensItInTheMainWindow()
    {
        omnidict::core::Settings settings(m_profile.filePath(u"quick.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"quick-dicts"_s),
                                                      m_profile.filePath(u"quick-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"quick.sqlite"_s));
        QSignalSpy ready(&window, &MainWindow::libraryReady);
        QSignalSpy mainShown(&window, &MainWindow::entryShown);
        QVERIFY(ready.wait()); // the main window is not shown: `omnidict --popup` starts like this

        omnidict::ui::QuickLookup* quick = window.quickLookup();
        QSignalSpy quickShown(quick, &omnidict::ui::QuickLookup::entryShown);
        window.showQuickLookup(u"perhaps"_s);
        QVERIFY(quick->isVisible());
        QVERIFY(!window.isVisible());
        QTRY_VERIFY(!quickShown.isEmpty());
        QCOMPARE(quickShown.last().at(1).toString(), u"perhaps"_s);
        QVERIFY(mainShown.isEmpty()); // its own requests: the main window saw none of them

        // Nothing found: the "did you mean" words are offered.
        auto* field = quick->findChild<QLineEdit*>(u"quickSearch"_s);
        quick->lookUp(u"prehaps"_s);
        QTRY_VERIFY(shownButton(*quick, u"quickSuggestion"_s) != nullptr);
        QCOMPARE(shownButton(*quick, u"quickSuggestion"_s)->text(), u"perhaps"_s);

        // Enter hands the word to the main window, which comes up with it; the popup closes.
        quick->lookUp(u"serendipity"_s);
        QTest::keyClick(field, Qt::Key_Return);
        QTRY_VERIFY(window.isVisible());
        QVERIFY(!quick->isVisible());
        QTRY_VERIFY(!mainShown.isEmpty() && mainShown.last().at(1).toString() == u"serendipity"_s);
    }

    void omnidictProOnFree()
    {
        // ADR-024 (Microsoft Store build): the menu entry, quick lookup's Pro prompt with its
        // free way out, and the trial's end said once (mocks/pro-prompts.html notes 2 to 4).
        omnidict::core::Settings settings(m_profile.filePath(u"pro.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"pro-dicts"_s),
                                                      m_profile.filePath(u"pro-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"pro.sqlite"_s));
        QSignalSpy ready(&window, &MainWindow::libraryReady);
        window.show();
        QVERIFY(ready.wait());
        auto* proAction = window.findChild<QAction*>(u"proAction"_s);
        QVERIFY(proAction != nullptr);
        auto* menu = qobject_cast<QMenu*>(proAction->parent());
        QVERIFY(menu != nullptr);
        Q_EMIT menu->aboutToShow();
        QVERIFY(!proAction->isVisible()); // every build but the Store's: no Pro at all

        omnidict::tests::FakePro pro(omnidict::services::ProStatus::Tier::Free);
        window.setProStatus(&pro);
        Q_EMIT menu->aboutToShow();
        QVERIFY(proAction->isVisible());
        QVERIFY(proAction->text().endsWith(u"Free"_s));
        QCOMPARE(settings.proNotice(), u"trial-ended"_s);
        QTRY_COMPARE(topNotes(window).size(), 1);
        Q_EMIT pro.statusChanged(); // a later answer: the line is not shown again
        QCOMPARE(topNotes(window).size(), 1);
        topNotes(window).constFirst()->actionButton()->click();
        QVERIFY(qobject_cast<omnidict::ui::WhatProAddsSheet*>(omnidict::ui::openedSheet(&window)) != nullptr);
        QVERIFY(topNotes(window).isEmpty());
        omnidict::ui::openedSheet(&window)->finish(false);

        omnidict::ui::QuickLookup* quick = window.quickLookup();
        QSignalSpy quickShown(quick, &omnidict::ui::QuickLookup::entryShown);
        window.showQuickLookup(u"perhaps"_s);
        QTRY_VERIFY(quick->findChild<QWidget*>(u"quickPro"_s)->isVisible());
        QVERIFY(quickShown.isEmpty());
        QVERIFY(quick->findChild<QPushButton*>(u"quickFree"_s)->isVisible()); // the free way on
        QVERIFY(quick->findChild<QPushButton*>(u"quickPlan"_s)->isVisible());

        // With Pro the same popup shows the entry.
        pro.set(omnidict::services::ProStatus::Tier::Pro);
        QTRY_VERIFY(!quickShown.isEmpty());
        QVERIFY(quick->findChild<QPushButton*>(u"quickOpen"_s)->isVisible());
        QVERIFY(!quick->findChild<QPushButton*>(u"quickPlan"_s)->isVisible());
        quick->close();
    }

    void quickLookupStartsWithTheClipboardAndEscapeClosesIt()
    {
        omnidict::core::Settings settings(m_profile.filePath(u"quick2.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"quick2-dicts"_s),
                                                      m_profile.filePath(u"quick2-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"quick2.sqlite"_s));
        QSignalSpy ready(&window, &MainWindow::libraryReady);
        window.show();
        QVERIFY(ready.wait());

        // No word given: the selection where the system has one, else the clipboard
        // (GNOME on Wayland: copy, then press the shortcut).
        QGuiApplication::clipboard()->setText(u"  bookshelf \nsecond line"_s);
        if (QGuiApplication::clipboard()->supportsSelection()) {
            QGuiApplication::clipboard()->setText(QString(), QClipboard::Selection);
        }
        omnidict::ui::QuickLookup* quick = window.quickLookup();
        QSignalSpy quickShown(quick, &omnidict::ui::QuickLookup::entryShown);
        window.showQuickLookup({});
        QTRY_VERIFY(!quickShown.isEmpty());
        QCOMPARE(quickShown.last().at(1).toString(), u"bookshelf"_s);

        QTest::keyClick(quick, Qt::Key_Escape);
        QVERIFY(!quick->isVisible());
        QVERIFY(window.isVisible()); // closing the popup leaves the main window alone
    }

    void closingTheWindowKeepsTheAppInTheTray()
    {
        // mocks/tray.html notes 3 and 4.
        omnidict::core::Settings settings(m_profile.filePath(u"tray.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"tray-dicts"_s),
                                                      m_profile.filePath(u"tray-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"tray.sqlite"_s));
        omnidict::services::Autostart autostart(u"com.ktechpit.omnidict-test"_s);
        omnidict::ui::Tray tray(window, settings, autostart, true);
        QVERIFY(tray.keepsRunning());
        QVERIFY(tray.icon()->isVisible());
        QVERIFY(!QApplication::quitOnLastWindowClosed());

        window.show();
        QVERIFY(!window.close()); // refused: hidden instead
        QVERIFY(!window.isVisible());
        QVERIFY(settings.trayNoticeShown());

        // The tray menu's Open brings it back.
        auto* open = tray.menu()->findChild<QAction*>(u"trayOpen"_s);
        QVERIFY(open != nullptr);
        open->trigger();
        QVERIFY(window.isVisible());

        // Quick lookup from the tray: an empty field, not the clipboard (note 2).
        QGuiApplication::clipboard()->setText(u"bookshelf"_s);
        tray.menu()->findChild<QAction*>(u"trayQuickLookup"_s)->trigger();
        omnidict::ui::QuickLookup* quick = window.quickLookup();
        QVERIFY(quick->isVisible());
        QTest::qWait(400); // past the wait for the popup to become active
        QVERIFY(quick->findChild<QLineEdit*>(u"quickSearch"_s)->text().isEmpty());
        quick->close();

        // Switched off: the icon goes and closing the window closes it.
        settings.setKeepInTray(false);
        QVERIFY(!tray.icon()->isVisible());
        QVERIFY(QApplication::quitOnLastWindowClosed());
        QVERIFY(window.close());
        QApplication::setQuitOnLastWindowClosed(false); // the rest of the tests
    }

    void thePopupStaysUsableWhileASheetIsOpen()
    {
        // Settings over the main window blocked the popup too (owner, 1.1.0 edge snap): sheets
        // are modal to the main window only.
        omnidict::core::Settings settings(m_profile.filePath(u"modal.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"modal-dicts"_s),
                                                      m_profile.filePath(u"modal-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"modal.sqlite"_s));
        QSignalSpy ready(&window, &MainWindow::libraryReady);
        window.show();
        QVERIFY(ready.wait());

        window.showSettings();
        tk::ui::Sheet* sheet = omnidict::ui::openedSheet(&window);
        QVERIFY(sheet != nullptr);
        window.showQuickLookup(u"perhaps"_s);
        omnidict::ui::QuickLookup* quick = window.quickLookup();
        QVERIFY(QTest::qWaitForWindowExposed(quick));
        QTest::keyClick(quick, Qt::Key_Escape); // reaches the popup: it closes
        QVERIFY(!quick->isVisible());
        QCOMPARE(omnidict::ui::openedSheet(&window), sheet);

        // Opening the word in the window puts the sheet away: the entry is what was asked for.
        window.showQuickLookup(u"perhaps"_s);
        QSignalSpy shown(&window, &MainWindow::entryShown);
        QTRY_VERIFY(quick->findChild<QPushButton*>(u"quickOpen"_s)->isVisible());
        quick->findChild<QPushButton*>(u"quickOpen"_s)->click();
        QTRY_VERIFY(!shown.isEmpty());
        QCOMPARE(omnidict::ui::openedSheet(&window), nullptr);
    }

    void donateOpensTheDonationPage()
    {
        // mocks/menu.html note 3.
        omnidict::core::Settings settings(m_profile.filePath(u"donate.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"donate-dicts"_s),
                                                      m_profile.filePath(u"donate-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"donate.sqlite"_s));
        auto* donate = window.findChild<QAction*>(u"donateAction"_s);
        QVERIFY(donate != nullptr);
        QVERIFY(!donate->icon().pixmap(16).isNull()); // the heart glyph is in the resources
        UrlCatcher browser;
        QDesktopServices::setUrlHandler(u"https"_s, &browser, "open");
        donate->trigger();
        QDesktopServices::unsetUrlHandler(u"https"_s);
        QCOMPARE(browser.urls, QList<QUrl>{omnidict::ui::donateUrl()});
    }

    void moreAppsOpensFromTheMenuAndFromAboutWhichClosesFirst()
    {
        // mocks/menu.html note 4, mocks/about.html note 5.
        omnidict::core::Settings settings(m_profile.filePath(u"more.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"more-dicts"_s),
                                                      m_profile.filePath(u"more-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"more.sqlite"_s));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* moreApps = window.findChild<QAction*>(u"moreAppsAction"_s);
        QVERIFY(moreApps != nullptr);
        QVERIFY(!moreApps->icon().pixmap(16).isNull()); // the grid glyph is in the resources

        moreApps->trigger();
        QCOMPARE(omnidict::ui::openedSheet(&window)->objectName(), u"moreAppsSheet"_s);
        omnidict::ui::openedSheet(&window)->finish(false);

        // All apps in About: the list takes About's place.
        window.showAbout();
        auto* about = qobject_cast<tk::ui::AboutSheet*>(omnidict::ui::openedSheet(&window));
        QVERIFY(about != nullptr);
        Q_EMIT about->allAppsRequested();
        QTRY_COMPARE(omnidict::ui::openedSheet(&window)->objectName(), u"moreAppsSheet"_s);
    }

    void creditsOpenOverAboutAndComeBackToIt()
    {
        omnidict::core::Settings settings(m_profile.filePath(u"credits.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"credits-dicts"_s),
                                                      m_profile.filePath(u"credits-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"credits.sqlite"_s));
        window.show();
        window.showAbout();
        tk::ui::Sheet* about = omnidict::ui::openedSheet(&window);
        about->findChild<QPushButton*>(u"creditsButton"_s)->click();
        tk::ui::Sheet* credits = omnidict::ui::openedSheet(&window);
        QCOMPARE(credits->objectName(), u"creditsSheet"_s);
        credits->finish(false);
        QTRY_COMPARE(omnidict::ui::openedSheet(&window), about);
    }

    void keysRestWhileASheetIsOpen()
    {
        omnidict::core::Settings settings(m_profile.filePath(u"keys.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"keys-dicts"_s),
                                                      m_profile.filePath(u"keys-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"keys.sqlite"_s));
        QSignalSpy shown(&window, &MainWindow::entryShown);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.setQuery(u"book"_s);
        QTRY_VERIFY(!shown.isEmpty());
        window.showSettings();
        tk::ui::Sheet* sheet = omnidict::ui::openedSheet(&window);
        QTest::keyClick(&window, Qt::Key_D, Qt::ControlModifier);
        QVERIFY(!window.findChild<omnidict::ui::EntryPane*>()->isFavourite());
        QTest::keyClick(&window, Qt::Key_F1);
        QCOMPARE(omnidict::ui::openedSheet(&window), sheet);
        sheet->finish(false);
        QTest::keyClick(&window, Qt::Key_F1);
        QCOMPARE(omnidict::ui::openedSheet(&window)->objectName(), u"shortcutsSheet"_s);
    }

    void withoutATrayNothingChanges()
    {
        // mocks/tray.html note 6: GNOME without the AppIndicator extension.
        omnidict::core::Settings settings(m_profile.filePath(u"notray.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"notray-dicts"_s),
                                                      m_profile.filePath(u"notray-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"notray.sqlite"_s));
        omnidict::services::Autostart autostart(u"com.ktechpit.omnidict-test"_s);
        omnidict::ui::Tray tray(window, settings, autostart, false);
        QVERIFY(settings.keepInTray());
        QVERIFY(!tray.keepsRunning());
        QVERIFY(!tray.icon()->isVisible());

        window.show();
        window.setTray(&tray);
        window.showSettings();
        const tk::ui::Sheet* sheet = omnidict::ui::openedSheet(&window);
        auto* keep = sheet->findChild<tk::ui::Switch*>(u"keepInTraySwitch"_s);
        auto* login = sheet->findChild<tk::ui::Switch*>(u"startAtLoginSwitch"_s);
        QVERIFY(keep != nullptr && login != nullptr);
        QVERIFY(!keep->isEnabled() && !keep->isChecked());
        QVERIFY(!login->isEnabled() && !login->isChecked());

        QVERIFY(window.close());
        QVERIFY(!settings.trayNoticeShown());
        QApplication::setQuitOnLastWindowClosed(false);
    }

    void quickLookupTakesOnlySomethingThatLooksLikeAWord()
    {
        using omnidict::ui::QuickLookup;
        QCOMPARE(QuickLookup::wordFrom(u"  run away  "_s), u"run away"_s);
        QCOMPARE(QuickLookup::wordFrom(u"first line\nsecond"_s), u"first line"_s);
        QCOMPARE(QuickLookup::wordFrom(u"one two three four five six"_s), QString()); // a sentence
        QCOMPARE(QuickLookup::wordFrom(QString(70, u'a')), QString());                // not a word
        QCOMPARE(QuickLookup::wordFrom(u"\n"_s), QString());
    }

    void noMatchSuggestsAndLinksGoBack()
    {
        omnidict::core::Settings settings(m_profile.filePath(u"links.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"links-dicts"_s),
                                                      m_profile.filePath(u"links-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"links.sqlite"_s));
        QSignalSpy ready(&window, &MainWindow::libraryReady);
        QSignalSpy shown(&window, &MainWindow::entryShown);
        QSignalSpy listed(&window, &MainWindow::resultsShown);
        window.resize(1000, 700); // two columns; one column has its own Back behaviour
        window.show();
        QVERIFY(ready.wait());
        auto* search = window.findChild<QLineEdit*>(u"search"_s);
        auto* results = window.findChild<QListView*>(u"results"_s);
        auto* back = window.findChild<QToolButton*>(u"backButton"_s);
        QVERIFY(search && results && back);

        // Nothing matches: suggestions, and no entry is opened on its own.
        listed.clear();
        QTest::keyClicks(search, u"prehaps"_s);
        QTRY_VERIFY(rows(results->model()).contains(u"# Did you mean"_s));
        QCOMPARE(rows(results->model()).value(1), u"perhaps"_s);
        QVERIFY(!window.findChild<QToolButton*>(u"favoriteButton"_s)->isVisible());
        QVERIFY(messageIn(window).contains(u"No entry for \"prehaps\""_s));
        QVERIFY(shownButton(window, u"searchDefinitions"_s) == nullptr); // already did

        // Nothing close: the whole width, and the way out.
        search->clear();
        QTest::keyClicks(search, u"zzxqqy"_s);
        QTRY_VERIFY(shownButton(window, u"clearSearch"_s) != nullptr);
        QVERIFY(!results->isVisible());
        shownButton(window, u"clearSearch"_s)->click();
        QTRY_VERIFY(results->isVisible());
        QVERIFY(search->text().isEmpty());

        // A link inside an entry opens that word; Back returns.
        search->clear();
        QTest::keyClicks(search, u"dictionary"_s);
        QTRY_VERIFY(!shown.isEmpty() && shown.last().at(1).toString() == u"dictionary"_s);
        QVERIFY(!back->isEnabled());
        QMetaObject::invokeMethod(window.findChild<omnidict::ui::EntryView*>(), "headwordActivated",
                                  Q_ARG(QString, u"word"_s));
        QTRY_COMPARE(shown.last().at(1).toString(), u"word"_s);
        QVERIFY(back->isEnabled());
        back->click();
        QTRY_COMPARE(shown.last().at(1).toString(), u"dictionary"_s);
        QVERIFY(!back->isEnabled());

        // The mouse's side buttons over the entry do the same, as in a browser.
        auto* forward = window.findChild<QToolButton*>(u"forwardButton"_s);
        QWidget* entryArea = window.findChild<omnidict::ui::EntryView*>()->viewport();
        QVERIFY(forward->isEnabled());
        QTest::mouseClick(entryArea, Qt::ForwardButton);
        QTRY_COMPARE(shown.last().at(1).toString(), u"word"_s);
        QTest::mouseClick(entryArea, Qt::BackButton);
        QTRY_COMPARE(shown.last().at(1).toString(), u"dictionary"_s);
        const qsizetype visits = shown.size();
        QTest::mouseClick(entryArea, Qt::BackButton); // nothing further back: no change
        QTest::qWait(50);
        QCOMPARE(shown.size(), visits);

        // A link to a word no dictionary has says so, and leads back.
        Q_EMIT window.findChild<omnidict::ui::EntryView*>()->headwordActivated(u"Canis familiaris"_s);
        QTRY_VERIFY(shownButton(window, u"backToEntry"_s) != nullptr);
        QVERIFY(messageIn(window).contains(u"No entry for \"Canis familiaris\""_s));
        QCOMPARE(shownButton(window, u"backToEntry"_s)->text(), u"Back to dictionary"_s);
        shownButton(window, u"backToEntry"_s)->click();
        QTRY_VERIFY(shown.size() > visits && shown.last().at(1).toString() == u"dictionary"_s);
    }

    void copiedEntriesKeepTheirLabelsAndCredit()
    {
        omnidict::ui::EntryView view;
        view.showEntry(u"<p class=\"def\"><span class=\"label\">derogatory</span> scoundrel</p>"_s,
                       u"From a test dictionary."_s);
        const QString text = view.plainText();
        QVERIFY(text.contains(u"derogatory scoundrel"_s));
        QVERIFY(text.contains(u"From a test dictionary."_s));
    }

    void thePlaceholderCountsOnlySwitchedOnDictionaries()
    {
        omnidict::core::Settings settings(m_profile.filePath(u"placeholder.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"placeholder-dicts"_s),
                                                      m_profile.filePath(u"placeholder-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {m_bundles.path()}, m_profile.filePath(u"placeholder.sqlite"_s));
        QSignalSpy ready(&window, &MainWindow::libraryReady);
        window.show();
        QVERIFY(ready.wait());
        auto* search = window.findChild<QLineEdit*>(u"search"_s);
        QCOMPARE(search->placeholderText(), u"Search Sample English"_s);
        settings.setDisabledDictionaries({u"sample-en"_s});
        QCOMPARE(search->placeholderText(), u"Switch on a dictionary to search"_s);
        QTRY_VERIFY(shownButton(window, u"openDictionaries"_s) != nullptr);
        QVERIFY(!search->isEnabled());
        settings.setDisabledDictionaries({});
        settings.setDictionaryFilter(u"sample-en"_s);
        QCOMPARE(search->placeholderText(), u"Search Sample English"_s);
    }

    void controlWheelDoesNotZoomTheEntry()
    {
        omnidict::ui::EntryView view;
        view.showEntry(u"<p class=\"def\">text</p>"_s, {});
        const qreal before = view.document()->defaultFont().pointSizeF();
        const int pixelsBefore = view.document()->defaultFont().pixelSize();
        QWheelEvent wheel(QPointF(5, 5), view.mapToGlobal(QPointF(5, 5)), QPoint(), QPoint(0, 120),
                          Qt::NoButton, Qt::ControlModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(view.viewport(), &wheel);
        QCOMPARE(view.document()->defaultFont().pointSizeF(), before);
        QCOMPARE(view.document()->defaultFont().pixelSize(), pixelsBefore);
    }

    void aboutCreditsEveryDictionary()
    {
        const QList<omnidict::services::DictionaryInfo> dictionaries = {
            {.dictId = u"wikt-xx-en"_s,
             .name = u"Xx-English"_s,
             .attribution = u"Data from Wiktionary & friends"_s,
             .license = u"CC-BY-SA-4.0"_s,
             .licenseUrl = u"https://creativecommons.org/licenses/by-sa/4.0/"_s,
             .version = u"2026.09.1"_s,
             .entryCount = 1234},
        };
        const QString html = omnidict::ui::creditHtml(dictionaries.constFirst());
        QVERIFY(html.contains(u"Data from Wiktionary &amp; friends"_s));
        QVERIFY(html.contains(u"https://creativecommons.org/licenses/by-sa/4.0/"_s));
        QVERIFY(html.contains(u"CC-BY-SA-4.0"_s));
        QVERIFY(!html.contains(u"Source"_s)); // a bundle from before schema 3 records none

        // The upstream source, named by its site (mocks/about.html note 4).
        omnidict::services::DictionaryInfo withSource = dictionaries.constFirst();
        withSource.sourceUrl = u"https://download.freedict.org/dictionaries/deu-eng/1.9-fd1/src.tar.xz"_s;
        const QString sourced = omnidict::ui::creditHtml(withSource);
        QVERIFY(sourced.contains(withSource.sourceUrl));
        QVERIFY(sourced.contains(u">download.freedict.org<"_s));
    }

    void noDictionariesSaysWhereItLooked()
    {
        const QTemporaryDir empty;
        omnidict::core::Settings settings(m_profile.filePath(u"other.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"other-dicts"_s),
                                                      m_profile.filePath(u"other-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        MainWindow window(settings, manager, {empty.path()}, m_profile.filePath(u"other.sqlite"_s));
        QSignalSpy ready(&window, &MainWindow::libraryReady);
        window.show();
        QVERIFY(ready.wait());
        QVERIFY(!window.findChild<QToolButton*>(u"favoriteButton"_s)->isVisible());
        QVERIFY(window.findChild<QWidget*>(u"firstRun"_s)->isVisible());
        QCOMPARE(window.findChild<QLineEdit*>(u"search"_s)->placeholderText(),
                 u"Add a dictionary to start"_s);
        QTRY_VERIFY(shownButton(window, u"firstRunRetry"_s) != nullptr); // no catalogue here
    }

    void aSavedWordOfASwitchedOffDictionarySaysSo()
    {
        QTemporaryDir bundles;
        for (const QString& name : {u"sample-en"_s}) {
            QVERIFY(QDir().mkpath(bundles.filePath(name)));
            QVERIFY(QFile::copy(m_bundles.filePath(u"sample-en/dict.sqlite"_s),
                                bundles.filePath(name + u"/dict.sqlite"_s)));
        }
        omnidict::core::Settings settings(m_profile.filePath(u"saved.ini"_s));
        omnidict::services::DictionaryManager manager(m_profile.filePath(u"saved-dicts"_s),
                                                      m_profile.filePath(u"saved-cache"_s),
                                                      QUrl(u"http://127.0.0.1:9/catalog.json"_s));
        const QString data = m_profile.filePath(u"saved.sqlite"_s);
        MainWindow window(settings, manager, {bundles.path()}, data);
        QSignalSpy shown(&window, &MainWindow::entryShown);
        window.show();
        window.setQuery(u"book"_s);
        QTRY_VERIFY(!shown.isEmpty());
        QTest::keyClick(&window, Qt::Key_D, Qt::ControlModifier);
        auto* pane = window.findChild<omnidict::ui::EntryPane*>();
        QTRY_VERIFY(pane->isFavourite());

        settings.setDisabledDictionaries({u"sample-en"_s});
        QTRY_VERIFY(shownButton(window, u"openDictionaries"_s) != nullptr);
        shownButton(window, u"openDictionaries"_s)->click();
        tk::ui::Sheet* sheet = omnidict::ui::openedSheet(&window);
        QVERIFY(sheet != nullptr);
        auto* on = sheet->findChild<tk::ui::Switch*>(u"dictSwitch_sample-en"_s);
        QVERIFY(on != nullptr && !on->isChecked());
        on->click();
        QVERIFY(settings.disabledDictionaries().isEmpty());
        QTRY_VERIFY(pane->showsEntry()); // the search that was there runs again
    }
};

QTEST_MAIN(TestSmoke)
#include "tst_smoke.moc"
