#include "ui/account_sheet.h"

#include "tk/ui/buttons.h"
#include "tk/ui/style.h"
#include "tk/ui/surfaces.h"
#include "tk/ui/text.h"
#include "ui/theme.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

constexpr int kWidth = 540;
constexpr int kTile = 36;
constexpr int kMeterHeight = 4;

QString longDate(const QDateTime& when)
{
    return QLocale().toString(when.toLocalTime().date(), u"d MMMM yyyy"_s);
}

/// "1 day", "5 days": Omnidict ships no translations yet, so tr()'s %n plural is not used.
QString days(qint64 count)
{
    return count == 1 ? QObject::tr("1 day") : QObject::tr("%1 days").arg(count);
}

/// "just now", "2 minutes ago", "3 hours ago", "on 16 November 2027".
QString sinceWords(const QDateTime& when)
{
    constexpr qint64 kMinute = 60;
    constexpr qint64 kHour = 60 * kMinute;
    constexpr qint64 kDay = 24 * kHour;
    const qint64 seconds = when.secsTo(QDateTime::currentDateTime());
    if (seconds < kMinute) {
        return QObject::tr("just now");
    }
    if (seconds < kHour) {
        const qint64 minutes = seconds / kMinute;
        return minutes == 1 ? QObject::tr("1 minute ago") : QObject::tr("%1 minutes ago").arg(minutes);
    }
    if (seconds < kDay) {
        const qint64 hours = seconds / kHour;
        return hours == 1 ? QObject::tr("1 hour ago") : QObject::tr("%1 hours ago").arg(hours);
    }
    return QObject::tr("on %1").arg(longDate(when));
}

/// Small muted text with links, as under a field.
QLabel* linkedNote(QWidget* parent)
{
    QLabel* note = tk::ui::label({}, tk::ui::Role::Small, tk::ui::Tone::Muted, parent);
    note->setWordWrap(true);
    note->setTextFormat(Qt::RichText);
    note->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
    return note;
}

} // namespace

AccountSheet::State AccountSheet::stateOf(const services::ProStatus& pro)
{
    using Tier = services::ProStatus::Tier;
    switch (pro.tier()) {
    case Tier::Trial:
        return State::Trial;
    case Tier::Pro: {
        if (pro.isForever()) {
            return State::Forever;
        }
        const qint64 left = QDateTime::currentDateTime().daysTo(pro.paidUntil());
        return left <= kEndsSoonDays ? State::EndsSoon : State::Until;
    }
    case Tier::Free:
        break;
    }
    return pro.endedPlan().isValid() ? State::Ended : State::Free;
}

QString AccountSheet::menuStatus(const services::ProStatus& pro)
{
    switch (stateOf(pro)) {
    case State::Trial:
        return tr("%1 left").arg(days(pro.trialDaysLeft()));
    case State::Forever:
        return tr("Forever");
    case State::Until:
    case State::EndsSoon:
        return tr("Until %1").arg(QLocale().toString(pro.paidUntil().toLocalTime().date(), u"d MMM yyyy"_s));
    case State::Free:
    case State::Ended:
        break;
    }
    return tr("Free");
}

AccountSheet::AccountSheet(services::ProStatus& pro, QWidget* parent)
    : Sheet(tr("Account"), parent, tk::ui::SheetWidth::Medium)
    , m_pro(pro)
    , m_pass(buildPass())
{
    setObjectName(u"accountSheet"_s);
    setWidthPx(kWidth);
    body()->addWidget(buildStatus());
    body()->addWidget(buildAccount());
    body()->addWidget(m_pass);
    buildFoot();
    connect(&m_pro, &services::ProStatus::statusChanged, this, &AccountSheet::refresh);
    connect(&m_pro, &services::ProStatus::checkingChanged, this, &AccountSheet::onCheckingChanged);
    m_checkedBefore = m_pro.lastChecked();
    refresh();
}

AccountSheet::~AccountSheet() = default;

QWidget* AccountSheet::buildStatus()
{
    auto* status = new QWidget(this);
    m_title = tk::ui::label({}, tk::ui::Role::BodyStrong, tk::ui::Tone::Text, status);
    m_title->setObjectName(u"accountTitle"_s);
    m_title->setWordWrap(true);
    m_text = linkedNote(status);
    m_text->setObjectName(u"accountText"_s);
    connect(m_text, &QLabel::linkActivated, this, &AccountSheet::whatProAddsRequested);
    m_meter = new QProgressBar(status);
    m_meter->setObjectName(u"accountMeter"_s);
    m_meter->setTextVisible(false);
    m_meter->setFixedHeight(tk::ui::scaled(kMeterHeight));

    auto* lines = new QVBoxLayout;
    lines->setSpacing(0);
    lines->addWidget(m_title);
    lines->addWidget(m_text);
    lines->addSpacing(tk::ui::gap::related());
    lines->addWidget(m_meter);
    auto* row = new QHBoxLayout(status);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(tk::ui::gap::items());
    auto* mark = new tk::ui::IconTile({}, kTile, true, status);
    mark->setPicture(appPicture());
    row->addWidget(mark, 0, Qt::AlignTop);
    row->addLayout(lines, 1);
    return status;
}

