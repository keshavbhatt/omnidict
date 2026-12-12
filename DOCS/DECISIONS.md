# Architecture Decision Records

Short, numbered, append-only. Format: Context, Decision, Consequences. Headings use a colon,
not a dash.

---

## ADR-001: Kit conventions override PLAN.md file naming and `.ui` usage (2026-09-27)

**Status.** Accepted.

**Context.** `DOCS/PLAN.md` was written before the project adopted the reusable
`rewrite-kit` conventions (the owner's reusable kit, kept outside this repository). The kit's `CODING_STANDARDS.md`
and `PLAYBOOK.md` already settle file naming, widget construction and library layering for a
Qt 6/C++20 desktop app; re-deriving those rules for Omnidict would just reinvent them.

**Decision.** Where the kit's conventions and `PLAN.md`'s originally-suggested file names
disagree, the kit wins: snake_case file names named after their primary class (`bundle.h`,
`main_window.cpp`, not `Bundle.h`/`MainWindow.cpp`), no `.ui` files (widgets are built in
code), one static library per directory layer so the linker enforces the dependency arrows,
`QT_NO_KEYWORDS`/`QT_NO_CAST_FROM_ASCII`/`QT_USE_QSTRINGBUILDER` defined globally, and PMF-only
signal/slot connects. `DOCS/CODING_STANDARDS.md` is the binding document day to day.

**Consequences.** `PLAN.md` section 3 has been rewritten to match. Any future document that
repeats a stale (`PascalCase.cpp`, `.ui`) example should be corrected on sight rather than
treated as an exception.

---

## ADR-002: Identity and paths derive from `app/src/app/version.h.in` only (2026-09-27)

**Status.** Accepted.

**Context.** Identity strings (application name, display name, organization, domain, desktop
id) tend to leak into multiple files and drift out of sync when the app is renamed or rebranded.

**Decision.** `app/src/app/version.h.in` is the single source for: application name
`omnidict`, display name `Omnidict`, organization `ktechpit`, domain `ktechpit.com`, and
desktop/AppStream id `com.ktechpit.omnidict`. Every other file (CMake, packaging manifests,
About dialog, settings paths) reads these constants rather than repeating the literals.

**Consequences.** A rebrand or a new build flavour touches one file. CMake configures
`version.h` from `version.h.in` so the values are available to C++ at compile time.

---

## ADR-003: SQLite through the sqlite3 C API behind a small RAII wrapper (2026-09-27)

**Status.** Accepted.

**Context.** Qt ships a SQL module (QtSql) that could open dictionary bundles, but it requires
a SQL driver plugin to be present at runtime, does not guarantee FTS5 support in the plugin
build shipped by a given distribution, and offers no clean way to force read-only, immutable
open flags.

**Decision.** The app opens dictionary bundles and the user-data database through the raw
`sqlite3` C API, wrapped in a small RAII class, `core/sqlite_db` (`SqliteDb`, `SqliteStatement`).
No other file may call `sqlite3_*` directly or construct a `QSqlDatabase`.

**Consequences.** Guaranteed FTS5 (linked directly, not via a system plugin), explicit
read-only/immutable open flags for installed bundles, no SQL driver plugin to ship in the snap
or Flatpak, and the same library and behaviour on every platform. The cost is writing and
testing a thin wrapper ourselves instead of using QtSql's API.

---

## ADR-004: Threading: SQLite worker thread and download thread pool are approved exceptions (2026-09-27)

**Status.** Accepted.

**Context.** `DOCS/CODING_STANDARDS.md` section 5 bans threads "unless measured", to keep the
app simple. Two specific needs are already known from `PLAN.md` section 7.4: SQLite
connections are per-thread and must not block the GUI thread, and downloads/decompression are
I/O-bound work that must not block it either.

**Decision.** A dedicated `QThread` per bundle-manager for SQLite access, and a `QThreadPool`
for downloads and zstd decompression, are pre-approved exceptions to the "no threads unless
measured" rule. Nothing else may add a thread without its own measurement and justification.

**Consequences.** These two are not built in M0; they arrive with the services that need them
(M2 for the SQLite worker, M3 for downloads). The UI thread only ever receives result structs
over signals, never touches SQLite or the network directly.

---

## ADR-005: Normalization uses ICU on both sides (2026-09-27)

**Status.** Accepted.

**Context.** Headword lookup must behave identically whether the query is normalized in the
Python pipeline (building `headword_norm`) or in the C++ client (normalizing what the user
typed). Both need the same Unicode-aware case folding and diacritic handling.

**Decision.** Normalization is implemented with ICU on both sides: PyICU in `pipeline/omnipipe/normalize.py`,
ICU4C in `app/src/core/normalize.cpp`. The algorithm, in order:

1. NFKC.
2. ICU case fold.
3. NFD.
4. Drop nonspacing marks (general category Mn) whose base character's script is Latin,
   Cyrillic or Greek.
5. NFC.
6. Collapse runs of Unicode `White_Space` to one space and trim.

`tests/normalize_vectors.json` is the contract: both test suites read it and must agree on
every vector.

**Consequences.** Known risk: the SDK/runtime snap ships ICU 74, while the pipeline host may
have a newer ICU (78, as of this writing), so Unicode versions can differ for recently added
characters. The shared test vectors stick to long-stable characters to avoid flaking on that
skew, and from M1 the pipeline's ICU version is recorded per bundle (a `meta` key) so a
mismatch is diagnosable later.

---

## ADR-006: `sort_key` is computed only in the pipeline (2026-09-27)

**Status.** Accepted.

**Context.** Locale-correct ordering needs an ICU collation key. If both the pipeline and the
client computed it, a difference between the two ICU versions (see ADR-005) would silently
reorder entries between a rebuild and a client update.

**Decision.** `sort_key` is computed once, at build time, in the pipeline: an ICU collation
key for the dictionary's `source_lang` locale, stored as a `BLOB` in `entries.sort_key`. The
client only ever compares `sort_key` values bytewise (`ORDER BY sort_key`); it never
recomputes or re-derives one.

**Consequences.** The client's ICU version can never affect ordering. Changing the collation
algorithm requires rebuilding affected bundles, not shipping a new client.

---

## ADR-007: Licence model (2026-09-27)

**Status.** Accepted.

**Context.** Omnidict is open source but reserves a path for a future Ktechpit account/licensing
module, matching the kit's "Model B" precedent (Playlist Downloader).

**Decision.** The program is GPL-3.0-or-later. A reserved path, `app/src/modules/AccountAndLicense/`,
`app/src/services/licensing/` and `app/src/core/licensing/` (not present until M3), is licensed
under `LicenseRef-Ktechpit-Licensing-Module` instead, with a GPLv3 section 7 additional
permission so official builds may combine the two. The tree is REUSE compliant via `REUSE.toml`;
no per-file SPDX headers are required outside the reserved paths. Dictionary content licences
are a separate matter, carried per bundle (`PLAN.md` D10) and are a legal attribution
obligation, not a code licence.

**Consequences.** `LICENSING.md`, `REUSE.toml` and `LICENSES/` describe and enforce this split.
Any file added under the reserved paths must carry the licensing-module SPDX identifier, not GPL.

---

## ADR-008: Dependencies (2026-09-27)

**Status.** Accepted.

**Context.** Every third-party dependency has a cost (build complexity, packaging, security
surface) and needs a documented reason and licence.

**Decision.** App: Qt 6.11, SQLite (FTS5), ICU, and zstd (from M3). Pipeline: PyICU and
zstandard. Dev-only: ruff, mypy, pytest. All are listed with version, licence and how they are
obtained in `THIRD_PARTY.md`. No new third-party dependency is added without an ADR and a
`THIRD_PARTY.md` row.

**Consequences.** `THIRD_PARTY.md` is kept current as a condition of merging any change that
adds a dependency.

---

## ADR-009: Dev builds use the KDE snap SDK, run against the kf6-core24 runtime (2026-09-27)

**Status.** Accepted.

**Context.** The app ships as a snap built on Qt 6.11 against the `kf6-core24` content snap.
For dev/prod parity, what compiles locally should be exactly what the shipped snap runs
against, including the exact Qt point release (6.11.1 as of this writing).

**Decision.** `scripts/dev-build.sh` builds against the `kde-qt6-core24-sdk` snap (Qt 6.11.1);
`scripts/dev-run.sh` runs the result against the `kf6-core24` runtime snap, using the same
libraries the shipped snap uses at runtime.

**Consequences.** Contributors install both snaps once (`sudo snap install kde-qt6-core24-sdk
kf6-core24`). A local system-Qt build is not supported as the primary workflow; CI uses the
same SDK/runtime pair.

---

## ADR-010: Monorepo: CMake root is `app/`, not the repo root (2026-09-27)

**Status.** Accepted.

**Context.** `pipeline/` (Python/uv) and `app/` (Qt/CMake) are two independent build systems
sharing one repository and one `tests/` directory of shared fixtures and vectors.

**Decision.** The CMake project root is `app/` (`app/CMakeLists.txt`), not the repository
root. Root-level `Makefile` targets (`make fixture`, `make test`, `make lint`) drive both
build systems and know to `cd`/point into `app/` and `pipeline/` as needed. Scripts and CI
account for the CMake root not being the repo root.

**Consequences.** IDEs and CI must be pointed at `app/` for CMake configuration, not the repo
root. This keeps the Python tooling (`pyproject.toml`, `uv.lock`) from ever being mistaken for
part of the CMake tree, and vice versa.

---

## ADR-011: App icon and brand colours (2026-09-27)

**Status.** Accepted.

**Context.** Flathub, the Snap Store and desktop launchers all need an app icon, a symbolic
variant and a pair of brand colours. The owner's `flathub-icon` recipe
(kept outside this repository) encodes Flathub's icon quality rules and checks them.

**Decision.** The icon is a closed book (the dictionary) with a lookup badge (a magnifier),
drawn on the GNOME 128 px grid: blue cover `#3584e4` with a darker spine and a visible page
block, orange badge `#ffa348`. The symbolic icon is the same book in one colour at 16 px.
Brand colours: light `#ffd6a5`, dark `#8f4a0f` (warm, complementary to the blue icon). The
sources are `app/src/resources/icons/hicolor/scalable/apps/com.ktechpit.omnidict.svg` and
`.../symbolic/apps/com.ktechpit.omnidict-symbolic.svg`; the PNGs next to them (16 to 512 px)
are rendered from those with the recipe's `build_icon_set.py`, and all of its checks pass.

**Consequences.** Any change to the icon edits the SVGs and re-renders the PNGs with the same
script, then re-runs its checks. The metainfo written in M5 carries
`<icon type="stock">com.ktechpit.omnidict</icon>` and the two `<branding>` colours above; the
snap's `icon:` points at the 512 px PNG or the scalable SVG.

---

## ADR-012: Child-table indexes added within schema version 1 (2026-09-27)

**Status.** Superseded in part (2026-09-27): the owner asked for the strict reading, so the
indexes ship with `schema_version` 2 together with ADR-013's suggestion table.

**Context.** PLAN 4.1 indexed `examples`, `pronunciations`, `forms` and `relations` only for
lookup, not by their parent. Opening one entry of the 884k-entry `wikt-en` bundle then scanned
600k examples once per sense (38 ms each), so an entry with 30 senses took over a second.

**Decision.** Four indexes join the DDL: `examples(sense_id, ordinal)`,
`pronunciations(entry_id)`, `forms(entry_id)`, `relations(entry_id)`. `schema_version` stays
1: no table, column or meaning changed, so every version-1 reader reads the new bundles as it
read the old ones, only faster, and no bundle had been published. The version exists to stop a
reader that cannot understand a bundle; an index never makes that happen.

**Consequences.** `DOCS/schema.md`, PLAN 4.1 and `build.py` carry the same DDL.
`test_client_queries_never_scan_a_table` checks with `EXPLAIN QUERY PLAN` that every query the
client runs (`app/src/core/bundle.cpp`) is answered from an index, so a new client query needs
a matching entry there. Should the owner prefer a strict reading of the rule, the fix is a
one-line bump to 2 before the first catalog is published.

---

## ADR-013: Spell suggestion with our own trigram and edit-distance suggester (2026-09-27)

**Status.** Accepted by the owner, 2026-09-27 (PLAN 9 question 4), with `schema_version` 2.

**Context.** Zero-result searches should offer "Did you mean". PLAN suggested SQLite's
spellfix1 extension or a custom Damerau-Levenshtein method. Both were measured on the three
M1 bundles; the numbers and the full comparison are in `DOCS/spell-suggestion.md`.

**Decision.** A `suggest` FTS5 table (built-in `trigram` tokenizer) over each bundle's distinct
`headword_norm`, built by the pipeline; the client takes candidates from it and ranks them by
Damerau-Levenshtein distance in C++, on the lookup thread, only on zero results. The bundle
gains a table, so `schema_version` goes to 2 together with ADR-012's indexes. Reason:
spellfix1 returned unrelated words for every Devanagari query, needs a vendored C extension
that no system SQLite ships, and makes bundles unreadable by tools without it; the custom
method matched it on English and Spanish, works for any script, and adds no dependency.

**Consequences.** A latency test holds suggestions under 100 ms on English (the
prototype's worst case was 337 ms in Python, so the query needs the tuning described in the
research note). Shared cases in `tests/suggest_cases.json` keep Python and C++ in step.

---

## ADR-014: Qt Svg and Lucide glyphs for the UI (2026-09-27)

**Status.** Accepted (follows the approved mocks, which draw every control with Lucide glyphs).

**Context.** The approved mocks use one icon family in both themes and in several states
(normal, muted, accent, disabled, the warm favourite star). Desktop icon themes differ per
distribution and are missing on Windows and macOS.

**Decision.** The rewrite kit's approach: Lucide SVGs, normalised to `stroke="#000000"`, live in
`app/src/resources/icons/ui/` and `ui::icons` tints them at runtime with Qt Svg, caching per
name, colour, size and pixel ratio. Qt Svg is a Qt module from the same SDK and runtime, so it
adds no new supplier. The filled favourite star is the outline glyph with a fill.

**Consequences.** New glyphs come in with the kit's `icons/pull.sh`. The ISC notice (and MIT for
the Feather-derived glyphs) ships in `app/src/resources/icons/ui/LICENSE`, is declared in
`REUSE.toml`, and is listed in About's open-source notices.

