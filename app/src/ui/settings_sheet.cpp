#include "ui/settings_sheet.h"

#include "core/settings.h"
#include "services/pro_status.h"
#include "tk/ui/buttons.h"
#include "tk/ui/choices.h"
#include "tk/ui/overlays.h"
#include "tk/ui/style.h"
#include "tk/ui/text.h"
#include "ui/key_recorder.h"
#include "ui/quick_lookup_key.h"
#include "ui/shortcut_list.h"
#include "ui/tray.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QToolButton>
#include <QUrl>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace omnidict::ui {

namespace {

constexpr int kPagesHeight = 412; // the sheet is 540 high, mocks/od/screens.js
constexpr int kWideRow = 640;     ///< below it a row's larger controls go under its words
constexpr int kPercentWidth = 44;

/// A recorded key (portable text, "Ctrl+Alt+D") as the keyboard names it here; the Windows
/// key reads "Win" (mocks/windows.html).
QString displayKey(const QString& portable)
{
    QString text =
        QKeySequence::fromString(portable, QKeySequence::PortableText).toString(QKeySequence::NativeText);
#ifdef Q_OS_WIN
    text.replace(u"Meta"_s, QCoreApplication::translate("KeyRecorder", "Win"));
#endif
    return text;
}

QLabel* secondLine(const QString& text, QWidget* parent)
{
    QLabel* note = tk::ui::label(text, tk::ui::Role::Small, tk::ui::Tone::Muted, parent);
    note->setWordWrap(true);
    return note;
}

/// A row with its words at the left and controls at the right, or under them (foldRows()).
struct Row
{
    QWidget* widget;
    QVBoxLayout* words;
    QHBoxLayout* controls;
    QHBoxLayout* line; ///< holds both
};

Row makeRow(QWidget* parent)
{
    auto* widget = new QWidget(parent);
    auto* line = new QHBoxLayout(widget);
    line->setContentsMargins(0, 0, 0, 0);
    line->setSpacing(tk::ui::gap::related());
    auto* words = new QVBoxLayout;
    words->setSpacing(0);
    line->addLayout(words, 1);
    line->addSpacing(tk::ui::gap::small());
    auto* controls = new QHBoxLayout;
    controls->setSpacing(tk::ui::gap::related());
    line->addLayout(controls);
    return {.widget = widget, .words = words, .controls = controls, .line = line};
}

} // namespace

SettingsSheet::SettingsSheet(core::Settings& settings, const Parts& parts, QWidget* parent)
    : tk::ui::SettingsSheet(parent)
    , m_settings(settings)
    , m_shortcuts(parts.shortcuts)
    , m_free(parts.pro != nullptr && !parts.pro->hasPro())
{
    setObjectName(u"settingsSheet"_s);
    setPagesHeightPx(kPagesHeight);
    buildGeneral(parts.dictionaryFolder);
    buildQuickLookup(parts.tray);
    buildEntries(addAppearancePage());
}

SettingsSheet::~SettingsSheet()
{
    if (m_recording && m_shortcuts != nullptr) {
        m_shortcuts->resume(); // closed while listening: the old key works again
    }
}