QWidget* AccountSheet::buildAccount()
{
    auto* account = new QWidget(this);
    auto* column = new QVBoxLayout(account);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(tk::ui::gap::small());
    QLabel* heading = tk::ui::label(tr("Account ID"), tk::ui::Role::Small, tk::ui::Tone::Muted, account);
    m_accountId = new QLineEdit(account);
    m_accountId->setObjectName(u"accountId"_s);
    m_accountId->setReadOnly(true);
    m_accountId->setFont(tk::ui::font(tk::ui::Role::Mono));
    m_accountId->setAccessibleName(heading->text());
    heading->setBuddy(m_accountId);
    QPushButton* copy =
        tk::ui::button(tr("Copy"), tk::ui::Kind::Default, tk::ui::Size::Default, u"copy"_s, account);
    copy->setObjectName(u"accountCopy"_s);
    copy->setToolTip(tr("Copy the Account ID"));
    connect(copy, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(m_pro.accountId());
        tk::ui::showToast(window(), tr("Account ID copied"));
    });
    auto* row = new QHBoxLayout;
    row->setSpacing(tk::ui::gap::related());
    row->addWidget(m_accountId, 1);
    row->addWidget(copy);
    m_why = linkedNote(account);
    m_why->setObjectName(u"accountChecked"_s);
    connect(m_why, &QLabel::linkActivated, &m_pro, [this] { m_pro.refresh(); });
    m_check = tk::ui::statusLine(tk::ui::State::Busy, {}, {}, account);
    m_check->setObjectName(u"accountCheck"_s);
    connect(m_check, &tk::ui::StatusLine::actionTriggered, &m_pro, [this] { m_pro.refresh(); });
    column->addWidget(heading);
    column->addLayout(row);
    column->addWidget(m_why);
    column->addWidget(m_check);
    return account;
}

QWidget* AccountSheet::buildPass()
{
    auto* pass = new tk::ui::NoteBox(tk::ui::State::Note, {}, tr("Get the Pass"), this);
    pass->setObjectName(u"accountPass"_s);
    pass->setRichText(
        u"<b>%1</b> %2 %3."_s.arg(tr("Omnidict is included in Ktechpit Pass."),
                                  tr("One purchase unlocks every Ktechpit app. Have one already?"),
                                  tk::ui::inlineLink(u"#pass"_s, tr("Add Omnidict to it"))));
    connect(pass, &tk::ui::NoteBox::linkActivated, this,
            [this] { QDesktopServices::openUrl(m_pro.passUrl()); });
    pass->actionButton()->setObjectName(u"accountPassGet"_s);
    pass->actionButton()->setToolTip(
        tr("Opens the Ktechpit Pass checkout in your browser, with this Account ID"));
    connect(pass, &tk::ui::NoteBox::actionTriggered, this,
            [this] { QDesktopServices::openUrl(m_pro.passCheckoutUrl()); });
    return pass;
}

void AccountSheet::buildFoot()
{
    // Close and Choose a plan; with Pro, Close alone, and Add more time beside it for a plan
    // that ends.
    const tk::ui::FootButtons foot = setFoot(tr("Choose a plan"));
    m_close = foot.cancel;
    m_close->setText(tr("Close"));
    m_choose = foot.primary;
    m_choose->setObjectName(u"accountChoose"_s);
    m_choose->setProperty("glyph", u"external-link"_s);
    m_choose->setToolTip(tr("Opens the checkout in your browser, with the prices in your currency"));
    m_moreTime = tk::ui::button(tr("Add more time"), tk::ui::Kind::Default, tk::ui::Size::Default, {}, this);
    m_moreTime->setObjectName(u"accountMoreTime"_s);
    m_moreTime->setToolTip(
        tr("Opens the checkout in your browser; the time added starts when this plan ends"));
    m_closeAlone = tk::ui::button(tr("Close"), tk::ui::Kind::Default, tk::ui::Size::Default, {}, this);
    m_closeAlone->setObjectName(u"accountCloseAlone"_s);
    const auto checkout = [this] {
        QDesktopServices::openUrl(m_pro.checkoutUrl(services::ProStatus::Source::Sheet));
    };
    connect(m_choose, &QPushButton::clicked, this, checkout);
    connect(m_moreTime, &QPushButton::clicked, this, checkout);
    connect(m_closeAlone, &QPushButton::clicked, this, [this] { finish(false); });
    foot.row->insertWidget(foot.row->indexOf(m_close), m_moreTime);
    foot.row->addWidget(m_closeAlone);
    QPushButton* manage =
        tk::ui::button(tr("Manage purchases"), tk::ui::Kind::Link, tk::ui::Size::Default, {}, this);
    manage->setObjectName(u"accountManage"_s);
    manage->setToolTip(tr("Your purchases on ktechpit.com"));
    connect(manage, &QPushButton::clicked, this, [this] { QDesktopServices::openUrl(m_pro.portalUrl()); });
    addFootLead(manage);
}