---

## ADR-015: Qt Network for downloads, zstd for `.odict` decompression (2026-09-27)

**Status.** Accepted.

**Context.** M3 (PLAN.md 5.3, 7.2) needs to fetch `catalog.json` and `.odict` files over HTTP
with resume support, and to decompress `.odict` bundles (zstd, matching
`pipeline/omnipipe/package.py`) into an installed `dict.sqlite`. `DOCS/DECISIONS.md` ADR-008
already named zstd as an app dependency "from M3"; this ADR is that arrival, plus the network
module it was always going to need alongside it.

**Decision.** `services/dictionary_manager.cpp` uses `Qt6::Network` (`QNetworkAccessManager`,
`QNetworkReply`, a `Range` header for resume) for every network call the app makes; nothing else
in the tree opens a socket. `core/installer.cpp` links the system/runtime zstd (via the project's
own `app/cmake/FindZstd.cmake`, since neither CMake nor the SDK ships one) and decompresses with
the streaming `ZSTD_decompressStream` C API, matching `zstandard`'s output on the pipeline side.
Dev builds get zstd's header from the `kde-qt6-core24-sdk` snap and its library from the
`core24` runtime farm the same way SQLite already does (`scripts/dev-build.sh`,
`app/cmake/SnapSdkWorkaround.cmake`), so the RPATH never reaches core24's glibc.

