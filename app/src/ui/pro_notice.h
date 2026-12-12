#pragma once

#include "services/lookup_service.h"
#include "services/pro_status.h"

#include <QString>

#include <optional>

namespace omnidict::ui {

/// The line at the top of the window when the trial or a plan ends, once each
/// (mocks/pro-prompts.html), Microsoft Store build only.
struct ProNotice
{
    enum class Action
    {
        ChoosePlan,
        WhatProAdds,
    };
    QString id; ///< remembered once shown, so the same line never comes back
    QString text;
    Action action = Action::ChoosePlan;
    /// Where a plan is asked for from here.
    services::ProStatus::Source source = services::ProStatus::Source::PlanEnd;
};

/// `on`: the name of the dictionary that stays on, when Free switched others off; else empty.
[[nodiscard]] std::optional<ProNotice> proNotice(const services::ProStatus& pro, const QString& on);

} // namespace omnidict::ui
