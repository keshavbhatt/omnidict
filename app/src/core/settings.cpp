#include "core/settings.h"

#include "core/logging.h"
#include "core/settings_keys.h"

#include <QSettings>

#include <algorithm>

namespace omnidict::core {

namespace {

// The defaults table: every setting's value before the user changes it.
constexpr Theme kDefaultTheme = Theme::System;
constexpr qreal kDefaultTextSize = 1.0;
constexpr qreal kMaxTextSize = 1.5;
constexpr int kPixelsAtHundredPercent = 15; // the default of Omnidict 1.2 and before
constexpr bool kDefaultShowBestMatch = true;
constexpr bool kDefaultSearchDefinitions = true;
constexpr bool kDefaultSuggestSpellings = true;
constexpr bool kDefaultRememberHistory = true;
constexpr bool kDefaultKeepInTray = true;
constexpr bool kDefaultStartAtLogin = false;
constexpr auto kDefaultQuickLookupKey = "Ctrl+Alt+D"; // as on Linux (owner, 2026-09-30)

} // namespace

Settings::Settings(const QString& iniFilePath, QObject* parent)
    : QObject(parent)
    , m_store(std::make_unique<QSettings>(iniFilePath, QSettings::IniFormat))
{
    qCDebug(lcCore) << "settings:" << m_store->fileName();
}

Settings::~Settings()
{
    m_store->sync();
}

bool Settings::boolValue(QLatin1StringView key, bool fallback) const
{
    return m_store->value(key, fallback).toBool();
}

bool Settings::store(QLatin1StringView key, const QVariant& value, const QVariant& fallback)
{
    if (m_store->value(key, fallback) == value) {
        return false;
    }
    if (value == fallback) {
        m_store->remove(key); // the file only holds what differs from the defaults
    } else {
        m_store->setValue(key, value);
    }
    return true;
}

QByteArray Settings::windowGeometry() const
{
    return m_store->value(keys::kWindowGeometry).toByteArray();
}

void Settings::setWindowGeometry(const QByteArray& geometry)
{
    store(keys::kWindowGeometry, geometry, QByteArray());
}

QString Settings::whatsNewSeenVersion() const
{
    return m_store->value(keys::kWhatsNewSeenVersion).toString();
}

void Settings::setWhatsNewSeenVersion(const QString& version)
{
    store(keys::kWhatsNewSeenVersion, version, QString());
}

Theme Settings::theme() const
{
    const int value = m_store->value(keys::kTheme, static_cast<int>(kDefaultTheme)).toInt();
    if (value < static_cast<int>(Theme::System) || value > static_cast<int>(Theme::Dark)) {
        return kDefaultTheme;
    }
    return static_cast<Theme>(value);
}

void Settings::setTheme(Theme theme)
{
    if (store(keys::kTheme, static_cast<int>(theme), static_cast<int>(kDefaultTheme))) {
        Q_EMIT themeChanged(theme);
    }
}

qreal Settings::textSize() const
{
    bool number = false;
    const qreal value = m_store->value(keys::kTextSize, kDefaultTextSize).toReal(&number);
    return number ? std::clamp(value, kDefaultTextSize, kMaxTextSize) : kDefaultTextSize;
}

void Settings::setTextSize(qreal size)
{
    store(keys::kTextSize, std::clamp(size, kDefaultTextSize, kMaxTextSize), kDefaultTextSize);
}

int Settings::entryTextPercent() const
{
    int percent = kDefaultEntryTextPercent;
    if (m_store->contains(keys::kEntryTextPercent)) {
        percent = m_store->value(keys::kEntryTextPercent).toInt();
    } else if (m_store->contains(keys::kEntryTextPixels)) {
        percent = qRound(m_store->value(keys::kEntryTextPixels).toInt() * 100.0 / kPixelsAtHundredPercent);
    }
    return std::clamp(percent, kMinEntryTextPercent, kMaxEntryTextPercent);
}

void Settings::setEntryTextPercent(int percent)
{
    const int clamped = std::clamp(percent, kMinEntryTextPercent, kMaxEntryTextPercent);
    if (clamped == entryTextPercent()) {
        return;
    }
    m_store->remove(keys::kEntryTextPixels); // its place is taken
    store(keys::kEntryTextPercent, clamped, kDefaultEntryTextPercent);
    Q_EMIT entryTextPercentChanged(clamped);
}

void Settings::stepEntryText(int direction)
{
    // From 107%, carried over from pixels, up goes to 110% and down to 100%.
    const int at = entryTextPercent();
    const int below = (at / kEntryTextStep) * kEntryTextStep;
    if (direction > 0) {
        setEntryTextPercent(below + kEntryTextStep);
    } else {
        setEntryTextPercent(at == below ? below - kEntryTextStep : below);
    }
}

bool Settings::showBestMatch() const
{
    return boolValue(keys::kShowBestMatch, kDefaultShowBestMatch);
}

void Settings::setShowBestMatch(bool enabled)
{
    if (store(keys::kShowBestMatch, enabled, kDefaultShowBestMatch)) {
        Q_EMIT searchOptionsChanged();
    }
}

bool Settings::searchDefinitions() const
{
    return boolValue(keys::kSearchDefinitions, kDefaultSearchDefinitions);
}

void Settings::setSearchDefinitions(bool enabled)
{
    if (store(keys::kSearchDefinitions, enabled, kDefaultSearchDefinitions)) {
        Q_EMIT searchOptionsChanged();
    }
}

bool Settings::suggestSpellings() const
{
    return boolValue(keys::kSuggestSpellings, kDefaultSuggestSpellings);
}

void Settings::setSuggestSpellings(bool enabled)
{
    if (store(keys::kSuggestSpellings, enabled, kDefaultSuggestSpellings)) {
        Q_EMIT searchOptionsChanged();
    }
}

QString Settings::dictionaryFilter() const
{
    return m_store->value(keys::kDictionaryFilter).toString();
}

void Settings::setDictionaryFilter(const QString& dictId)
{
    if (store(keys::kDictionaryFilter, dictId, QString())) {
        Q_EMIT dictionaryFilterChanged(dictId);
    }
}

QStringList Settings::dictionaryOrder() const
{
    return m_store->value(keys::kDictionaryOrder).toStringList();
}

void Settings::setDictionaryOrder(const QStringList& dictIds)
{
    if (store(keys::kDictionaryOrder, dictIds, QStringList())) {
        Q_EMIT dictionaryPreferencesChanged();
    }
}

QStringList Settings::disabledDictionaries() const
{
    return m_store->value(keys::kDisabledDictionaries).toStringList();
}

void Settings::setDisabledDictionaries(const QStringList& dictIds)
{
    if (store(keys::kDisabledDictionaries, dictIds, QStringList())) {
        Q_EMIT dictionaryPreferencesChanged();
    }
}

QString Settings::proNotice() const
{
    return m_store->value(keys::kProNotice).toString();
}

void Settings::setProNotice(const QString& notice)
{
    store(keys::kProNotice, notice, QString());
}

bool Settings::quickLookupNoKeyNoticeShown() const
{
    return boolValue(keys::kQuickLookupNoKeyNoticeShown, false);
}

void Settings::setQuickLookupNoKeyNoticeShown(bool shown)
{
    store(keys::kQuickLookupNoKeyNoticeShown, shown, false);
}

QString Settings::quickLookupKey() const
{
    return m_store->value(keys::kQuickLookupKey, QString::fromLatin1(kDefaultQuickLookupKey)).toString();
}

void Settings::setQuickLookupKey(const QString& key)
{
    store(keys::kQuickLookupKey, key, QString::fromLatin1(kDefaultQuickLookupKey));
}

bool Settings::keepInTray() const
{
    return boolValue(keys::kKeepInTray, kDefaultKeepInTray);
}

void Settings::setKeepInTray(bool enabled)
{
    if (store(keys::kKeepInTray, enabled, kDefaultKeepInTray)) {
        Q_EMIT keepInTrayChanged(enabled);
    }
}

bool Settings::startAtLogin() const
{
    return boolValue(keys::kStartAtLogin, kDefaultStartAtLogin);
}

void Settings::setStartAtLogin(bool enabled)
{
    if (store(keys::kStartAtLogin, enabled, kDefaultStartAtLogin)) {
        Q_EMIT startAtLoginChanged(enabled);
    }
}

bool Settings::trayNoticeShown() const
{
    return boolValue(keys::kTrayNoticeShown, false);
}

void Settings::setTrayNoticeShown(bool shown)
{
    store(keys::kTrayNoticeShown, shown, false);
}

bool Settings::rememberHistory() const
{
    return boolValue(keys::kRememberHistory, kDefaultRememberHistory);
}

void Settings::setRememberHistory(bool enabled)
{
    if (store(keys::kRememberHistory, enabled, kDefaultRememberHistory)) {
        Q_EMIT rememberHistoryChanged(enabled);
    }
}

} // namespace omnidict::core
