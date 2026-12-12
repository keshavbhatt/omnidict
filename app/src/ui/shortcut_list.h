#pragma once

#include "tk/ui/shared.h"

#include <QKeySequence>
#include <QList>

namespace omnidict::ui {

/// Every shortcut of the app, by group, as the Keyboard shortcuts sheet lists them
/// (mocks/shortcuts.html). The window takes its keys from here, so the sheet cannot disagree.
[[nodiscard]] const QList<tk::ui::ShortcutGroup>& shortcutGroups();
/// The keys of the shortcut with this id, in portable text ("Ctrl+F|Ctrl+K").
[[nodiscard]] QString shortcutKeys(const QString& id);
/// The same as sequences, the first one the one tooltips and menus name.
[[nodiscard]] QList<QKeySequence> shortcutSequences(const QString& id);

} // namespace omnidict::ui
