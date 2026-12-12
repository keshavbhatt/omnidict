#pragma once

#include <QProcessEnvironment>
#include <QString>
#include <QStringList>
#include <QUrl>

namespace omnidict::services {
class GlobalShortcuts;
}

/// Where the quick lookup key is chosen on this desktop, and what to run where there is none.
namespace omnidict::ui::quick_lookup_key {

/// The command a desktop's custom shortcut should run to open quick lookup, for the way this
/// copy was installed (Flatpak, snap, AppImage or a plain install).
[[nodiscard]] QString popupCommand();

/// The program that opens the desktop's own shortcut settings, where the portal keeps the
/// key: KDE's Shortcuts page, from outside a sandbox (a Flatpak or snap cannot start it).
/// Empty where there is none to start.
[[nodiscard]] QStringList settingsCommand();
/// The same page as a URL, for a Flatpak or snap on KDE: KDE handles `systemsettings:` addresses
/// (System Settings registers them), and Qt opens URLs through the portal from a sandbox. Empty
/// elsewhere.
[[nodiscard]] QUrl settingsUrl();

/// Opens wherever the key is changed: the portal's own dialog where it has one, else KDE's
/// Shortcuts page (as a URL from a sandbox, as a program outside one).
void openSettings(services::GlobalShortcuts* shortcuts);
/// Whether openSettings() can open anything here, or Omnidict records the key itself.
[[nodiscard]] bool canChange(const services::GlobalShortcuts* shortcuts);

/// The name KDE's Shortcuts page lists the shortcut under: the snap's app id ("snap.omnidict",
/// among the system services) or the desktop file's "Omnidict".
[[nodiscard]] QString entryName();
/// The key Omnidict suggests to the desktop, as people write it ("Ctrl+Alt+D").
[[nodiscard]] QString suggested();

/// This process's environment without what points at Omnidict's own Qt and libraries, for
/// starting a desktop program (System Settings) that must use the system's.
[[nodiscard]] QProcessEnvironment systemEnvironment();
/// Starts `command` detached with systemEnvironment(); nothing when it is empty.
void startWithSystemEnvironment(const QStringList& command);

} // namespace omnidict::ui::quick_lookup_key
