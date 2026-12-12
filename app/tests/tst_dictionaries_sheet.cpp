#include "core/settings.h"
#include "fake_catalog.h"
#include "fake_pro.h"
#include "services/dictionary_manager.h"
#include "tk/ui/choices.h"
#include "tk/ui/lists.h"
#include "tk/ui/text.h"
#include "ui/dictionaries_sheet.h"
#include "ui/pro_prompt.h"
#include "ui/sheets.h"
#include "ui/theme.h"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QToolButton>

using namespace omnidict::core;
using namespace omnidict::services;
using namespace omnidict::tests;
using namespace omnidict::ui;

namespace {

/// The text of every visible label under `root`, one per line.
QString wordsOn(const QWidget* root)
{
    QStringList words;
    for (const QLabel* label : root->findChildren<QLabel*>()) {
        if (label->isVisibleTo(root)) {
            words << label->text();
        }
    }
    return words.join(u'\n');
}

/// The sheet open over a window, as in the app.
struct Bench
{
    Bench(DictionaryManager& manager, Settings& settings, const QList<DictionaryInfo>& installed,
          const QString& root)
        : sheet(new DictionariesSheet(manager, settings, installed, root))
    {
        window.resize(1024, 700);
        window.show();
        openSheet(sheet, &window);
        (void)QTest::qWaitForWindowActive(&window);
    }

    QWidget window;
    DictionariesSheet* sheet;
};

/// The rows of the Installed tab, top to bottom, by dictionary.
QStringList installedOrder(const QWidget* sheet)
{
    QList<QWidget*> rows = sheet->findChildren<QWidget*>(QRegularExpression(u"^installedRow_"_s));
    erase_if(rows, [](const QWidget* row) { return row->isHidden(); }); // replaced, deleted later
    std::ranges::sort(rows, {}, [](const QWidget* row) { return row->y(); });
    QStringList ids;
    for (const QWidget* row : std::as_const(rows)) {
        ids << row->objectName().mid(13);
    }
    return ids;
}

/// A control of a row that is still there: a rebuilt row is hidden first and deleted later.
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

/// GUI tests (offscreen) for the Dictionaries sheet (mocks/dictionaries.html).
class TestDictionariesSheet : public QObject
{
    Q_OBJECT

private:
    QTemporaryDir m_dir;
    std::unique_ptr<Settings> m_look;

    [[nodiscard]] QString iniPath(const QString& name) const { return m_dir.filePath(name + u".ini"_s); }

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        QCoreApplication::setApplicationName(u"Omnidict"_s);
        QCoreApplication::setApplicationVersion(u"0.1.0"_s);
        m_look = std::make_unique<Settings>(iniPath(u"look"_s));
        applyTheme(*qApp, *m_look);
    }