void SettingsSheet::buildGeneral(const QString& dictionaryFolder)
{
    tk::ui::SettingsPage* page = addPage(u"settings"_s, tr("General"));
    tk::ui::SettingsSection* search = page->addSection(tr("Search"));
    const auto add = [this](tk::ui::SettingsSection* section, const QString& name, const QString& text,
                            const QString& note, bool on, void (core::Settings::*set)(bool)) {
        tk::ui::Switch* toggle = section->addSwitch(text, note);
        toggle->setObjectName(name);
        toggle->setChecked(on);
        connect(toggle, &tk::ui::Switch::toggled, &m_settings, set);
    };
    add(search, u"showBestMatchSwitch"_s, tr("Show the best match while typing"), {},
        m_settings.showBestMatch(), &core::Settings::setShowBestMatch);
    add(search, u"searchDefinitionsSwitch"_s, tr("Also search inside definitions"),
        tr("From 3 letters, below the headword matches."), m_settings.searchDefinitions(),
        &core::Settings::setSearchDefinitions);
    add(search, u"suggestSpellingsSwitch"_s, tr("Suggest spellings when nothing matches"), {},
        m_settings.suggestSpellings(), &core::Settings::setSuggestSpellings);

    tk::ui::SettingsSection* history = page->addSection(tr("History"));
    add(history, u"rememberHistorySwitch"_s, tr("Remember opened entries"), {}, m_settings.rememberHistory(),
        &core::Settings::setRememberHistory);
    // The answer and Undo take the row's place, until Settings closes (mocks/settings.html).
    const Row clear = makeRow(history);
    m_historyTitle = tk::ui::label({}, tk::ui::Role::Body, tk::ui::Tone::Text, clear.widget);
    m_historyTitle->setObjectName(u"historyTitle"_s);
    clear.words->addWidget(m_historyTitle);
    clear.words->addWidget(secondLine(tr("Favourites are kept."), clear.widget));
    m_clearHistory =
        tk::ui::button(tr("Clear"), tk::ui::Kind::Default, tk::ui::Size::Default, {}, clear.widget);
    m_clearHistory->setObjectName(u"clearHistoryButton"_s);
    m_clearHistory->setToolTip(tr("Clear history"));
    m_undoClear = tk::ui::button(tr("Undo"), tk::ui::Kind::Default, tk::ui::Size::Default, {}, clear.widget);
    m_undoClear->setObjectName(u"undoClearHistoryButton"_s);
    m_undoClear->setToolTip(tr("Bring the history back"));
    clear.line->addWidget(m_clearHistory);
    clear.line->addWidget(m_undoClear);
    connect(m_clearHistory, &QPushButton::clicked, this, [this] {
        Q_EMIT clearHistoryRequested();
        showHistoryCleared(true);
        m_undoClear->setFocus();
    });
    connect(m_undoClear, &QPushButton::clicked, this, [this] {
        Q_EMIT undoClearHistoryRequested();
        showHistoryCleared(false);
        m_clearHistory->setFocus();
    });
    showHistoryCleared(false);
    history->addRow(clear.widget, tr("Clear history"));

    tk::ui::SettingsSection* storage = page->addSection(tr("Dictionary folder"));
    auto* folder = new tk::ui::PathLine(dictionaryFolder, storage);
    folder->setObjectName(u"dictionaryFolder"_s);
    connect(folder, &tk::ui::PathLine::copied, this,
            [this] { tk::ui::showToast(window(), tr("Path copied")); });
    connect(folder, &tk::ui::PathLine::showInFolderRequested, this,
            [](const QString& path) { QDesktopServices::openUrl(QUrl::fromLocalFile(path)); });
    storage->addRow(folder, dictionaryFolder);
}

void SettingsSheet::showHistoryCleared(bool cleared)
{
    m_historyTitle->setText(cleared ? tr("History cleared") : tr("Clear history"));
    m_clearHistory->setVisible(!cleared);
    m_undoClear->setVisible(cleared);
}

void SettingsSheet::buildQuickLookup(Tray* tray)
{
    tk::ui::SettingsPage* page = addPage(u"search"_s, tr("Quick lookup"));
    tk::ui::SettingsSection* shortcut = page->addSection(tr("Shortcut"));
    m_shortcutBox = new QWidget(shortcut);
    auto* column = new QVBoxLayout(m_shortcutBox);
    column->setContentsMargins(0, 0, 0, 0);
    shortcut->addRow(m_shortcutBox, tr("Quick lookup shortcut keys"));
    if (m_shortcuts != nullptr) {
        connect(m_shortcuts, &services::GlobalShortcuts::stateChanged, this, [this] {
            if (!m_recording) { // the field stays until a key is recorded or the user cancels
                refreshShortcut();
            }
        });
    }
    refreshShortcut();
    buildBackground(page, tray);
}

bool SettingsSheet::recordsKey() const
{
    const services::GlobalShortcuts* shortcuts = m_shortcuts.data();
    return shortcuts != nullptr && shortcuts->recordsKey();
}

