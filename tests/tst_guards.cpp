// SPDX-License-Identifier: MIT
#include "gallery.h"
#include "sections.h"
#include "tk/ui/testing.h"
#include "tk/ui/ui.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog> // ui_lint: dialog allowed: what the guard must catch
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMenu>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalSpy>
#include <QSpinBox>
#include <QTest>
#include <QToolButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;
using namespace tk::ui;

// The guards, run on the gallery: every part in every state, at a large desktop font in the
// smallest window an app must work in, in both moods.
class GuardsTest : public QObject
{
    Q_OBJECT

private:
    static QString listed(const QStringList& faults) { return faults.join(u'\n'); }

    static Sheet* openSheet(const QWidget* window)
    {
        const auto* scrim = window->findChild<QWidget*>(u"sheetScrim"_s);
        return scrim != nullptr ? scrim->findChild<Sheet*>() : nullptr;
    }

    static void useMood(Mood mood)
    {
        Config next = config();
        next.mood = mood;
        setConfig(next);
    }

private Q_SLOTS:
    void initTestCase()
    {
        QFont desktop = QApplication::font();
        desktop.setPointSizeF(13.0);
        QApplication::setFont(desktop);
        Config config;
        config.brand = gallery::brands().first().brand;
        config.appName = u"Style gallery"_s;
        init(*qApp, config);
        setTheme(Theme::Light);
        setAnimationsOff(true);
    }

    void galleryHasNoFaults_data()
    {
        QTest::addColumn<bool>("stage");
        QTest::addColumn<bool>("dark");
        QTest::newRow("refined light") << false << false;
        QTest::newRow("refined dark") << false << true;
        QTest::newRow("stage light") << true << false;
        QTest::newRow("stage dark") << true << true;
    }

    void galleryHasNoFaults()
    {
        QFETCH(bool, stage);
        QFETCH(bool, dark);
        useMood(stage ? Mood::Stage : Mood::Refined);
        setTheme(dark ? Theme::Dark : Theme::Light);
        gallery::Gallery window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.growToContent();

        QTRY_VERIFY2(testing::deadButtons(&window).isEmpty(), qPrintable(listed(testing::deadButtons(&window))));
        QTRY_VERIFY2(testing::iconButtonsWithoutTooltip(&window).isEmpty(),
                 qPrintable(listed(testing::iconButtonsWithoutTooltip(&window))));
        QTRY_VERIFY2(testing::unnamedFields(&window).isEmpty(), qPrintable(listed(testing::unnamedFields(&window))));
        QTRY_VERIFY2(testing::greyMainButtonsWithoutReason(&window).isEmpty(),
                 qPrintable(listed(testing::greyMainButtonsWithoutReason(&window))));
        QTRY_VERIFY2(testing::clippedText(&window).isEmpty(), qPrintable(listed(testing::clippedText(&window))));
        QTRY_VERIFY2(testing::overlaps(&window).isEmpty(), qPrintable(listed(testing::overlaps(&window))));
        QTRY_VERIFY2(testing::touchingNeighbours(&window).isEmpty(),
                 qPrintable(listed(testing::touchingNeighbours(&window))));
        QTRY_VERIFY2(testing::iconsOffTheFirstLine(&window).isEmpty(),
                 qPrintable(listed(testing::iconsOffTheFirstLine(&window))));
        QTRY_VERIFY2(testing::overflowWithoutBar(&window).isEmpty(), qPrintable(listed(testing::overflowWithoutBar(&window))));
        QTRY_VERIFY2(testing::overlaysWithoutClose(&window).isEmpty(),
                 qPrintable(listed(testing::overlaysWithoutClose(&window))));
        useMood(Mood::Refined);
        setTheme(Theme::Light);
    }

    void everyOverlayHasANamedClose_data()
    {
        QTest::addColumn<QString>("which");
        QTest::newRow("form") << u"form"_s;
        QTest::newRow("confirm") << u"confirm"_s;
        QTest::newRow("sheet") << u"sheet"_s;
        QTest::newRow("settings") << u"settings"_s;
        QTest::newRow("what's new") << u"whatsnew"_s;
        QTest::newRow("about") << u"about"_s;
        QTest::newRow("report") << u"report"_s;
    }