**Consequences.** `app/CMakeLists.txt` gains `find_package(Qt6 ... Network)` and
`find_package(Zstd REQUIRED)`; `THIRD_PARTY.md`'s zstd row is no longer "from M3" but in use, and
gains a Qt Network row. `core/` stays free of Qt Network (ADR/CODING_STANDARDS layering:
`services/` may use Qt Network, `core/` may not), so `core/installer.cpp` is still testable
without a network stack, only a file on disk.

## ADR-016: Dictionaries hosted on GitHub Releases, built by GitHub Actions (2026-09-28)

**Status.** Accepted (owner, 2026-09-28): one rolling release, source links instead of
re-hosted sources. The workflow is written (`.github/workflows/dictionaries.yml`) and runs
only when started by hand; nothing is published until the owner does (PLAN 9 question 2).

**Context.** The catalogue is 297 dictionaries and 1.45 GB of `.odict` files today (median
2.3 MB, largest `wikt-en` 275 MB), about 4 to 5 GB once the Wiktionary languages above 1,000
senses are added. Download traffic, not storage, is what a paid host would charge for.
Options compared: GitHub Releases (no bandwidth charge, 2 GB per file, 1,000 files per
release), Cloudflare R2 (10 GB free, no egress fees, card on file), Hugging Face datasets,
Internet Archive and SourceForge (free but slow or redirect-heavy), GitHub or Cloudflare
Pages (too small per file for bundles, fine for `catalog.json`).