QString SettingsSheet::shownKey() const
{
    const services::GlobalShortcuts* shortcuts = m_shortcuts.data();
    if (shortcuts == nullptr) {
        return {};
    }
    return shortcuts->recordsKey() ? displayKey(shortcuts->key()) : shortcuts->trigger();
}

void SettingsSheet::refreshShortcut()
{
    if (m_shortcutRow != nullptr) {
        m_shortcutRow->hide();
        m_shortcutBox->layout()->removeWidget(m_shortcutRow);
        m_shortcutRow->deleteLater(); // later: one of its buttons may be what asked for this
    }
    const services::GlobalShortcuts* shortcuts = m_shortcuts.data();
    const State state = shortcuts != nullptr ? shortcuts->state() : State::Unavailable;
    if (!recordsKey() && (state == State::Unavailable || state == State::Declined)) {
        addCommand();
    } else {
        const Row row = makeRow(m_shortcutBox);
        m_shortcutRow = row.widget;
        addShortcutWords(row.words, state);
        if (m_recording) {
            addRecorder(row.controls);
        } else {
            addShortcutControls(row.controls, state);
        }
        row.controls->addStretch(1);
        m_shortcutLine = row.line;
        foldRows();
    }
    m_shortcutRow->setObjectName(u"quickLookupShortcutRow"_s);
    m_shortcutBox->layout()->addWidget(m_shortcutRow);
    m_shortcutRow->show();
    if (auto* recorder = m_shortcutRow->findChild<KeyRecorder*>(); recorder != nullptr) {
        recorder->setFocus(Qt::OtherFocusReason);
    }
}

void SettingsSheet::addShortcutWords(QVBoxLayout* words, State state)
{
    auto* title = new QHBoxLayout;
    title->setSpacing(tk::ui::gap::related());
    title->addWidget(
        tk::ui::label(tr("Quick lookup shortcut"), tk::ui::Role::Body, tk::ui::Tone::Text, m_shortcutRow));
    if (m_free) {
        QWidget* mark = tk::ui::proMark(m_shortcutRow);
        mark->setObjectName(u"quickLookupProMark"_s);
        title->addWidget(mark);
    }
    title->addStretch(1);
    words->addLayout(title);
    if (state == State::Taken && !m_recording) {
        tk::ui::StatusLine* taken = tk::ui::statusLine(
            tk::ui::State::Warning, tr("%1 is taken by another app. Choose other keys.").arg(shownKey()), {},
            m_shortcutRow);
        taken->setObjectName(u"quickLookupTaken"_s);
        words->addWidget(taken);
        return;
    }
    QLabel* hint = secondLine(m_recording ? tr("Press the new keys.") : shortcutHint(state), m_shortcutRow);
    hint->setObjectName(u"quickLookupHint"_s);
    hint->setTextFormat(Qt::RichText); // the entry's name in bold (no key)
    words->addWidget(hint);
}

void SettingsSheet::addShortcutControls(QHBoxLayout* row, State state)
{
    const bool noKey = state == State::NoKey;
    const bool off = noKey && recordsKey();
    QWidget* keys = nullptr;
    if (state == State::Checking) {
        keys = tk::ui::label(tr("Checking..."), tk::ui::Role::Body, tk::ui::Tone::Muted, m_shortcutRow);
    } else if (noKey) {
        keys = tk::ui::badge(off ? tr("Off") : tr("No key"),
                             off ? tk::ui::BadgeKind::Neutral : tk::ui::BadgeKind::Warning, m_shortcutRow);
    } else {
        // Taken too: the cap stays, so the user sees which key is held.
        keys = tk::ui::keyCaps(shownKey(), m_shortcutRow);
    }
    keys->setObjectName(u"quickLookupKeys"_s);
    row->addWidget(keys);
    if (state == State::Checking || !quick_lookup_key::canChange(m_shortcuts)) {
        return;
    }
    QString words = tr("Change...");
    if (noKey) {
        words = off ? tr("Choose keys...") : tr("Choose a key...");
    }
    QPushButton* change = tk::ui::button(words, noKey && !off ? tk::ui::Kind::Primary : tk::ui::Kind::Default,
                                         tk::ui::Size::Default, {}, m_shortcutRow);
    change->setObjectName(u"quickLookupChange"_s);
    change->setToolTip(recordsKey() ? tr("Press the keys to use")
                                    : tr("Opens the desktop's own shortcut settings"));
    connect(change, &QPushButton::clicked, this, [this] {
        if (!recordsKey()) {
            quick_lookup_key::openSettings(m_shortcuts);
            return;
        }
        m_shortcuts->pause(); // so pressing the current key reaches the field
        m_recording = true;
        refreshShortcut();
    });
    row->addWidget(change);
}

