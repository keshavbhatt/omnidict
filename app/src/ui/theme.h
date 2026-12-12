#pragma once

#include <QColor>
#include <QIcon>

class QApplication;

namespace omnidict::core {
class Settings;
}

namespace omnidict::ui {

/// Sets up the look once, before any window: Omnidict's blue in ktechpit-style's calm desktop
/// mood, the stored theme (System follows the desktop) and Size of text and controls. The
/// Appearance page of Settings stores the user's choices in `settings`.
void applyTheme(QApplication& app, core::Settings& settings);

/// Omnidict's own colours beside the module's tokens (DOCS/DESIGN.md), for the theme on screen.
struct AppColors
{
    QColor headword;
    QColor pattern; ///< grammar in an entry: "[masculine]"
    QColor warm;    ///< the favourite star and the frequency marks
};
[[nodiscard]] AppColors appColors();

/// The two sides of the window. The entry is the lighter one in light and the darker one in dark,
/// so its text has the stronger contrast of the two in both (DOCS/DESIGN.md).
[[nodiscard]] QColor listShade();
[[nodiscard]] QColor entryShade();

/// The text of an entry in pixels: content, a little larger than the app's text, at the chosen
/// Text size in entries on top of Size of text and controls.
[[nodiscard]] int entryPixels(int percent);

/// The app icon (hicolor set).
[[nodiscard]] QIcon appIcon();
/// The app icon without the empty margin the desktop's icon keeps, for use inside the app: the
/// header, About and Account. Drawn from the vector file, so it is sharp at any size.
[[nodiscard]] QIcon appPicture();

} // namespace omnidict::ui
