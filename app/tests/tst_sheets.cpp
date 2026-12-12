#include "core/settings.h"
#include "fake_hotkey.h"
#include "fake_portal.h"
#include "services/global_shortcuts.h"
#include "services/lookup_service.h"
#include "tk/ui/choices.h"
#include "tk/ui/shared.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/about_sheet.h"
#include "ui/diagnostics.h"
#include "ui/key_recorder.h"
#include "ui/quick_lookup_key.h"
#include "ui/report_sheet.h"
#include "ui/settings_sheet.h"
#include "ui/sheets.h"
#include "ui/shortcut_list.h"
#include "ui/theme.h"
#include "ui/whats_new_sheet.h"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

#include <AppCatalog.h>
#include <algorithm>
#include <memory>

using namespace Qt::StringLiterals;
using omnidict::core::Settings;
using omnidict::core::Theme;
using omnidict::services::DictionaryInfo;
using namespace omnidict::ui;

namespace {

QList<DictionaryInfo> sampleDictionaries()
{
    return {
        {.dictId = u"wikt-es-en"_s,
         .name = u"Spanish - English"_s,
         .attribution = u"Wiktionary, the free dictionary"_s,
         .license = u"CC BY-SA 4.0"_s,
         .licenseUrl = u"https://creativecommons.org/licenses/by-sa/4.0/"_s,
         .version = u"2026.09.27"_s,
         .entryCount = 110538},
    };
}

// isVisible() reflects the whole ancestor chain (a row hidden by the filter
// hides its label too), so the sheet must be open.
bool anyLabelVisible(const QWidget* root, const QString& text)
{
    const auto labels = root->findChildren<QLabel*>();
    return std::ranges::any_of(
        labels, [&text](const QLabel* label) { return label->text() == text && label->isVisible(); });
}

/// `sheet` open over a window, as in the app.
template <typename T>
struct Opened
{
    explicit Opened(T* made)
        : sheet(made)
    {
        window.resize(1024, 700);
        window.show();
        openSheet(made, &window);
        (void)QTest::qWaitForWindowActive(&window);
    }
    T* operator->() const { return sheet; }

    QWidget window;
    T* sheet;
};

SettingsSheet* settingsSheet(Settings& settings, omnidict::services::GlobalShortcuts* shortcuts = nullptr)
{
    auto* sheet =
        new SettingsSheet(settings, {.dictionaryFolder = u"/tmp/omnidict-dicts"_s, .shortcuts = shortcuts});
    sheet->setCurrentPage(SettingsSheet::QuickLookup);
    return sheet;
}

/// A part of the shortcut row that is there now; the row is drawn again for each state.
template <typename T>
T* live(const QWidget* sheet, const QString& name)
{
    for (T* found : sheet->findChildren<T*>(name)) {
        if (found->isVisibleTo(sheet)) {
            return found;
        }
    }
    return nullptr;
}

} // namespace

/// GUI tests (offscreen) for the sheets: settings, shortcuts, what's new, bug
/// report, diagnostics and about.
class TestSheets : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;

    [[nodiscard]] QString iniPath(const QString& name) const { return m_dir.filePath(name + u".ini"_s); }

    std::unique_ptr<Settings> m_look;