void SettingsSheet::addRecorder(QHBoxLayout* row)
{
    auto* recorder = new KeyRecorder(m_shortcutRow);
    const auto keep = [this] {
        m_recording = false;
        m_shortcuts->resume();
        refreshShortcut();
    };
    const auto take = [this](const QString& key) {
        m_recording = false;
        m_shortcuts->setKey(key); // registers it; stateChanged() may follow
        refreshShortcut();
    };
    connect(recorder, &KeyRecorder::recorded, this, take);
    connect(recorder, &KeyRecorder::cancelled, this, keep);
    row->addWidget(recorder);
    QPushButton* off =
        tk::ui::button(tr("Turn off"), tk::ui::Kind::Default, tk::ui::Size::Default, {}, m_shortcutRow);
    off->setObjectName(u"quickLookupTurnOff"_s);
    off->setToolTip(tk::ui::tipWithKey(tr("No shortcut; quick lookup opens from the tray menu"),
                                       QKeySequence(Qt::Key_Backspace)));
    connect(off, &QPushButton::clicked, this, [take] { take({}); });
    row->addWidget(off);
    QPushButton* cancel =
        tk::ui::button(tr("Cancel"), tk::ui::Kind::Default, tk::ui::Size::Default, {}, m_shortcutRow);
    cancel->setObjectName(u"quickLookupCancel"_s);
    cancel->setToolTip(tk::ui::tipWithKey(tr("Keep the keys as they were"), QKeySequence(Qt::Key_Escape)));
    connect(cancel, &QPushButton::clicked, this, keep);
    row->addWidget(cancel);
}

void SettingsSheet::addCommand()
{
    m_shortcutRow = new QWidget(m_shortcutBox);
    auto* column = new QVBoxLayout(m_shortcutRow);
    column->setContentsMargins(0, 0, 0, 0);
    column->setSpacing(0);
    column->addWidget(
        tk::ui::label(tr("Quick lookup shortcut"), tk::ui::Role::Body, tk::ui::Tone::Text, m_shortcutRow));
    column->addWidget(
        secondLine(tr("This desktop gives apps no global shortcuts. Add a custom shortcut in its "
                      "keyboard settings that runs this command:"),
                   m_shortcutRow));
    column->addSpacing(tk::ui::gap::related());
    const QString command = quick_lookup_key::popupCommand();
    auto* field = new QLineEdit(command, m_shortcutRow);
    field->setObjectName(u"quickLookupCommand"_s);
    field->setReadOnly(true);
    field->setFont(tk::ui::font(tk::ui::Role::Mono));
    field->setAccessibleName(tr("The command"));
    QPushButton* copy =
        tk::ui::button(tr("Copy"), tk::ui::Kind::Default, tk::ui::Size::Default, u"copy"_s, m_shortcutRow);
    copy->setObjectName(u"quickLookupCopy"_s);
    copy->setToolTip(tr("Copy the command"));
    connect(copy, &QPushButton::clicked, this, [this, command] {
        QGuiApplication::clipboard()->setText(command);
        tk::ui::showToast(window(), tr("Command copied"));
    });
    auto* line = new QHBoxLayout;
    line->setSpacing(tk::ui::gap::related());
    line->addWidget(field, 1);
    line->addWidget(copy);
    column->addLayout(line);
}