    void everyOverlayHasANamedClose()
    {
        QFETCH(QString, which);
        gallery::Gallery window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        gallery::openOverlay(&window, which);
        QTest::qWait(50);

        auto* scrim = window.findChild<QWidget*>(u"sheetScrim"_s);
        QVERIFY(scrim != nullptr);
        auto* sheet = scrim->findChild<Sheet*>();
        QVERIFY(sheet != nullptr);
        QVERIFY(sheet->isOpen());
        QCOMPARE(sheet->closeButton()->accessibleName(), u"Close"_s);
        QCOMPARE(sheet->closeButton()->toolTip(), u"Close (Esc)"_s);
        QVERIFY(sheet->closeButton()->isVisible());
        QVERIFY(window.rect().contains(sheet->geometry().translated(scrim->pos())));
        QVERIFY2(testing::allFaults(scrim).isEmpty(), qPrintable(listed(testing::allFaults(scrim))));

        if (sheet->primaryButton() != nullptr) {
            QVERIFY(sheet->cancelButton() != nullptr);
            QVERIFY(sheet->cancelButton()->geometry().right() < sheet->primaryButton()->geometry().left());
            const QPoint primaryEnd = sheet->primaryButton()->mapTo(sheet, QPoint(sheet->primaryButton()->width(), 0));
            QVERIFY(sheet->width() - primaryEnd.x() <= pad::sheet() + 2);
        }

        QTest::keyClick(sheet, Qt::Key_Escape);
        QTRY_VERIFY(window.findChild<QWidget*>(u"sheetScrim"_s) == nullptr || !window.findChild<QWidget*>(u"sheetScrim"_s)->isVisible());
    }

    void aDestructiveSheetStartsOnCancel()
    {
        gallery::Gallery window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        gallery::openOverlay(&window, u"confirm"_s);
        Sheet* sheet = openSheet(&window);
        QVERIFY(sheet != nullptr);
        QCOMPARE(sheet->primaryButton()->text(), u"Delete 3 invoices"_s);
        QCOMPARE(QApplication::focusWidget(), sheet->cancelButton());
        QTest::keyClick(sheet->cancelButton(), Qt::Key_Return);
        QVERIFY(sheet->isOpen());
        sheet->finish(false);
    }

    void enterPressesTheButtonWithTheFocus()
    {
        QWidget window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* sheet = new Sheet(u"Quit while it downloads?"_s);
        auto* field = new QLineEdit(sheet);
        sheet->body()->addWidget(field);
        const FootButtons foot = sheet->setFoot(u"Quit"_s);
        QSignalSpy quit(foot.primary, &QPushButton::clicked);
        QSignalSpy kept(foot.cancel, &QPushButton::clicked);
        sheet->open(&window);

        field->setFocus();
        QTest::keyClick(field, Qt::Key_Return);
        QCOMPARE(quit.size(), 1);
        foot.cancel->setFocus();
        QTest::keyClick(foot.cancel, Qt::Key_Return);
        QCOMPARE(kept.size(), 1);
        QCOMPARE(quit.size(), 1);
    }

    // A sheet widens for a foot of long button names rather than cutting them; a number box
    // is named once, not once more for its text part.
    void aSheetFitsItsFootAndANumberBoxIsNamedOnce()
    {
        QWidget window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* sheet = new Sheet(u"Transcribe 4 files with Pro"_s);
        sheet->setWidthPx(360);
        auto* number = new QSpinBox(sheet);
        number->setAccessibleName(u"Characters per line"_s);
        sheet->body()->addWidget(number);
        const FootButtons foot = sheet->setFoot(u"Choose a plan"_s);
        connect(foot.primary, &QPushButton::clicked, sheet, [sheet] { sheet->finish(true); });
        QPushButton* way = button(u"Transcribe the first file and leave the rest"_s);
        connect(way, &QPushButton::clicked, sheet, [sheet] { sheet->finish(false); });
        sheet->addFootLead(way);
        sheet->open(&window);
        QTRY_VERIFY2(testing::allFaults(&window).isEmpty(), qPrintable(listed(testing::allFaults(&window))));
        QVERIFY(sheet->width() > scaled(360));
        number->setAccessibleName({});
        QCOMPARE(testing::unnamedFields(&window).size(), 1);
        sheet->finish(false);
    }

    void aMessageShownUnderTheFoldComesIntoView()
    {
        QWidget window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto* sheet = new Sheet(u"Export"_s);
        for (int i = 0; i < 14; ++i) {
            auto* field = new QLineEdit(sheet);
            field->setAccessibleName(u"Field %1"_s.arg(i));
            sheet->body()->addWidget(field);
        }
        auto* warning = new NoteBox(State::Warning, u"Notes.srt is already in this folder."_s, {}, sheet);
        warning->hide();
        sheet->body()->addWidget(warning);
        sheet->setCloseFoot();
        sheet->open(&window);
        QTRY_VERIFY(sheet->isVisible());
        auto* scroll = sheet->findChild<QScrollArea*>();
        QVERIFY(scroll != nullptr);
        QTRY_VERIFY(scroll->verticalScrollBar()->maximum() > 0); // the body is taller than the room
        warning->show();
        sheet->reveal(warning);
        QTRY_VERIFY(scroll->viewport()->rect().contains(
            QRect(warning->mapTo(scroll->viewport(), QPoint(0, 0)), warning->size())));
        sheet->finish(false);
    }

