#pragma once

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariant>

#include <memory>

class QSettings;

namespace omnidict::core {

enum class Theme
{
    System,
    Light,
    Dark,
};

/// Typed facade over QSettings (DOCS/CODING_STANDARDS.md): the only place that
/// constructs a QSettings. Defaults live in settings.cpp; every setter that
/// changes a value emits a signal, so the rest of the app reacts instead of
/// polling.
class Settings : public QObject
{
    Q_OBJECT
    Q_DISABLE_COPY_MOVE(Settings)

public:
    /// Text size in entries, in percent of the app's text for reading, its bounds and one step
    /// of Ctrl+Plus and Ctrl+Minus (mocks/settings.html, Appearance).
    static constexpr int kDefaultEntryTextPercent = 100;
    static constexpr int kMinEntryTextPercent = 70;
    static constexpr int kMaxEntryTextPercent = 190;
    static constexpr int kEntryTextStep = 10;

    /// Settings kept in an INI file at `iniFilePath` (in the profile directory).
    explicit Settings(const QString& iniFilePath, QObject* parent = nullptr);
    ~Settings() override;

    // window/
    [[nodiscard]] QByteArray windowGeometry() const;
    void setWindowGeometry(const QByteArray& geometry);
    /// The app version whose What's new sheet was last shown; empty on a first run.
    [[nodiscard]] QString whatsNewSeenVersion() const;
    void setWhatsNewSeenVersion(const QString& version);

    // appearance/
    [[nodiscard]] Theme theme() const;
    void setTheme(Theme theme);
    /// Size of text and controls: 1 follows the desktop, up to 1.5.
    [[nodiscard]] qreal textSize() const;
    void setTextSize(qreal size);
    /// A size kept in pixels by Omnidict 1.2 and before carries over (15 px is 100%).
    [[nodiscard]] int entryTextPercent() const;
    void setEntryTextPercent(int percent); ///< clamped to the bounds above
    /// To the next whole step up (1) or down (-1).
    void stepEntryText(int direction);

    // search/
    /// Show the best match while typing (the entry follows the first result).
    [[nodiscard]] bool showBestMatch() const;
    void setShowBestMatch(bool enabled);
    [[nodiscard]] bool searchDefinitions() const;
    void setSearchDefinitions(bool enabled);
    [[nodiscard]] bool suggestSpellings() const;
    void setSuggestSpellings(bool enabled);
    /// The dictionary the search is restricted to; empty searches all of them.
    [[nodiscard]] QString dictionaryFilter() const;
    void setDictionaryFilter(const QString& dictId);

    // dictionaries/
    /// Dictionary ids in the order the user arranged them (result groups follow
    /// it); dictionaries not listed come after, by name.
    [[nodiscard]] QStringList dictionaryOrder() const;
    void setDictionaryOrder(const QStringList& dictIds);
    /// Installed dictionaries the user switched off: not searched, not in the filter.
    [[nodiscard]] QStringList disabledDictionaries() const;
    void setDisabledDictionaries(const QStringList& dictIds);

    // quickLookup/
    /// The main window already said that the desktop gave Quick Lookup no key; it says so once.
    [[nodiscard]] bool quickLookupNoKeyNoticeShown() const;
    /// Omnidict Pro: which one-time line the main window last showed ("trial-ended",
    /// "plan-ended:<date>", "ends-soon:<date>"), so each shows once (mocks/pro-prompts.html).
    [[nodiscard]] QString proNotice() const;
    void setProNotice(const QString& notice);
    void setQuickLookupNoKeyNoticeShown(bool shown);
    /// The key Omnidict registers itself where it records one (Windows, mocks/windows.html), in
    /// QKeySequence's portable text ("Ctrl+Alt+D"); empty when the user turned it off.
    [[nodiscard]] QString quickLookupKey() const;
    void setQuickLookupKey(const QString& key);

    // background/ (mocks/tray.html)
    /// Closing the window keeps the app running in the tray, where the desktop has one.
    [[nodiscard]] bool keepInTray() const;
    void setKeepInTray(bool enabled);
    /// The user asked for Omnidict to start at login, in the tray (the desktop holds the
    /// actual autostart entry; services::Autostart writes it).
    [[nodiscard]] bool startAtLogin() const;
    void setStartAtLogin(bool enabled);
    /// The desktop already said once that closing the window left the app in the tray.
    [[nodiscard]] bool trayNoticeShown() const;
    void setTrayNoticeShown(bool shown);

    // history/
    [[nodiscard]] bool rememberHistory() const;
    void setRememberHistory(bool enabled);

Q_SIGNALS:
    void themeChanged(omnidict::core::Theme theme);
    void entryTextPercentChanged(int percent);
    /// Any of showBestMatch, searchDefinitions or suggestSpellings changed.
    void searchOptionsChanged();
    void dictionaryFilterChanged(const QString& dictId);
    void rememberHistoryChanged(bool enabled);
    void keepInTrayChanged(bool enabled);
    void startAtLoginChanged(bool enabled);
    /// The order or the switched-off set changed.
    void dictionaryPreferencesChanged();

private:
    [[nodiscard]] bool boolValue(QLatin1StringView key, bool fallback) const;
    /// Stores the value; true when it changed.
    bool store(QLatin1StringView key, const QVariant& value, const QVariant& fallback);

    std::unique_ptr<QSettings> m_store;
};

} // namespace omnidict::core
