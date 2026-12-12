#include "ui/pro_notice.h"

#include <QCoreApplication>
#include <QLocale>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

constexpr qint64 kEndsSoonDays = 7; // once, a week before a plan for a time ends

QString tr(const char* text)
{
    return QCoreApplication::translate("omnidict::ui::ProNotice", text);
}

QString longDate(const QDateTime& when)
{
    return QLocale().toString(when.date(), u"d MMMM yyyy"_s);
}

} // namespace

std::optional<ProNotice> proNotice(const services::ProStatus& pro, const QString& on)
{
    using Source = services::ProStatus::Source;
    using Tier = services::ProStatus::Tier;
    if (pro.tier() == Tier::Free) {
        const QString stays =
            on.isEmpty()
                ? tr("Omnidict stays free with one dictionary at a time.")
                : tr("Omnidict stays free with one dictionary at a time: %1 stays on, the others are "
                     "switched off.")
                      .arg(on);
        if (const QDateTime ended = pro.endedPlan(); ended.isValid()) {
            return ProNotice{.id = u"plan-ended:"_s + ended.date().toString(Qt::ISODate),
                             .text = tr("Your Omnidict Pro plan ended on %1.").arg(longDate(ended)) + u' ' +
                                     stays,
                             .action = ProNotice::Action::ChoosePlan,
                             .source = Source::PlanEnd};
        }
        return ProNotice{.id = u"trial-ended"_s,
                         .text = tr("Your Pro trial has ended.") + u' ' + stays,
                         .action = ProNotice::Action::WhatProAdds,
                         .source = Source::TrialEnd};
    }
    if (pro.tier() != Tier::Pro || pro.isForever()) {
        return std::nullopt;
    }
    const QDateTime until = pro.paidUntil();
    const qint64 days = QDateTime::currentDateTime().daysTo(until);
    if (days < 0 || days > kEndsSoonDays) {
        return std::nullopt;
    }
    QString when = tr("Omnidict Pro ends in %1 days, on %2.").arg(days).arg(longDate(until));
    if (days == 0) {
        when = tr("Omnidict Pro ends today.");
    } else if (days == 1) {
        when = tr("Omnidict Pro ends in 1 day, on %1.").arg(longDate(until));
    }
    return ProNotice{.id = u"ends-soon:"_s + until.date().toString(Qt::ISODate),
                     .text =
                         when + u' ' + tr("Choose a plan to add more time; it starts when this one ends."),
                     .action = ProNotice::Action::ChoosePlan,
                     .source = Source::EndsSoon};
}

} // namespace omnidict::ui