    void fieldsShareOneHeightFocusedOrNot()
    {
        QWidget window;
        window.resize(400, 300);
        auto* column = new QVBoxLayout(&window);
        auto* line = new QLineEdit(&window);
        auto* number = new QSpinBox(&window);
        auto* choice = new QComboBox(&window);
        choice->addItem(u"2"_s);
        for (QWidget* field : std::initializer_list<QWidget*>{line, number, choice}) {
            column->addWidget(field);
        }
        column->addStretch();
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        for (QWidget* field : std::initializer_list<QWidget*>{line, number, choice}) {
            const int before = field->height();
            field->setFocus();
            QTRY_VERIFY(field->hasFocus());
            QApplication::processEvents();
            QCOMPARE(field->height(), before);
        }
        QCOMPARE(number->height(), line->height());
        QCOMPARE(choice->height(), line->height());
    }

    void aToolBarKeepsHiddenWhatTheAppHid()
    {
        QWidget window;
        window.resize(1024, 640);
        auto* column = new QVBoxLayout(&window);
        auto* bar = new ToolBar(&window);
        column->addWidget(bar);
        column->addStretch();
        auto* tools = new QWidget(bar);
        auto* row = new QHBoxLayout(tools);
        row->setContentsMargins(0, 0, 0, 0);
        row->addWidget(button(u"Copy text"_s, Kind::Default, Size::Default, {}, tools));
        bar->addWidget(tools);
        auto* find = new QAction(u"Find"_s, bar);
        find->setProperty("glyph", u"search"_s);
        QToolButton* findButton = bar->addAction(find);
        bar->addSeparator();
        bar->addWidget(button(u"Export"_s, Kind::Primary));
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));

        // Hidden by the app, while a narrow window folds and a wide one unfolds.
        tools->hide();
        findButton->hide();
        for (const int width : {300, 1024, 280, 900}) {
            window.resize(width, 640);
            QTest::qWait(30);
            QVERIFY2(tools->isHidden(), qPrintable(u"at %1 px"_s.arg(width)));
            QVERIFY2(findButton->isHidden(), qPrintable(u"at %1 px"_s.arg(width)));
            // Nothing to fold but what the app hid: no More button with an empty menu.
            QVERIFY(bar->moreButton()->isHidden());
        }
        // Shown again by the app, it folds and comes back as before.
        findButton->show();
        window.resize(200, 640);
        QTRY_VERIFY(bar->moreButton()->isVisible());
        QVERIFY(findButton->isHidden());
        window.resize(1024, 640);
        QTRY_VERIFY(findButton->isVisible());
        QVERIFY(bar->moreButton()->isHidden());

        // Hidden through its action while folded into More, it stays hidden when the bar
        // unfolds, and leaves the More menu.
        window.resize(200, 640);
        QTRY_VERIFY(findButton->isHidden());
        find->setVisible(false);
        window.resize(1024, 640);
        QTest::qWait(30);
        QVERIFY(findButton->isHidden());
        window.resize(200, 640);
        QTest::qWait(30);
        QVERIFY(!bar->moreButton()->menu()->actions().contains(find));
        find->setVisible(true);
        window.resize(1024, 640);
        QTRY_VERIFY(findButton->isVisible());
    }

    void aLongChoiceIsCutWithItsWholeNameInTheTip()
    {
        QWidget window;
        window.resize(1024, 640);
        auto* column = new QVBoxLayout(&window);
        auto* combo = new QComboBox(&window);
        combo->setAccessibleName(u"Microphone"_s);
        const QString long_ = u"Core Ultra 200H/200V Series Processors HD Audio Microphones"_s;
        combo->addItems({long_, u"Headset"_s});
        combo->setFixedWidth(scaled(220));
        column->addWidget(combo);
        column->addStretch();
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_COMPARE(combo->toolTip(), long_);
        combo->setCurrentIndex(1);
        QTRY_VERIFY(combo->toolTip().isEmpty());
        // A tooltip the app set is its own.
        combo->setToolTip(u"The microphone to record from"_s);
        combo->setCurrentIndex(0);
        QTest::qWait(50);
        QCOMPARE(combo->toolTip(), u"The microphone to record from"_s);
    }

    void aFormSaysWhyItsButtonIsGrey()
    {
        gallery::Gallery window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        gallery::openOverlay(&window, u"form"_s);
        Sheet* sheet = openSheet(&window);
        QVERIFY(sheet != nullptr);
        QVERIFY(!sheet->primaryButton()->isEnabled());
        QVERIFY(sheet->footLine()->isVisible());
        QCOMPARE(sheet->footLine()->text(), u"Add a name to save."_s);
        QCOMPARE(sheet->primaryButton()->accessibleDescription(), u"Add a name to save."_s);
        auto* name = qobject_cast<QLineEdit*>(QApplication::focusWidget());
        QVERIFY(name != nullptr);
        QCOMPARE(name->accessibleName(), u"Name or company"_s);
        QTest::keyClicks(name, u"Brightside Bakery"_s);
        QVERIFY(sheet->primaryButton()->isEnabled());
        QVERIFY(!sheet->footLine()->isVisible());
        sheet->finish(false);
    }

    void aToastHasUndoAndANamedDismiss()
    {
        gallery::Gallery window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        bool undone = false;
        Toast* toast = showToast(&window, u"3 invoices deleted"_s, u"Undo"_s, [&undone] { undone = true; });
        QTRY_VERIFY(toast->isVisible());
        QTRY_COMPARE(toast->dismissButton()->accessibleName(), u"Dismiss"_s);
        QTRY_VERIFY(!toast->dismissButton()->toolTip().isEmpty());
        QTRY_COMPARE(toast->actionButton()->text(), u"Undo"_s);
        const QRect box(toast->mapTo(&window, QPoint(0, 0)), toast->size());
        QVERIFY(window.rect().contains(box));
        QVERIFY(qAbs(box.center().x() - window.rect().center().x()) <= 1);
        QVERIFY2(testing::overlaysWithoutClose(&window).isEmpty(),
                 qPrintable(listed(testing::overlaysWithoutClose(&window))));
        toast->actionButton()->click();
        QVERIFY(undone);
    }

    // The desktop's text size changes while the app runs: spacing, margins and fixed sizes
    // follow at once, and going back gives the first layout again.
    void aLiveTextSizeChangeRelaysTheWindow()
    {
        const QFont before = QApplication::font();
        QFont small = before;
        small.setPointSizeF(10.0);
        QApplication::setFont(small);
        QTest::qWait(20);
        gallery::Gallery window;
        window.resize(1024, 640);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        window.growToContent();
        auto* probe = new QWidget(&window);
        auto* box = new QVBoxLayout(probe);
        box->setSpacing(gap::groups());
        box->setContentsMargins(pad::page(), pad::card(), pad::page(), pad::card());
        auto* knob = new QWidget(probe);
        knob->setFixedSize(scaled(36), scaled(36));
        box->addWidget(knob);
        const int spacing = box->spacing();
        const QMargins margins = box->contentsMargins();

        QApplication::setFont(before);
        QTest::qWait(100);
        window.growToContent();
        QTest::qWait(50);
        window.growToContent();
        QTRY_VERIFY(gap::groups() > spacing);
        QTRY_COMPARE(box->spacing(), gap::groups());
        QTRY_COMPARE(box->contentsMargins(), QMargins(pad::page(), pad::card(), pad::page(), pad::card()));
        QTRY_COMPARE(knob->size(), QSize(scaled(36), scaled(36)));
        QTRY_VERIFY2(testing::allFaults(&window).isEmpty(), qPrintable(listed(testing::allFaults(&window))));

        QApplication::setFont(small);
        QTRY_COMPARE(box->spacing(), spacing);
        QTRY_COMPARE(box->contentsMargins(), margins);
        QTRY_COMPARE(knob->size(), QSize(scaled(36), scaled(36)));
        QApplication::setFont(before);
        QTest::qWait(50);
    }

    void anOpenDialogWindowIsAFault()
    {
        QVERIFY(testing::dialogWindows().isEmpty());
        QDialog stray; // ui_lint: dialog allowed: what the guard must catch
        stray.show();
        QVERIFY(QTest::qWaitForWindowExposed(&stray));
        QCOMPARE(testing::dialogWindows().size(), 1);
        stray.close();
        QVERIFY(testing::dialogWindows().isEmpty());
    }

    void theGuardsCatchFaults()
    {
        QWidget window;
        window.resize(300, 200);
        auto* dead = new QPushButton(u"Does nothing"_s, &window);
        dead->setGeometry(10, 10, 120, 32);
        auto* nameless = new QToolButton(&window);
        nameless->setGeometry(20, 20, 32, 32);
        auto* field = new QLineEdit(&window);
        field->setGeometry(10, 100, 120, 32);
        auto* cut = new QLabel(u"A label that is far too long for the room it was given"_s, &window);
        cut->setGeometry(150, 100, 40, 20);
        window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(!testing::deadButtons(&window).isEmpty());
        QVERIFY(!testing::iconButtonsWithoutTooltip(&window).isEmpty());
        QVERIFY(!testing::unnamedFields(&window).isEmpty());
        QVERIFY(!testing::clippedText(&window).isEmpty());
        QVERIFY(!testing::overlaps(&window).isEmpty());
    }
};

QTEST_MAIN(GuardsTest)
#include "tst_guards.moc"