**Decision.**
- `.odict` files and `catalog.json` are served from GitHub Releases. Cloudflare R2 is the
  fallback if GitHub ever limits the traffic; each catalogue entry carries its own URL, so a
  move is a new catalogue, not a new app.
- GitHub Actions builds the bundles and attaches them to the release; the owner's machine is
  not in the upload path (its disk could not hold a full build anyway).
- Upstream sources (FreeDict `.src.tar.xz`, Kengdic's `kengdic.tsv`) are not re-hosted in the
  release; this keeps the file count down. Whether a link to the upstream source is enough
  for the GPL, AGPL and MPL dictionaries is an open point, see Consequences.

**The rolling release.** One release, tag `dictionaries`, holds every bundle as
`<dict_id>-<version>.odict` (`package.py --flat-urls`, since a release has no folders) and the
`catalog.json` the app reads, at a URL that never changes:
`https://github.com/<owner>/<repo>/releases/download/dictionaries/catalog.json`. A run:
1. drops every bundle the published catalogue no longer lists (those are two runs old);
2. builds the dictionaries asked for (all by default) in chunks, one dictionary at a time
   per runner (`make ci-bundle-<id>`), uploading each bundle as it is done, replacing a file
   of the same name;
3. merges the new manifests into the published catalogue (`catalog.py --previous
   --manifests-only`: a dictionary that was not rebuilt, or whose chunk failed, keeps its
   entry) and uploads it.
Bundles of the previous catalogue stay until the next run, so an app that read it recently
can still download them. 623 dictionaries today; a monthly run that renews the 328 Wiktionary
ones peaks near 950 files, under GitHub's 1,000 per release. If that ever gets tight, the
Wiktionary bundles move to a release of their own.

**Consequences.**
- The Wiktionary cut-off dropped from 10,000 to 1,000 senses (DOCS/sources.md
  "Wiktionary languages").
- The app follows GitHub's redirect to its file host (Qt 6's default redirect policy); a
  test with a redirecting server is to be added before publishing.
- Copyleft: for GPL-3.0 and AGPL-3.0 dictionaries distributed online, an offer to supply the
  source on request is not enough on its own (GPLv3 section 6(b) covers physical products
  only); section 6(d) allows pointing to a copy on a third party's server, such as FreeDict's
  own release, as long as it stays available. Settled (owner, 2026-09-28): every bundle
  records its upstream source in `source_url` (schema 3) and the About card links it.
- Needs the GitHub repository, which the owner has deferred.

## ADR-017: Packaging: snap and Flatpak built in CI, AppImage deferred (2026-09-28)

**Status.** Accepted (owner, 2026-09-28).