QString SettingsSheet::shortcutHint(State state) const
{
    if (recordsKey()) {
        // Windows: the selection through UI Automation, else the clipboard (services::focusedSelection).
        return state == State::NoKey ? tr("Turned off. Quick lookup still opens from the tray menu.")
                                     : tr("Select or copy a word in any app, then press it.");
    }
    const bool kde = qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains(u"KDE"_s);
    if (state == State::NoKey) {
        return kde ? tr("The desktop accepted the shortcut but gave it no key. Choose one in System "
                        "Settings, Keyboard, Shortcuts, <b>%1</b>: tick the suggested %2 or add your own.")
                         .arg(quick_lookup_key::entryName().toHtmlEscaped(), quick_lookup_key::suggested())
                   : tr("The desktop accepted the shortcut but gave it no key. Choose one in the "
                        "desktop's keyboard settings.");
    }
    QString press = tr("Select a word in any app and press it.");
    if (quick_lookup_key::canChange(m_shortcuts)) {
        return press;
    }
    return press + u' ' +
           (kde ? tr("Change it in System Settings, Keyboard, Shortcuts, %1.")
                      .arg(quick_lookup_key::entryName())
                : tr("Change it in the desktop's keyboard settings."));
}

void SettingsSheet::buildBackground(tk::ui::SettingsPage* page, Tray* tray)
{
    // Both rows need a tray (mocks/tray.html).
    const bool available = tray != nullptr && tray->isAvailable();
    m_tray = available ? tray : nullptr;
    tk::ui::SettingsSection* background = page->addSection(tr("Background"));
    tk::ui::Switch* keep = background->addSwitch(
        tr("Keep running in the tray when the window is closed"),
        available ? tr("Quick lookup works only while Omnidict runs.")
                  : tr("This desktop shows no tray icons. On GNOME, the AppIndicator extension adds them."));
    keep->setObjectName(u"keepInTraySwitch"_s);
    keep->setChecked(available && m_settings.keepInTray());
    keep->setEnabled(available);
    connect(keep, &tk::ui::Switch::toggled, &m_settings, &core::Settings::setKeepInTray);

    m_login = background->addSwitch(tr("Start at login, in the tray"), u" "_s);
    m_login->setObjectName(u"startAtLoginSwitch"_s);
    m_login->setChecked(available && m_settings.startAtLogin());
    if (available) {
        connect(m_login, &tk::ui::Switch::toggled, tray, &Tray::setStartAtLogin);
        // The desktop may refuse (the portal's dialog): the switch shows what is in effect.
        connect(tray, &Tray::startAtLoginSettled, this, [this](bool enabled) {
            const QSignalBlocker blocker(m_login);
            m_login->setChecked(enabled);
            refreshStartAtLogin();
        });
    }
    // Windows switched it off: the way to its own page (mocks/windows.html note 4).
    auto* holder = new QWidget(background);
    auto* line = new QHBoxLayout(holder);
    line->setContentsMargins(0, 0, 0, 0);
    m_startupSettings = tk::ui::button(tr("Open Startup settings"), tk::ui::Kind::Default,
                                       tk::ui::Size::Small, u"external-link"_s, holder);
    m_startupSettings->setObjectName(u"startAtLoginSettings"_s);
    connect(m_startupSettings, &QPushButton::clicked, this,
            [] { QDesktopServices::openUrl(QUrl(u"ms-settings:startupapps"_s)); });
    line->addWidget(m_startupSettings);
    line->addStretch(1);
#ifdef Q_OS_WIN
    background->addRow(holder, tr("Startup settings"));
#else
    if (available && tray->startAtLoginBlocked()) {
        background->addRow(holder, tr("Startup settings")); // tests; Linux never blocks it
    } else {
        holder->hide();
    }
#endif
    refreshStartAtLogin();
}

void SettingsSheet::refreshStartAtLogin()
{
    const bool available = m_tray != nullptr;
    const bool blocked = available && m_tray->startAtLoginBlocked();
    m_login->setEnabled(available && !blocked);
    m_startupSettings->setVisible(blocked);
    if (blocked) {
        m_login->setNote(tr("Turned off in Windows Settings, Apps, Startup. Turn Omnidict on there."));
    } else {
        m_login->setNote(available ? tr("Ready for quick lookup without opening the window.")
                                   : tr("Needs a tray, as above."));
    }
}

