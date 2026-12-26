#!/bin/sh
set -eu

ROOT=$(CDPATH= cd -- "$(dirname "$0")" && pwd)
ZIME="$ROOT/bin/zime"
CC="${ZIME_MINGW_CC:-x86_64-w64-mingw32-gcc}"

usage() {
    printf 'Usage: %s <source.zime> [output.exe] [extra compiler flags...]\n' "$0" >&2
    printf 'Example: %s main.zime app.exe -lws2_32\n' "$0" >&2
    exit 1
}

[ "$#" -ge 1 ] || usage
case "$1" in
    -h|--help)
        usage
        ;;
esac

if [ ! -x "$ZIME" ]; then
    printf 'build-windows: %s not found; run make first\n' "$ZIME" >&2
    exit 1
fi
if ! command -v "$CC" >/dev/null 2>&1; then
    printf 'build-windows: MinGW compiler not found: %s\n' "$CC" >&2
    printf 'Install it, for example: sudo apt install mingw-w64\n' >&2
    exit 1
fi

src=$1
shift

out=
case "${1-}" in
    ''|-*) ;;
    *) out=$1; shift ;;
esac
if [ -z "$out" ]; then
    case "$src" in
        *.zime) out=${src%.zime}.exe ;;
        *) out=${src}.exe ;;
    esac
fi

tmp=$(mktemp -d "${TMPDIR:-/tmp}/zime-win.XXXXXX")
trap 'rm -rf "$tmp"' EXIT INT TERM
gen="$tmp/out.c"

if ! "$ZIME" __transpile "$src" "$gen"; then
    printf 'build-windows: transpile failed for %s\n' "$src" >&2
    exit 1
fi

"$CC" -std=c23 -O2 -static "$gen" "$@" -o "$out"
printf 'built %s\n' "$out"
