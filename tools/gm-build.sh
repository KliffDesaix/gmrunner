#!/bin/bash
# Builds a GameMaker project (.yyp) into a folder gmRunner can run, with GameMaker's own compiler
# (Igor, VM output for macOS): game.ios plus the project's included files.
# Works on macOS and in WSL, with GameMaker for Windows.
#
#   tools/gm-build.sh path/to/project.yyp out-dir
#
# GMTEST_VERSION (default 2026) is the version of GameMaker to build with, when there are several.
# Needs GameMaker installed and signed in (Igor won't build otherwise); GMTEST_RUNTIME, GMTEST_USER
# and GMTEST_PREFABS point at the runtime, user folder and prefab libraries when they aren't found
# by themselves.
set -eu
[ $# -eq 2 ] || { echo "usage: $0 project.yyp out-dir" >&2; exit 2; }
project="$(cd "$(dirname "$1")" && pwd)/$(basename "$1")"
out="$(mkdir -p "$2" && cd "$2" && pwd)"

if [ "$(uname)" = Darwin ]; then
    shared=/Users/Shared; igor=bin/igor/osx/arm64/Igor
    native() { printf '%s' "$1"; }
    sep=/
else
    shared=/mnt/c/ProgramData; igor=bin/igor/windows/x64/Igor.exe
    native() { wslpath -w "$1"; }
    sep='\'
fi
runtime="${GMTEST_RUNTIME:-$(ls -d "$shared"/GameMaker*/Cache/runtimes/runtime-"${GMTEST_VERSION:-2026}".* 2>/dev/null | sort -V | tail -1)}"
# Each line of versions has folders of its own (GameMakerStudio2, GameMakerStudio2-LTS,
# GameMakerStudio2-LTS2026), and 2022 keeps the user's in another place.
line="$(basename "$(dirname "$(dirname "$(dirname "${runtime:-/x/GameMakerStudio2/x/x/x}")")")")"
user="${GMTEST_USER:-$(ls -d "$HOME/Library/Application Support/$line"/*_* "$HOME/.config/$line"/*_* \
    /mnt/c/Users/*/AppData/Roaming/"$line"/*_* 2>/dev/null | grep -v unknownUser | head -1)}"
# The IDE's prefab libraries (downloaded when a project that uses them is opened).
prefabs="${GMTEST_PREFABS:-$(ls -d "$shared/$line/Prefabs" 2>/dev/null || true)}"
[ -n "$runtime" ] || { echo "no GameMaker runtime found (set GMTEST_RUNTIME)" >&2; exit 1; }
[ -n "$user" ] || { echo "GameMaker isn't signed in (no user folder; set GMTEST_USER)" >&2; exit 1; }

work="$out/.igor"
rm -rf "${work:?}"; mkdir -p "$work/temp" "$work/cache" "$work/out"
# Igor's project loader often crashes (an access violation in its parallel loading), far less
# on one core, so it gets one and tries again. Its macOS packaging step fails too, after the game
# data is written, which is all we need.
for try in 1 2 3 4 5 6 7 8; do
    ( cd "$work" && DOTNET_PROCESSOR_COUNT=1 WSLENV="${WSLENV:+$WSLENV:}DOTNET_PROCESSOR_COUNT" \
        "$runtime/$igor" --project="$(native "$project")" --rp="$(native "$runtime")" --uf="$(native "$user")" \
        ${prefabs:+--pf="$(native "$prefabs")"} --temp="$(native "$work/temp")" --cache="$(native "$work/cache")" \
        --of="$(native "$work/out")${sep}game.zip" \
        -r=VM -j=8 -- Mac PackageZip > "$out/igor.log" 2>&1 ) 2>/dev/null || true
    [ -f "$work/out/assets/game.ios" ] && break
done
[ -f "$work/out/assets/game.ios" ] || { echo "Igor didn't build $project; see $out/igor.log" >&2; exit 1; }
# Code that doesn't compile is only reported: the game is written all the same, broken.
# (The missing signing certificate is the packaging step's complaint.)
errors="$(grep '^Error : ' "$out/igor.log" | grep -v 'certificate' || true)"
[ -z "$errors" ] || { echo "$errors" >&2; exit 1; }
cp -R "$work/out/assets/." "$out/"  # game.ios
cp "$work/out/"*.dat "$out/" 2>/dev/null || true  # audio groups
cp "$work/out/"*.yytex "$out/" 2>/dev/null || true  # dynamic texture groups
datafiles="$(dirname "$project")/datafiles"
[ -d "$datafiles" ] && cp -R "$datafiles/." "$out/"
rm -rf "${work:?}"
