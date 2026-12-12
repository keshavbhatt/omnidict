# Changelog

All notable changes to Omnidict. The format follows [Keep a Changelog](https://keepachangelog.com/);
versions follow [Semantic Versioning](https://semver.org/).

## [1.3.0] - 2026-12-13

A fresh look, and downloads that tell you more.

### Added
- Downloads show how much has come, how fast, and how long is left. The Dictionaries button shows a ring while one runs.
- A download that was stopped is offered again with Continue, and Omnidict asks before it quits during one.
- Settings has a search field, and Size of text and controls makes the whole app larger, up to 150%.

### Changed
- A new look for every window, in light and dark.
- Text size in entries is now a percentage, on top of the size of everything else. The size you chose is kept for entries; the result list now follows Size of text and controls.
- Links inside an entry are coloured, and underlined under the pointer.
- Report a problem puts the details in the report for you, with nothing to paste.
- On Windows, the quick lookup shortcut has a Turn off button.

### Fixed
- A download that stopped on a server error keeps what had arrived, so it carries on from there.
- On Windows, a dictionary can be removed, and an update no longer leaves the old version on the disk. If something else keeps a dictionary from being removed, Omnidict now says so. (#5)
- On Windows, Show in folder opens the folder the dictionaries are really in. (#5)

## [1.2.0] - 2026-11-18

Omnidict comes to Windows.

### Added
- Omnidict for Windows 10 and 11, from the Microsoft Store. Quick lookup reads the word selected in the app you are in, and Settings can start Omnidict at login.
- More apps from Ktechpit: About shows two of them in place of the More apps button, and the main menu lists them all, each with a way to get it.

## [1.1.0] - 2026-10-24

Quick lookup keeps working with the window closed.

### Added
- Omnidict can keep running in the tray when its window is closed, so the quick lookup shortcut keeps working. On by default where the desktop shows tray icons; Settings turns it off.
- Settings can start Omnidict at login, in the tray, ready for quick lookup.
- A Donate item in the main menu.

### Fixed
- The quick lookup shortcut works again after Omnidict is restarted. On KDE Plasma it only worked the first time Omnidict ran.
- The quick lookup popup can be used while Settings or another Omnidict window is open.
- When the desktop gives quick lookup two keys, Settings shows both.

## [1.0.1] - 2026-10-21

Quick lookup fixes.

### Fixed
- When the desktop accepts the quick lookup shortcut but gives it no key (KDE does this, for example for the snap), Omnidict now says so once and shows where to choose one. Settings shows "No key" and names the entry to look for in System Settings.
- An installed Omnidict started from a terminal or a file manager now lists its quick lookup shortcut under Omnidict, not under the program that started it.

## [1.0.0] - 2026-10-15

The first stable version.

### Changed
- The first-run suggestions are English WordNet, English Wiktionary and Spanish-English.
- The list of available dictionaries opens at once instead of pausing while it fills.

## [0.1.0] - 2026-09-30

The first version: an offline dictionary with more than six hundred free dictionaries to
choose from, in hundreds of languages.

### Added
- A catalogue of dictionaries to download: Wiktionary for over three hundred languages, hundreds of FreeDict bilingual dictionaries, English WordNet, JMdict (Japanese), CC-CEDICT (Chinese) and Kengdic (Korean).
- Filter the catalogue by language and provider, and see each dictionary's size and number of entries before downloading.
- Downloads run in the background, resume after an interruption and are checked before they are installed; updates are offered when a newer version is out.
- Reorder dictionaries, switch them off, or remove them.
- Results appear as you type, grouped by dictionary, with the best match first.
- Accents are optional: resume finds résumé; an inflected form finds its entry: ran finds run.
- Wildcards: ? stands for one letter and * for any run of letters.
- "Did you mean" suggestions when a word is misspelled, in every script.
- Words that appear only inside definitions are listed under "Also found in definitions".
- Favourites and recent lookups; Ctrl+D stars the entry on screen.
- Links inside an entry open that word, and Back returns; the mouse's back and forward buttons work as in a browser.
- Light and dark themes that follow the desktop, and a text size you can change.
- Keyboard shortcuts for everything, listed with F1.
- An About screen that credits every dictionary and links its source, and a bug report sheet.
- Quick lookup: select a word in any app and press Ctrl+Alt+D to see its meaning in a small window; `omnidict --popup` opens it from a custom shortcut on desktops without global shortcuts.