void SettingsSheet::buildEntries(tk::ui::SettingsPage* page)
{
    tk::ui::SettingsSection* entries = page->addSection(tr("Entries"));
    const Row row = makeRow(entries);
    row.words->addWidget(
        tk::ui::label(tr("Text size in entries"), tk::ui::Role::Body, tk::ui::Tone::Text, row.widget));
    const QList<QKeySequence> keys = shortcutSequences(u"text"_s); // larger, smaller
    row.words->addWidget(secondLine(tr("Only the words of an entry. %1 and %2 change it from anywhere.")
                                        .arg(tk::ui::keyText(keys.value(0)), tk::ui::keyText(keys.value(1))),
                                    row.widget));
    // The keys are the window's own actions, so the buttons only name them.
    const auto step = [this, &row](const QString& icon, const QString& name, const QKeySequence& key,
                                   const QString& objectName, int direction) {
        QToolButton* button = tk::ui::iconButton(icon, tk::ui::tipWithKey(name, key), {},
                                                 tk::ui::Kind::Default, tk::ui::Size::Default, row.widget);
        button->setObjectName(objectName);
        button->setAccessibleName(name);
        connect(button, &QToolButton::clicked, this,
                [this, direction] { m_settings.stepEntryText(direction); });
        return button;
    };
    m_smaller = step(u"zoom-out"_s, tr("Smaller text"), keys.value(1), u"entryTextSmaller"_s, -1);
    m_larger = step(u"zoom-in"_s, tr("Larger text"), keys.value(0), u"entryTextLarger"_s, 1);
    m_entryText = new tk::ui::NumberLabel({}, tk::ui::Role::Body, row.widget);
    m_entryText->setObjectName(u"entryTextPercent"_s);
    m_entryText->setAlignment(Qt::AlignCenter);
    m_entryText->setMinimumWidth(tk::ui::scaled(kPercentWidth));
    m_resetText = tk::ui::button(tr("Reset"), tk::ui::Kind::Flat, tk::ui::Size::Default, {}, row.widget);
    m_resetText->setObjectName(u"entryTextReset"_s);
    m_resetText->setToolTip(
        tk::ui::tipWithKey(tr("Reset text size"), shortcutSequences(u"reset-text"_s).value(0)));
    connect(m_resetText, &QPushButton::clicked, this,
            [this] { m_settings.setEntryTextPercent(core::Settings::kDefaultEntryTextPercent); });
    for (QWidget* part : {static_cast<QWidget*>(m_smaller), static_cast<QWidget*>(m_entryText),
                          static_cast<QWidget*>(m_larger), static_cast<QWidget*>(m_resetText)}) {
        row.controls->addWidget(part);
    }
    row.controls->addStretch(1);
    m_entryLine = row.line;
    entries->addRow(row.widget, tr("Text size in entries larger smaller"));
    connect(&m_settings, &core::Settings::entryTextPercentChanged, this, &SettingsSheet::refreshEntryText);
    refreshEntryText();
}

void SettingsSheet::resizeEvent(QResizeEvent* event)
{
    tk::ui::SettingsSheet::resizeEvent(event);
    foldRows();
}

void SettingsSheet::foldRows()
{
    const auto direction =
        width() < tk::ui::scaled(kWideRow) ? QBoxLayout::TopToBottom : QBoxLayout::LeftToRight;
    for (QHBoxLayout* line : {m_entryLine.data(), m_shortcutLine.data()}) {
        if (line != nullptr) {
            line->setDirection(direction);
        }
    }
}

void SettingsSheet::refreshEntryText()
{
    const int percent = m_settings.entryTextPercent();
    m_entryText->setText(tr("%1%").arg(percent));
    m_smaller->setEnabled(percent > core::Settings::kMinEntryTextPercent);
    m_larger->setEnabled(percent < core::Settings::kMaxEntryTextPercent);
    m_resetText->setEnabled(percent != core::Settings::kDefaultEntryTextPercent);
}

} // namespace omnidict::ui
