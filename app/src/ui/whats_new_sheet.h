#pragma once

#include "tk/ui/shared.h"

#include <QString>

namespace omnidict::core {
class Settings;
}

namespace omnidict::ui {

/// CHANGELOG.md as built into the app.
[[nodiscard]] QString bundledChangelog();

/// What's new (mocks/whats-new.html), filled from a changelog, on `version` where it has a
/// section, else on the newest one (a development build ahead of the changelog).
[[nodiscard]] tk::ui::WhatsNewSheet* makeWhatsNewSheet(const QString& markdown, const QString& version,
                                                       QWidget* parent);

/// True after an update: another version's notes were the last ones seen. False on a first run.
[[nodiscard]] bool shouldShowWhatsNew(const core::Settings& settings, const QString& currentVersion);

} // namespace omnidict::ui