private Q_SLOTS:
    void windowTitlesEndWithTheAppNameSoQtAddsNoDash()
    {
        QGuiApplication::setApplicationDisplayName(u"Omnidict"_s);
        QCOMPARE(tk::ui::titleWithApp(u"Settings"_s), u"Settings - Omnidict"_s);
        QCOMPARE(tk::ui::titleWithApp(u"About Omnidict"_s), u"About Omnidict"_s);
    }

    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setApplicationName(u"Omnidict"_s);
        QCoreApplication::setApplicationVersion(u"0.1.0"_s);
        m_look = std::make_unique<Settings>(iniPath(u"look"_s));
        applyTheme(*qApp, *m_look);
        // More apps from Ktechpit from the bundled catalog only: the test-mode cache is empty,
        // and no refresh starts while the tests run.
        ktechpit::CatalogConfig config;
        config.hostAppId = u"omnidict"_s;
        config.source = u"omnidict"_s;
        config.oneLineText = true;
        config.refreshDelayMs = 3600 * 1000;
        ktechpit::AppCatalog::init(config);
    }

    void settingsTogglesWriteSettings()
    {
        Settings settings(iniPath(u"settings"_s));
        const Opened sheet(new SettingsSheet(settings, {.dictionaryFolder = u"/tmp/omnidict-dicts"_s}));

        auto* bestMatch = sheet->findChild<tk::ui::Switch*>(u"showBestMatchSwitch"_s);
        auto* searchDefinitions = sheet->findChild<tk::ui::Switch*>(u"searchDefinitionsSwitch"_s);
        auto* suggestSpellings = sheet->findChild<tk::ui::Switch*>(u"suggestSpellingsSwitch"_s);
        auto* remember = sheet->findChild<tk::ui::Switch*>(u"rememberHistorySwitch"_s);
        QVERIFY(bestMatch && searchDefinitions && suggestSpellings && remember);
        QVERIFY(bestMatch->isChecked());
        QVERIFY(searchDefinitions->isChecked());
        QVERIFY(suggestSpellings->isChecked());
        QVERIFY(remember->isChecked());
        bestMatch->click();
        QVERIFY(!settings.showBestMatch());
        searchDefinitions->click();
        QVERIFY(!settings.searchDefinitions());
        suggestSpellings->click();
        QVERIFY(!settings.suggestSpellings());
        remember->click();
        QVERIFY(!settings.rememberHistory());

        // Clear history says so in its place and can be undone there.
        QSignalSpy cleared(sheet.sheet, &SettingsSheet::clearHistoryRequested);
        QSignalSpy undone(sheet.sheet, &SettingsSheet::undoClearHistoryRequested);
        auto* title = sheet->findChild<QLabel*>(u"historyTitle"_s);
        sheet->findChild<QPushButton*>(u"clearHistoryButton"_s)->click();
        QCOMPARE(cleared.size(), 1);
        QCOMPARE(title->text(), u"History cleared"_s);
        sheet->findChild<QPushButton*>(u"undoClearHistoryButton"_s)->click();
        QCOMPARE(undone.size(), 1);
        QCOMPARE(title->text(), u"Clear history"_s);
    }

    void appearanceChangesTheThemeAndTheEntryText()
    {
        Settings settings(iniPath(u"appearance"_s));
        auto* made = new SettingsSheet(settings, {.dictionaryFolder = u"/tmp/omnidict-dicts"_s});
        made->setCurrentPage(SettingsSheet::Appearance);
        const Opened sheet(made);
        auto* percent = sheet->findChild<QLabel*>(u"entryTextPercent"_s);
        auto* reset = sheet->findChild<QPushButton*>(u"entryTextReset"_s);
        QVERIFY(percent != nullptr && reset != nullptr);
        const int before = settings.entryTextPercent();
        sheet->findChild<QToolButton*>(u"entryTextLarger"_s)->click();
        QVERIFY(settings.entryTextPercent() > before);
        QVERIFY(percent->text().contains(QString::number(settings.entryTextPercent())));
        reset->click();
        QCOMPARE(settings.entryTextPercent(), before);
        sheet->findChild<QToolButton*>(u"entryTextSmaller"_s)->click();
        QVERIFY(settings.entryTextPercent() < before);

        // The module's theme choice is the app's setting (the look's, which the app was given).
        tk::ui::setTheme(tk::ui::Theme::Light);
        QCOMPARE(m_look->theme(), Theme::System); // only a pick in Settings is stored
    }

    void settingsExplainTheCustomShortcutWhereTheDesktopHasNoGlobalOnes()
    {
        omnidict::core::Settings settings(m_dir.filePath(u"quick.ini"_s));
        const Opened sheet(settingsSheet(settings)); // no shortcut service: unavailable
        auto* command = live<QLineEdit>(sheet.sheet, u"quickLookupCommand"_s);
        QVERIFY(command != nullptr);
        QVERIFY(live<QWidget>(sheet.sheet, u"quickLookupKeys"_s) == nullptr);
        QVERIFY(command->text().contains(u"--popup"_s));

        // The command matches how this copy was installed.
        qputenv("FLATPAK_ID", "com.ktechpit.omnidict");
        QCOMPARE(quick_lookup_key::popupCommand(), u"flatpak run com.ktechpit.omnidict --popup"_s);
        qunsetenv("FLATPAK_ID");
        qputenv("SNAP_NAME", "omnidict");
        QCOMPARE(quick_lookup_key::popupCommand(), u"snap run omnidict --popup"_s);
        qunsetenv("SNAP_NAME");
        qputenv("APPIMAGE", "/home/me/Omnidict.AppImage");
        QCOMPARE(quick_lookup_key::popupCommand(), u"\"/home/me/Omnidict.AppImage\" --popup"_s);
        qunsetenv("APPIMAGE");
        QCOMPARE(quick_lookup_key::popupCommand(), u"omnidict --popup"_s);

        // Changing the key: KDE's Shortcuts page from outside a sandbox, nothing from inside.
        const QByteArray desktop = qgetenv("XDG_CURRENT_DESKTOP");
        qputenv("XDG_CURRENT_DESKTOP", "KDE");
        qunsetenv("SNAP"); // ctest from the cmake snap runs everything with SNAP set
        qunsetenv("FLATPAK_ID");
        QCOMPARE(quick_lookup_key::settingsCommand(), (QStringList{u"systemsettings"_s, u"kcm_keys"_s}));
        QVERIFY(!quick_lookup_key::settingsUrl().isValid()); // native: the program itself
        qputenv("SNAP", "/snap/omnidict/5");
        QVERIFY(quick_lookup_key::settingsCommand().isEmpty()); // a sandbox cannot start it,
        QCOMPARE(quick_lookup_key::settingsUrl(), QUrl(u"systemsettings://kcm_keys"_s)); // but opens it
        qunsetenv("SNAP");
        qputenv("XDG_CURRENT_DESKTOP", "GNOME");
        QVERIFY(quick_lookup_key::settingsCommand().isEmpty());
        QVERIFY(!quick_lookup_key::settingsUrl().isValid());
        qputenv("XDG_CURRENT_DESKTOP", desktop);

        // System Settings starts with the system's libraries, not the ones Omnidict runs on.
        qputenv("LD_LIBRARY_PATH", "/snap/kf6-core24/current/usr/lib");
        qputenv("QT_PLUGIN_PATH", "/snap/kf6-core24/current/usr/lib/qt6/plugins");
        const QProcessEnvironment environment = quick_lookup_key::systemEnvironment();
        QVERIFY(!environment.contains(u"LD_LIBRARY_PATH"_s));
        QVERIFY(!environment.contains(u"QT_PLUGIN_PATH"_s));
        QVERIFY(environment.contains(u"PATH"_s));
    }

    void settingsSayWhenTheDesktopGaveTheShortcutNoKey()
    {
        // mocks/quick-lookup-no-key.html notes 2 and 3; issue #1 (KDE, the snap).
        omnidict::tests::PrivateBus bus;
        if (bus.address().isEmpty()) {
            QSKIP("no private D-Bus daemon for the fake portal");
        }
        omnidict::tests::FakePortal portal(bus.address());
        QVERIFY(portal.isRegistered());
        const QByteArray address = qgetenv("DBUS_SESSION_BUS_ADDRESS");
        const QByteArray desktop = qgetenv("XDG_CURRENT_DESKTOP");
        qputenv("DBUS_SESSION_BUS_ADDRESS", bus.address().toUtf8());
        qputenv("XDG_CURRENT_DESKTOP", "KDE");
        qputenv("SNAP", "/snap/omnidict/5");
        qputenv("SNAP_NAME", "omnidict");
        omnidict::services::GlobalShortcuts shortcuts(u"com.ktechpit.omnidict"_s);
        shortcuts.start();
        QTRY_COMPARE(shortcuts.state(), omnidict::services::GlobalShortcuts::State::NoKey);

        Settings settings(iniPath(u"no-key"_s));
        {
            const Opened sheet(settingsSheet(settings, &shortcuts));
            auto* status = live<tk::ui::Badge>(sheet.sheet, u"quickLookupKeys"_s);
            auto* change = live<QPushButton>(sheet.sheet, u"quickLookupChange"_s);
            auto* hint = live<QLabel>(sheet.sheet, u"quickLookupHint"_s);
            QVERIFY(status != nullptr && change != nullptr && hint != nullptr);
            QCOMPARE(status->text(), u"No key"_s); // in words, not colour alone
            QCOMPARE(change->text(), u"Choose a key..."_s);
            QVERIFY(hint->text().contains(u"snap.omnidict"_s)); // where KDE lists the snap
            QVERIFY(hint->text().contains(u"Ctrl+Alt+D"_s));    // the suggested key to tick

            // The user chose a key in System Settings: the row shows it.
            portal.changeTrigger(u"Meta+Shift+O"_s);
            QTRY_COMPARE(live<QPushButton>(sheet.sheet, u"quickLookupChange"_s)->text(), u"Change..."_s);
            QVERIFY(live<tk::ui::Badge>(sheet.sheet, u"quickLookupKeys"_s) == nullptr); // key caps now
        }

        qputenv("DBUS_SESSION_BUS_ADDRESS", address);
        qputenv("XDG_CURRENT_DESKTOP", desktop);
        qunsetenv("SNAP");
        qunsetenv("SNAP_NAME");
    }

    // mocks/windows.html: where Omnidict records the key itself (Windows).
    void aRecordedKeyIsChangedInSettings()
    {
        auto backend = std::make_unique<omnidict::tests::FakeHotkey>();
        omnidict::tests::FakeHotkey* fake = backend.get();
        omnidict::services::GlobalShortcuts shortcuts(u"com.ktechpit.omnidict"_s);
        shortcuts.useBackend(std::move(backend), u"Ctrl+Alt+D"_s);
        shortcuts.start();

        Settings settings(iniPath(u"recorded-key"_s));
        const Opened sheet(settingsSheet(settings, &shortcuts));
        const auto change = [&sheet] { return live<QPushButton>(sheet.sheet, u"quickLookupChange"_s); };
        const auto recorder = [&sheet] { return live<KeyRecorder>(sheet.sheet, u"quickLookupRecorder"_s); };
        const auto hint = [&sheet] { return live<QLabel>(sheet.sheet, u"quickLookupHint"_s)->text(); };
        QVERIFY(change() != nullptr);
        QCOMPARE(change()->text(), u"Change..."_s);
        QCOMPARE(hint(), u"Select or copy a word in any app, then press it."_s);   // note 5
        QVERIFY(live<QLineEdit>(sheet.sheet, u"quickLookupCommand"_s) == nullptr); // the key always works

        // Note 2: Change... listens for the new keys, with the old key released.
        change()->click();
        QVERIFY(recorder() != nullptr);
        QVERIFY(recorder()->hasFocus());
        QVERIFY(hint().startsWith(u"Press the new keys."_s));
        QVERIFY(fake->registered().isEmpty());
        QTest::keyClick(recorder(), Qt::Key_K); // no Ctrl, Alt or Win: still listening
        QVERIFY(recorder() != nullptr);
        QTest::keyClick(recorder(), Qt::Key_K, Qt::ControlModifier | Qt::ShiftModifier);
        QTRY_VERIFY(recorder() == nullptr);
        QCOMPARE(fake->registered(), u"Ctrl+Shift+K"_s);
        QCOMPARE(change()->text(), u"Change..."_s);

        // Escape, and Cancel, keep the old key, and the sheet stays open.
        change()->click();
        QTest::keyClick(recorder(), Qt::Key_Escape);
        QTRY_VERIFY(recorder() == nullptr);
        QCOMPARE(openedSheet(&sheet.window), sheet.sheet);
        QCOMPARE(fake->registered(), u"Ctrl+Shift+K"_s);
        change()->click();
        live<QPushButton>(sheet.sheet, u"quickLookupCancel"_s)->click();
        QTRY_VERIFY(recorder() == nullptr);
        QCOMPARE(fake->registered(), u"Ctrl+Shift+K"_s);

        // Backspace, and Turn off, switch it off; keys can be chosen again.
        change()->click();
        QTest::keyClick(recorder(), Qt::Key_Backspace);
        QTRY_VERIFY(recorder() == nullptr);
        QVERIFY(fake->registered().isEmpty());
        QCOMPARE(live<tk::ui::Badge>(sheet.sheet, u"quickLookupKeys"_s)->text(), u"Off"_s);
        QCOMPARE(change()->text(), u"Choose keys..."_s);
        change()->click();
        QTest::keyClick(recorder(), Qt::Key_J, Qt::ControlModifier | Qt::AltModifier);
        QTRY_COMPARE(fake->registered(), u"Ctrl+Alt+J"_s);
        change()->click();
        live<QPushButton>(sheet.sheet, u"quickLookupTurnOff"_s)->click();
        QTRY_VERIFY(fake->registered().isEmpty());
    }

    void closingSettingsWhileItListensKeepsTheKey()
    {
        auto backend = std::make_unique<omnidict::tests::FakeHotkey>();
        const omnidict::tests::FakeHotkey* fake = backend.get();
        omnidict::services::GlobalShortcuts shortcuts(u"com.ktechpit.omnidict"_s);
        shortcuts.useBackend(std::move(backend), u"Ctrl+Alt+D"_s);
        shortcuts.start();
        Settings settings(iniPath(u"closed-key"_s));
        const Opened sheet(settingsSheet(settings, &shortcuts));
        live<QPushButton>(sheet.sheet, u"quickLookupChange"_s)->click();
        QVERIFY(fake->registered().isEmpty());
        sheet->finish(false);
        QTRY_COMPARE(fake->registered(), u"Ctrl+Alt+D"_s);
    }

    void aRecordedKeyTakenByAnotherAppIsShown()
    {
        auto backend = std::make_unique<omnidict::tests::FakeHotkey>(QStringList{u"Ctrl+Alt+D"_s});
        omnidict::services::GlobalShortcuts shortcuts(u"com.ktechpit.omnidict"_s);
        shortcuts.useBackend(std::move(backend), u"Ctrl+Alt+D"_s);
        shortcuts.start();

        Settings settings(iniPath(u"taken-key"_s));
        const Opened sheet(settingsSheet(settings, &shortcuts));
        auto* taken = live<QWidget>(sheet.sheet, u"quickLookupTaken"_s);
        QVERIFY(taken != nullptr); // note 3: a mark, not colour alone
        QStringList words;
        for (const QLabel* label : taken->findChildren<QLabel*>()) {
            words << label->text();
        }
        QVERIFY(words.join(u' ').contains(u"Ctrl+Alt+D is taken by another app"_s));
        QCOMPARE(live<QPushButton>(sheet.sheet, u"quickLookupChange"_s)->text(), u"Change..."_s);
    }

    void theRecorderTakesOnlyKeysWindowsCanRegister()
    {
        QCOMPARE(KeyRecorder::keyFor(Qt::ControlModifier | Qt::AltModifier, Qt::Key_D), u"Ctrl+Alt+D"_s);
        QCOMPARE(KeyRecorder::keyFor(Qt::MetaModifier | Qt::AltModifier, Qt::Key_D), u"Meta+Alt+D"_s);
        QCOMPARE(KeyRecorder::keyFor(Qt::ControlModifier, Qt::Key_F5), u"Ctrl+F5"_s);
        QVERIFY(KeyRecorder::keyFor(Qt::ShiftModifier, Qt::Key_D).isEmpty()); // typing, not a shortcut
        QVERIFY(KeyRecorder::keyFor(Qt::NoModifier, Qt::Key_D).isEmpty());
        QVERIFY(KeyRecorder::keyFor(Qt::ControlModifier, Qt::Key_Semicolon).isEmpty()); // not in the list
    }

    void shortcutsFilterHidesRowsAndEmptyGroups()
    {
        const Opened sheet(new tk::ui::ShortcutSheet(shortcutGroups()));
        auto* filter = sheet->findChild<QLineEdit*>();
        QVERIFY(filter);
        QVERIFY(anyLabelVisible(sheet.sheet, u"Settings"_s));
        QVERIFY(anyLabelVisible(sheet.sheet, u"Quit"_s));
        QTest::keyClicks(filter, u"quit"_s);
        QTRY_COMPARE(sheet->shownRows(), 1);
        QVERIFY(!anyLabelVisible(sheet.sheet, u"Settings"_s));
        filter->clear();
        QTRY_VERIFY(anyLabelVisible(sheet.sheet, u"Settings"_s));
    }

    void whatsNewListsTheReleaseAndShowsOnlyAfterAnUpdate()
    {
        const QString markdown = bundledChangelog();
        QVERIFY(markdown.contains(u"0.1.0"_s));
        const Opened sheet(makeWhatsNewSheet(markdown, u"0.1.0"_s, nullptr));
        QVERIFY(sheet->versionList()->currentText().contains(u"0.1.0"_s));
        const Opened ahead(makeWhatsNewSheet(markdown, u"99.0"_s, nullptr)); // ahead of the changelog
        QCOMPARE(ahead->versionList()->currentIndex(), 0);

        Settings settings(iniPath(u"whatsnew"_s));
        QVERIFY(!shouldShowWhatsNew(settings, u"0.1.0"_s)); // first run: nothing seen yet
        settings.setWhatsNewSeenVersion(u"0.1.0"_s);
        QVERIFY(!shouldShowWhatsNew(settings, u"0.1.0"_s)); // already seen this version
        settings.setWhatsNewSeenVersion(u"0.0.9"_s);
        QVERIFY(shouldShowWhatsNew(settings, u"0.1.0"_s)); // seen an older version
    }

    void diagnosticsTextHasVersionAndDictionaryButNoHomePath()
    {
        const QString text = diagnosticsText(sampleDictionaries());
        QVERIFY(text.contains(u"0.1.0"_s));
        QVERIFY(text.contains(u"Spanish - English"_s));
        QVERIFY(text.contains(u"Spanish - English 2026.09.27"_s));
        QVERIFY(!text.contains(QDir::homePath()));
    }

    void creditsNameEveryDictionaryAndThePartsOmnidictIsMadeWith()
    {
        const Opened sheet(makeCreditsSheet(sampleDictionaries(), nullptr));
        QStringList texts;
        for (const QLabel* label : sheet->findChildren<QLabel*>()) {
            texts << label->text();
        }
        const QString all = texts.join(u'\n');
        for (const QString& name : {u"Spanish - English"_s, u"Qt"_s, u"SQLite"_s, u"KtechpitApps"_s}) {
            QVERIFY2(all.contains(name), qPrintable(name));
        }
        QVERIFY(all.contains(u"creativecommons.org/licenses/by-sa/4.0"_s));
    }

    void moreAppsListsEveryOtherApp()
    {
        // mocks/more-apps.html.
        const Opened sheet(makeMoreAppsSheet(u"menu"_s, nullptr));
        const qsizetype apps = ktechpit::AppCatalog::instance()->allApps().size();
        QVERIFY(apps > 0);
        QCOMPARE(sheet->shownApps(), static_cast<int>(apps));
        sheet->searchField()->setText(u"zzzz"_s);
        QCOMPARE(sheet->shownApps(), 0);
    }

    void aReportOpensFilledIn()
    {
        const QString details = diagnosticsText(sampleDictionaries());
        const QUrl issue = ReportSheet::issueUrl(u"The star is gone\nIt was there."_s, details);
        QCOMPARE(issue.host(), u"github.com"_s);
        const QString query = QUrl::fromPercentEncoding(issue.query(QUrl::FullyEncoded).toUtf8());
        QVERIFY(query.contains(u"The star is gone"_s));
        QVERIFY(query.contains(u"2026.09.27"_s)); // the details go along
        QCOMPARE(ReportSheet::mailUrl(u"x"_s, details).scheme(), u"mailto"_s);

        // What was typed survives a sheet closed by mistake.
        {
            const Opened sheet(new ReportSheet(details));
            sheet->textArea()->setPlainText(u"half a report"_s);
        }
        const Opened again(new ReportSheet(details));
        QCOMPARE(again->textArea()->toPlainText(), u"half a report"_s);
    }
};

QTEST_MAIN(TestSheets)
#include "tst_sheets.moc"
