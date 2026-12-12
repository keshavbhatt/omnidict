// SPDX-License-Identifier: MIT
#include "tk/ui/testing.h"
#include "tk/ui/ui.h"

#include <QImage>
#include <QPixmap>
#include <QApplication>
#include <QComboBox>
#include <QDragEnterEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QScreen>
#include <QSignalSpy>
#include <QTest>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

using namespace Qt::StringLiterals;
using namespace tk::ui;

Q_DECLARE_METATYPE(const QMimeData*)

// The sheets every app shares, and the window as a drop target.
class SharedTest : public QObject
{
    Q_OBJECT

private:
    QWidget* m_window = nullptr;

    static bool scrolls(const Sheet* sheet)
    {
        const auto areas = sheet->findChildren<QScrollArea*>();
        return std::any_of(areas.begin(), areas.end(), [](const QScrollArea* area) {
            return area->isVisibleTo(area->window()) && area->verticalScrollBar()->maximum() > 0;
        });
    }

    static QPushButton* named(const QWidget* in, const QString& text)
    {
        const auto all = in->findChildren<QPushButton*>();
        for (QPushButton* b : all) {
            if (b->text() == text) {
                return b;
            }
        }
        return nullptr;
    }

    static SettingsSheet* settings()
    {
        auto* sheet = new SettingsSheet;
        SettingsPage* general = sheet->addPage(u"settings"_s, u"General"_s);
        SettingsSection* start = general->addSection(u"Start"_s);
        start->addSwitch(u"Start with the computer"_s);
        start->addSwitch(u"Keep running in the tray when the window is closed"_s,
                         u"Reminders still arrive, and the window comes back from the tray icon."_s);
        SettingsSection* region = general->addSection(u"Language and region"_s);
        region->addFields({Field::combo(u"Language"_s, {u"English"_s}), Field::combo(u"Dates"_s, {u"12 Dec 2026"_s})});
        SettingsPage* backup = sheet->addPage(u"save"_s, u"Backup"_s);
        backup->addSection(u"Copies"_s)->addSwitch(u"Back up every night"_s);
        return sheet;
    }

private Q_SLOTS:
    void initTestCase()
    {
        Config config;
        config.appName = u"Shared"_s;
        init(*qApp, config);
        setTheme(Theme::Light);
        setAnimationsOff(true);
        qRegisterMetaType<const QMimeData*>("const QMimeData*");
        m_window = new QWidget;
        m_window->resize(scaled(1024), scaled(640));
        m_window->show();
        QVERIFY(QTest::qWaitForWindowExposed(m_window));
    }

    void settingsKeepsItsPageNamesInANarrowWindow()
    {
        QWidget window;
        window.resize(600, 560);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* sheet = new SettingsSheet;
        sheet->addPage(u"settings"_s, u"General"_s);
        sheet->addPage(u"search"_s, u"Quick lookup"_s);
        sheet->addAppearancePage();
        sheet->open(&window);
        for (int page = 0; page < 3; ++page) {
            sheet->setCurrentPage(page);
            QTest::qWait(50);
            const auto rows = sheet->findChildren<ListRow*>();
            QVERIFY(!rows.isEmpty());
            for (const ListRow* row : rows) {
                const ElidedLabel* name = row->titleLabel();
                QVERIFY2(name->width() >= name->fontMetrics().horizontalAdvance(row->title()), qPrintable(row->title()));
            }
        }
    }

    void cleanupTestCase() { delete m_window; }

