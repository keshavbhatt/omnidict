# DESIGN: Omnidict

Principle: **type, read, done**. One search field finds a word in every installed dictionary,
the best match is readable before Enter is pressed, and nothing else competes for attention.
Every screen has an HTML mock in `mocks/` (open `mocks/index.html`; the bar at the top of a page
switches theme, text size and window size). No screen or visible change is coded before its mock
is approved; approval is recorded per screen in `mocks/index.html` and `PROGRESS.md` (CLAUDE.md
standing rule).

Since 1.3.0 Omnidict is drawn with the Ktechpit design system (`libs/ktechpit-style`, ADR-026).
Its mocks are in `mocks/`, written by `mocks/build.py` from the system's mock kit (`mocks/ds/`, a
copy that is never edited here) and `mocks/od/`. `mocks/v1/` is the look up to 1.2.0.

## 1. Brand and tokens

- Name: Omnidict. Mark: the app icon (ADR-011), a blue book with an orange lookup badge.
- The brand colour is the icon's blue, `#1C71D8` (`#62A0EA` on dark), in the Refined mood. Every
  other colour, size, space and corner comes from the module's tokens (`tk/ui/style.h`).
- Omnidict adds three colours of its own (`app/src/ui/theme.h`):

| Colour | Used for |
|---|---|
| `headword` | the headword of an entry |
| `pattern` | grammar patterns such as `[masculine]` |
| `warm` | the favourite star and the frequency diamonds, and nothing else |

The entry is the side of the window with the stronger contrast in both themes: in light it is the
module's `panel` and the list its `bg`, in dark the other way round (owner, 2026-12-12: the entry as
the lighter side looked unusual in dark). The header shows the app icon itself, not a glyph.

The entry's text follows Text size in entries, in percent, on top of Size of text and controls.

## 2. Layout

```
+---------------------------------------------------------------+
| [ search ..................... ] [All dictionaries v]   [D] [=] |  header bar
+-----------------------+---------------------------------------+
| SPANISH - ENGLISH     | [<] [>]  Spanish - English      [c][*] |  entry bar
|  perro          *     |                                       |
|  perra                |   perro  ****                         |
| ENGLISH               |   /ˈpero/                             |
|  perron               |   1 NOUN [masculine]                  |
| ALSO FOUND IN DEFS    |   dog ...                             |
+-----------------------+---------------------------------------+
```

No menu bar on Linux and Windows: the header carries the Dictionaries button and the main
menu, and the shortcuts sheet lists every action. macOS keeps its native menu bar. Dialogs
are sheets over the window.

## 3. Screens

| Mock | Shows | Milestone |
|---|---|---|
| `main.html` | Results grouped by dictionary, entry with the new entry bar and attribution line | M2 |
| `main-empty.html` | Empty search: favourites, recent, welcome tips | M2 |
| `main-no-results.html` | Zero matches with "Did you mean" (look only; method open) | M2 |
| `main-link.html` | After following a link inside an entry, with Back | M2 |
| `filter.html` | The dictionary filter popup | M2 |
| `menu.html` | The main menu | M2 |
| `settings.html` | Settings sheet | M2 |
| `shortcuts.html` | Keyboard shortcuts sheet (F1, Ctrl+/) | M2 |
| `whats-new.html` | What's new sheet with a version picker | M2 |
| `bug-report.html` | Report a problem sheet | M2 |
| `about.html` | About with dictionary credits, open-source notices, diagnostics | M2/M3 |
| `main-no-dictionaries.html` | First run with nothing installed | M3 |
| `dictionaries.html` | Manage dictionaries: installed, order, updates | M3 |
| `dictionaries-available.html` | Manage dictionaries: catalogue and downloads | M3 |
| `quick-lookup-no-key.html` | Quick lookup when the desktop bound no key: one-time notice, Settings row | M3 |
| `main-narrow.html` | The window under 720 px wide, one side at a time | 1.3.0 |
| `more-apps.html` | More apps from Ktechpit | 1.2.0 |
| `account.html`, `pro-compare.html`, `pro-prompts.html` | Microsoft Store build only | 1.2.0 |
| `tray.html` | Tray icon and menu, the first-close notice, the Background settings | M5 |

## 4. Rules that survive the mocks

- The best match is shown while typing, but only an Enter or a click records it in Recent.
- Every entry ends with its dictionary's credit and licence (the content licence requires it).
- Favourites use the warm colour; nothing else does, so the star is always recognisable.
- No modal dialog for what can be a popup; sheets never stack.
- Every screen works at 1024 by 640 and scales up; below 720 px the list and entry share one
  column with Back returning to the list. The window goes down to 600 by 480, where the buttons
  of every sheet still fit.
- Dark and light are both first class; screenshots for the owner are taken in both.
- Keyboard: every action has a shortcut shown in its tooltip and in the shortcuts sheet;
  Escape clears the search or closes the sheet; the focus ring is the design system's.
- Colour is never the only signal: the favourite star changes shape (outline or filled),
  states carry words.
- Nothing in the UI mentions accounts or app licensing (CLAUDE.md).