    void installedTabListsInSettingsOrder()
    {
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        const QString pathA = dictDir.filePath(u"a/1/dict.sqlite"_s);
        const QString pathB = dictDir.filePath(u"b/1/dict.sqlite"_s);
        const QString pathC = dictDir.filePath(u"c/1/dict.sqlite"_s);
        writeDummyFile(pathA);
        writeDummyFile(pathB);
        writeDummyFile(pathC);

        Settings settings(iniPath(u"order"_s));
        settings.setDictionaryOrder({u"b"_s, u"a"_s});

        DictionaryManager manager(dictDir.path(), cacheDir.path(),
                                  QUrl(u"http://127.0.0.1:1/catalog.json"_s));
        const QList<DictionaryInfo> installed{
            makeInstalled(u"a"_s, u"A Dictionary"_s, u"1"_s, pathA),
            makeInstalled(u"b"_s, u"B Dictionary"_s, u"1"_s, pathB),
            makeInstalled(u"c"_s, u"C Dictionary"_s, u"1"_s, pathC),
        };
        Bench bench(manager, settings, installed, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;

        QCOMPARE(installedOrder(sheet), (QStringList{u"b"_s, u"a"_s, u"c"_s}));
    }

    void togglingSwitchWritesDisabledDictionaries()
    {
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        const QString path = dictDir.filePath(u"a/1/dict.sqlite"_s);
        writeDummyFile(path);

        Settings settings(iniPath(u"toggle"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(),
                                  QUrl(u"http://127.0.0.1:1/catalog.json"_s));
        const QList<DictionaryInfo> installed{makeInstalled(u"a"_s, u"A Dictionary"_s, u"1"_s, path)};
        Bench bench(manager, settings, installed, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;

        auto* toggle = sheet->findChild<tk::ui::Switch*>(u"dictSwitch_a"_s);
        QVERIFY(toggle != nullptr);
        QVERIFY(toggle->isChecked());
        toggle->click();
        QVERIFY(settings.disabledDictionaries().contains(u"a"_s));
        toggle->click();
        QVERIFY(!settings.disabledDictionaries().contains(u"a"_s));
    }

    void onFreeASecondDictionaryAsksAndSwaps()
    {
        // mocks/pro-prompts.html note 1: Omnidict Free searches one dictionary at a time; Use
        // ... instead switches the other one off in the same step.
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        const QString pathA = dictDir.filePath(u"a/1/dict.sqlite"_s);
        const QString pathB = dictDir.filePath(u"b/1/dict.sqlite"_s);
        writeDummyFile(pathA);
        writeDummyFile(pathB);
        Settings settings(iniPath(u"free"_s));
        settings.setDisabledDictionaries({u"b"_s});
        DictionaryManager manager(dictDir.path(), cacheDir.path(),
                                  QUrl(u"http://127.0.0.1:1/catalog.json"_s));
        const QList<DictionaryInfo> installed{makeInstalled(u"a"_s, u"Spanish - English"_s, u"1"_s, pathA),
                                              makeInstalled(u"b"_s, u"German - English"_s, u"1"_s, pathB)};
        Bench bench(manager, settings, installed, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;
        omnidict::tests::FakePro pro(omnidict::services::ProStatus::Tier::Free);
        sheet->setProStatus(&pro);

        // Cancel: nothing changes, the switch goes back and the sheet is there again.
        live<tk::ui::Switch>(sheet, u"dictSwitch_b"_s)->click();
        auto* prompt = qobject_cast<DictionaryProPrompt*>(openedSheet(&bench.window));
        QVERIFY(prompt != nullptr);
        QVERIFY(wordsOn(prompt).contains(u"Spanish - English"_s));
        prompt->cancelButton()->click();
        QTRY_COMPARE(openedSheet(&bench.window), sheet);
        QCOMPARE(settings.disabledDictionaries(), QStringList{u"b"_s});
        QVERIFY(!live<tk::ui::Switch>(sheet, u"dictSwitch_b"_s)->isChecked());

        // Use German - English instead: swapped, and the switches show it.
        live<tk::ui::Switch>(sheet, u"dictSwitch_b"_s)->click();
        prompt = qobject_cast<DictionaryProPrompt*>(openedSheet(&bench.window));
        QVERIFY(prompt != nullptr);
        auto* swap = prompt->findChild<QPushButton*>(u"promptSwap"_s);
        QVERIFY(swap != nullptr && swap->text().contains(u"German - English"_s));
        swap->click();
        QTRY_COMPARE(openedSheet(&bench.window), sheet);
        QCOMPARE(settings.disabledDictionaries(), QStringList{u"a"_s});
        QVERIFY(live<tk::ui::Switch>(sheet, u"dictSwitch_b"_s)->isChecked());
        QVERIFY(!live<tk::ui::Switch>(sheet, u"dictSwitch_a"_s)->isChecked());

        // A purchase that comes while it asks: what was asked for, beside the other.
        live<tk::ui::Switch>(sheet, u"dictSwitch_a"_s)->click();
        QVERIFY(qobject_cast<DictionaryProPrompt*>(openedSheet(&bench.window)) != nullptr);
        pro.set(omnidict::services::ProStatus::Tier::Pro);
        QTRY_COMPARE(openedSheet(&bench.window), sheet);
        QVERIFY(settings.disabledDictionaries().isEmpty());

        // With Pro (or the trial) nothing asks.
        live<tk::ui::Switch>(sheet, u"dictSwitch_a"_s)->click();
        QCOMPARE(settings.disabledDictionaries(), QStringList{u"a"_s});
        live<tk::ui::Switch>(sheet, u"dictSwitch_a"_s)->click();
        QCOMPARE(openedSheet(&bench.window), sheet);
        QVERIFY(settings.disabledDictionaries().isEmpty());
    }

    void movingRowWithAltDownWritesDictionaryOrder()
    {
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        const QString pathA = dictDir.filePath(u"a/1/dict.sqlite"_s);
        const QString pathB = dictDir.filePath(u"b/1/dict.sqlite"_s);
        writeDummyFile(pathA);
        writeDummyFile(pathB);

        Settings settings(iniPath(u"move"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(),
                                  QUrl(u"http://127.0.0.1:1/catalog.json"_s));
        const QList<DictionaryInfo> installed{
            makeInstalled(u"a"_s, u"A Dictionary"_s, u"1"_s, pathA),
            makeInstalled(u"b"_s, u"B Dictionary"_s, u"1"_s, pathB),
        };
        Bench bench(manager, settings, installed, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;

        QCOMPARE(installedOrder(sheet), (QStringList{u"a"_s, u"b"_s})); // by name
        auto* more = live<QToolButton>(sheet, u"moreButton_a"_s);
        QVERIFY(more != nullptr);
        more->setFocus();
        QTest::keyClick(more, Qt::Key_Down, Qt::AltModifier);
        QCOMPARE(settings.dictionaryOrder(), (QStringList{u"b"_s, u"a"_s}));
        QTRY_COMPARE(installedOrder(sheet), (QStringList{u"b"_s, u"a"_s}));
    }

    void draggingARowByItsGripMovesIt()
    {
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        const QString path = dictDir.filePath(u"x/1/dict.sqlite"_s);
        writeDummyFile(path);
        Settings settings(iniPath(u"drag"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(),
                                  QUrl(u"http://127.0.0.1:1/catalog.json"_s));
        Bench bench(manager, settings,
                    {makeInstalled(u"a"_s, u"A Dictionary"_s, u"1"_s, path),
                     makeInstalled(u"b"_s, u"B Dictionary"_s, u"1"_s, path),
                     makeInstalled(u"c"_s, u"C Dictionary"_s, u"1"_s, path)},
                    dictDir.path());
        DictionariesSheet* sheet = bench.sheet;
        QTRY_COMPARE(installedOrder(sheet), (QStringList{u"a"_s, u"b"_s, u"c"_s}));
        const auto gripOf = [sheet](const QString& id) {
            return live<tk::ui::ListRow>(sheet, u"installedRow_"_s + id)->gripHandle();
        };

        // Let go where it began: nothing is written, and the cursor is the window's own again.
        QWidget* grip = gripOf(u"a"_s);
        QTest::mousePress(grip, Qt::LeftButton);
        QTest::mouseMove(grip, grip->rect().center() + QPoint(0, 3));
        QTest::mouseRelease(grip, Qt::LeftButton);
        QVERIFY(settings.dictionaryOrder().isEmpty());
        QVERIFY(QApplication::overrideCursor() == nullptr);

        const int rowHeight = live<tk::ui::ListRow>(sheet, u"installedRow_a"_s)->height();
        QTest::mousePress(grip, Qt::LeftButton);
        const QPoint target = grip->mapToGlobal(grip->rect().center()) + QPoint(0, (rowHeight * 2) + 8);
        for (int step = 1; step <= 10; ++step) {
            const QPoint from = grip->mapToGlobal(grip->rect().center());
            QTest::mouseMove(grip, grip->mapFromGlobal(
                                       QPoint(from.x(), from.y() + ((target.y() - from.y()) * step / 10))));
        }
        QTest::mouseRelease(grip, Qt::LeftButton);
        QCOMPARE(settings.dictionaryOrder(), (QStringList{u"b"_s, u"c"_s, u"a"_s}));
        QVERIFY(QApplication::overrideCursor() == nullptr);
    }

    void newerCatalogVersionShowsUpdateOnInstalledRow()
    {
        TestHttpServer server;
        const QByteArray body = QByteArrayLiteral("odict body");
        server.addRoute(
            u"/catalog.json"_s,
            catalogJson(QJsonArray{manifest(u"a"_s, u"A Dictionary"_s, u"2026.10.1"_s, u"es"_s, u"en"_s,
                                            u"Wiktionary"_s, u"http://example.invalid/a"_s, body)}));

        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        const QString path = dictDir.filePath(u"a/2026.09.1/dict.sqlite"_s);
        writeDummyFile(path);

        Settings settings(iniPath(u"update"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(), server.urlFor(u"/catalog.json"_s));
        QSignalSpy catalogChanged(&manager, &DictionaryManager::catalogChanged);
        const QList<DictionaryInfo> installed{makeInstalled(u"a"_s, u"A Dictionary"_s, u"2026.09.1"_s, path)};
        Bench bench(manager, settings, installed, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;

        QVERIFY(catalogChanged.wait(5000));
        auto* update = sheet->findChild<QPushButton*>(u"installedUpdateButton_a"_s);
        QVERIFY(update != nullptr);
    }

    void checkForUpdatesReportsWhatItFound()
    {
        TestHttpServer server;
        const QByteArray body = QByteArrayLiteral("odict body");
        server.addRoute(u"/catalog.json"_s,
                        catalogJson(QJsonArray{
                            manifest(u"a"_s, u"A Dictionary"_s, u"2026.10.1"_s, u"es"_s, u"en"_s,
                                     u"Wiktionary"_s, u"http://example.invalid/a"_s, body),
                            manifest(u"b"_s, u"B Dictionary"_s, u"1"_s, u"es"_s, u"en"_s, u"Wiktionary"_s,
                                     u"http://example.invalid/b"_s, body),
                        }));
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        const QString pathA = dictDir.filePath(u"a/2026.09.1/dict.sqlite"_s);
        const QString pathB = dictDir.filePath(u"b/1/dict.sqlite"_s);
        writeDummyFile(pathA);
        writeDummyFile(pathB);
        Settings settings(iniPath(u"check"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(), server.urlFor(u"/catalog.json"_s));
        QSignalSpy catalogChanged(&manager, &DictionaryManager::catalogChanged);
        Bench bench(manager, settings,
                    {makeInstalled(u"a"_s, u"A Dictionary"_s, u"2026.09.1"_s, pathA),
                     makeInstalled(u"b"_s, u"B Dictionary"_s, u"1"_s, pathB)},
                    dictDir.path());
        DictionariesSheet* sheet = bench.sheet;
        QVERIFY(catalogChanged.wait(5000)); // the read on opening says nothing
        auto* check = sheet->findChild<QPushButton*>(u"checkUpdatesButton"_s);
        tk::ui::StatusLine* result = sheet->footLine();
        QVERIFY(check != nullptr && result != nullptr);
        QVERIFY(result->words()->text().isEmpty());

        check->click();
        QCOMPARE(check->text(), u"Checking..."_s);
        QVERIFY(catalogChanged.wait(5000));
        QCOMPARE(check->text(), u"Check for updates"_s);
        QVERIFY(!result->isHidden());
        QCOMPARE(result->words()->text(), u"1 update available"_s);

        // Up to date once "a" is at the catalogue's version.
        const QString newA = dictDir.filePath(u"a/2026.10.1/dict.sqlite"_s);
        writeDummyFile(newA);
        sheet->setInstalled({makeInstalled(u"a"_s, u"A Dictionary"_s, u"2026.10.1"_s, newA),
                             makeInstalled(u"b"_s, u"B Dictionary"_s, u"1"_s, pathB)});
        check->click();
        QVERIFY(catalogChanged.wait(5000));
        QCOMPARE(result->words()->text(), u"All dictionaries are up to date"_s);
    }

    void checkForUpdatesReportsAFailure()
    {
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        const QString path = dictDir.filePath(u"a/1/dict.sqlite"_s);
        writeDummyFile(path);
        Settings settings(iniPath(u"checkfail"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(),
                                  QUrl(u"http://127.0.0.1:1/catalog.json"_s));
        QSignalSpy failed(&manager, &DictionaryManager::catalogFailed);
        Bench bench(manager, settings, {makeInstalled(u"a"_s, u"A Dictionary"_s, u"1"_s, path)},
                    dictDir.path());
        DictionariesSheet* sheet = bench.sheet;
        QTRY_VERIFY(!failed.isEmpty()); // the read on opening
        auto* check = sheet->findChild<QPushButton*>(u"checkUpdatesButton"_s);
        check->click();
        QVERIFY(failed.wait(5000));
        QVERIFY(sheet->footLine()->words()->text().startsWith(u"Could not check. "_s));
        QCOMPARE(check->text(), u"Check for updates"_s);
    }

    void refreshReadsTheCatalogueAgain()
    {
        TestHttpServer server;
        const QByteArray body = QByteArrayLiteral("odict body");
        server.addRoute(
            u"/catalog.json"_s,
            catalogJson(QJsonArray{manifest(u"a"_s, u"A Dictionary"_s, u"2026.10.1"_s, u"es"_s, u"en"_s,
                                            u"Wiktionary"_s, u"http://example.invalid/a"_s, body)}));
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        Settings settings(iniPath(u"refresh"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(), server.urlFor(u"/catalog.json"_s));
        QSignalSpy catalogChanged(&manager, &DictionaryManager::catalogChanged);
        Bench bench(manager, settings, {}, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;
        QVERIFY(catalogChanged.wait(5000)); // the read on opening
        sheet->showTab(DictionariesSheet::Available);

        auto* refresh = sheet->findChild<QPushButton*>(u"refreshCatalogButton"_s);
        QVERIFY(refresh != nullptr && refresh->isVisible());
        QCOMPARE(sheet->footLine()->words()->text(), u"1 dictionary, updated just now"_s);
        refresh->click();
        QCOMPARE(refresh->text(), u"Refreshing..."_s);
        QVERIFY(catalogChanged.wait(5000));
        QCOMPARE(refresh->text(), u"Refresh"_s);
        QCOMPARE(catalogChanged.size(), 2);
    }

    void refreshWithTheSameCatalogueKeepsTheRows()
    {
        TestHttpServer server;
        const QByteArray body = QByteArrayLiteral("odict body");
        server.addRoute(
            u"/catalog.json"_s,
            catalogJson(QJsonArray{manifest(u"a"_s, u"A Dictionary"_s, u"2026.10.1"_s, u"es"_s, u"en"_s,
                                            u"Wiktionary"_s, u"http://example.invalid/a"_s, body)}));
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        Settings settings(iniPath(u"samecatalog"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(), server.urlFor(u"/catalog.json"_s));
        QSignalSpy catalogChanged(&manager, &DictionaryManager::catalogChanged);
        Bench bench(manager, settings, {}, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;
        sheet->showTab(DictionariesSheet::Available);
        QVERIFY(catalogChanged.wait(5000)); // the read on opening
        auto* row = sheet->findChild<QWidget*>(u"availableRow_a"_s);
        QVERIFY(row != nullptr);

        sheet->findChild<QPushButton*>(u"refreshCatalogButton"_s)->click();
        QVERIFY(catalogChanged.wait(5000));
        QTest::qWait(50); // a rebuild would delete the row on the next pass
        QCOMPARE(sheet->findChild<QWidget*>(u"availableRow_a"_s), row);
        QVERIFY(sheet->footLine()->words()->text().contains(u"just now"_s));
    }

    void longCatalogueIsBuiltInBatches()
    {
        TestHttpServer server;
        const QByteArray body = QByteArrayLiteral("odict body");
        constexpr int kCount = 150;
        QJsonArray entries;
        for (int i = 0; i < kCount; ++i) {
            const QString id = u"d%1"_s.arg(i, 3, 10, QLatin1Char('0'));
            entries.append(manifest(id, u"Dictionary %1"_s.arg(id), u"1"_s, u"en"_s, u"en"_s, u"Test"_s,
                                    u"http://example.invalid/"_s + id, body));
        }
        server.addRoute(u"/catalog.json"_s, catalogJson(entries));
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        Settings settings(iniPath(u"batches"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(), server.urlFor(u"/catalog.json"_s));
        QSignalSpy catalogChanged(&manager, &DictionaryManager::catalogChanged);
        Bench bench(manager, settings, {}, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;
        sheet->showTab(DictionariesSheet::Available);
        QVERIFY(catalogChanged.wait(5000));

        const auto rows = [&sheet] {
            return sheet->findChildren<QWidget*>(QRegularExpression(u"^availableRow_"_s));
        };
        QVERIFY(!rows().isEmpty()); // the first screenful at once
        QTRY_COMPARE(rows().size(), kCount);
        const QList<QWidget*> built = rows();
        for (int i = 0; i < kCount; ++i) {
            QCOMPARE(built.at(i)->objectName(), u"availableRow_d%1"_s.arg(i, 3, 10, QLatin1Char('0')));
        }

        // A filter typed while batches are pending replaces them.
        sheet->findChild<QLineEdit*>(u"availableFilter"_s)->setText(u"d14"_s);
        QTRY_COMPARE(rows().size(), 10);
        QTest::qWait(50);
        QCOMPARE(rows().size(), 10);
    }

    void availableTabLanguageFilterHidesRows()
    {
        TestHttpServer server;
        const QByteArray body = QByteArrayLiteral("odict body");
        server.addRoute(u"/catalog.json"_s,
                        catalogJson(QJsonArray{
                            manifest(u"fr-en"_s, u"French - English"_s, u"1"_s, u"fr"_s, u"en"_s,
                                     u"Wiktionary"_s, u"http://example.invalid/fr"_s, body),
                            manifest(u"de-en"_s, u"German - English"_s, u"1"_s, u"de"_s, u"en"_s,
                                     u"Wiktionary"_s, u"http://example.invalid/de"_s, body),
                        }));

        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        Settings settings(iniPath(u"filter"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(), server.urlFor(u"/catalog.json"_s));
        QSignalSpy catalogChanged(&manager, &DictionaryManager::catalogChanged);
        Bench bench(manager, settings, {}, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;
        sheet->showTab(DictionariesSheet::Available);

        QVERIFY(catalogChanged.wait(5000));
        QVERIFY(sheet->findChild<QWidget*>(u"availableRow_fr-en"_s) != nullptr);
        QVERIFY(sheet->findChild<QWidget*>(u"availableRow_de-en"_s) != nullptr);

        auto* fromCombo = sheet->findChild<QComboBox*>(u"fromLanguage"_s);
        QVERIFY(fromCombo != nullptr);
        const int frIndex = fromCombo->findData(u"fr"_s);
        QVERIFY(frIndex >= 0);
        fromCombo->setCurrentIndex(frIndex);

        QVERIFY(sheet->findChild<QWidget*>(u"availableRow_fr-en"_s) != nullptr);
        QTRY_VERIFY(sheet->findChild<QWidget*>(u"availableRow_de-en"_s) == nullptr);

        // English names, as in the dictionary names: "English", not "American English".
        auto* toCombo = sheet->findChild<QComboBox*>(u"toLanguage"_s);
        QVERIFY(toCombo != nullptr);
        QCOMPARE(toCombo->itemText(toCombo->findData(u"en"_s)), u"English"_s);
        QCOMPARE(toCombo->maxVisibleItems(), 12);
    }

    void availableTabCountsFiltersByProviderAndShowsEntries()
    {
        TestHttpServer server;
        const QByteArray body = QByteArrayLiteral("odict body");
        server.addRoute(
            u"/catalog.json"_s,
            catalogJson(QJsonArray{
                manifest(u"wikt-en"_s, u"English"_s, u"1"_s, u"en"_s, u"en"_s, u"Wiktionary contributors"_s,
                         u"http://example.invalid/en"_s, body, 0, u"kaikki"_s, 857931),
                manifest(u"wikt-fr-en"_s, u"French - English"_s, u"1"_s, u"fr"_s, u"en"_s,
                         u"Wiktionary contributors"_s, u"http://example.invalid/fr"_s, body, 0, u"kaikki"_s),
                manifest(u"freedict-de-en"_s, u"German-English (FreeDict)"_s, u"1"_s, u"de"_s, u"en"_s,
                         u"Frank Richter"_s, u"http://example.invalid/de"_s, body, 0, u"freedict"_s),
            }));
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        Settings settings(iniPath(u"provider"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(), server.urlFor(u"/catalog.json"_s));
        QSignalSpy catalogChanged(&manager, &DictionaryManager::catalogChanged);
        Bench bench(manager, settings, {}, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;
        QVERIFY(catalogChanged.wait(5000));

        // Rows are built only when the Available tab shows; its count is there before.
        QVERIFY(sheet->findChild<QWidget*>(u"availableRow_wikt-en"_s) == nullptr);
        sheet->showTab(DictionariesSheet::Available);
        QVERIFY(sheet->findChild<QWidget*>(u"availableRow_wikt-en"_s) != nullptr);

        // Typing in the name filter rebuilds once the typing pauses, not per keystroke.
        auto* filter = sheet->findChild<QLineEdit*>(u"availableFilter"_s);
        QTest::keyClicks(filter, u"Germ"_s);
        QVERIFY(sheet->findChild<QWidget*>(u"availableRow_wikt-en"_s) != nullptr); // not yet
        QTRY_VERIFY(sheet->findChild<QWidget*>(u"availableRow_wikt-en"_s) == nullptr);
        QVERIFY(sheet->findChild<QWidget*>(u"availableRow_freedict-de-en"_s) != nullptr);
        filter->clear();
        QTRY_VERIFY(sheet->findChild<QWidget*>(u"availableRow_wikt-en"_s) != nullptr);

        auto* entries = sheet->findChild<QLabel*>(u"entryCount_wikt-en"_s);
        QVERIFY(entries != nullptr);
        QCOMPARE(entries->text(), u"%1 entries"_s.arg(QLocale().toString(857931)));

        auto* provider = sheet->findChild<QComboBox*>(u"provider"_s);
        QVERIFY(provider != nullptr);
        QCOMPARE(provider->count(), 3); // Any, FreeDict (1), Wiktionary (2)
        QCOMPARE(provider->itemText(2), u"Wiktionary (2)"_s);
        provider->setCurrentIndex(provider->findData(u"FreeDict"_s));
        QVERIFY(sheet->findChild<QWidget*>(u"availableRow_freedict-de-en"_s) != nullptr);
        QTRY_VERIFY(sheet->findChild<QWidget*>(u"availableRow_wikt-en"_s) == nullptr);
        const QLabel* footer = sheet->footLine()->words();
        QVERIFY(footer->text().startsWith(u"1 of 3 dictionaries"_s));
        provider->setCurrentIndex(0);
        QVERIFY(footer->text().startsWith(u"3 dictionaries"_s));

        // Nothing fits: it says so, with the way back.
        filter->setText(u"zzz"_s);
        auto* state = sheet->findChild<QWidget*>(u"availableState"_s);
        QTRY_VERIFY(state->isVisible());
        auto* clear = sheet->findChild<QPushButton*>(u"clearFilters"_s);
        QVERIFY(clear != nullptr);
        clear->click();
        QTRY_VERIFY(sheet->findChild<QWidget*>(u"availableRow_wikt-en"_s) != nullptr);
    }

    void emptyInstalledTabLeadsToTheCatalogue()
    {
        TestHttpServer server;
        const QByteArray body = QByteArrayLiteral("odict body");
        server.addRoute(
            u"/catalog.json"_s,
            catalogJson(QJsonArray{manifest(u"a"_s, u"A Dictionary"_s, u"1"_s, u"es"_s, u"en"_s,
                                            u"Wiktionary"_s, u"http://example.invalid/a"_s, body),
                                   manifest(u"b"_s, u"B Dictionary"_s, u"1"_s, u"de"_s, u"en"_s,
                                            u"Wiktionary"_s, u"http://example.invalid/b"_s, body)}));
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        Settings settings(iniPath(u"empty"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(), server.urlFor(u"/catalog.json"_s));
        QSignalSpy catalogChanged(&manager, &DictionaryManager::catalogChanged);
        Bench bench(manager, settings, {}, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;
        QVERIFY(catalogChanged.wait(5000));

        auto* tabs = sheet->findChild<tk::ui::Tabs*>(u"dictionariesTabs"_s);
        QCOMPARE(tabs->current(), 0);
        auto* empty = sheet->findChild<QWidget*>(u"installedEmpty"_s);
        QVERIFY(empty != nullptr && empty->isVisible());
        QVERIFY(wordsOn(empty).contains(u"Choose from 2 free dictionaries."_s));
        auto* browse = live<QPushButton>(sheet, u"browseDictionaries"_s);
        QVERIFY(browse != nullptr);
        browse->click();
        QCOMPARE(tabs->current(), 1);
    }

    void unknownLanguageCodesUseTheCatalogueName()
    {
        TestHttpServer server;
        const QByteArray body = QByteArrayLiteral("odict body");
        QJsonObject oldEnglish =
            manifest(u"wikt-ang-en"_s, u"Old English-English (Wiktionary)"_s, u"1"_s, u"ang"_s, u"en"_s,
                     u"Wiktionary"_s, u"http://example.invalid/ang"_s, body);
        oldEnglish.insert(u"source_lang_name"_s, u"Old English"_s);
        oldEnglish.insert(u"target_lang_name"_s, u"English"_s);
        const QJsonObject noName = manifest(u"wikt-xx-en"_s, u"Unnamed"_s, u"1"_s, u"qqq"_s, u"en"_s,
                                            u"Wiktionary"_s, u"http://example.invalid/qqq"_s, body);
        server.addRoute(u"/catalog.json"_s, catalogJson(QJsonArray{oldEnglish, noName}));
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        Settings settings(iniPath(u"names"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(), server.urlFor(u"/catalog.json"_s));
        QSignalSpy catalogChanged(&manager, &DictionaryManager::catalogChanged);
        Bench bench(manager, settings, {}, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;
        QVERIFY(catalogChanged.wait(5000));

        auto* from = sheet->findChild<QComboBox*>(u"fromLanguage"_s);
        QCOMPARE(from->itemText(from->findData(u"ang"_s)), u"Old English"_s);
        QCOMPARE(from->itemText(from->findData(u"qqq"_s)), u"Qqq"_s); // no name anywhere: the code
    }

    void downloadingKeepsTheListInPlace()
    {
        // Forty rows; the reader scrolls to the last and downloads it. The list must
        // stay where it is and the other rows must not be rebuilt.
        QFile fixture(QString::fromUtf8(OMNIDICT_FIXTURE_BUNDLE));
        QVERIFY(fixture.open(QIODevice::ReadOnly));
        const QByteArray raw = fixture.readAll();
        const QByteArray compressed = zstdCompress(raw);
        TestHttpServer server;
        server.addRoute(u"/last.odict"_s, compressed);
        QJsonArray entries;
        for (int i = 0; i < 40; ++i) {
            const QString id = u"d%1"_s.arg(i, 2, 10, QLatin1Char('0'));
            entries.append(manifest(id, u"Dictionary %1"_s.arg(id), u"1"_s, u"en"_s, u"en"_s, u"Test"_s,
                                    server.urlFor(u"/last.odict"_s).toString(), compressed, raw.size()));
        }
        server.addRoute(u"/catalog.json"_s, catalogJson(entries));
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        Settings settings(iniPath(u"inplace"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(), server.urlFor(u"/catalog.json"_s));
        QSignalSpy catalogChanged(&manager, &DictionaryManager::catalogChanged);
        Bench bench(manager, settings, {}, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;
        sheet->showTab(DictionariesSheet::Available);
        QVERIFY(catalogChanged.wait(5000));
        QCoreApplication::processEvents();

        auto* scroll = sheet->findChild<QScrollArea*>(u"availableList"_s);
        QVERIFY(scroll != nullptr);
        // Rows past the first screenful are built in batches after the sheet shows.
        QTRY_VERIFY(sheet->findChild<QPushButton*>(u"downloadButton_d39"_s) != nullptr);
        QTRY_VERIFY(scroll->verticalScrollBar()->maximum() > 0); // rows laid out
        scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
        const int position = scroll->verticalScrollBar()->value();
        QVERIFY(position > 0);
        auto* firstRow = sheet->findChild<QWidget*>(u"availableRow_d00"_s);
        QVERIFY(firstRow != nullptr);

        QSignalSpy downloadChanged(&manager, &DictionaryManager::downloadChanged);
        sheet->findChild<QPushButton*>(u"downloadButton_d39"_s)->click();
        QVERIFY(downloadChanged.wait(5000));
        QTest::qWait(50); // a rebuild would restore the position on the next pass
        QCOMPARE(scroll->verticalScrollBar()->value(), position);
        QCOMPARE(sheet->findChild<QWidget*>(u"availableRow_d00"_s), firstRow); // not rebuilt
    }

    void clickingDownloadEndsWithInstalledState()
    {
        QFile fixture(QString::fromUtf8(OMNIDICT_FIXTURE_BUNDLE));
        QVERIFY2(fixture.exists(), "fixture bundle missing: run `make fixture` at the repository root first");
        QVERIFY(fixture.open(QIODevice::ReadOnly));
        const QByteArray raw = fixture.readAll();
        const QByteArray compressed = zstdCompress(raw);
        QVERIFY(!compressed.isEmpty());

        TestHttpServer server;
        server.addRoute(u"/sample-en.odict"_s, compressed);
        server.addRoute(
            u"/catalog.json"_s,
            catalogJson(QJsonArray{
                manifest(u"sample-en"_s, u"Sample English"_s, u"2026.09.1"_s, u"en"_s, u"en"_s, u"Sample"_s,
                         server.urlFor(u"/sample-en.odict"_s).toString(), compressed, raw.size())}));

        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        Settings settings(iniPath(u"download"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(), server.urlFor(u"/catalog.json"_s));
        QSignalSpy catalogChanged(&manager, &DictionaryManager::catalogChanged);
        Bench bench(manager, settings, {}, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;
        sheet->showTab(DictionariesSheet::Available);
        QVERIFY(catalogChanged.wait(5000));

        auto* download = sheet->findChild<QPushButton*>(u"downloadButton_sample-en"_s);
        QVERIFY(download != nullptr);
        QSignalSpy downloadChanged(&manager, &DictionaryManager::downloadChanged);
        QSignalSpy installedSpy(&manager, &DictionaryManager::installed);
        download->click();
        QVERIFY(!downloadChanged.isEmpty() || downloadChanged.wait(5000));
        QVERIFY(installedSpy.wait(10000));

        QTRY_VERIFY(live<QPushButton>(sheet, u"downloadButton_sample-en"_s) == nullptr);
        QTRY_VERIFY(
            wordsOn(sheet->findChild<QWidget*>(u"availableRow_sample-en"_s)).contains(u"Installed"_s));
    }

    void aDownloadShowsHowFarItIsAndCanBeCancelled()
    {
        TestHttpServer server;
        const QByteArray body(qsizetype{4} * 1024 * 1024, 'x');
        server.addStallingRoute(u"/big.odict"_s, body);
        server.addRoute(
            u"/catalog.json"_s,
            catalogJson(QJsonArray{manifest(u"big"_s, u"Big"_s, u"1"_s, u"en"_s, u"en"_s, u"Test"_s,
                                            server.urlFor(u"/big.odict"_s).toString(), body)}));
        QTemporaryDir dictDir;
        QTemporaryDir cacheDir;
        Settings settings(iniPath(u"cancel"_s));
        DictionaryManager manager(dictDir.path(), cacheDir.path(), server.urlFor(u"/catalog.json"_s));
        QSignalSpy catalogChanged(&manager, &DictionaryManager::catalogChanged);
        Bench bench(manager, settings, {}, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;
        sheet->showTab(DictionariesSheet::Available);
        QVERIFY(catalogChanged.wait(5000));
        QTRY_VERIFY(live<QPushButton>(sheet, u"downloadButton_big"_s) != nullptr);
        live<QPushButton>(sheet, u"downloadButton_big"_s)->click();
        auto* row = sheet->findChild<QWidget*>(u"availableRow_big"_s);
        QTRY_VERIFY(wordsOn(row).contains(u"2.1 of 4.2 MB"_s));
        QVERIFY(live<QPushButton>(sheet, u"downloadButton_big"_s) == nullptr);
        auto* cancel = live<QToolButton>(sheet, u"cancelButton_big"_s);
        QVERIFY(cancel != nullptr);
        cancel->click();
        QTRY_VERIFY(live<QPushButton>(sheet, u"downloadButton_big"_s) != nullptr);
        QVERIFY(live<QToolButton>(sheet, u"cancelButton_big"_s) == nullptr);
    }

    void removingAsksFirst()
    {
        QTemporaryDir dictDir;
        const QString path = dictDir.filePath(u"a/1/dict.sqlite"_s);
        writeDummyFile(path);
        Settings settings(iniPath(u"confirm"_s));
        DictionaryManager manager(dictDir.path(), dictDir.path(), QUrl(u"http://127.0.0.1:1/catalog.json"_s));
        const QList<DictionaryInfo> installed{makeInstalled(u"a"_s, u"A Dictionary"_s, u"1"_s, path)};
        Bench bench(manager, settings, installed, dictDir.path());
        DictionariesSheet* sheet = bench.sheet;

        auto* menu = live<QToolButton>(sheet, u"moreButton_a"_s)->findChild<QMenu*>(u"moreMenu_a"_s);
        QVERIFY(menu != nullptr);
        menu->findChild<QAction*>(u"removeAction_a"_s)->trigger();
        tk::ui::Sheet* confirm = openedSheet(&bench.window);
        QVERIFY(confirm != nullptr && confirm->objectName() == u"confirmRemoveSheet"_s);
        QVERIFY(wordsOn(confirm).contains(u"are kept"_s));
        confirm->cancelButton()->click();
        QTRY_COMPARE(openedSheet(&bench.window), sheet);
        QVERIFY(QFile::exists(path));

        QSignalSpy removed(&manager, &DictionaryManager::removed);
        menu->findChild<QAction*>(u"removeAction_a"_s)->trigger();
        confirm = openedSheet(&bench.window);
        QVERIFY(confirm != nullptr);
        confirm->primaryButton()->click();
        QTRY_COMPARE(removed.size(), 1);
        QTRY_COMPARE(openedSheet(&bench.window), sheet);
    }

    void removeAbsentForDictionaryOutsideRoot()
    {
        QTemporaryDir dictDir;   // dictionariesRoot
        QTemporaryDir elsewhere; // simulates a --bundles directory
        const QString path = elsewhere.filePath(u"a/1/dict.sqlite"_s);
        writeDummyFile(path);

        Settings settings(iniPath(u"outside"_s));
        DictionaryManager manager(dictDir.path(), dictDir.path(), QUrl(u"http://127.0.0.1:1/catalog.json"_s));
        const QList<DictionaryInfo> installed{makeInstalled(u"a"_s, u"A Dictionary"_s, u"1"_s, path)};
        Bench bench(manager, settings, installed, dictDir.path());

        auto* menu = bench.window.findChild<QMenu*>(u"moreMenu_a"_s);
        QVERIFY(menu != nullptr);
        QVERIFY(menu->findChild<QAction*>(u"removeAction_a"_s) == nullptr);
        QVERIFY(!menu->actions().isEmpty()); // "Show in folder..." is still offered
    }
};

QTEST_MAIN(TestDictionariesSheet)
#include "tst_dictionaries_sheet.moc"
