// Omnidict Pro on the Microsoft Store build (ADR-024, mocks/account.html, pro-compare.html,
// pro-prompts.html),
// with a stand-in for the licensing module.

#include "core/settings.h"
#include "fake_pro.h"
#include "ui/account_sheet.h"
#include "ui/free_limit.h"
#include "ui/pro_notice.h"
#include "ui/pro_prompt.h"
#include "ui/settings_sheet.h"
#include "ui/sheets.h"
#include "ui/theme.h"
#include "ui/what_pro_adds_sheet.h"

#include <QApplication>
#include <QDesktopServices>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>

#include <memory>

using namespace Qt::StringLiterals;
using omnidict::services::DictionaryInfo;
using omnidict::services::ProStatus;
using omnidict::tests::FakePro;
using omnidict::ui::AccountSheet;
using Tier = ProStatus::Tier;

namespace {

DictionaryInfo dictionary(const QString& dictId)
{
    DictionaryInfo info;
    info.dictId = dictId;
    info.name = dictId.toUpper();
    return info;
}

/// Stands in for the browser.
class UrlCatcher : public QObject
{
    Q_OBJECT

public:
    QList<QUrl> urls;

public Q_SLOTS:
    void open(const QUrl& url) { urls.append(url); }
};

bool visible(const QWidget* sheet, const QString& name)
{
    const auto* widget = sheet->findChild<QWidget*>(name);
    return widget != nullptr && widget->isVisibleTo(sheet);
}

/// `made` open over `window`.
template <typename T>
T* opened(T* made, QWidget& window)
{
    window.resize(1024, 700);
    window.show();
    omnidict::ui::openSheet(made, &window);
    return made;
}

} // namespace

class TestPro : public QObject
{
    Q_OBJECT

