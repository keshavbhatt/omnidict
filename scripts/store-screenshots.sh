#!/usr/bin/env bash
# Store screenshots (the metainfo's <screenshots>): plain captures of the real app, as
# Flathub's quality guidelines ask, rendered headless from dictionaries built locally.
#
#   scripts/store-screenshots.sh            # writes screenshots/store/*.png
#
# The dictionaries are the published ones, installed by the app itself into a cache of their own
# (about 1.6 GB, kept for the next time). The catalogue shot reads the published catalogue, so it
# shows the real one.
set -euo pipefail

root=$(cd "$(dirname "$0")/.." && pwd)
out="$root/screenshots/store"
work=$(mktemp -d "${TMPDIR:-/tmp}/omnidict-shots.XXXXXX")
trap 'rm -rf "$work"' EXIT
size=1200x760
mkdir -p "$out"

cache="${XDG_CACHE_HOME:-$HOME/.cache}/omnidict-screenshots"

# bundles <dir> <dict_id>...: a directory of links to the named dictionaries, installed first.
bundles() {
    local dir=$1
    shift
    mkdir -p "$dir"
    for id in "$@"; do
        if [ ! -d "$cache/dictionaries/$id" ]; then
            echo "installing $id" >&2
            env -u OMNIDICT_CATALOG_URL QT_QPA_PLATFORM=offscreen OMNIDICT_DEBUG_INSTALL="$id" \
                "$root/scripts/dev-run.sh" -- --profile "$cache" >/dev/null 2>&1 ||
                { echo "cannot install $id" >&2; exit 1; }
        fi
        ln -s "$cache/dictionaries/$id" "$dir/$id"
    done
}

# profile <dir> <theme: 1 light, 2 dark>: a scratch profile, What's new already seen.
profile() {
    mkdir -p "$1"
    printf '[appearance]\ntheme=%s\n\n[window]\nwhatsNewSeenVersion=%s\n' "$2" \
        "$(awk '/^project\(omnidict/ {on = 1} on && $1 == "VERSION" {print $2; exit}' "$root/app/CMakeLists.txt")" \
        >"$1/settings.ini"
}

# shot <name> <theme> <bundles dir> [KEY=value...]: one headless capture.
shot() {
    local name=$1 theme=$2 dir=$3
    shift 3
    profile "$work/profile-$name" "$theme"
    env -u OMNIDICT_CATALOG_URL QT_QPA_PLATFORM=offscreen OMNIDICT_DEBUG_WINDOW_SIZE="$size" OMNIDICT_DEBUG_GRAB="$work/$name.png" "$@" \
        "$root/scripts/dev-run.sh" -- --bundles "$dir" --profile "$work/profile-$name" >/dev/null 2>&1
    [ -s "$work/$name.png" ] || { echo "no capture for $name" >&2; exit 1; }
}

bundles "$work/english" wikt-en oewn-en freedict-en-de freedict-en-fr wikt-es-en
bundles "$work/cjk" jmdict-ja-en cedict-zh-en kengdic-ko-en

shot lookup 1 "$work/english" OMNIDICT_DEBUG_QUERY=book
shot suggestions 1 "$work/english" OMNIDICT_DEBUG_QUERY=dictionery
shot dark 2 "$work/cjk" OMNIDICT_DEBUG_QUERY=水
shot catalogue 1 "$work/english" OMNIDICT_DEBUG_OPEN=available

cp "$work/lookup.png" "$out/00-lookup.png"
cp "$work/catalogue.png" "$out/01-catalogue.png"
cp "$work/suggestions.png" "$out/02-suggestions.png"
cp "$work/dark.png" "$out/03-dark.png"
ls -l "$out"
