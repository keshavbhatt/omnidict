#include "ui/tray.h"

#include "core/settings.h"
#include "services/autostart.h"
#include "services/global_shortcuts.h"
#include "tk/ui/icons.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "ui/main_window.h"
#include "ui/theme.h"

#include <QAction>
#include <QApplication>
#include <QKeySequence>
#include <QMenu>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

constexpr int kNoticeMs = 8000;
constexpr const char* kGlyph = "glyph";

/// The colour app icon, sent to the panel as pixels: a theme icon goes as a name, which the
/// desktop cannot find for a snap or a Flatpak (their icons are inside the sandbox), and the
/// panel then shows nothing.
QIcon trayIcon()
{
    return appIcon();
}

} // namespace

Tray::Tray(MainWindow& window, core::Settings& settings, services::Autostart& autostart, bool available,
           QObject* parent)
    : QObject(parent)
    , m_window(window)
    , m_settings(settings)
    , m_autostart(autostart)
    , m_available(available)
    , m_icon(new QSystemTrayIcon(trayIcon(), this))
    , m_menu(new QMenu)
{
    m_icon->setToolTip(u"Omnidict"_s);
    buildMenu();
    m_icon->setContextMenu(m_menu);
    // The panel keeps the pictures it was sent: new ones when the theme changes.
    connect(tk::ui::notifier(), &tk::ui::StyleNotifier::changed, this, [this] {
        for (QAction* action : m_menu->actions()) {
            if (const QString glyph = action->property(kGlyph).toString(); !glyph.isEmpty()) {
                action->setIcon(tk::ui::icons::themed(glyph, tk::ui::Tone::Muted));
            }
        }
    });
    connect(m_icon, &QSystemTrayIcon::activated, this, &Tray::onActivated);
    connect(&m_settings, &core::Settings::keepInTrayChanged, this, [this] {
        update();
        if (!keepsRunning() && !m_window.isVisible()) {
            m_window.bringToFront(); // the tray went away with the window hidden in it
        }
    });
    connect(&m_autostart, &services::Autostart::finished, this, [this](bool enabled, bool /*ok*/) {
        m_settings.setStartAtLogin(enabled);
        Q_EMIT startAtLoginSettled(enabled);
    });
    // The user may have removed the entry in the desktop's settings; a file-based entry is
    // rewritten so it runs this copy (an AppImage that moved, a new version).
    // The startup task's state is Windows' to tell (it may have been switched off there).
    if (services::Autostart::method() == services::Autostart::Method::StartupTask) {
        m_autostart.refresh();
    } else if (services::Autostart::method() == services::Autostart::Method::DesktopFile) {
        if (m_settings.startAtLogin() && m_autostart.isEnabled()) {
            m_autostart.setEnabled(true);
        } else {
            m_settings.setStartAtLogin(m_autostart.isEnabled());
        }
    }
    window.setTray(this);
    update();
}

Tray::~Tray()
{
    delete m_menu; // not parented: a QMenu's parent would have to be a widget
}

bool Tray::systemTrayAvailable()
{
    return QSystemTrayIcon::isSystemTrayAvailable();
}

bool Tray::startAtLoginBlocked() const
{
    return m_autostart.isBlocked();
}

bool Tray::keepsRunning() const
{
    return m_available && m_settings.keepInTray();
}

void Tray::buildMenu()
{
    auto* title = m_menu->addAction(appIcon(), u"Omnidict"_s);
    title->setEnabled(false);
    m_menu->addSeparator();
    const auto add = [this](const QString& icon, const QString& text, auto slot) {
        QAction* action = tk::ui::addMenuItem(m_menu, icon, text);
        action->setProperty(kGlyph, icon);
        connect(action, &QAction::triggered, &m_window, slot);
        return action;
    };
    add(u"book-open"_s, tr("Open Omnidict"), [this] {
        m_window.bringToFront();
    })->setObjectName(u"trayOpen"_s);
    m_quickLookup = add(u"search"_s, tr("Quick lookup"), [this] { m_window.showQuickLookup({}, {}, false); });
    m_quickLookup->setObjectName(u"trayQuickLookup"_s);
    m_menu->addSeparator();
    add(u"library"_s, tr("Dictionaries..."), [this] {
        m_window.bringToFront();
        m_window.showDictionaries();
    });
    add(u"settings"_s, tr("Settings"), [this] {
        m_window.bringToFront();
        m_window.showSettings();
    });
    m_menu->addSeparator();
    QAction* quit = add(u"power"_s, tr("Quit Omnidict"), [this] { m_window.quit(); });
    quit->setObjectName(u"trayQuit"_s);
}

void Tray::update()
{
    const bool keep = keepsRunning();
    m_icon->setVisible(keep);
    // Without the tray, closing the main window ends the app as before.
    QApplication::setQuitOnLastWindowClosed(!keep);
}

void Tray::setGlobalShortcuts(services::GlobalShortcuts* shortcuts)
{
    if (m_shortcuts != nullptr) {
        disconnect(m_shortcuts, nullptr, this, nullptr);
    }
    m_shortcuts = shortcuts;
    if (shortcuts != nullptr) {
        connect(shortcuts, &services::GlobalShortcuts::stateChanged, this, &Tray::updateQuickLookupKey);
    }
    updateQuickLookupKey();
}

void Tray::updateQuickLookupKey()
{
    // The key the desktop bound, shown beside the item (mocks/tray.html note 2); none
    // without one. Only a label: the desktop owns the key.
    QKeySequence key;
    if (const services::GlobalShortcuts* shortcuts = m_shortcuts.data();
        shortcuts != nullptr && shortcuts->state() == services::GlobalShortcuts::State::Active) {
        // The first key when the desktop bound several ("Meta+Shift+O, Ctrl+Alt+D").
        key = QKeySequence::fromString(shortcuts->trigger().section(u", "_s, 0, 0), QKeySequence::NativeText);
    }
    m_quickLookup->setShortcut(key);
    m_quickLookup->setShortcutContext(Qt::WidgetShortcut);
}

void Tray::showFirstCloseNotice()
{
    if (m_settings.trayNoticeShown()) {
        return;
    }
    m_settings.setTrayNoticeShown(true);
    m_icon->showMessage(tr("Omnidict is still running"),
                        tr("Quick lookup keeps working. Open or quit Omnidict from its icon in the panel."),
                        appIcon(), kNoticeMs);
}

void Tray::setStartAtLogin(bool enabled)
{
    m_autostart.setEnabled(enabled);
}

void Tray::onActivated(QSystemTrayIcon::ActivationReason reason)
{
    if (reason != QSystemTrayIcon::Trigger) {
        return; // the context menu opens by itself
    }
    // A left click shows the window, or hides it when it is already in front (note 1).
    if (m_window.isVisible() && m_window.isActiveWindow()) {
        m_window.hide();
        return;
    }
    m_window.bringToFront();
}

} // namespace omnidict::ui