    QTemporaryDir m_dir;
    std::unique_ptr<omnidict::core::Settings> m_look;

private Q_SLOTS:
    void initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);
        m_look = std::make_unique<omnidict::core::Settings>(m_dir.filePath(u"look.ini"_s));
        omnidict::ui::applyTheme(*qApp, *m_look);
    }

    void freeKeepsTheFirstDictionaryInTheUsersOrder()
    {
        // mocks/pro-prompts.html note 3.
        const QList<DictionaryInfo> installed{dictionary(u"a"_s), dictionary(u"b"_s), dictionary(u"c"_s),
                                              dictionary(u"d"_s)};
        const QStringList order{u"c"_s, u"a"_s, u"b"_s};
        QCOMPARE(omnidict::ui::free_limit::switchedOn(installed, order, {u"b"_s}),
                 (QStringList{u"c"_s, u"a"_s, u"d"_s}));
        const QStringList disabled = omnidict::ui::free_limit::disabledForFree(installed, order, {u"b"_s});
        QCOMPARE(omnidict::ui::free_limit::switchedOn(installed, order, disabled), QStringList{u"c"_s});
        QVERIFY(disabled.contains(u"b"_s)); // already off stays off
        // Nothing on, or one on: nothing changes.
        QCOMPARE(omnidict::ui::free_limit::disabledForFree(installed, order, {u"a"_s, u"b"_s, u"d"_s}),
                 (QStringList{u"a"_s, u"b"_s, u"d"_s}));
    }

    void theSheetNamesEveryState_data()
    {
        QTest::addColumn<int>("tier");
        QTest::addColumn<int>("daysPaid"); // 0: Forever or none
        QTest::addColumn<int>("state");
        QTest::addColumn<bool>("pass");
        QTest::addColumn<bool>("choose");
        QTest::addColumn<bool>("moreTime");
        QTest::newRow("trial") << static_cast<int>(Tier::Trial) << 0
                               << static_cast<int>(AccountSheet::State::Trial) << true << true << false;
        QTest::newRow("free") << static_cast<int>(Tier::Free) << 0
                              << static_cast<int>(AccountSheet::State::Free) << true << true << false;
        QTest::newRow("forever") << static_cast<int>(Tier::Pro) << 0
                                 << static_cast<int>(AccountSheet::State::Forever) << false << false << false;
        QTest::newRow("year") << static_cast<int>(Tier::Pro) << 300
                              << static_cast<int>(AccountSheet::State::Until) << false << false << true;
        QTest::newRow("soon") << static_cast<int>(Tier::Pro) << 5
                              << static_cast<int>(AccountSheet::State::EndsSoon) << true << true << false;
        QTest::newRow("ended") << static_cast<int>(Tier::Free) << -3
                               << static_cast<int>(AccountSheet::State::Ended) << true << true << false;
    }

    void theSheetNamesEveryState()
    {
        // mocks/account.html: where things stand, then Choose a plan or Add more time.
        QFETCH(int, tier);
        QFETCH(int, daysPaid);
        QFETCH(int, state);
        QFETCH(bool, pass);
        QFETCH(bool, choose);
        QFETCH(bool, moreTime);
        FakePro pro;
        pro.set(static_cast<Tier>(tier),
                daysPaid != 0 ? QDateTime::currentDateTime().addDays(daysPaid).addSecs(3600) : QDateTime());
        QCOMPARE(static_cast<int>(AccountSheet::stateOf(pro)), state);
        QWidget window;
        const AccountSheet* sheet = opened(new AccountSheet(pro), window);
        QCOMPARE(visible(sheet, u"accountPass"_s), pass);
        QCOMPARE(visible(sheet, u"accountChoose"_s), choose);
        QCOMPARE(visible(sheet, u"accountMoreTime"_s), moreTime);
        QCOMPARE(sheet->findChild<QLineEdit*>(u"accountId"_s)->text(), pro.accountId());
        const QString title = sheet->findChild<QLabel*>(u"accountTitle"_s)->text();
        QVERIFY(!title.isEmpty());
        QVERIFY2(!title.contains(u'('), qPrintable(title)); // no "day(s)"
        QVERIFY(!AccountSheet::menuStatus(pro).isEmpty());
    }

    void theSheetFollowsAPurchase()
    {
        FakePro pro(Tier::Free);
        QWidget window;
        const AccountSheet* sheet = opened(new AccountSheet(pro), window);
        QVERIFY(visible(sheet, u"accountChoose"_s));
        pro.set(Tier::Pro);
        QVERIFY(!visible(sheet, u"accountChoose"_s));
    }

    void chooseAPlanAndThePassOpenTheirPages()
    {
        FakePro pro(Tier::Free);
        QWidget window;
        const AccountSheet* sheet = opened(new AccountSheet(pro), window);
        UrlCatcher browser;
        QDesktopServices::setUrlHandler(u"https"_s, &browser, "open");
        sheet->findChild<QPushButton*>(u"accountChoose"_s)->click();
        sheet->findChild<QPushButton*>(u"accountPassGet"_s)->click();
        sheet->findChild<QPushButton*>(u"accountManage"_s)->click();
        QCOMPARE(browser.urls.size(), 3);
        QVERIFY(browser.urls.at(0).query().contains(u"source=sheet"_s));
        QCOMPARE(browser.urls.at(1), pro.passCheckoutUrl());
        QCOMPARE(browser.urls.at(2), pro.portalUrl());

        // What Pro adds carries the place it was asked from.
        const auto* compare =
            opened(new omnidict::ui::WhatProAddsSheet(pro, ProStatus::Source::QuickLookup), window);
        compare->findChild<QPushButton*>(u"whatProChoose"_s)->click();
        QDesktopServices::unsetUrlHandler(u"https"_s);
        QVERIFY(browser.urls.constLast().query().contains(u"source=quick_lookup"_s));
    }

    void settingsMarksQuickLookupAsProOnFree()
    {
        // mocks/pro-prompts.html note 2.
        omnidict::core::Settings settings(m_dir.filePath(u"settings.ini"_s));
        FakePro pro(Tier::Free);
        const omnidict::ui::SettingsSheet onFree(settings, {.dictionaryFolder = m_dir.path(), .pro = &pro});
        pro.set(Tier::Trial);
        const omnidict::ui::SettingsSheet onTrial(settings, {.dictionaryFolder = m_dir.path(), .pro = &pro});
        const omnidict::ui::SettingsSheet onLinux(settings, {.dictionaryFolder = m_dir.path()});
        // Only the shortcut row can carry the mark; with no shortcuts at all it has no row.
        QVERIFY(onTrial.findChild<QWidget*>(u"quickLookupProMark"_s) == nullptr);
        QVERIFY(onLinux.findChild<QWidget*>(u"quickLookupProMark"_s) == nullptr);
    }

    void theNoticesNameWhatEndsAndWhatStays()
    {
        FakePro pro(Tier::Trial);
        QVERIFY(!omnidict::ui::proNotice(pro, {}));
        pro.set(Tier::Free);
        auto notice = omnidict::ui::proNotice(pro, u"English"_s);
        QVERIFY(notice);
        QCOMPARE(notice->id, u"trial-ended"_s);
        QVERIFY(notice->text.contains(u"English stays on"_s));
        QCOMPARE(notice->action, omnidict::ui::ProNotice::Action::WhatProAdds);
        const QString trial = notice->text;
        pro.set(Tier::Free, QDateTime::currentDateTime().addDays(-2));
        notice = omnidict::ui::proNotice(pro, {});
        QVERIFY(notice->id.startsWith(u"plan-ended:"_s));
        QVERIFY(!notice->text.contains(u"stays on"_s)); // only one dictionary: nothing was switched off
        pro.set(Tier::Pro, QDateTime::currentDateTime().addDays(5).addSecs(60));
        notice = omnidict::ui::proNotice(pro, {});
        QVERIFY(notice->id.startsWith(u"ends-soon:"_s));
        QVERIFY(notice->text.contains(u"in 5 days"_s));
        pro.set(Tier::Pro, QDateTime::currentDateTime().addDays(30));
        QVERIFY(!omnidict::ui::proNotice(pro, {}));
        pro.set(Tier::Pro); // Forever
        QVERIFY(!omnidict::ui::proNotice(pro, {}));
    }
};

QTEST_MAIN(TestPro)
#include "tst_pro.moc"
