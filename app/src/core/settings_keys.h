#pragma once

#include <QLatin1StringView>

// Every persisted key lives here exactly once. Format: "section/camelCase".
// Adding a key = adding a typed accessor pair on core::Settings + a test.
namespace omnidict::core::keys {

// window/
inline constexpr QLatin1StringView kWindowGeometry{"window/geometry"};
inline constexpr QLatin1StringView kWhatsNewSeenVersion{"window/whatsNewSeenVersion"};

// appearance/
inline constexpr QLatin1StringView kTheme{"appearance/theme"};
inline constexpr QLatin1StringView kTextSize{"appearance/textSize"};
inline constexpr QLatin1StringView kEntryTextPercent{"appearance/entryTextPercent"};
/// Pixels, written by Omnidict 1.2 and before; read until a percentage is chosen.
inline constexpr QLatin1StringView kEntryTextPixels{"appearance/entryTextSize"};

// search/
inline constexpr QLatin1StringView kShowBestMatch{"search/showBestMatch"};
inline constexpr QLatin1StringView kSearchDefinitions{"search/searchDefinitions"};
inline constexpr QLatin1StringView kSuggestSpellings{"search/suggestSpellings"};
inline constexpr QLatin1StringView kDictionaryFilter{"search/dictionaryFilter"};

// dictionaries/
inline constexpr QLatin1StringView kDictionaryOrder{"dictionaries/order"};
inline constexpr QLatin1StringView kDisabledDictionaries{"dictionaries/disabled"};

// quickLookup/
inline constexpr QLatin1StringView kQuickLookupNoKeyNoticeShown{"quickLookup/noKeyNoticeShown"};
/// Omnidict Pro: the last one-time line the main window showed (ADR-024).
inline constexpr QLatin1StringView kProNotice{"pro/notice"};
inline constexpr QLatin1StringView kQuickLookupKey{"quickLookup/key"};

// background/
inline constexpr QLatin1StringView kKeepInTray{"background/keepInTray"};
inline constexpr QLatin1StringView kStartAtLogin{"background/startAtLogin"};
inline constexpr QLatin1StringView kTrayNoticeShown{"background/trayNoticeShown"};

// history/
inline constexpr QLatin1StringView kRememberHistory{"history/remember"};

} // namespace omnidict::core::keys