AccountSheet::Words AccountSheet::wordsFor(State state) const
{
    const QString free = tr("one dictionary at a time, no quick lookup");
    switch (state) {
    case State::Trial:
        return {.title = tr("Pro trial: %1 left").arg(days(m_pro.trialDaysLeft())),
                .text = tr("Everything in Pro is yours to use until %1. After that Omnidict stays free with "
                           "one dictionary at a time.")
                            .arg(longDate(m_pro.trialEnd()))};
    case State::Free:
        break;
    case State::Forever:
        return {.title = tr("Pro, Forever"),
                .text = tr("Thank you. Every Pro feature is yours, in every update.")};
    case State::Until:
        return {.title = tr("Pro, until %1").arg(longDate(m_pro.paidUntil())),
                .text = tr("Thank you. Every Pro feature is yours until then. Choose a plan again before it "
                           "ends to add more time.")};
    case State::EndsSoon:
        return {
            .title = tr("Pro ends in %1")
                         .arg(days(qMax<qint64>(0, QDateTime::currentDateTime().daysTo(m_pro.paidUntil())))),
            .text = tr("Your plan runs until %1. After that Omnidict goes back to Free: %2. Choose a plan "
                       "to add more time; it starts when this one ends.")
                        .arg(longDate(m_pro.paidUntil()), free)};
    case State::Ended:
        return {.title = tr("Your Pro plan ended on %1").arg(longDate(m_pro.endedPlan())),
                .text = tr("Omnidict is Free again: %1. Your dictionaries, favourites and history are all "
                           "still here; choose a plan to switch Pro back on.")
                            .arg(free)};
    }
    return {.title = tr("Free"),
            .text = tr("Look words up in one dictionary at a time, and switch between them freely.")};
}

void AccountSheet::onCheckingChanged(bool checking)
{
    if (checking) {
        m_checkedBefore = m_pro.lastChecked();
        m_checkFailed = false;
    } else {
        // The service only says a check is over; without a newer answer it did not get through.
        m_checkFailed = m_pro.lastChecked() == m_checkedBefore;
    }
    refresh();
}

void AccountSheet::refresh()
{
    const State state = stateOf(m_pro);
    const Words words = wordsFor(state);
    m_title->setText(words.title);
    m_text->setText(words.text.toHtmlEscaped() + u' ' +
                    tk::ui::inlineLink(u"#whatpro"_s, tr("See what Pro adds")) + u'.');
    m_meter->setVisible(state == State::Trial);
    if (state == State::Trial) {
        m_meter->setRange(0, m_pro.trialDays());
        m_meter->setValue(m_pro.trialDaysLeft());
        m_meter->setToolTip(tr("%1 of %2 days left").arg(m_pro.trialDaysLeft()).arg(m_pro.trialDays()));
    }
    m_accountId->setText(m_pro.accountId());

    const bool paid = state == State::Forever || state == State::Until;
    m_pass->setVisible(!paid);
    m_close->setVisible(!paid);
    m_choose->setVisible(!paid);
    m_choose->setEnabled(!paid); // Enter presses it otherwise
    m_moreTime->setVisible(state == State::Until);
    m_closeAlone->setVisible(paid);
    refreshCheck(state);
}

void AccountSheet::refreshCheck(State state)
{
    const bool failed = m_checkFailed && !m_pro.checking();
    QString why = tr("The checkout asks for it, and it is how a purchase finds this copy of Omnidict.");
    if (!m_pro.checking() && !failed) {
        if (m_pro.lastChecked().isValid()) {
            why += u' ' + tr("Checked with Ktechpit %1.").arg(sinceWords(m_pro.lastChecked()));
        }
        const QString again = tk::ui::inlineLink(u"#check"_s, tr("Check again"));
        const bool paid = state == State::Forever || state == State::Until;
        why += u' ' + (paid ? again + u'.' : tr("Bought already? %1.").arg(again));
    }
    m_why->setText(why);
    m_check->setVisible(m_pro.checking() || failed);
    m_check->setState(failed ? tk::ui::State::Error : tk::ui::State::Busy);
    m_check->setText(failed ? tr("Could not reach Ktechpit.") : tr("Checking with Ktechpit..."));
    m_check->setAction(failed ? tr("Check again") : QString());
}

} // namespace omnidict::ui
