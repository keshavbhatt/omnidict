# Progress

Newest first. One entry per working session.

## Milestone status

| Milestone | Status |
|---|---|
| M0 Scaffold | done locally; CI not yet run (no remote) |
| M1 Kaikki + packaging + catalog | done: three real bundles, catalog served and verified locally |
| M2 Qt client (search, entry view, app shell) | done: every approved M2 mock built; lazy opening measured and not needed yet (B10) |
| M3 Manage dictionaries + downloader + About | download/install backend done; dialog UI still to do |
| M4 More converters, real catalog | done locally: every converter written (KEngDic added 2026-09-28); 328 Wiktionary languages listed, built in full by CI once the repository exists; hosting on GitHub Releases decided (ADR-016), publishing waits for the owner |
| M5 Packaging | done: desktop file, metainfo, snap (built in CI), Flatpak manifest, snap and release workflows, store screenshots (ADR-017); AppImage workflow (ADR-018, owner 2026-09-30), not yet run |
| M6 Web app | todo |

## 2026-12-12 - 1.3.0 prepared

- Owner: "continue further refinements and once done prepare new release", to publish in the evening.
- Found with the published dictionaries, which the sample one could not show: in a window wider than
  the text column every entry was wrapped too wide and cut off at the right (the column was set after
  the text was wrapped); the lines stood 30 px apart where the mock says 24 (Qt counts a line height
  from the font's own line); a sense without a part of speech had its number on a line of its own.
  Fixed; `tst_guards` walks a 1600 by 900 window too and checks that the entry fits its column.
- GitHub #5 (Windows): a dictionary could not be removed, nor the old version after an update, because
  its database was open. The lookup service closes first; older versions go once the new one is open;
  a failure is told. Show in folder opens the Store package's real folder (`services/real_path`). The
  Windows code is built and tested by CI only: not yet run on Windows.
- An independent review of the branch found, and these are fixed with tests: Enter on Keep downloading
  quit the app (ktechpit-style: Enter presses the button with the focus); an error page from the
  server replaced a part download; quitting during an install used a deleted object; no Back in one
  column for a word whose dictionary is gone; Download it again stuck after Cancel; a sheet left open
  over "Open in Omnidict". The tray menu's icons follow the theme again (not seen on a desktop).
- The result list no longer follows the entry's old text size: the changelog says so.
- Store pictures: `scripts/store-screenshots.sh` installs its dictionaries through the app and needs no
  built ones; the Microsoft Store set for 1.3.0 is in `DOCS/private/microsoft-store-images/1.3.0`.
- The module fix is on the branch `enter-on-focused-button` of the local ktechpit-style repository,
  made from the version Omnidict has; its `main` has newer work of its own and needs the merge.

## 2026-12-12 - Design system, second half: the app

- The app is drawn with `ktechpit-style` (ADR-026), on the branch `design-system`, local only. The
  app's own style, theme, icons and dialogs are deleted. Quick lookup, the tray and the Microsoft
  Store's Account and Pro screens are ported too; that variant builds and passes its tests on Linux.
- New in the app because the mocks have it: Undo for Clear history, time left on downloads,
  Continue for a kept download, a question before quitting during one, the details put into a
  problem report, a Turn off button for the recorded shortcut (Windows), and on Free the filter
  switches to the dictionary that is picked.
- Checked: 21 test programs, warnings as errors, clang-format and clang-tidy at the CI's versions.
  `tst_guards` walks 56 states in five looks (light, dark, 125%, 150%, 600 by 560) and finds
  nothing. Every state was looked at in light; dark, 150% and narrow were sampled; the app was
  also run on the Simple English Wiktionary.
- Fixed while looking: catalogue rows squeezed to one line's height, a second scroll bar in
  Settings in a low window, a scroll bar with nothing to scroll, the shortcut field cut off in a
  narrow window, Pro lines piling up, and the focus landing on the Dictionaries button at first
  start.
- After the owner's look: in dark the list and the entry swapped shades, so the entry is the darker
  side, and the header, About and Account show the app's real icon. Mocks changed to match. The
  module gained what it needed for that (`brandMark` and `IconTile` take a picture) and was pulled
  from the local repository: its commits are not pushed yet.
- The pull also made Settings give way in a low window, so our own `SheetHeight` is gone. It widened
  Settings' side list, which cut off controls in a narrow window: they go under their words there,
  and `tst_guards` now finds content cut off at the side.
- Differs from the mocks: What's new has the module's gift icon in About and sparkles in the menu.
- Wanted in the module: a two-line `ListRow` keeps its height (its least height is one line's); a
  `Switch` without words keeps no room for them; `NoteBox`
  keeps its icon on the first line with rich text at larger sizes (the one fault `tst_guards`
  skips); the separators of a menu with a Pro mark reach its edge; the glyphs library, power and
  a filled star, and a button icon in a colour of its own; an email button in Report a problem; a
  name of the app's own for the notices link in About; a splitter; extra content in EmptyState;
  `compile_commands.json` out of its repository.
- Waits for the owner: a look at the app on the desktop (tray, quick lookup's shortcut and Wayland
  are not covered headlessly), new store screenshots, then the release.

## 2026-12-12 - Design system, first half: the mocks (approved)

- Owner: the next version moves Omnidict onto `ktechpit-style`, after Transcriber. Branch
  `design-system`. No app code is changed yet.
- The approved mocks moved to `DOCS/mocks/v1/`. All screens are redrawn with the system's mock kit
  in `DOCS/mocks/` (24 pages, `python3 DOCS/mocks/build.py`), all marked Unapproved. Newly drawn:
  the narrow window, every dictionary switched off, downloads that run, wait and fail, no
  internet, quick lookup without a word or a match, and the shared Account sheets (Windows).
- Checked: `DOCS/mocks/od/check.sh` (light and dark, 10 and 13 pt, 150%, 1280 and 1024 wide) reports
  only open menus covering what is under them; `node DOCS/mocks/ds/check-contrast.js` finds no
  failing pair.
- UX audit of the mocks (owner asked): every state and the journeys, read against the app's code.
  Fixed in the mocks: the dictionary filter folded to the same icon as Dictionaries and hid the
  choice; states that contradicted the window behind them; Search definitions offered when they
  were searched already. Drawn because the app has them: installing, an update offered in the
  catalogue or failed, the shortcut turned off, Check again at work and failing, a sheet in the
  narrow window.
- Flaws the audit found in 1.2.0 itself, fixed in the mocks, to fix in the code with the second
  half: only Backspace turns the Windows shortcut off; the
  problem report asks the person to paste what the app could put in; "History cleared" shows
  behind Settings; a failed Check again says nothing; on Free the filter says All dictionaries.
- Second audit, a fresh pass over every state and journey (owner asked). Newly drawn: quitting
  during a download, a download kept after a restart, not enough space, an old catalogue without
  internet, a saved word whose dictionary is gone, one dictionary switched off, and on Free the
  filter and a new dictionary. A download's size on disk is told before it starts. The mocks now
  agree on one set of dictionaries and sizes.
- **Approved 2026-12-12.** Owner: "review and approve the mocks, to me they look fine. and build
  the application". The three open notes were answered yes and are in the design system too: links
  inside an entry are underlined only on hover and focus, the window may be narrower than 960, the
  entry text size is in percent.
- Needed in the module before the code: icons library, power, clock and a filled star; an email
  button in Report a problem; a name of the app's own for the Legal notices link.

## 2026-11-18 - Omnidict live on the Microsoft Store

- Owner: certification passed and Omnidict is public on the Microsoft Store
  (https://apps.microsoft.com/detail/9P5NP69TJVS6). Checked the live page: listing, screenshots,
  ESRB E10+ and In-App Purchases shown, and the trailer plays at the top with the window clear
  of the faded sides.
- README: "Get it from Microsoft" badge next to Flathub and the Snap Store, and the intro now
  says Linux and Windows.
- `windows-store` merged into `main` (fast-forward, owner: "merge it"; the owner pushes).
- Release 1.2.0 prepared: changelog dated, metainfo release (appstreamcli validate passes),
  `project(VERSION)` 1.2.0. The new things Linux users see are the More apps from Ktechpit cards
  and list (ADR-023); the release text names Windows and leaves Omnidict Pro out, as the standing
  rule says. The feature lists in the metainfo and snap descriptions are unchanged. `make test`
  passes; `make lint` passes except the host clang-tidy (LLVM 23), the known mismatch with CI's
  22.1.8, and no C++ changed.
- Privacy URL: the owner says the apps' policy is https://ktechpit.com/USS/public/privacy.php,
  which already covers the Account ID and licence checks; the first submission used
  https://ktechpit.com/privacy/. Corrected in a Partner Center update draft (submission
  1152921505702439156, saved and checked after a reload, not submitted). The 1.2.0 MSIX goes into
  the same draft once `main` is pushed and CI builds it; submitting stays the owner's.
- Snap arm64 dropped (ADR-025, owner chose option A): the push of `main` made the arm64 snap
  build fail because KDE no longer publishes `kde-qt6-core24-sdk` for arm64 (KDE bug 528483,
  closed as intentional). amd64 built and went to edge. arm64 snap users stay on 1.1.0.
- CI 44317765235 on `main` (08b5b90) green: Omnidict-1.2.0-x64.msix (unsigned, for Partner
  Center) and the signed test copy, identity `12809keshavnrj.Omnidict` 1.2.0.0, in
  `~/Downloads/omnidict-windows-msix-1.2.0`. The owner tests it on Windows and uploads it to the
  update draft.
- Release 1.2.0 out (owner tagged `v1.2.0` on 8b37f52): GitHub release with the AppImage; snap
  1.2.0 on stable for amd64 (revision 26) after six re-runs, as GitHub's runners could not reach
  the Snap Store for about two hours. arm64 stays on 1.1.0 (ADR-025). Flathub update committed on
  the owner's clone, branch `update-1.2.0`, for the owner to push and open as a PR.

## 2026-11-16 - Omnidict Pro on the Microsoft Store build

- Owner: no Microsoft payout profile, so the Store listing is free and Omnidict Pro is sold on
  ktechpit.com through the Ktechpit licensing module, Windows only (ADR-024, replacing the
  paid listing of 2026-11-14). Decisions: 14-day trial; Free searches one dictionary at a
  time (first two, then one, owner); Pro adds all dictionaries and quick lookup; plans
  Forever or for a time; included in Ktechpit Pass; app code OMNIDICT on the server.
- Mocks `pro.html` and `pro-prompts.html` approved the same day, then built: the module
  copied unchanged from PixelFx and `services::LicenseService`, both behind
  `OMNIDICT_LICENSING` (on for WIN32 only); `services::ProStatus` (GPL) for the UI;
  `ui::ProDialog`, `ui::DictionaryProPrompt`, `ui::free_limit`; quick lookup's Free state,
  the Settings Pro mark, the main menu entry and the one-time lines. The style sheet gained
  its missing `success` colour. Checked headlessly against the mocks in every state; new
  `tst_pro`, and Free cases in `tst_dictionaries_dialog` and `tst_smoke`. A build with
  `OMNIDICT_LICENSING=ON` compiles on Linux too.
- Owner tested the CI 43875027096 MSIX on Windows (trial, Account ID `win...`) and asked for the
  plans line under the Account ID to go: removed from the sheet and from `mocks/pro.html`.
- The owner spotted more in the Windows screenshot; `mocks/pro.html` updated first and approved,
  then built: Copy and Get the Pass at full height (Get the Pass centred), the focus on Choose
  a plan, `ui::monospaceFont()` (Cascadia Mono or Consolas on Windows instead of Courier New, also
  for About's diagnostics, the bug report and Settings), a minus sign for not included, the
  table's marks level with each row's name, the app's check glyph for included (as PixelFx), a
  visible meter track, and the layers glyph in the Pass box.
- Owner tested the CI 43890070183 MSIX (commit 5dd8120) on Windows: works as expected. Its
  unsigned `Omnidict-1.1.0-x64.msix` is the one for Partner Center.
- Partner Center draft filled in (owner uploaded the package): the English listing rewritten for
  search (owner: "add SEO friendly description so we get more installs"), privacy policy URL
  (the personal-information answer is Yes once the package declares internet use), the age
  ratings questionnaire (IARC 12+: a full dictionary defines profanities and drugs), six
  3840x2160 screenshots with captions, the tile and box art, and a 25-second trailer with its
  thumbnail and 16:9 Super hero art, all as for PixelFx (owner). Every section is Complete;
  submitting stays the owner's. Store assets and their tools are in `DOCS/private/` (not in git).
- The owner submitted Omnidict 1.1.0 to the Microsoft Store for certification (2026-11-16).

## 2026-11-14 - Windows test package approved; paid on the Store

- CI run 43561921601 green (Windows 19/19); the owner tested its MSIX on Windows: More apps and
  the selected word work. Owner: Omnidict is a paid app on the Microsoft Store, no free trial,
  priced in Partner Center (ADR-022); `packaging/windows/store-listing.md` no longer says it
  is free. No code change.

## 2026-11-13 - More apps from Ktechpit; the selected word on Windows

- Owner tested the self-signed MSIX on Windows: everything as expected, except quick lookup
  opens empty when a word is only selected (Windows has no primary selection; the approved
  mock takes the clipboard). Options written up in `DOCS/windows-selection.md` (UI
  Automation, then the clipboard; a simulated Ctrl+C only opt-in), waiting for the owner.
- Owner: integrate the KtechpitApps module as in PixelFx (ADR-023). Module v1.1.1 added as a
  squashed subtree in `app/src/modules/KtechpitApps`. Mocks `more-apps.html`, `about.html`
  note 5 and `menu.html` note 4 approved by the owner the same day ("mocks look fine"), then
  built: two cards under About's tabs in place of the More apps button, the main menu entry
  with the grid glyph, `ui::MoreAppsDialog` (See all closes About first), the module's object
  names styled in `ui::style`, KtechpitApps in About's Open source tab, and
  `OMNIDICT_DEBUG_OPEN=moreapps`. Checked headlessly against the mocks; new tests in
  `tst_sheets` and `tst_smoke`. README, snap, metainfo and Store texts now mention the weekly
  app list.
- Owner approved `windows.html` note 5 revised: quick lookup on Windows reads the selected word
  of the app with the focus through UI Automation (`services::focusedSelection`,
  `selection_windows.cpp`: a worker thread, at most 300 ms, Omnidict's own windows skipped),
  then the clipboard as before. The Settings hint and Store texts say "select or copy".

## 2026-11-12 - Windows build and the Microsoft Store

- Owner, 2026-11-12: package Omnidict for Windows and publish it on the Microsoft Store, as
  PixelFx is (ADR-022). "Omnidict" reserved in Partner Center the same day (Store ID
  9P5NP69TJVS6, identity `12809keshavnrj.Omnidict`); a package is due within three months.
- On branch `windows-store`: CI `windows` job (MSVC 2022, Qt 6.11.2 through
  `scripts/ci/fetch-qt.py`, SQLite/ICU/zstd from vcpkg via `app/vcpkg.json`, ctest), then
  `scripts/ci/package-windows.ps1` builds the MSIX for Partner Center and a self-signed copy to
  try out. Manifest `packaging/windows/AppxManifest.xml.in`; logos and `.ico` from
  `scripts/windows-store-assets.py`; the program is a GUI (WIN32) executable with its icon.
- Mock `mocks/windows.html` approved by the owner the same day (default key Ctrl+Alt+D, as
  on Linux), then built: `services::HotkeyBackend` (RegisterHotKey on Windows, a fake in
  tests), `GlobalShortcuts` records its own key (`useBackend`, `setKey`, `State::Taken`,
  `pause`/`resume` while Settings listens), `ui::KeyRecorder`, the Settings rows for each
  state, and start at login through the startup task (`autostart_windows.cpp`, C++/WinRT;
  the manifest declares `OmnidictStartup`). Settings states checked headlessly against the
  mock; new tests in `tst_global_shortcuts` and `tst_sheets`.
- First Windows CI run (the packaging commit): MSVC built everything first time, 15 of 19
  suites passed, `tst_normalize` among them, so ICU 79 matches the pipeline. The four
  failures were test assumptions, fixed: `/proc` as an unwritable place, golden files checked
  out with CRLF (`.gitattributes` keeps `tests/` LF), desktop-file autostart tests (skipped on
  Windows, a startup-task test instead), and a single-instance test sending from the primary's
  own thread (PixelFx found the same: a named pipe needs the other side to accept). The Linux
  job failed installing a snap (a Snap Store network error).
- Local `make lint`: the host clang-tidy (LLVM 23) still fails on files this work does not
  touch; the changed files pass with CI's clang-tidy 22.1.8.

## 2026-10-24 - Simple English Wiktionary, README banner

- Release 1.1.0 prepared (owner, 2026-10-24): changelog dated, metainfo release
  (appstreamcli validate passes), `project(VERSION)` 1.1.0, a tray line in the metainfo and
  snap descriptions (the Snap Store listing text is edited by hand). Flathub manifest in the
  owner's flathub clone: tag v1.1.0, its commit, and `--talk-name=org.kde.StatusNotifierWatcher`,
  committed locally; pushing it and opening the PR wait for the owner.

- README: banner (`screenshots/readme/banner.svg`, rendered with Inkscape to `banner.png`,
  1280x640, also fits GitHub's social preview), store badges, the four store screenshots
  and the feature list; the stale pre-release status replaced.
- New dictionary `wikt-simple-en`, Simple English (Wiktionary), asked for by a user for a
  young reader (owner, 2026-10-24). Kaikki converter: a dictionary now has an edition
  (`dictionary` or `simplewiktionary`), which sets its URL and cache folder;
  `simple_records` reshapes that edition's records (DOCS/sources.md "Simple English").
  Built locally: 25,682 entries, 6.9 MB `.odict`; `tst_real_bundles` passes with its new
  `tests/known_headwords.json` row, and the app shows it (headless grab of "dog").
  Not published: the dictionaries workflow builds it alone with `dicts: wikt-simple-en`
  when the owner starts it, and merges it into the published catalogue.
- Quick lookup key dead after a restart (owner report, KDE Plasma 6.7.5 Wayland, snap 1.0.1):
  on start the service skipped `BindShortcuts` when `ListShortcuts` already had the shortcut
  from an earlier run, but xdg-desktop-portal-kde 6.7.4+ only fires keys bound in the current
  session (found first in glate-ng, its commit 31b02a2). Seen live: with the snap running,
  kglobalaccel's `snap_omnidict` component was inactive though `kglobalshortcutsrc` holds
  Ctrl+Alt+D and Meta+Shift+O. Now it binds on every start; the fake portal behaves like KDE
  (saved shortcuts listed, only bound ones fire) and `aSavedShortcutIsBoundAgain` covers it
  (fails on the old code). Checked live with the dev build and a temporary desktop file: the
  component is active while it runs. glate-ng's other fix (show the window anew for focus) is
  not needed: the popup closes when it loses focus, so it always appears anew.
- Tray (owner, 2026-10-24): mock `tray.html` approved and built (ADR-020): `ui::Tray`,
  `services::Autostart`, `--background`, a Background group in Settings, close hides the
  window while the tray shows, `MainWindow::quit()` for Ctrl+Q, the tray's Quit and logout.
  Tests: `tst_autostart` (file, AppImage quoting, snap path, Flatpak portal choice) and two
  smoke tests with a forced tray (close hides, notice once, empty quick lookup from the tray,
  switch off; no tray changes nothing). Checked live on KDE Plasma 6.7.5 Wayland with the dev
  build: the tray item registers, its menu matches the mock, closing the window (a KWin
  script) leaves the app running, `--background` opens no window, Quit from the menu ends
  the app. The snap's `autostart:` and the Flatpak's StatusNotifierWatcher permission are in
  the repo; the Flathub copy waits for the owner.
- Owner's check of the 1.1.0 edge snap (`1.1.0+gite270d53`): (1) no tray icon: the snap
  registered its item but sent only the icon name `com.ktechpit.omnidict-symbolic`, which
  Plasma cannot find outside the sandbox; it now sends the colour icon as pixels (checked
  over D-Bus: no IconName, IconPixmap 16 to 64 px). (2) No icons in the tray menu: the main
  menu's glyphs added. (3) Settings showed "Meta | Shift | O, Ctrl | Alt | D" for two keys:
  key caps split alternatives on ", " with "or" between. (4) The popup could not be used
  while Settings was open: every sheet was application modal; now window modal, with a test.
  CI's clang-tidy 22.1.8 also flagged `tst_smoke.cpp:265` (use auto), fixed.
- Donate in the main menu (owner, 2026-10-24): `menu.html` note 3 approved and built, a
  Lucide heart glyph (`REUSE.toml` row), `AboutDialog::donateUrl()` shared with the About
  window, test `donateOpensTheDonationPage`; in the 1.1.0 notes.
- Snap publishing as in glate-ng (owner, 2026-10-24; ADR-021): tags to stable, edge versions
  `X.Y.Z+git<hash>`, the tag checked against `project(VERSION)`, artifacts kept 14 days,
  older branch builds cancelled.
- Host: Arch's `/usr/bin/cmake` fails to start (`libnettle.so.8` gone with nettle 4); the
  build directory uses the cmake snap, so run `make test`/`make lint` with
  `PATH=/var/lib/snapd/snap/bin:$PATH`.

## 2026-10-21 - Release 1.0.1

- Release checklist: changelog section dated 2026-10-21, metainfo release added (appstreamcli
  validate passes), `project(VERSION)` 1.0.1. Snap description unchanged: it lists features,
  and this release only fixes the quick lookup shortcut. Tag `v1.0.1` pushed at the owner's
  request (release, snap to candidate, AppImage by the workflows); Flathub update waits for the
  owner.

## 2026-10-21 - Quick lookup with no key (issue #1)

- Issue #1 (snap, KDE Wayland: the shortcut does nothing) reproduced with the 1.0.0 snap on
  this host: KDE registered the snap's shortcut as `snap.omnidict` with no key. KDE keeps the
  suggested Ctrl+Alt+D as an unticked default and binds nothing until the user picks a key;
  the app treated that as Active and Settings said only "Not set". Pressing the shortcut over
  D-Bus (kglobalaccel `invokeShortcut`) opened the popup with the selected word, so the snap
  works end to end once a key is set. Reply posted on the issue.
- Mock `quick-lookup-no-key.html` approved (owner, 2026-10-21) and built: a new
  `GlobalShortcuts::State::NoKey`; Settings shows "No key" with a mark in the warning colour, a
  primary "Choose a key..." and the entry name KDE lists (`snap.omnidict` for the snap, among
  the system services); the main window says so once with a toast that stays until closed
  (`Toast::showUntilClosed`), closed early when a key arrives. Setting
  `quickLookup/noKeyNoticeShown`.
- Found while checking: an unsandboxed Omnidict's `Registry.Register` always failed with
  "Connection already associated with an application ID", because Qt reads the portal's
  colour scheme on the shared connection first. KDE then filed the shortcut under the
  launching program (Konsole, Dolphin entries on this host, removed at the owner's request).
  The shortcut service now uses a D-Bus connection of its own whose first call is Register.
  Checked live: with the desktop file installed the id registers and the shortcut lands under
  Omnidict. Without an installed desktop file (a dev build, an AppImage that is not
  integrated) the portal still refuses the id ("App info not found") and KDE files it under
  the launcher; nothing the app can do there.
- Tests: `app/tests/fake_portal.h` runs a fake GlobalShortcuts portal on a private
  `dbus-daemon` (a config with no service directories, so the real portal is never started on
  it); `tst_global_shortcuts` covers Active, NoKey, ShortcutsChanged and registering before
  any other call (fails against the shared connection), `tst_sheets` the Settings row,
  `tst_smoke` the one-time notice. The tests skip without `dbus-daemon`.
- Fixed an existing failure: `tst_sheets` assumed no `SNAP` variable, but ctest from the cmake
  snap runs every test with `SNAP=/snap/cmake/<rev>`.

## 2026-10-15 - Flathub draft, Available tab speed

- Flathub submission drafted locally (owner opens the PR): `com.ktechpit.omnidict.yaml` on the
  `omnidict` branch of the owner's flathub clone, built from the `v0.1.0` tag. Built and
  installed with `org.flatpak.Builder` on this host at the owner's request; the manifest lint
  passes, the repo lint only reports screenshots not mirrored (Flathub's build mirrors them).
- Available tab no longer stutters on opening (owner report). Measured headless with the real
  catalogue (623 rows): every opening built all rows twice more than needed, once for the
  PaletteChange that showing the sheet sends and once when the catalogue read on opening
  brought the same catalogue, each about 300 ms of row building, styling and layout on the UI
  thread. Now a PaletteChange rebuilds only when the scheme flips, an unchanged catalogue
  rebuilds nothing, and the rows come in blocks: 30 at once (first paint after about 10 ms),
  then 60 per event-loop turn, about 25 ms each, all 623 in about 300 ms. A grab of the sheet
  matches the one before the change pixel for pixel, apart from the footer's time.
- Host notes: `uv` is gone from `~/.local/bin` (tests ran with the copy inside
  `org.flatpak.Builder`); clang-tidy is now LLVM 23, whose new checks
  (`readability-trailing-comma` and others) fail `make lint` across files this change does not
  touch; `tst_sheets` fails `settingsExplainTheCustomShortcutWhereTheDesktopHasNoGlobalOnes`
  here with or without the change.

## 2026-09-30 - Quick lookup, AppImage

- Quick lookup (owner approved the mock, Ctrl+Alt+D, launcher search later): research in
  DOCS/quick-lookup.md, ADR-019. `services::GlobalShortcuts` (Qt DBus, xdg-desktop-portal),
  `ui::QuickLookup` (frameless popup, compact entry view), `omnidict --popup [word]`, the
  Wayland activation token passed from a second launch, Settings "Quick lookup" rows.
  Tested headless (best match, own request ids, clipboard start, nothing found, Escape,
  Enter to the main window, Settings fallback per package); the service is never started
  headless and its tests point D-Bus at a missing bus, so no test reaches the real portal.
  Not yet tried on a real desktop: that is the owner's to do (it registers a real shortcut).
- AppImage workflow (ADR-018): the first run failed on Qt 6.11's renamed Wayland plugin (one
  `libqwayland.so` now); fixed. The dry run then passed: a 46.7 MB AppImage that, on this Arch
  host, starts, reads the GitHub catalogue over HTTPS, installs a dictionary and looks a word up.
- Release 0.1.0 prepared (owner): changelog dated 2026-09-30, metainfo `<release>` (Flathub's
  appstream lint now passes clean), quick lookup in the store and snap descriptions,
  `project(VERSION)` already 0.1.0; release.yml marks the version release Latest. The tag
  v0.1.0 is the owner's to push. The snap is already published by the owner (stable has an
  earlier 0.1.0 build, revision 4); the Flatpak comes later. The snap description is now one
  line per paragraph, since the store kept the YAML's line wraps.

## 2026-09-29 - Published catalogue, GitHub as the default

- The owner made the repository public (free CI) and ran the dictionaries workflow: 623
  dictionaries and catalog.json in the rolling release, 3.05 GB; checked entry by entry (schema
  3, names and source links on all, release-asset URLs) and one download against its checksum.
- Finnish was 490 MB (3.3 GB installed): 74% of its stored forms were possessive forms. The
  owner chose to leave possessive forms out (DOCS/sources.md "Kaikki notes"); Finnish keeps 29
  forms per entry instead of 133. The owner re-ran the workflow.
- The app tested against the release from a scratch profile: HTTPS, GitHub's redirect and the
  checksum all work (Sumerian, Kengdic installed); About shows the source links.
- The default catalogue is now the rolling release (owner). A cached catalogue records its
  address and is ignored when the address changes, so a switch never shows a stale list.
- Store screenshot of the catalogue regenerated against the real catalogue; the sheet grab
  hook waits for a catalogue still being read.
- The Dictionaries sheet opened slowly (owner): 631 ms, of which 476 went to native language
  names in the filters. They are English names now, from the catalogue ("Dhivehi", not boxes);
  the Available rows are built only when that tab shows, and the name filter waits for a pause
  in typing. The sheet opens in 21 ms; the Available tab builds its 623 rows in about 130 ms.
- A download with the right size and the wrong checksum is treated as a replaced file ("updated
  on the server", catalogue re-read), as a rolling-release rebuild can keep the size.
- Dhivehi (Thaana) shows boxes: the only Thaana font here, Noto Sans Thaana, has no GSUB table
  and Qt will not shape the script without one (DOCS/LESSONS.md). Not an Omnidict bug.

## 2026-09-28 - M5 packaging

- Owner: AppImage deferred, snap name `omnidict`, links on github.com/keshavbhatt/omnidict.
- `app/dist/linux/`: desktop file (validates) and metainfo (validates; `<release>` comes with
  the release checklist), installed by CMake with the binary and icons.
- Store text tuned with the FlathubSEO playbook at the owner's request: summary "Offline
  dictionary for any language" (35), first keywords dictionary, wiktionary, thesaurus,
  "dictionary" in ten languages, languages named in the description. A Flathub search baseline
  showed the "<language> dictionary" queries have no real answer today
  (FlathubSEO/docs/omnidict-keyword-research.md).
- `snap/snapcraft.yaml` (kde-neon-6, expands cleanly), `.github/workflows/snap.yml`,
  `.github/workflows/release.yml` (tag checks tested locally), Flatpak manifest (passes
  flatpak-builder-lint; the runtime's SQLite has FTS5 and trigram).
- `scripts/store-screenshots.sh`: four plain captures in `screenshots/store/`.
- A download test through an HTTP redirect (catalogue, download, resume with Range), the way
  GitHub serves release assets.
- CHANGELOG 0.1.0 rewritten for the catalogue app (it still described three built-in
  dictionaries).

## 2026-09-28 - Hosting, Wiktionary languages, Kengdic

- Hosting (owner): GitHub Releases, bundles built and attached by GitHub Actions, upstream
  sources not re-hosted (ADR-016, PLAN 9 question 2). Nothing is published yet.
- Wiktionary (owner): every Kaikki language with at least 1,000 senses, historical languages
  in, Translingual out. `kaikki.py --discover` writes the checked-in
  `pipeline/kaikki-languages.tsv` (320 languages; the 8 reconstructed `Proto-` languages wait
  for the owner). Dump URLs now drop spaces and punctuation from the file name, which 16
  languages need. A sample of 12 new languages (Old English, Ancient Greek, Gothic, Sumerian,
  Egyptian, Korean, Cantonese, Middle English, Old Norse, Navajo, Hokkien, Latin) was built
  locally; the full set is for CI, since this machine's disk cannot hold it. Cantonese and
  Hokkien came out nearly empty, so every language was converted in a streamed dry run: only
  the three Chinese varieties (Mandarin, Cantonese, Hokkien, filed under "Chinese" by
  Wiktionary) are empty, and they are now excluded.
- Kengdic converter (FEATURES A13): `kengdic-ko-en`, 106,211 entries, hanja as forms, graded
  senses first; licence `MPL-2.0 OR LGPL-2.0-or-later` from the upstream README
  (DOCS/sources.md "Kengdic notes" has the discrepancy with its `datapackage.json`). Added to
  `tests/known_headwords.json`.
- Owner-reported fixes: language drop-downs open a 12-row scrolling list instead of a
  screen-high popup (`combobox-popup: 0`); "English", "español" and "中文" replace Qt's
  territory names ("American English", "español de España", "简体中文"); the About footer
  spans the sheet like the other sheets.
- Mocks approved and built (owner, 2026-09-28): the Available tab counts the catalogue
  ("Available (308)", "Showing 24 of 308 dictionaries."), filters by provider (from the
  catalogue's `source.converter`, now parsed by `core::Catalog`; `core::providerName` maps it
  to Wiktionary, FreeDict, ...), and shows entries, size and action in aligned columns; an
  empty Installed tab shows "No dictionaries yet" with Browse dictionaries, which opens the
  Available tab. Verified headlessly against the local 308-dictionary catalogue.
- Owner-reported, fixed: the removal confirmation's footer spans the sheet; the mouse's back
  and forward buttons go Back and Forward anywhere in the main window (on release, as in a
  browser, only while the toolbar button is enabled).
- Check for updates (mock approved 2026-09-28): "Checking..." while the catalogue is read,
  then "N updates available", "All dictionaries are up to date" or "Could not check: ...".
- Owner decisions, same day, built: schema 3 adds optional `source_lang_name`,
  `target_lang_name` and `source_url` to bundles and manifests (every converter fills them;
  schema 2 bundles still open). The language filters use the English name where Qt has none
  (about half the Wiktionary codes). The 8 reconstructed `Proto-` languages are in (328
  Wiktionary languages, 623 dictionaries in all). The rolling release is written:
  `package.py --flat-urls`, `catalog.py --previous --manifests-only`, `make ci-bundle-<id>`
  and `.github/workflows/dictionaries.yml` (manual start only), checked locally end to end on
  Sumerian; it cannot run until the repository exists.
- About cards link each dictionary's upstream source after its licence, named by its site
  (mock approved 2026-09-28); Kengdic links GitHub's page for the file at the pinned commit.

## 2026-09-27 - M3 download and install backend

Backend half of "Manage dictionaries" (PLAN 5.3, 7.2, 7.4), matching `pipeline/omnipipe/package.py`
and `catalog.py` exactly; the dialog UI is separate work.

- `core::Catalog`/`core::CatalogEntry`/`core::parseCatalog`: strict `catalog.json` parsing (a
  missing or wrong-typed required field names the offending entry; an entry with a newer
  `schema_version` than `Bundle::kSupportedSchemaVersion` is skipped, not an error);
  `core::compareVersions` for dotted numeric versions.
- `core::installBundle`/`core::removeInstalled`/`core::installedSize`: verifies an `.odict`'s
  size and streamed sha256 against its catalogue entry, zstd-decompresses it (streaming
  `ZSTD_decompressStream`) into `<root>/<dictId>/<version>/dict.sqlite.part`, renames it into
  place only after `Bundle::open` confirms its `dict_id` and `version` match, then removes every
  other installed version of that dictionary. Any failure removes the partial output and leaves
  a previously installed version untouched.
- `services::DictionaryManager`: GUI-thread `QObject` owning a `QNetworkAccessManager`. Fetches
  and caches `catalog.json` (24h TTL unless forced, `OMNIDICT_CATALOG_URL` overrides the default
  `http://localhost:8000/catalog.json`). Queues downloads, at most 2 concurrent (PLAN 7.2), with
  resume through a `Range` header (falls back to a fresh download when a server ignores it); the
  verify+decompress step runs on `QThreadPool::globalInstance()` (ADR-004), result posted back
  with `QMetaObject::invokeMethod`. `cancel()` keeps the partial file for a later resume;
  `remove()` uninstalls.
- ADR-015 (Qt Network + zstd); `THIRD_PARTY.md` zstd row updated from "from M3" to in-use, new
  Qt Network row; `app/cmake/FindZstd.cmake` (CMake ships no module of its own); dev build links
  zstd through the core24 runtime farm the same way SQLite already does.
- Tests: `tst_catalog`, `tst_installer` (builds its own `.odict` with the zstd C API), and
  `tst_dictionary_manager` (a `QTcpServer`-based HTTP server, 127.0.0.1 only: catalogue fetch,
  the 2-at-a-time limit, cancel, a 404 failure message, and a full install through a resumed
  Range request). `make test` and `make lint` both clean.

## 2026-09-28 - M4: four new sources, 297 dictionaries

- Converters, written in parallel by four agents in worktrees and merged here: Open English
  WordNet (`oewn-en`, 128,009 entries), JMdict (`jmdict-ja-en`, 218,840; readings and romaji
  as forms, so `taberu` finds 食べる), CC-CEDICT (`cedict-zh-en`, 121,362; pinyin with tone
  marks as forms, so `nihao` finds 你好) and FreeDict (291 of 305 dictionaries: a free
  licence read from each TEI header and at least 1000 headwords). Licences and notes for each
  in `DOCS/sources.md`, the FreeDict table generated by `--list --markdown`.
- Checked by hand: licence headers of a sample of FreeDict dictionaries against what the
  converter decided. Fixed from that: a header naming several licences gives an SPDX `AND`
  (deu-eng: GPL-3.0-only AND AGPL-3.0-only), an explicit capital "OR under the terms" gives
  `OR` (eng-ell), and within one family only the highest version counts. Also fixed from the
  full build: the dictionary's own TEI file is read (not a header-only one), XInclude is
  followed (eng-pol), translations marked on `<quote>` and nested senses are read (224
  dictionaries nest senses; all were rebuilt).
- Copyleft: GPL dictionaries oblige the publisher to link their source (the FreeDict release
  and this converter); noted in `DOCS/sources.md` for when publishing is decided.
- App: sans-serif fallbacks for Chinese, Japanese and Korean text (the desktop picked a serif
  face); credits no longer end in a doubled full stop. The Available tab lists all 297 and
  opens in about 2 s from start-up.
- Tests: 355 pipeline, 17 C++ suites; the real-dictionary gate now covers 8 bundles, with
  spelling cases in Chinese, Japanese, German and French (all answer within 25 ms).
- Local build: `pipeline/out` 4.6 GB, sources 878 MB, 16 GB free.

## 2026-09-27 - Mocks approved; schema 2 with spelling suggestions; M2 shell and M3 built

Owner decisions: the 14 mocks approved; our own spell suggester (ADR-013); schema_version 2
(ADR-012 indexes plus the `suggest` table).

- Schema 2: `suggest` FTS5 trigram table with start and end markers; Python reference
  (`omnipipe.suggest`) and `core::Suggester` agree on `tests/suggest_cases.json`; worst case
  19 ms on English, 4 ms Spanish, 1 ms Hindi (`tst_real_bundles`). Bundles rebuilt (English
  809 to 844 MB) and repackaged; the local catalogue lists schema 2.
- UI from the mocks: design tokens with a live theme switch, tinted Lucide glyphs (ADR-014),
  settings facade, header with search field and dictionary filter, grouped results with
  stars, "Did you mean", collapsible "Also found in definitions", entry bar with Back,
  Forward, Copy and the star, credit line under every entry, empty and no-match states, one
  column below 720 px. Sheets: settings, shortcuts, What's new, report a bug, About with
  credits, open-source notices and diagnostics. Clearing history can be undone.
- App shell from the kit: log sink, single instance per profile.
- M3: catalogue parsing, verified install (size, sha256, zstd, re-open check), download
  manager with 2 at a time and resume (ADR-015, Qt Network and zstd), first-run screen,
  Dictionaries sheet (order, switch off, update, remove, language filters). Headless check:
  `OMNIDICT_DEBUG_INSTALL=wikt-hi-en` installed the real package in 0.7 s, English (262 MB) in
  6 s, and the window searched them.
- Work split across three agents in worktrees (sheets, backend, Dictionaries sheet), merged
  and reviewed here; every screen checked against its mock in screenshots.
- Deviations from the mocks, since closed (2026-09-28): rows found through an inflected form
  now show that form with "from <headword>" (`EntryPreview::matchedForm`); the language filters
  are drawn as the mock's chips; the Installing ring turns. Owner, 2026-09-28: no dictionary
  ships with the app (PLAN 9 question 5). Update checked end to end: a real Hindi package
  marked 2026.09.2 installed over 2026.09.1 and removed the old folder. Start-up with 54
  dictionaries: 0.87 s and 76 MB peak, so lazy opening waits (FEATURES B10). Owner,
  2026-09-28: no telemetry (PLAN 9 question 6); the licensing module and the GitHub remote
  wait until later.
- Tests: 253 pipeline, 17 C++ suites. Lint clean.

## 2026-09-27 - Design mocks, spell-suggestion research, publishing stays local

Owner direction: mocks for everything before more UI work; nothing published until ready;
research spellfix1 against a custom suggester before choosing.

- `DOCS/DESIGN.md` (tokens from the app icon, layout, screen list, rules) and 14 HTML mocks in
  `DOCS/mocks/` following the approach of the owner's Ultimate Media Downloader mocks: the
  current window restyled plus the rest of M2 (empty search, no match, followed link, filter,
  main menu, settings, shortcuts, What's new, bug report, About) and M3 (first run,
  dictionaries installed and available). New in the design: an entry bar with Back, Forward,
  Copy and the star, and a credit line at the end of every entry. All await review.
- Spell suggestion: both methods measured on the three real bundles
  (`DOCS/spell-suggestion.md`). spellfix1 returns unrelated words for every Hindi query; our own
  trigram and edit-distance method matches it on English and Spanish. Recommendation: our own,
  in the bundle, with `schema_version` 2 shared with ADR-012 (ADR-013, proposed). Not
  implemented.
- PLAN 9 question 2 answered: publishing stays local. CLAUDE.md gains the mocks-first and
  local-publishing rules.

## 2026-09-27 - M1 delivered, M2 core features

M1:
- Kaikki converter (`omnipipe.converters.kaikki`): streams gzipped dumps, merges a word's
  records into one entry, skips inflection-only records (their forms stay on the lemma), keeps
  romanizations as forms, maps grammar tags to `pattern` and usage tags to `label`, turns wiki
  links into `lex:` links. Notes and numbers in DOCS/sources.md.
- Bundles from the 2026-09-25 dumps: `wikt-hi-en` 23,029 entries (57 MB, 11.5 MB packed),
  `wikt-es-en` 113,073 (169 MB, 40 MB), `wikt-en` 883,985 (809 MB, 262 MB). English builds in
  5 minutes with flat memory (112 MB); it skips the final VACUUM because the disk is 98% full.
- `package.py` (zstd `.odict`, manifest, sha256; deterministic), `catalog.py`, `make fetch /
  build / package / catalog / serve / all`. Acceptance: all three bundles downloaded from a
  local HTTP server and verified (size, sha256, installed size); `test_serve.py` runs the same
  flow on the fixture in CI.
- Round-trip gate (`tst_real_bundles`): the C++ `Bundle` answers 20 known headwords, 3
  inflected or romanized forms, a prefix and a full-text query in every built bundle.
- It caught two real problems. Typing `día` returned the entry `dia` first: exact spellings
  now rank first. Opening an English entry took over a second because child tables had no
  parent index: four indexes added (ADR-012, for the owner to confirm), 22.6 s to 45 ms for
  the whole gate; `test_client_queries_never_scan_a_table` keeps it so.
- `build.py` streams in batches and builds indexes after the load.

M2 (core features; the kit's app-shell pieces are still open, see FEATURES E1 to E8):
- Entry HTML contract (DOCS/entry-html.md) with two independent renderers, C++
  (`core::renderEntry`) and Python (`omnipipe.render`), agreeing byte for byte on 9 golden files.
- `core::Library` (bundle discovery, both layouts, newest version wins), `core::SearchEngine`
  (grouped results, exact then prefix then "also found in definitions", wildcards, dictionary
  filter, dictionaries ranked by match quality), `core::UserData` (history and favourites).
- Window: search field with 80 ms debounce, dictionary filter, grouped result list, entry view
  with `lex:` links, star button (Ctrl+D), favourites and recent entries on an empty search.
  All dictionary access on one lookup thread (`services::LookupService`, ADR-004).
- Run it: `scripts/dev-run.sh -- --bundles pipeline/out --profile <scratch dir>`.
  Headless: `OMNIDICT_DEBUG_QUERY=perro OMNIDICT_DEBUG_GRAB=shot.png QT_QPA_PLATFORM=offscreen`.
- Verified: 8 C++ suites (including `tst_smoke`, which drives the window offscreen through
  search, open, star and history), 230 pipeline tests, lint clean; screenshots checked for
  Spanish, English and romanized Hindi queries.
- Not yet: kit app-shell pieces (settings, log sink, single instance, theme switch, About,
  bug report, shortcuts sheet, What's new), spell suggestion (open question), lazy opening
  with an LRU of connections (PLAN 7.3), translations.

## 2026-09-27 - M0 delivered

- Pipeline (`omnipipe`): canonical schema dataclasses with strict validation, restricted HTML
  sanitizer, ICU normalization and collation keys, `build.py` (JSONL to `dict.sqlite`, exact
  PLAN 4.1 DDL, quality gates fail the build on any stripped markup or empty preview),
  `Converter` contract. 139 pytest cases; ruff, ruff format and `mypy --strict` clean.
- Shared contract: `tests/normalize_vectors.json` (44 vectors, 17 scripts). The C++ side (ICU
  74 from the SDK) produces exactly what the pipeline (PyICU 2.16.2 on ICU 78.2) produces.
  Worth knowing: Thai `น้ำ` does not round-trip byte-for-byte (SARA AM is a composition
  exclusion) and Devanagari nukta letters stay decomposed; both are Unicode behaviour and are
  recorded in the vectors.
- App core: `SqliteDb` RAII wrapper, `normalizeHeadword`, `Bundle` (metadata checks, exact
  lookup through headwords and forms, prefix search, full-text search, full entry load),
  `Result<T>`, logging categories, the kit's changelog module. `omnidict --lookup <bundle>
  <word>` is the headless check. Tests: `tst_bundle` (15 test functions on the pipeline-built fixture,
  including refusing a newer schema and missing metadata), `tst_normalize`, `tst_changelog`.
  Built with warnings as errors; clang-format and clang-tidy clean.
- Dev build: the SDK carries SQLite's headers but only a dangling `libsqlite3.so`; the library
  is linked from the core24 base through the runtime farm so the RPATH never reaches core24's
  glibc (`scripts/dev-build.sh`).
- App icon and brand colours from the `flathub-icon` recipe (ADR-011), installed under
  `share/icons/hicolor` by CMake on Linux.
- CI: `.github/workflows/ci.yml` (pipeline lint and tests, fixture artifact, app build and
  ctest on the snap SDK, pinned clang-format 22.1.1 and clang-tidy 22.1.8, shellcheck, REUSE).
  Passes actionlint; not yet run on GitHub because the repository has no remote.
- Licensing module licence text deferred to M3 with the module's code: REUSE rejects a licence
  file that no file uses. The REUSE annotation reserving the module's paths stays.
- Verified: `make test`, `make lint`, headless lookups (exact, prefix suggestion, not found).

## 2026-09-27 - Project started

- Project started: Omnidict, a cross-platform (Linux first) desktop dictionary app, Qt 6.11 /
  C++20 / CMake client in `app/`, Python 3.12 pipeline (`omnipipe`) in `pipeline/`, one
  canonical `.odict` SQLite bundle per dictionary.
- Owner decisions recorded: name Omnidict everywhere (binary `omnidict`, namespace
  `omnidict::<layer>`, CMake prefix `OMNIDICT_`/`omnidict_`, logging category root
  `omnidict.`); identity `com.ktechpit.omnidict`, org `ktechpit`, domain `ktechpit.com`,
  developer Keshav Bhatt; pipeline package `omnipipe`; bundle extension `.odict`; UI is Qt
  Widgets, not QML; C++ style follows the rewrite kit (snake_case files, no `.ui`, layered
  static libraries); Qt 6.11 from the `kde-qt6-core24-sdk` snap, run against `kf6-core24`;
  licence is GPL-3.0-or-later plus the Ktechpit licensing module under its own licence (REUSE
  compliant); pipeline tooling is uv, Python 3.12, ruff, mypy --strict, pytest; scope for now
  is the scaffold plus milestone M0; version starts at 0.1.0.
- Repository scaffold and documentation written from the rewrite kit's templates: `DOCS/PLAN.md`
  updated in place for the Omnidict rename and the kit's layout/naming conventions;
  `DOCS/README.md`, `DOCS/CODING_STANDARDS.md`, `DOCS/DECISIONS.md` (ADR-001 through ADR-010),
  `DOCS/FEATURES.md`, `DOCS/ROADMAP.md`, `DOCS/LESSONS.md`, `DOCS/schema.md`, `DOCS/sources.md`;
  root `CLAUDE.md`, `README.md`, `CHANGELOG.md`, `LICENSING.md`, `REUSE.toml`, `THIRD_PARTY.md`,
  and `LICENSES/`.
- Open: everything in `DOCS/PLAN.md` section 9 that is not yet resolved (CDN/object store
  provider, spell-suggestion implementation, whether to bundle an initial English dictionary,
  telemetry confirmation).
