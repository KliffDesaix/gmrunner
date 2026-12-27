#!/bin/sh
# Puts the libraries some builds need as source into third_party/ (git ignores them there), in the
# versions the releases are built with. What is already there is left alone.
#   tools/fetch-deps.sh             both
#   tools/fetch-deps.sh sdl2        SDL2, for the Android and iOS apps
#   tools/fetch-deps.sh borealis    Borealis, for the Switch's game list
set -eu
root="$(cd "$(dirname "$0")/.." && pwd)"

sdl_version=2.32.10
sdl_sha256=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
borealis_commit=5f08b286f3df737f3321d2247a6fe633fcead03c

[ $# -gt 0 ] || set -- sdl2 borealis
for dep in "$@"; do
    case "$dep" in
        sdl2) to="$root/third_party/SDL2" ;;
        borealis) to="$root/third_party/borealis" ;;
        *) echo "unknown library $dep (sdl2, borealis)" >&2; exit 2 ;;
    esac
    [ ! -e "$to" ] || { echo "$dep: already in third_party"; continue; }
    if [ "$dep" = sdl2 ]; then
        tmp="$(mktemp -d)"
        curl -fsSL -o "$tmp/sdl.tar.gz" \
            "https://github.com/libsdl-org/SDL/releases/download/release-$sdl_version/SDL2-$sdl_version.tar.gz"
        echo "$sdl_sha256  $tmp/sdl.tar.gz" | shasum -a 256 -c - >/dev/null
        tar xzf "$tmp/sdl.tar.gz" -C "$tmp"
        mv "$tmp/SDL2-$sdl_version" "$to"
        rm -rf "${tmp:?}"
        echo "$dep: $sdl_version"
    else
        git init -q "$to"
        git -C "$to" fetch -q --depth 1 https://github.com/xfangfang/borealis "$borealis_commit"
        git -C "$to" checkout -q FETCH_HEAD
        echo "$dep: $borealis_commit"
    fi
done