    // A sheet opened right after another closed, before the closed one is deleted, opens; a
    // sheet deleted while open takes its dimming with it; a window closed over an open sheet
    // goes quietly.
    void sheetsComeAndGoInAnyOrder()
    {
        auto* first = new Sheet(u"First"_s);
        bool firstGone = false;
        connect(first, &QObject::destroyed, this, [&firstGone] { firstGone = true; });
        first->setCloseFoot();
        first->open(m_window);
        first->finish(false);
        auto* second = new Sheet(u"Second"_s);
        second->setCloseFoot();
        second->open(m_window);
        QVERIFY(second->isOpen());
        QTRY_VERIFY(firstGone);
        QVERIFY(second->isOpen());

        delete second;
        QTRY_COMPARE(m_window->findChildren<QWidget*>(u"sheetScrim"_s).size(), 0);
        QCOMPARE(testing::allFaults(m_window), QStringList());

        auto* window = new QWidget;
        window->resize(800, 600);
        window->show();
        auto* third = new Sheet(u"Third"_s);
        bool thirdGone = false;
        connect(third, &QObject::destroyed, this, [&thirdGone] { thirdGone = true; });
        third->setCloseFoot();
        third->open(window);
        delete window;
        QVERIFY(thirdGone);
        m_window->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(m_window));
    }

    // A question asked from inside a sheet takes its place, and Cancel gives the sheet back as
    // it was, with what was typed in it.
    void aQuestionStandsInForItsSheet()
    {
        auto* form = new Sheet(u"New customer"_s);
        Field* name = Field::line(u"Name or company"_s, {}, form);
        form->body()->addWidget(name);
        form->setFoot(u"Add customer"_s);
        form->open(m_window);
        name->lineEdit()->setText(u"Brightside Bakery"_s);

        auto* question = new Sheet(u"Add a second Brightside Bakery?"_s);
        const FootButtons ask = question->setFoot(u"Add another"_s);
        connect(ask.primary, &QPushButton::clicked, question, [question] { question->finish(true); });
        question->openOver(form);
        QVERIFY(question->isOpen());
        QCOMPARE(question->under(), form);
        QVERIFY(form->isOpen());
        QVERIFY(!form->isVisible());
        QCOMPARE(m_window->findChildren<QWidget*>(u"sheetScrim"_s).size(), 1);
        QCOMPARE(testing::allFaults(m_window), QStringList());

        question->finish(false);
        QVERIFY(form->isOpen());
        QTRY_VERIFY(form->isVisible());
        QCOMPARE(name->lineEdit()->text(), u"Brightside Bakery"_s);
        QCOMPARE(m_window->findChildren<QWidget*>(u"sheetScrim"_s).size(), 1);

        // A plain open() still closes the sheet that is open.
        auto* other = new Sheet(u"Other"_s);
        other->setCloseFoot();
        other->open(m_window);
        QVERIFY(!form->isOpen());
        other->finish(false);
        QTRY_COMPARE(m_window->findChildren<QWidget*>(u"sheetScrim"_s).size(), 0);
    }

    // A question deleted while it stands in gives its sheet back; focus returns to the control
    // that asked; an unrelated sheet opened meanwhile closes both, leaving one sheet.
    void aStandInLeavesNothingBehind()
    {
        auto* form = new Sheet(u"New customer"_s);
        Field* name = Field::line(u"Name or company"_s, {}, form);
        form->body()->addWidget(name);
        form->setFoot(u"Add customer"_s);
        form->open(m_window);
        name->lineEdit()->setFocus();
        QTRY_VERIFY(name->lineEdit()->hasFocus());

        auto* question = new Sheet(u"Add a second one?"_s);
        question->setFoot(u"Add another"_s);
        question->openOver(form);
        delete question;
        QVERIFY(form->isOpen());
        QTRY_VERIFY(form->isVisible());
        QCOMPARE(m_window->findChildren<QWidget*>(u"sheetScrim"_s).size(), 1);
        QCOMPARE(m_window->findChildren<QWidget*>(u"sheetScrimAside"_s).size(), 0);

        name->lineEdit()->setFocus();
        QTRY_VERIFY(name->lineEdit()->hasFocus());
        auto* again = new Sheet(u"Add a second one?"_s);
        again->setFoot(u"Add another"_s);
        again->openOver(form);
        again->finish(false);
        QTRY_VERIFY(name->lineEdit()->hasFocus());

        auto* asking = new Sheet(u"Add a second one?"_s);
        asking->setFoot(u"Add another"_s);
        asking->openOver(form);
        auto* other = new Sheet(u"Other"_s);
        other->setCloseFoot();
        other->open(m_window);
        QVERIFY(!asking->isOpen());
        QVERIFY(!form->isOpen());
        QTRY_COMPARE(m_window->findChildren<QWidget*>(u"sheetScrim"_s).size(), 1);
        QCOMPARE(m_window->findChildren<QWidget*>(u"sheetScrimAside"_s).size(), 0);
        other->finish(false);
        QTRY_COMPARE(m_window->findChildren<QWidget*>(u"sheetScrim"_s).size(), 0);
    }

    // In dark the Pro mark on a chosen segment is drawn like its label, in text: the muted word it
    // has elsewhere nearly vanished on the lifted piece.
    void aProMarkOnAChosenSegmentIsDrawnInText()
    {
        setTheme(Theme::Dark);
        QWidget holder;
        auto* box = new SegmentBox({u"Fast"_s, QString()}, 1, nullptr, &holder, SegmentFit::Content);
        setProMark(box->segment(1), true);
        box->adjustSize();
        holder.resize(box->size());
        holder.show();
        QVERIFY(QTest::qWaitForWindowExposed(&holder));
        const QImage image = box->grab().toImage();
        const QRect mark = box->segment(1)->geometry();
        const QColor piece = image.pixelColor(mark.left() + 3, mark.top() + 3);
        double best = 0;
        for (int y = mark.top(); y <= mark.bottom(); ++y) {
            for (int x = mark.left(); x <= mark.right(); ++x) {
                best = std::max(best, contrast(image.pixelColor(x, y), piece));
            }
        }
        holder.close();
        setTheme(Theme::Light);
        m_window->activateWindow();
        QVERIFY(QTest::qWaitForWindowActive(m_window));
        QVERIFY2(best >= 4.5, qPrintable(u"the word reaches %1:1 on the chosen piece"_s.arg(best, 0, 'f', 2)));
    }

    // A row's progress words change in place: the label stays, so nothing under it jumps.
    void aRowsProgressKeepsItsLabel()
    {
        ListRow row(u"Fast"_s);
        row.setNote(u"Quick drafts and clear speech"_s, State::Note, true);
        row.setBusy(u"Downloading, 1 MB of 148 MB"_s);
        const QLabel* label = row.noteLabel();
        QVERIFY(label != nullptr);
        row.setBusy(u"Downloading, 2 MB of 148 MB"_s);
        QCOMPARE(row.noteLabel(), label);
        QCOMPARE(label->text(), u"Downloading, 2 MB of 148 MB"_s);
        row.setBusy({});
        QVERIFY(row.noteLabel() != nullptr);
        QCOMPARE(row.noteLabel()->text(), u"Quick drafts and clear speech"_s);
        QVERIFY(row.noteLabel()->wordWrap());
    }

    // Rows that only show something sit in line with their section's words, with no fill
    // under the pointer.
    void aFlushRowLinesUpWithItsSection()
    {
        auto* sheet = new SettingsSheet;
        SettingsSection* section = sheet->addPage(u"keyboard"_s, u"Shortcuts"_s)->addSection(u"Everywhere"_s);
        auto* row = new ListRow(u"New invoice"_s);
        row->setFlush(true);
        section->addRow(row, u"New invoice"_s);
        sheet->open(m_window);
        QTRY_VERIFY(row->isVisible());
        const QLabel* label = nullptr;
        for (const QLabel* l : section->findChildren<QLabel*>()) {
            if (l->text() == u"Everywhere"_s) {
                label = l;
            }
        }
        QVERIFY(label != nullptr);
        QCOMPARE(row->titleLabel()->mapTo(sheet, QPoint()).x(), label->mapTo(sheet, QPoint()).x());
        QCOMPARE(testing::allFaults(m_window), QStringList());
        sheet->finish(false);
    }

    // An app with a tall page asks for taller pages: the sheet grows by as much, on every page.
    void settingsPagesCanBeTaller()
    {
        SettingsSheet* usual = settings();
        usual->open(m_window);
        QTRY_VERIFY(usual->height() > 0);
        const int before = usual->height();
        usual->finish(false);
        SettingsSheet* tall = settings();
        tall->setPagesHeightPx(392);
        tall->open(m_window);
        QTRY_COMPARE(tall->height(), before + scaled(392) - scaled(346));
        QCOMPARE(testing::allFaults(m_window), QStringList());
        tall->finish(false);
    }

    // In a low window the pages get shorter, so there is one scroll bar and not one inside another.
    void settingsPagesGiveWayInALowWindow()
    {
        const QSize usual = m_window->size();
        SettingsSheet* sheet = settings();
        sheet->setPagesHeightPx(700);
        m_window->resize(usual.width(), scaled(560));
        sheet->open(m_window);
        QTRY_VERIFY(sheet->height() > 0 && sheet->height() <= m_window->height());
        QTRY_VERIFY2(!scrolls(sheet), "the pages must give way, not the sheet");
        m_window->resize(usual.width(), scaled(1000));
        QTRY_VERIFY(sheet->height() > scaled(700));
        sheet->finish(false);
        m_window->resize(usual);
    }

    void settingsFitsAndSaysChangesAreSaved()
    {
        SettingsSheet* sheet = settings();
        sheet->open(m_window);
        QTRY_COMPARE(sheet->width(), scaled(720));
        QTRY_VERIFY2(!scrolls(sheet), "a short page must not scroll");
        QTRY_VERIFY(named(sheet, u"Close"_s) != nullptr);
        QTRY_VERIFY(named(sheet, u"Cancel"_s) == nullptr);
        const auto* line = sheet->findChild<StatusLine*>(u"footLine"_s);
        QVERIFY(line != nullptr);
        QCOMPARE(line->text(), u"Changes are saved as you make them."_s);
        QCOMPARE(testing::allFaults(m_window), QStringList());
        sheet->finish(false);
    }

    // The Appearance page changes the size at once, in the open sheet, and hands the choice
    // to the app to store.
    void appearanceSetsTheSizeOfTextAndControlsAtOnce()
    {
        QList<qreal> stored;
        QList<Theme> storedThemes;
        Config hooked = config();
        hooked.storeTextSize = [&stored](qreal size) { stored << size; };
        hooked.storeTheme = [&storedThemes](Theme theme) { storedThemes << theme; };
        setConfig(hooked);

        SettingsSheet* sheet = settings();
        sheet->addAppearancePage();
        sheet->open(m_window);
        sheet->setCurrentPage(sheet->pageCount() - 1);
        const auto boxes = sheet->findChildren<SegmentBox*>();
        QCOMPARE(boxes.size(), 2);
        SegmentBox* themes = boxes.at(0);
        SegmentBox* sizes = boxes.at(1);
        QCOMPARE(themes->accessibleName(), u"Theme"_s);
        QCOMPARE(sizes->accessibleName(), u"Size of text and controls"_s);
        QCOMPARE(sizes->accessibleDescription(), u"Makes everything in the app larger. 100% follows the desktop."_s);
        QCOMPARE(sizes->segment(0)->text(), u"100%"_s);
        QCOMPARE(sizes->segment(3)->text(), u"150%"_s);
        QCOMPARE(sizes->current(), 0);
        const qreal before = textScale();
        const int width = sheet->width();

        sizes->segment(2)->click();
        QTRY_COMPARE(textSize(), 1.25);
        QTRY_VERIFY(qAbs(textScale() - (before * 1.25)) < 0.0001);
        QTRY_COMPARE(stored, QList<qreal>({1.25}));
        QTRY_COMPARE(sheet->width(), std::min(scaled(720), m_window->width() - (2 * pad::page())));
        QTRY_VERIFY(sheet->width() > width);
        QTRY_VERIFY2(testing::allFaults(m_window).isEmpty(), qPrintable(testing::allFaults(m_window).join(u'\n')));

        setTextSize(1.5);
        QTRY_COMPARE(sizes->current(), 3);
        QTRY_COMPARE(stored, QList<qreal>({1.25}));

        themes->segment(2)->click();
        QCOMPARE(theme(), Theme::Dark);
        QCOMPARE(storedThemes, QList<Theme>({Theme::Dark}));
        themes->segment(1)->click();

        sizes->segment(0)->click();
        QTRY_COMPARE(textSize(), 1.0);
        QTRY_COMPARE(textScale(), before);
        QTRY_COMPARE(sheet->width(), width);
        QTRY_VERIFY2(testing::allFaults(m_window).isEmpty(), qPrintable(testing::allFaults(m_window).join(u'\n')));
        sheet->finish(false);
        setConfig(Config{config().brand, config().mood, config().appName, config().popupShadows, {}, {}});
    }

    void settingsSearchNarrowsPagesAndRows()
    {
        SettingsSheet* sheet = settings();
        sheet->open(m_window);
        QCOMPARE(sheet->currentPage(), 0);
        sheet->searchField()->setText(u"night"_s);
        QCOMPARE(sheet->currentPage(), 1);
        const auto switches = sheet->findChildren<Switch*>();
        int shown = 0;
        for (const Switch* toggle : switches) {
            shown += toggle->isVisibleTo(sheet) ? 1 : 0;
        }
        QCOMPARE(shown, 1);

        sheet->searchField()->setText(u"zebra"_s);
        const auto* none = sheet->findChild<EmptyState*>();
        QVERIFY(none != nullptr && none->isVisibleTo(sheet));
        QVERIFY(none->titleLabel()->text().contains(u"zebra"_s));
        QPushButton* clear = named(sheet, u"Clear search"_s);
        QVERIFY(clear != nullptr);
        clear->click();
        QVERIFY(sheet->searchField()->text().isEmpty());
        QVERIFY(!none->isVisibleTo(sheet));
        shown = 0;
        sheet->setCurrentPage(0);
        for (const Switch* toggle : switches) {
            shown += toggle->isVisibleTo(sheet) ? 1 : 0;
        }
        QCOMPARE(shown, 2);
        sheet->finish(false);
    }

    void settingsSearchFindsASectionByItsLabel()
    {
        SettingsSheet* sheet = settings();
        sheet->open(m_window);
        sheet->searchField()->setText(u"region"_s);
        QCOMPARE(sheet->currentPage(), 0);
        const auto combos = sheet->findChildren<QComboBox*>();
        QCOMPARE(combos.size(), 2);
        for (const QComboBox* combo : combos) {
            QVERIFY(combo->isVisibleTo(sheet));
        }
        const auto switches = sheet->findChildren<Switch*>();
        for (const Switch* toggle : switches) {
            QVERIFY(!toggle->isVisibleTo(sheet));
        }
        sheet->finish(false);
    }

    void whatsNewShowsThePickedVersion()
    {
        auto* sheet = new WhatsNewSheet({{u"2.4"_s, {{u"search"_s, u"Search finds amounts"_s, u"Type 1350."_s}}},
                                         {u"2.3"_s, {{u"printer"_s, u"Print several at once"_s, u"Select them."_s}}}});
        sheet->open(m_window);
        QTRY_COMPARE(sheet->versionList()->count(), 2);
        QTRY_COMPARE(sheet->versionList()->currentText(), u"Version 2.4"_s);
        QTRY_VERIFY(!sheet->versionList()->accessibleName().isEmpty());
        QTRY_VERIFY2(!scrolls(sheet), "a short list must not scroll");
        const auto has = [sheet](const QString& text) {
            const auto labels = sheet->findChildren<QLabel*>();
            return std::any_of(labels.begin(), labels.end(),
                               [&text](const QLabel* l) { return l->text() == text && !l->isHidden(); });
        };
        QVERIFY(has(u"Search finds amounts"_s));
        sheet->versionList()->setCurrentIndex(1);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QTRY_VERIFY2(!scrolls(sheet), "the sheet takes the height of the picked version");
        QTRY_VERIFY(has(u"Print several at once"_s));
        QTRY_VERIFY(!has(u"Search finds amounts"_s));
        QTRY_VERIFY(named(sheet, u"Close"_s) != nullptr);
        QTRY_VERIFY2(testing::allFaults(m_window).isEmpty(), qPrintable(testing::allFaults(m_window).join(u'\n')));
        sheet->finish(false);
    }

    void aboutTellsWhatWasAskedFor()
    {
        AboutInfo info;
        info.appName = u"Invoice Desk"_s;
        info.version = u"2.4.0"_s;
        info.mark = u"receipt"_s;
        info.links = {{u"external-link"_s, u"Product page"_s, QUrl(u"https://example.com/a"_s)}};
        info.moreApps = {{u"layers"_s, u"PDF Sumo"_s, u"Every PDF job, offline"_s, QUrl(u"https://example.com/b"_s)}};
        auto* sheet = new AboutSheet(info);
        sheet->open(m_window);
        QTRY_COMPARE(sheet->width(), scaled(460));
        QTRY_VERIFY2(!scrolls(sheet), "About must not scroll in a roomy window");
        QSignalSpy news(sheet, &AboutSheet::whatsNewRequested);
        QSignalSpy report(sheet, &AboutSheet::reportRequested);
        QSignalSpy keys(sheet, &AboutSheet::shortcutsRequested);
        QSignalSpy links(sheet, &AboutSheet::linkActivated);
        const auto rows = sheet->findChildren<ListRow*>();
        QCOMPARE(rows.size(), 4);
        for (ListRow* row : rows) {
            QTest::mouseClick(row, Qt::LeftButton);
        }
        QCOMPARE(news.count(), 1);
        QCOMPARE(report.count(), 1);
        QCOMPARE(keys.count(), 1);
        QCOMPARE(links.count(), 1);
        QCOMPARE(links.first().first().toUrl(), QUrl(u"https://example.com/b"_s));
        named(sheet, u"Product page"_s)->click();
        QCOMPARE(links.count(), 2);
        QCOMPARE(testing::allFaults(m_window), QStringList());
        sheet->finish(false);
    }

    void theAppsOwnIconFillsItsMark()
    {
        QPixmap own(64, 64);
        own.fill(Qt::red);
        QWidget* mark = brandMark(u"Invoice Desk"_s, QIcon(own), m_window);
        auto* tile = mark->findChild<IconTile*>();
        QVERIFY(tile != nullptr);
        QCOMPARE(tile->width(), scaled(28));
        const QImage shown = tile->grab().toImage();
        QCOMPARE(shown.pixelColor(shown.width() / 2, shown.height() / 2), QColor(Qt::red));
        QCOMPARE(shown.pixelColor(2, shown.height() / 2), QColor(Qt::red));
        tile->setPicture({}); // the icon on the app's colour again
        const QImage plain = tile->grab().toImage();
        QCOMPARE(plain.pixelColor(2, plain.height() / 2).rgb(), tokens().accentStrong.rgb());
        delete mark;
    }

    void aboutLinksToTheWholeListWithTheAppsOwnIcons()
    {
        AboutInfo info;
        info.appName = u"Invoice Desk"_s;
        info.version = u"2.4.0"_s;
        info.mark = u"receipt"_s;
        QPixmap own(48, 48);
        own.fill(Qt::red);
        OtherApp app{u"layers"_s, u"PDF Sumo"_s, u"Every PDF job, offline"_s, QUrl(u"https://example.com/b"_s)};
        app.picture = QIcon(own);
        info.moreApps = {app};
        auto* plain = new AboutSheet(info);
        QVERIFY2(named(plain, u"See all apps"_s) == nullptr, "See all apps shows only when the host has the list");
        delete plain;
        info.allApps = true;
        auto* sheet = new AboutSheet(info);
        sheet->open(m_window);
        QSignalSpy all(sheet, &AboutSheet::allAppsRequested);
        QPushButton* see = named(sheet, u"See all apps"_s);
        QVERIFY(see != nullptr);
        see->click();
        QCOMPARE(all.count(), 1);
        // The app's own icon is drawn, not the glyph on a tile.
        const auto rows = sheet->findChildren<ListRow*>();
        ListRow* card = *std::find_if(rows.begin(), rows.end(), [](ListRow* r) { return r->toolTip().contains(u"example.com/b"_s); });
        QTRY_VERIFY(card->isVisible());
        const QImage shot = card->grab().toImage();
        bool red = false;
        for (int y = 0; y < shot.height() && !red; ++y) {
            for (int x = 0; x < shot.width() / 3 && !red; ++x) {
                const QColor c = shot.pixelColor(x, y);
                red = c.red() > 200 && c.green() < 60 && c.blue() < 60;
            }
        }
        QVERIFY2(red, "the card shows the app's own icon");
        QCOMPARE(testing::allFaults(m_window), QStringList());
        sheet->finish(false);
    }

    void moreAppsSearchesAndAsks()
    {
        const auto app = [](const QString& name, const QString& line, bool installed) {
            OtherApp other{u"layers"_s, name, line, QUrl(u"https://example.com/"_s + name)};
            other.id = name.toLower();
            other.installed = installed;
            return other;
        };
        auto* sheet = new MoreAppsSheet;
        sheet->setApps({app(u"Omnidict"_s, u"Offline dictionary for any language, with 600 free dictionaries"_s, true),
                        app(u"Glate"_s, u"Translate text"_s, false), app(u"PixelFx"_s, u"Quick image retouching"_s, false)});
        sheet->setStatus(u"3 apps."_s);
        sheet->open(m_window);
        QCOMPARE(sheet->shownApps(), 3);
        QVERIFY(sheet->searchField()->hasFocus() || !m_window->isActiveWindow());
        QSignalSpy gets(sheet, &MoreAppsSheet::getRequested);
        QSignalSpy links(sheet, &MoreAppsSheet::linkActivated);
        QSignalSpy refreshes(sheet, &MoreAppsSheet::refreshRequested);
        const auto buttons = sheet->findChildren<QPushButton*>();
        const auto gettable = std::count_if(buttons.begin(), buttons.end(), [](QPushButton* b) { return b->text() == u"Get"; });
        QCOMPARE(gettable, 2);
        QPushButton* get = *std::find_if(buttons.begin(), buttons.end(),
                                         [](QPushButton* b) { return b->toolTip().contains(u"Glate"_s); });
        get->click();
        QCOMPARE(gets.count(), 1);
        QCOMPARE(gets.first().first().toString(), u"glate"_s);
        named(sheet, u"Refresh"_s)->click();
        QCOMPARE(refreshes.count(), 1);
        sheet->setRefreshing(true);
        QVERIFY(!named(sheet, u"Refresh"_s)->isEnabled());
        sheet->setRefreshing(false);
        // The search looks in the names and the lines.
        sheet->searchField()->setText(u"dictionar"_s);
        QCOMPARE(sheet->shownApps(), 1);
        ListRow* shown = nullptr;
        QTRY_VERIFY([&] {
            const auto cards = sheet->findChildren<ListRow*>();
            for (ListRow* card : cards) {
                if (card->isVisible() && card->height() >= size::row()) {
                    shown = card;
                }
            }
            return shown != nullptr;
        }());
        QTest::mouseClick(shown, Qt::LeftButton, {}, QPoint(scaled(20), shown->height() / 2));
        QCOMPARE(links.count(), 1);
        QCOMPARE(links.first().first().toUrl(), QUrl(u"https://example.com/Omnidict"_s));
        sheet->searchField()->setText(u"zzz"_s);
        QCOMPARE(sheet->shownApps(), 0);
        QVERIFY(named(sheet, u"Clear the search"_s) != nullptr);
        QTRY_VERIFY(named(sheet, u"Clear the search"_s)->isVisible());
        named(sheet, u"Clear the search"_s)->click();
        QCOMPARE(sheet->shownApps(), 3);
        QTRY_VERIFY2(testing::allFaults(m_window).isEmpty(), qPrintable(testing::allFaults(m_window).join(u'\n')));
        sheet->finish(false);
    }

    void whatsNewReadsAChangelogRelease()
    {
        Release release{u"0.2"_s, {}, u"Faster, and a fix."_s,
                        {{u"Added"_s, {u"Search by town."_s, u"Duplicate an invoice."_s}},
                         {u"Fixed"_s, {u"The due date stays put."_s}}}};
        auto* sheet = new WhatsNewSheet({release});
        sheet->open(m_window);
        QTRY_VERIFY(sheet->isVisible());
        QStringList shown;
        const auto labels = sheet->findChildren<QLabel*>();
        for (const QLabel* l : labels) {
            if (!l->isHidden()) {
                const auto* words = qobject_cast<const Paragraph*>(l);
                shown << (words != nullptr ? words->paragraph() : l->text());
            }
        }
        for (const QString& text : {u"Faster, and a fix."_s, u"Added"_s, u"Search by town."_s, u"Duplicate an invoice."_s,
                                    u"Fixed"_s, u"The due date stays put."_s}) {
            QVERIFY2(shown.contains(text), qPrintable(text));
        }
        QVERIFY2(shown.indexOf(u"Faster, and a fix."_s) < shown.indexOf(u"Added"_s), "the opening line comes first");
        QTRY_VERIFY2(testing::allFaults(m_window).isEmpty(), qPrintable(testing::allFaults(m_window).join(u'\n')));
        sheet->finish(false);
    }

    void aboutOffersLegalNotices()
    {
        AboutInfo info;
        info.appName = u"Invoice Desk"_s;
        info.version = u"2.4.0"_s;
        info.mark = u"receipt"_s;
        info.line = u"Your invoices stay on this computer."_s;
        info.madeBy = u"Made by Ktechpit."_s;
        info.legalNotices = true;
        auto* sheet = new AboutSheet(info);
        sheet->open(m_window);
        QTRY_VERIFY(sheet->isVisible());
        QSignalSpy legal(sheet, &AboutSheet::legalNoticesRequested);
        QPushButton* link = named(sheet, u"Legal notices"_s);
        QVERIFY(link != nullptr);
        link->click();
        QCOMPARE(legal.count(), 1);
        QVERIFY(sheet->footLine()->isHidden());
        const auto labels = sheet->findChildren<QLabel*>();
        QVERIFY(std::any_of(labels.begin(), labels.end(), [](const QLabel* l) { return l->text() == u"Made by Ktechpit."_s; }));
        QVERIFY(std::any_of(labels.begin(), labels.end(),
                            [](const QLabel* l) {
                                const auto* words = qobject_cast<const Paragraph*>(l);
                                return words != nullptr && words->paragraph() == u"Your invoices stay on this computer."_s;
                            }));
        QCOMPARE(testing::allFaults(m_window), QStringList());
        sheet->finish(false);
    }

    void shortcutsSearchNarrowsTheList()
    {
        auto* sheet = new ShortcutSheet({{u"general"_s, u"General"_s, {{u"open"_s, u"Open files"_s, u"Ctrl+O"_s}}},
                                         {u"transcript"_s,
                                          u"Transcript"_s,
                                          {{u"edit"_s, u"Edit the line"_s, u"Return|F2"_s},
                                           {u"zoom"_s, u"Zoom in, zoom out"_s, u"Ctrl++;Ctrl+-"_s}}}},
                                        u"transcript"_s);
        sheet->open(m_window);
        QTRY_VERIFY(sheet->searchField()->hasFocus());
        QCOMPARE(sheet->shownRows(), 3);
        const int tall = sheet->height();
        const QWidget* list = sheet->findChild<QWidget*>(u"shortcutList"_s);
        QTRY_COMPARE(list->parentWidget()->height(), list->height());
        const auto shownLabels = [sheet] {
            QStringList out;
            const auto labels = sheet->findChildren<QLabel*>();
            for (const QLabel* l : labels) {
                if (l->isVisibleTo(sheet)) {
                    out << l->text();
                }
            }
            return out;
        };
        QTRY_VERIFY(shownLabels().contains(u"Transcript"_s));
        QVERIFY2(shownLabels().indexOf(u"Transcript"_s) < shownLabels().indexOf(u"General"_s),
                 "the group it was opened from comes first");
        sheet->search(u"f2"_s);
        QCOMPARE(sheet->shownRows(), 1);
        sheet->search(u"zoom"_s);
        QCOMPARE(sheet->shownRows(), 1);
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QTRY_COMPARE(sheet->height(), tall);
        sheet->search(u"nothing like this"_s);
        QCOMPARE(sheet->shownRows(), 0);
        QPushButton* clear = named(sheet, u"Clear the search"_s);
        QTRY_VERIFY(clear != nullptr && clear->isVisible());
        clear->click();
        QCOMPARE(sheet->shownRows(), 3);
        QTRY_VERIFY2(testing::allFaults(m_window).isEmpty(), qPrintable(testing::allFaults(m_window).join(u'\n')));
        sheet->finish(false);
    }

    void keysAreWrittenAsTheDesktopWritesThem()
    {
        QCOMPARE(keysInWords(u"Return|F2"_s), u"Enter or F2"_s);
        QCOMPARE(keySequences(u"Ctrl++;Ctrl+-"_s).size(), 2);
        QCOMPARE(tipWithKeys(u"Edit the line"_s, u"Return|F2"_s), u"Edit the line (Enter or F2)"_s);
        QCOMPARE(tipWithKeys(u"Edit"_s, {}), u"Edit"_s);
    }

    void splitButtonOpensItsMenuUnderTheArrow()
    {
        const SplitButton split = splitButton(u"Copy text"_s, u"copy"_s, u"More ways to copy"_s, Kind::Default,
                                              Size::Default, m_window);
        addMenuItem(split.menu, u"clock"_s, u"Copy text with times"_s);
        split.widget->move(400, 40);
        split.widget->show();
        QTRY_VERIFY(split.more->isVisible());
        QCOMPARE(split.more->toolTip(), u"More ways to copy"_s);
        QCOMPARE(split.main->text(), u"Copy text"_s);
        QVERIFY(split.main->geometry().right() < split.more->geometry().left());
        split.more->click();
        QTRY_VERIFY(split.menu->isVisible());
        const QMargins shadow = split.menu->contentsMargins();
        const int menuRight = split.menu->geometry().right() - shadow.right();
        const int arrowRight = split.more->mapToGlobal(QPoint(split.more->width() - 1, 0)).x();
        QVERIFY2(std::abs(menuRight - arrowRight) <= 1, qPrintable(u"%1 vs %2"_s.arg(menuRight).arg(arrowRight)));
        split.menu->close();

        // At the screen's left edge, lining up with the arrow would push the menu off it: the
        // menu stays on the screen instead.
        split.widget->move(0, 40);
        split.more->click();
        QTRY_VERIFY(split.menu->isVisible());
        const int menuLeft = split.menu->geometry().left() + split.menu->contentsMargins().left();
        QVERIFY(menuLeft >= split.more->screen()->availableGeometry().left());
        split.menu->close();
        delete split.widget;
    }

    void detailListShowsNamesAndValues()
    {
        auto* list = new DetailList(m_window);
        list->addRow(u"Length"_s, u"1:02:15"_s);
        const int model = list->addRow(u"Model"_s, u"Fast"_s);
        list->setValue(model, u"Balanced"_s);
        QCOMPARE(list->count(), 2);
        QCOMPARE(list->value(model), u"Balanced"_s);
        list->clear();
        QCOMPARE(list->count(), 0);
        delete list;
    }

    void reportHandsOverWordsAndDetails()
    {
        auto* sheet = new ReportSheet({{u"Invoice Desk 2.4.0"_s, u"KDE Plasma"_s}, u"nothing from your invoices"_s});
        sheet->open(m_window);
        QTRY_COMPARE(sheet->width(), scaled(520));
        QTRY_VERIFY(sheet->textArea()->hasFocus());
        const auto* details = sheet->findChild<QLabel*>(u"reportDetails"_s);
        QVERIFY(details != nullptr);
        QCOMPARE(details->text(), u"Invoice Desk 2.4.0\nKDE Plasma"_s);
        QVERIFY(details->accessibleName().contains(u"nothing from your invoices"_s));
        sheet->textArea()->setPlainText(u"  It closed.  "_s);
        QSignalSpy asked(sheet, &ReportSheet::openPageRequested);
        named(sheet, u"Open the report page"_s)->click();
        QCOMPARE(asked.count(), 1);
        QCOMPARE(asked.first().first().toString(), u"It closed.\n\nInvoice Desk 2.4.0\nKDE Plasma"_s);
        QVERIFY(named(sheet, u"Copy details"_s) != nullptr);
        QVERIFY(named(sheet, u"Cancel"_s) != nullptr);
        { const QStringList faults = testing::allFaults(m_window); QVERIFY2(faults.isEmpty(), qPrintable(faults.join(u"\n"_s))); }
        sheet->finish(false);
    }

    void reportDetailsNameTheAppFirst()
    {
        const QStringList lines = reportDetails(u"Invoice Desk 2.4.0"_s);
        QCOMPARE(lines.size(), 2);
        QVERIFY(lines.first().startsWith(u"Invoice Desk 2.4.0"_s));
        QVERIFY(lines.first().contains(u"Qt 6"_s));
    }

    void dropAreaShowsOnlyWhileFilesAreHeldOver()
    {
        QWidget window;
        window.resize(scaled(600), scaled(400));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* drop = new DropArea(&window, [](const QMimeData* data) {
            return data->hasUrls() ? DropVerdict{true, u"Drop to add 1 PDF"_s, {}}
                                   : DropVerdict{false, u"This cannot be added"_s, u"Only PDF files."_s};
        });
        QVERIFY(window.acceptDrops());
        QVERIFY(!drop->isVisible());
        QSignalSpy dropped(drop, &DropArea::dropped);
        QSignalSpy refused(drop, &DropArea::refused);

        QMimeData files;
        files.setUrls({QUrl::fromLocalFile(u"/tmp/a.pdf"_s)});
        const QPoint at(scaled(50), scaled(50));
        QDragEnterEvent enter(at, Qt::CopyAction, &files, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&window, &enter);
        QVERIFY(drop->isVisible());
        QVERIFY(enter.isAccepted());
        QCOMPARE(enter.dropAction(), Qt::CopyAction);
        QCOMPARE(drop->accessibleName(), u"Drop to add 1 PDF"_s);
        // The wash covers the whole window, so no edge of the page is left bare.
        QCOMPARE(drop->geometry(), window.rect());
        QVERIFY(drop->testAttribute(Qt::WA_TransparentForMouseEvents));

        QDragLeaveEvent leave;
        QApplication::sendEvent(&window, &leave);
        QVERIFY(!drop->isVisible());
        QCOMPARE(dropped.count() + refused.count(), 0);

        QApplication::sendEvent(&window, &enter);
        QDropEvent let(at, Qt::CopyAction, &files, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&window, &let);
        QVERIFY(!drop->isVisible());
        QCOMPARE(dropped.count(), 1);

        QMimeData words;
        words.setText(u"hello"_s);
        QDragEnterEvent enterWords(at, Qt::CopyAction, &words, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&window, &enterWords);
        QVERIFY(drop->isVisible());
        QVERIFY(!drop->verdict().takes);
        QCOMPARE(enterWords.dropAction(), Qt::IgnoreAction);
        QCOMPARE(drop->accessibleName(), u"This cannot be added. Only PDF files."_s);
        QDropEvent letWords(at, Qt::CopyAction, &words, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&window, &letWords);
        QVERIFY(!drop->isVisible());
        QCOMPARE(refused.count(), 1);
        QCOMPARE(dropped.count(), 1);
    }

    void aRefusingDropBoxStaysASoftStep()
    {
        // The box of files that cannot be taken is a faint step on the wash, in either theme,
        // so its words keep their contrast: never a dark slab.
        for (const Theme theme : {Theme::Light, Theme::Dark}) {
            setTheme(theme);
            const Tokens& t = tokens();
            QWidget window;
            window.resize(scaled(600), scaled(400));
            window.show();
            QVERIFY(QTest::qWaitForWindowExposed(&window));
            auto* drop = new DropArea(&window, [](const QMimeData*) { return DropVerdict{}; });
            drop->showVerdict({false, u"These files cannot be added"_s, u"Only PDF files."_s});
            drop->setGeometry(window.rect());
            drop->show();
            const QImage shot = drop->grab().toImage();
            const qreal ratio = shot.devicePixelRatio();
            const QPoint inside(drop->width() / 2, scaled(12) + 1 + scaled(6));
            const QColor box = shot.pixelColor((QPointF(inside) * ratio).toPoint());
            const QString seen = u"%1 box %2"_s.arg(t.dark ? u"dark"_s : u"light"_s, box.name());
            QVERIFY2(contrast(t.text, box) >= 4.5, qPrintable(seen));
            QVERIFY2(contrast(t.muted, box) >= 4.5, qPrintable(seen));
        }
        setTheme(Theme::Light);
    }
};

QTEST_MAIN(SharedTest)
#include "tst_shared.moc"