**Context.** M5 (PLAN 8) packages the app. The rewrite kit packages its apps as a snap on the
kde-neon-6 extension, built by GitHub Actions, and a Flatpak built by Flathub; its Flatpak
repackages a closed-source snap, which Omnidict, being open source, does not need. An
AppImage has no ready Qt 6.11 runtime to build against.

**Decision.**
- **Snap** `omnidict` (owner registers the name), core24, kde-neon-6 extension, built by
  `.github/workflows/snap.yml` for amd64 and arm64 (arm64 dropped by ADR-025); store publishing is opt-in by repo variable
  (main to edge, tags to candidate), promotion to stable by hand. Superseded on 2026-10-24
  by ADR-021: tags go straight to stable.
- **Flatpak** `com.ktechpit.omnidict` on `org.kde.Platform` 6.11, built from source by
  Flathub; SQLite (FTS5), zstd and ICU come from the runtime, so no extra modules.
- **AppImage** deferred until after the first release (FEATURES F3). The option on the table
  is a CI build on Ubuntu 22.04 with Qt from aqtinstall and linuxdeploy, which would need its
  own ADR and `THIRD_PARTY.md` rows.
- **Releases**: `.github/workflows/release.yml` makes a GitHub release from a version tag,
  with that version's CHANGELOG section as notes, after checking the tag against
  `project(VERSION)` and that the section is dated.
- **Store text** follows the FlathubSEO playbook (summary of 35 characters, `dictionary`,
  `wiktionary`, `thesaurus` as the first three keywords); screenshots are plain window captures
  from `scripts/store-screenshots.sh`.
- Homepage, bug tracker and screenshots point at `github.com/keshavbhatt/omnidict`, which
  does not exist until the owner creates the repository.

**Consequences.** Nothing is built or published from this machine. The appstream lint stays
red on unreachable URLs and the missing `<release>` until the repository is public and the
release checklist runs. `packaging/README.md` is the working reference.

## ADR-018: AppImage built in CI with Qt from the Qt installer and linuxdeploy (2026-09-30)

**Status.** Accepted (owner, 2026-09-30: "add appimage support too in CI, similar to" the
whatsie workflow). Replaces ADR-017's deferral of the AppImage.

**Context.** An AppImage has no Qt runtime to build against, unlike the snap (kde-neon-6) and
the Flatpak (KDE runtime): Qt has to be bundled. The owner's whatsie app already ships one from
GitHub Actions this way.

**Decision.** `.github/workflows/appimage.yml` on `ubuntu-22.04` (glibc 2.35, the widest
compatibility GitHub offers): Qt 6.11 from the official installer (`jurplel/install-qt-action`,
which uses aqtinstall; the base download includes Qt Svg, Qt Wayland and Qt's ICU), SQLite,
zstd and ICU from Ubuntu 22.04, bundled with `linuxdeploy` and `linuxdeploy-plugin-qt`
(continuous builds) with the X11, Wayland (Qt 6.11's single `libqwayland.so` and its
`wayland-*` helpers) and offscreen platform plugins. The job builds the
normalization test and runs it (Ubuntu 22.04's ICU 70 is older than the snap's 74), checks the
bundle for the platform plugins and Qt Svg, and starts the AppImage once (`--version`).

**Where it goes.** A version tag attaches `omnidict-<version>-x86_64.AppImage` to that
version's release, which `release.yml` creates with the changelog notes (the AppImage job waits
for it). It never goes to the rolling `dictionaries` release, which is not marked Latest, so
the version release stays the one people see first. A manual run without a tag keeps the file
on the run for 7 days, for testing between releases.

**Consequences.** x86_64 only for now (an arm64 AppImage needs an arm64 Qt build and runner).
The CI tools are rows in `THIRD_PARTY.md`; nothing new ships in the snap or the Flatpak.

## ADR-019: Quick lookup's global shortcut through the xdg-desktop-portal, with Qt DBus (2026-09-30)

**Status.** Accepted (owner, 2026-09-30; research in DOCS/quick-lookup.md).

**Context.** Quick lookup needs a key that works while another app has focus, from the
Flatpak and the snap, on Wayland and X11. A sandboxed app cannot grab keys on Wayland, and
KDE's KGlobalAccel works on KDE only. The xdg-desktop-portal `GlobalShortcuts` portal is
implemented by KDE Plasma (5.27+), GNOME (48+) and Hyprland, and reachable from Flatpak and
from a snap's `desktop` plug. Qt has no API for it.

**Decision.** `services::GlobalShortcuts` talks to `org.freedesktop.portal.GlobalShortcuts`
with Qt DBus (a Qt module, in both runtimes and bundled in the AppImage): one shortcut,
`quick-lookup`, suggested as Ctrl+Alt+D; the desktop owns the key, asks the user once and
lets them change it. Where the portal is missing, Settings explains a custom desktop shortcut
running `omnidict --popup`. No X11 key grab (the portal covers KDE on X11; GNOME dropped X11).

