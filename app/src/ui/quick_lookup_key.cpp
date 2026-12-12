#include "ui/quick_lookup_key.h"

#include "services/global_shortcuts.h"

#include <QDesktopServices>
#include <QKeySequence>
#include <QProcess>

using namespace Qt::StringLiterals;

namespace omnidict::ui::quick_lookup_key {

namespace {

bool isSandboxed()
{
    return !qEnvironmentVariableIsEmpty("FLATPAK_ID") || !qEnvironmentVariableIsEmpty("SNAP");
}

bool isKde()
{
    return qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains(u"KDE"_s);
}

} // namespace

QString popupCommand()
{
    if (const QString flatpak = qEnvironmentVariable("FLATPAK_ID"); !flatpak.isEmpty()) {
        return u"flatpak run %1 --popup"_s.arg(flatpak);
    }
    if (const QString snap = qEnvironmentVariable("SNAP_NAME"); !snap.isEmpty()) {
        return u"snap run %1 --popup"_s.arg(snap);
    }
    if (const QString appImage = qEnvironmentVariable("APPIMAGE"); !appImage.isEmpty()) {
        return u"\"%1\" --popup"_s.arg(appImage);
    }
    return u"omnidict --popup"_s;
}

QProcessEnvironment systemEnvironment()
{
    // What points at Omnidict's own libraries (the dev runtime, an AppImage) would make a
    // desktop program load them instead of the system's: System Settings then failed with
    // "module org.kde.kirigami is not installed".
    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    for (const char* name : {"LD_LIBRARY_PATH", "LD_PRELOAD", "QT_PLUGIN_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH",
                             "QML_IMPORT_PATH", "QML2_IMPORT_PATH", "QT_FORCE_STDERR_LOGGING"}) {
        environment.remove(QString::fromLatin1(name));
    }
    return environment;
}

void startWithSystemEnvironment(const QStringList& command)
{
    if (command.isEmpty()) {
        return;
    }
    QProcess process;
    process.setProgram(command.first());
    process.setArguments(command.mid(1));
    process.setProcessEnvironment(systemEnvironment());
    process.startDetached();
}

QUrl settingsUrl()
{
    if (!isSandboxed() || !isKde()) {
        return {};
    }
    return {u"systemsettings://kcm_keys"_s};
}

QStringList settingsCommand()
{
    if (isSandboxed() || !isKde()) {
        return {};
    }
    return {u"systemsettings"_s, u"kcm_keys"_s};
}

void openSettings(services::GlobalShortcuts* shortcuts)
{
    if (shortcuts != nullptr && shortcuts->canConfigure()) {
        shortcuts->configure(); // the portal's own dialog (interface version 2)
        return;
    }
    if (const QUrl url = settingsUrl(); url.isValid()) {
        QDesktopServices::openUrl(url); // from the Flatpak or snap, through the portal
        return;
    }
    startWithSystemEnvironment(settingsCommand());
}

bool canChange(const services::GlobalShortcuts* shortcuts)
{
    return shortcuts != nullptr && (shortcuts->recordsKey() || shortcuts->canConfigure() ||
                                    !settingsCommand().isEmpty() || settingsUrl().isValid());
}

QString entryName()
{
    if (const QString snap = qEnvironmentVariable("SNAP_NAME"); !snap.isEmpty()) {
        return u"snap."_s + snap;
    }
    return u"Omnidict"_s;
}

QString suggested()
{
    return QKeySequence(QString::fromLatin1(services::GlobalShortcuts::kPreferredTrigger).toUpper())
        .toString(QKeySequence::NativeText);
}

} // namespace omnidict::ui::quick_lookup_key