**Consequences.** Qt DBus joins the app's Qt modules (`THIRD_PARTY.md`). The shortcut works
only while Omnidict runs. The service is never started headless, so tests and screenshots
cannot put the desktop's approval dialog on a real session.

## ADR-020: Tray icon and start at login (2026-10-24)

**Status.** Accepted (owner, 2026-10-24: asked for the tray, approved `mocks/tray.html`).

**Context.** Quick lookup works only while Omnidict runs (ADR-019), and closing the window
ended the app, so the key stopped working with it. `DOCS/quick-lookup.md` had left a tray out
because GNOME shows tray icons only with the AppIndicator extension.

**Decision.** `ui::Tray` shows a `QSystemTrayIcon` (StatusNotifierItem on Linux, so KDE,
Cinnamon, Xfce and GNOME with the extension show it), drawn with the colour app icon sent as
pixels: a theme icon goes to the panel as a name, which the desktop cannot resolve for a snap
or a Flatpak (the 1.1.0 edge snap showed an empty slot), so the mock's tinted symbolic icon
is not used. Its menu has Open, Quick lookup (an empty field;
the key the desktop bound beside it), Dictionaries, Settings and Quit. While it shows, closing
the window hides it; the first time, the desktop shows a notification. `MainWindow::quit()`
(Ctrl+Q, the tray's Quit) and the session ending close for real, since
`QApplication::quit()` gives up when a window refuses to close. Settings has a Background
group: "Keep running in the tray" (on by default) and "Start at login, in the tray" (off by
default). Start at login runs `omnidict --background` (no window, only the tray icon):
`services::Autostart` writes `~/.config/autostart/com.ktechpit.omnidict.desktop`, or
`$SNAP_USER_DATA/.config/autostart/` for the snap, whose `autostart:` key makes snapd start
it; a Flatpak asks the Background portal. Where the desktop has no tray, both switches are
greyed with the reason and nothing changes from 1.0.

**Consequences.** No new dependency (`QSystemTrayIcon` is Qt Widgets). The Flatpak manifest
gains `--talk-name=org.kde.StatusNotifierWatcher`; the Flathub copy needs the same line,
which waits for the owner. The tray's quick lookup and quit paths are checked by tests with
a forced tray, and by hand on KDE Plasma 6.7 (2026-10-24).

## ADR-021: Snap tags go straight to stable; edge builds name the commit (2026-10-24)

**Status.** Accepted (owner, 2026-10-24: "similar to glate", whose ADR-007 does this).

**Context.** ADR-017 sent version tags to candidate and left the promotion to stable to the
owner by hand; edge builds carried the same version as the release they led to.

**Decision.** `.github/workflows/snap.yml`: a push to `main` publishes to edge with the
version `X.Y.Z+git<hash>` (set in `snap/snapcraft.yaml` when the build is not exactly the
version's tag); a `vX.Y.Z` tag publishes `X.Y.Z` straight to stable, after checking the tag
against `project(VERSION)`. Edge is where a build is checked before it is tagged. Builds are
not kept as workflow artifacts (owner, 2026-10-27: the store channels are the download); a
newer push to a branch cancels its older build, never a tag's. Publishing stays gated by `PUBLISH_TO_STORE` and `SNAPCRAFT_STORE_CREDENTIALS`.

**Consequences.** Tagging is the decision to ship to every snap user. ADR-017's "tags to
candidate, promotion by hand" no longer holds.

## ADR-022: Omnidict on the Microsoft Store as an MSIX (2026-11-12)

**Status.** Packaging accepted (owner, 2026-11-12: "package the application for windows and
publish it in microsoft store similar to ../pixelfx"). The Windows quick lookup key and start
at login are accepted in principle (owner, 2026-11-12: native versions in the first Windows
release); `mocks/windows.html` approved the same day, with the default key Ctrl+Alt+D as on
Linux.

**Context.** Windows builds were F5, "v2, LATER". The owner pulled them forward for the
Microsoft Store, the way PixelFx ships there (PixelFx ADR-018, same publisher account). The
name "Omnidict" was reserved in Partner Center on 2026-11-12 (Store ID 9P5NP69TJVS6); a
package must be submitted within three months or the name is released. The Linux builds take
SQLite, ICU and zstd from the system or a runtime; Windows has none of them. Quick lookup's
key (ADR-019) and start at login (ADR-020) go through xdg-desktop-portal, which Windows lacks.

**Decision.**
- An MSIX, a full-trust desktop app, built by CI's `windows` job after its tests
  (`scripts/ci/package-windows.ps1`): the installed program, Qt by `windeployqt`, the vcpkg
  libraries and the MSVC runtime inside the package. The Store signs what it is given, so no
  code-signing certificate is bought. CI also signs a copy with a certificate made for that
  run, kept with the certificate as the `omnidict-windows-msix` artifact, so the owner can
  install and try the exact package before submitting it.
- MSVC 2022, Qt 6.11.2 from download.qt.io through `scripts/ci/fetch-qt.py` (copied from
  PixelFx: aqtinstall cannot read Qt 6.11's Windows repository yet). SQLite (with FTS5, for
  the suggester's trigram index), ICU and zstd come from vcpkg (`app/vcpkg.json`, at the
  baseline PixelFx builds with: SQLite 3.54.1, ICU 79.1, zstd 1.5.7). The shared
  normalization vectors (`tst_normalize`) run on Windows, so ICU 79 is held to the pipeline
  like every other build's ICU.
- The identity in `packaging/windows/AppxManifest.xml.in` is the one Partner Center assigned:
  `12809keshavnrj.Omnidict`, publisher `CN=4537E417-5797-495B-9457-854BBCC482B6`, display
  name `keshavnrj`. The package version is `project(VERSION)` with a fourth number of 0. The
  manifest asks for `internetClient` (the catalogue and downloads) and `runFullTrust`.
- The logos and the program's `.ico` are drawn from the app icon by
  `scripts/windows-store-assets.py` and committed.
- Quick lookup's key on Windows: Omnidict registers it itself (`services::HotkeyBackend`,
  `RegisterHotKey` with no window, read through Qt's native event filter), and Settings
  records a new key (`ui::KeyRecorder`), kept as `quickLookup/key`, since Windows has no
  service that lets the user pick it. A key another app holds is `GlobalShortcuts::State::Taken`.
  The popup starts with the word selected in the app the user is in, read through UI
  Automation before the popup takes the focus (`services::focusedSelection`, at most 300 ms),
  and with the clipboard's word when that app gives none (owner, 2026-11-13, after testing on
  Windows; `DOCS/windows-selection.md`, `mocks/windows.html` note 5 revised and approved).
- Start at login: the package's startup task (`uap5:StartupTask` id `OmnidictStartup`,
  `Windows.ApplicationModel.StartupTask` through C++/WinRT from the Windows SDK), which starts
  the app without arguments, so `Autostart::launchedAtLogin()` reads the activation kind to
  start in the tray. Switched off by the user in Windows, it cannot be switched on by the app:
  Settings says so and links to `ms-settings:startupapps`.

**Consequences.** vcpkg is a build tool on Windows only, not shipped (THIRD_PARTY.md). The
CI run takes longer; vcpkg's binary cache keeps rebuilt libraries between runs. A release for
the Store is the CI artifact of the tagged commit, uploaded in Partner Center by the owner.
The Store listing text follows the rule for release text: no accounts or licensing.
On the Store Omnidict was to be a paid app with no free trial (owner, 2026-11-14); replaced
two days later by a free listing with Omnidict Pro sold through the Ktechpit licensing module
(ADR-024), as a paid listing needs a Microsoft payout profile.


## ADR-023: More apps from Ktechpit (2026-11-13)

**Status.** Accepted (owner, 2026-11-13: "integrate KtechpitApps module similar to ../pixelfx";
`mocks/more-apps.html`, `about.html` note 5 and `menu.html` note 4 approved the same day).

**Context.** The owner wants people who use Omnidict to find the other Ktechpit apps, as PixelFx
does (PixelFx ADR-017). The KtechpitApps module (MIT, the owner's) does this for the Ktechpit Qt
apps: a catalog from ktechpit.com with a copy built in, cards with Get, and a full list.
Omnidict's About had a More apps button that opened the products page in the browser.

**Decision.**
- The module lives in `app/src/modules/KtechpitApps` as a squashed `git subtree` of its own
  repository at tag v1.1.1, so an update is one `git subtree pull`; `ui` links it. Its code keeps
  its own style: `make lint` and CI's clang-format and clang-tidy skip `app/src/modules`, and
  `REUSE.toml` marks it MIT.
- Two cards under About's tabs, drawn at random each time About opens, always shown (no setting
  to hide them, as in PixelFx); they replace the More apps button. The full list is an Omnidict
  sheet (`ui::MoreAppsDialog`, the module's `MoreAppsView` inside, three columns) from the main
  menu's More apps from Ktechpit and from See all, which closes About first. Never at start, in
  What's new or on the first-run panel.
- Get opens the software centre for the way Omnidict was installed (snap, Flatpak, AppImage,
  native, or the product page on Windows); web links carry `?ref=omnidict-about` or
  `omnidict-menu`. One line per name and description (`oneLineText`), as in the mock.

**Consequences.** One GET of the catalog and its icons at most weekly, 20 seconds after start,
sending nothing about the user, cached in the user's cache folder. This amends PLAN section 9,
question 6 ("the only network use is the dictionary catalogue and downloads"); the README, snap,
metainfo and Store texts now say so. The snap's `network` plug, the Flatpak's network and the
MSIX's `internetClient` already allow it. The descriptions come from the site's catalog and are
fixed there; on Windows the site lists only Torrhunt and Whatsie today.


## ADR-024: Omnidict Pro on the Microsoft Store build (2026-11-16)

**Status.** Accepted (owner, 2026-11-16). `mocks/pro.html` and `mocks/pro-prompts.html`
approved the same day, after three revisions: plans for a time, Ktechpit Pass, and one
dictionary on Free.

**Context.** The plan for the Store was a paid app (ADR-022, 2026-11-14), but a paid Store app
needs a Microsoft payout profile, which the owner does not have and wants to avoid. PixelFx
sells Pro on the Store through the Ktechpit licensing module and Ktechpit's own checkout (its
ADR-016 and ADR-018); Store policy 10.8.7 lets apps that are not games take their own payments.
LICENSING.md has reserved the module's paths since the start (ADR-007, "Model B").

**Decision.**
- The Store listing is free. Omnidict Pro is sold on ktechpit.com: app code OMNIDICT,
  checkout slug `omnidict`, a 14-day trial for every new install, plans Forever or for a time,
  and Omnidict is included in Ktechpit Pass. The owner sets these up on the server.
- Windows only. The module (`app/src/modules/AccountAndLicense`, copied unchanged from
  PixelFx) and `services::LicenseService` build only with `OMNIDICT_LICENSING`, on by default
  for WIN32 and off elsewhere, so no Linux package contains code under the module's licence.
  The UI depends on `services::ProStatus`, an interface under the GPL; null means everything is
  included, which is every non-Store build.
- Free: everything in the main window and every dictionary to download, but one dictionary
  searched at a time (`ui::free_limit`, GPL); quick lookup (the key and the tray item) shows
  its Pro prompt with Look it up in Omnidict as the free way out. Nothing is ever uninstalled:
  at the trial's or a plan's end, the first dictionary in the user's order stays on and the
  others are switched off; a dictionary installed on Free arrives switched off when another
  is on; switching a second one on asks, with Use ... instead as a one-click swap.
- One-time lines in the main window (`pro/notice`): the trial's end, a plan's end, and 7 days
  before a plan for a time ends. The Pro sheet shows every state; the meter is the trial's
  only, as the server reports a plan's end but not its start.
- Choose a plan sends the checkout a `source` (sheet, dictionary, quick_lookup, trial_end,
  plan_end, ends_soon). Debug builds take `OMNIDICT_DEBUG_LICENSE=pro|trial|free|neterr`.

**Consequences.** The Store's product declaration says the app takes purchases outside the
Microsoft Store commerce system. Release text keeps the rule on accounts and licensing; the
Pro sheet and prompts are UI, not release text. Changing what Free includes is a change to
`ui::free_limit` and the Pro sheet's table. A plan for a time ends on its date offline too.

## ADR-025: The snap is amd64 only (2026-11-18)

**Status.** Accepted (owner, 2026-11-18: option A).

**Context.** The arm64 snap build (ADR-017) failed on 2026-11-18: `kde-qt6-core24-sdk` is no
longer published for arm64, only amd64. KDE closed the report (KDE bug 528483, 2026-11-07) as
intentional: arm64 builds failed more than its maintainer could support. The runtime
`kf6-core24` still has arm64. The last arm64 build that passed was on 2026-10-27, so the arm64
snap in the store is 1.1.0.

**Decision.** `snap/snapcraft.yaml` lists amd64 only and `.github/workflows/snap.yml` builds
only amd64. Rejected: building arm64 against a Qt 6.11 fetched by us while running on KDE's
runtime (a new dependency, hard to keep in step with the runtime, which KDE may drop next), and
leaving the job red until KDE changes its mind.

**Consequences.** arm64 snap users stay on 1.1.0, which keeps working while `kf6-core24` has
arm64. Flathub builds its own arm64 and is where they get updates. If KDE publishes the SDK
for arm64 again, adding the platform and the matrix row back is enough.

## ADR-026: The interface comes from ktechpit-style (2026-12-12)

**Status.** Accepted (owner, 2026-12-12: "in next version of omnidict we need to adapt
ktechpit-style"; the mocks approved the same day).

**Context.** Omnidict carried its own style sheet, tokens, icons, switch, toast and dialogs.
The studio now has one design system for every app, the `ktechpit-style` module (MIT, the
owner's), which Transcriber adopted first.

**Decision.**
- The module is a squashed subtree in `libs/ktechpit-style`, from
  github.com/keshavbhatt/ktechpit-style, never edited here. A change goes into its own
  repository and is pulled with `git subtree pull`.
- The app's own styling is deleted. What stays Omnidict's: the headword, pattern and warm
  colours (`ui/theme.h`), the entry's style sheet, and five glyphs the module does not have.
- Sheets open over the window and never stack; one that asks a question opens in the place of
  the sheet below it, which comes back. Window shortcuts rest while a sheet is open.
- Text size in entries is a percentage on top of the module's Size of text and controls; the
  old pixel setting is read once and converted.
- `tst_guards` runs the module's guards over every state in five looks. With
  `OMNIDICT_GRAB_DIR` set it saves each state as a picture, for comparing with the mocks.

**Consequences.** No new third-party code: the module depends on Qt only, and its glyphs are the
Lucide set already in use. The snap, AppImage, Windows and Flatpak builds need `libs/` beside
`app/`, so they must build from the repository root. The module's source becomes public with the
next push of this repository. Rejected: copying the module's parts into `app/src/ui`, which is
the drift the module exists to end.
