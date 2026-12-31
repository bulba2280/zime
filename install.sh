#!/bin/sh
# Zime installer. Installs the latest GitHub release when available and falls
# back to building the selected source revision.
set -eu

REPO="${ZIME_REPO:-bulba2280/zime}"
VERSION="${ZIME_VERSION:-latest}"
INSTALL_DIR="${ZIME_INSTALL_DIR:-}"
BIN_DIR="${ZIME_BIN_DIR:-}"
TMP_ROOT="${TMPDIR:-/tmp}"

if [ -z "$INSTALL_DIR" ]; then
    if [ -n "${TERMUX_VERSION:-}" ] || [ "$(uname -o 2>/dev/null || true)" = "Android" ]; then
        INSTALL_DIR="${PREFIX:-$HOME/.local}/opt/zime"
    else
        INSTALL_DIR="$HOME/.local/share/zime"
    fi
fi
if [ -z "$BIN_DIR" ]; then
    if [ -n "${TERMUX_VERSION:-}" ] || [ "$(uname -o 2>/dev/null || true)" = "Android" ]; then
        BIN_DIR="${PREFIX:-$HOME/.local}/bin"
    else
        BIN_DIR="$HOME/.local/bin"
    fi
fi

if [ -t 1 ] && [ -z "${NO_COLOR:-}" ]; then
    C_RESET="$(printf '\033[0m')"
    C_BOLD="$(printf '\033[1m')"
    C_BLUE="$(printf '\033[34m')"
    C_GREEN="$(printf '\033[32m')"
    C_YELLOW="$(printf '\033[33m')"
    C_RED="$(printf '\033[31m')"
else
    C_RESET=""
    C_BOLD=""
    C_BLUE=""
    C_GREEN=""
    C_YELLOW=""
    C_RED=""
fi

info() {
    printf '%s==>%s %s\n' "$C_BLUE$C_BOLD" "$C_RESET" "$1"
}

ok() {
    printf '%s ok %s %s\n' "$C_GREEN$C_BOLD" "$C_RESET" "$1"
}

warn() {
    printf '%swarning:%s %s\n' "$C_YELLOW$C_BOLD" "$C_RESET" "$1" >&2
}

die() {
    printf '%serror:%s %s\n' "$C_RED$C_BOLD" "$C_RESET" "$1" >&2
    exit 1
}

need_tool() {
    command -v "$1" >/dev/null 2>&1 || die "required tool not found: $1"
}

download() {
    url="$1"
    dest="$2"
    if command -v curl >/dev/null 2>&1; then
        curl -fsSL --retry 2 --connect-timeout 15 "$url" -o "$dest"
    elif command -v wget >/dev/null 2>&1; then
        wget -q --tries=2 --timeout=15 -O "$dest" "$url"
    else
        die "curl or wget is required"
    fi
}

fetch_text() {
    url="$1"
    if command -v curl >/dev/null 2>&1; then
        curl -fsSL --connect-timeout 10 "$url" 2>/dev/null || return 1
    elif command -v wget >/dev/null 2>&1; then
        wget -q --timeout=10 -O - "$url" 2>/dev/null || return 1
    else
        return 1
    fi
}

detect_os() {
    raw="$(uname -s 2>/dev/null || printf unknown)"
    case "$raw" in
        Linux*) printf 'linux' ;;
        Darwin*) printf 'macos' ;;
        MINGW*|MSYS*|CYGWIN*) printf 'windows' ;;
        *) printf 'linux' ;;
    esac
}

detect_arch() {
    raw="$(uname -m 2>/dev/null || printf unknown)"
    case "$raw" in
        x86_64|amd64) printf 'x86_64' ;;
        aarch64|arm64) printf 'aarch64' ;;
        armv7*|armv8l) printf 'armv7' ;;
        *) printf '%s' "$raw" ;;
    esac
}

show_image() {
    image="$1"
    if [ -n "${ZIME_NO_IMAGE:-}" ] || [ ! -t 1 ] || [ ! -f "$image" ]; then
        return 0
    fi

    if [ -n "${KITTY_WINDOW_ID:-}" ]; then
        if command -v base64 >/dev/null 2>&1; then
            payload="$(base64 < "$image" | tr -d '\n')"
            len="${#payload}"
            offset=1
            first=1
            while [ "$offset" -le "$len" ]; do
                chunk="$(printf '%s' "$payload" | cut -c "$offset-$((offset + 4095))")"
                if [ "$first" -eq 1 ]; then
                    if [ "$offset" -eq 1 ] && [ "$len" -le 4096 ]; then
                        printf '\033_Gf=100,a=T,t=d;%s\033\\' "$chunk"
                    else
                        printf '\033_Gf=100,a=T,t=d,m=1;%s\033\\' "$chunk"
                    fi
                    first=0
                elif [ "$((offset + 4096))" -le "$len" ]; then
                    printf '\033_Gm=1;%s\033\\' "$chunk"
                else
                    printf '\033_Gm=0;%s\033\\' "$chunk"
                fi
                offset=$((offset + 4096))
            done
            printf '\n'
            return 0
        fi
    fi

    case "${TERM_PROGRAM:-}" in
        iTerm.app|WezTerm)
            if command -v base64 >/dev/null 2>&1; then
                payload="$(base64 < "$image" | tr -d '\n')"
                printf '\033]1337;File=inline=1;width=32;preserveAspectRatio=1:%s\a\n' "$payload"
                return 0
            fi
            ;;
    esac

    if command -v chafa >/dev/null 2>&1; then
        chafa -s 36x18 "$image" 2>/dev/null && return 0
    fi
    if command -v viu >/dev/null 2>&1; then
        viu -w 36 -h 18 "$image" 2>/dev/null && return 0
    fi
    if command -v img2sixel >/dev/null 2>&1; then
        img2sixel -w 280 "$image" 2>/dev/null && return 0
    fi
    return 0
}

resolve_latest_tag() {
    repo="$1"
    url="https://github.com/$repo/releases/latest"
    if command -v curl >/dev/null 2>&1; then
        final="$(curl -fsSL -o /dev/null -w '%{url_effective}' "$url" 2>/dev/null || true)"
        case "$final" in
            */releases/tag/*)
                tag="${final##*/releases/tag/}"
                [ -n "$tag" ] && printf '%s\n' "$tag" && return 0
                ;;
        esac
    fi
    if command -v wget >/dev/null 2>&1; then
        header="$(wget -S --max-redirect=0 -O /dev/null "$url" 2>&1 | grep -i '^ *location:' | head -n 1 || true)"
        case "$header" in
            *"/releases/tag/"*)
                tag="${header##*/releases/tag/}"
                tag="${tag%%[[:space:]]*}"
                [ -n "$tag" ] && printf '%s\n' "$tag" && return 0
                ;;
        esac
    fi
    fetch_text "https://api.github.com/repos/$repo/releases/latest" | sed -n 's/.*"tag_name"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' | head -n 1 || true
}

extract_archive() {
    archive="$1"
    dest="$2"
    mkdir -p "$dest"
    case "$archive" in
        *.zip)
            need_tool unzip
            unzip -q "$archive" -d "$dest"
            ;;
        *)
            tar -xzf "$archive" -C "$dest"
            ;;
    esac
}

find_source_root() {
    dir="$1"
    if [ -f "$dir/Makefile" ] && [ -f "$dir/src/main.zime" ]; then
        printf '%s' "$dir"
        return 0
    fi
    for child in "$dir"/*; do
        if [ -d "$child" ] && [ -f "$child/Makefile" ] && [ -f "$child/src/main.zime" ]; then
            printf '%s' "$child"
            return 0
        fi
    done
    return 1
}

find_bin_root() {
    dir="$1"
    if [ -x "$dir/bin/zime" ] && [ -x "$dir/bin/zime-ng" ]; then
        printf '%s' "$dir"
        return 0
    fi
    for child in "$dir"/*; do
        if [ -d "$child" ] && [ -x "$child/bin/zime" ] && [ -x "$child/bin/zime-ng" ]; then
            printf '%s' "$child"
            return 0
        fi
    done
    return 1
}

build_from_source() {
    src="$1"
    need_tool make
    if ! command -v gcc >/dev/null 2>&1 && ! command -v clang >/dev/null 2>&1; then
        die "gcc or clang is required to build from source"
    fi
    info "Building Zime from source..."
    (cd "$src" && make -j2) >/dev/null
    [ -x "$src/bin/zime" ] || die "build finished without bin/zime"
    [ -x "$src/bin/zime-ng" ] || die "build finished without bin/zime-ng"
}

install_tree() {
    src="$1"
    [ -x "$src/bin/zime" ] || die "archive does not contain bin/zime"
    [ -x "$src/bin/zime-ng" ] || die "archive does not contain bin/zime-ng"
    mkdir -p "$INSTALL_DIR" "$BIN_DIR"
    if [ -d "$INSTALL_DIR" ]; then
        rm -rf "$INSTALL_DIR/bin" "$INSTALL_DIR/std" "$INSTALL_DIR/vendor" "$INSTALL_DIR/docs" "$INSTALL_DIR/assets"
    fi
    cp -R "$src/bin" "$INSTALL_DIR/bin"
    [ -d "$src/std" ] && cp -R "$src/std" "$INSTALL_DIR/std"
    [ -d "$src/vendor" ] && cp -R "$src/vendor" "$INSTALL_DIR/vendor"
    [ -d "$src/docs" ] && cp -R "$src/docs" "$INSTALL_DIR/docs"
    [ -d "$src/assets" ] && cp -R "$src/assets" "$INSTALL_DIR/assets"
    [ -f "$src/LICENSE" ] && cp "$src/LICENSE" "$INSTALL_DIR/LICENSE"
    chmod +x "$INSTALL_DIR/bin/zime" "$INSTALL_DIR/bin/zime-ng"
    ln -sf "$INSTALL_DIR/bin/zime" "$BIN_DIR/zime"
    ln -sf "$INSTALL_DIR/bin/zime-ng" "$BIN_DIR/zime-ng"
    if [ -x "$INSTALL_DIR/bin/zime-pkg" ]; then
        chmod +x "$INSTALL_DIR/bin/zime-pkg"
        ln -sf "$INSTALL_DIR/bin/zime-pkg" "$BIN_DIR/zime-pkg"
    fi
}

if [ -z "${TERM:-}" ] && [ -t 1 ]; then
    TERM=xterm
    export TERM
fi

OS="$(detect_os)"
ARCH="$(detect_arch)"
TMP_DIR="$(mktemp -d "$TMP_ROOT/zime-install.XXXXXX")"
trap 'rm -rf "$TMP_DIR"' EXIT HUP INT TERM

info "Installing Zime for $OS/$ARCH"
if [ -f "./assets/zime.png" ]; then
    show_image "./assets/zime.png"
fi

RESOLVED="$VERSION"
if [ "$VERSION" = "latest" ]; then
    info "Resolving latest release..."
    RESOLVED="$(resolve_latest_tag "$REPO")"
    if [ -z "$RESOLVED" ]; then
        warn "Could not resolve a GitHub release, using main branch"
        RESOLVED="main"
    fi
fi

INSTALLED=0
if [ "${ZIME_SOURCE_ONLY:-0}" != "1" ] && [ "$RESOLVED" != "main" ]; then
    VERSION_NO_V="${RESOLVED#v}"
    ASSET="zime-${VERSION_NO_V}-${OS}-${ARCH}.tar.gz"
    if [ "$OS" = "windows" ]; then
        ASSET="zime-${VERSION_NO_V}-${OS}-${ARCH}.zip"
    fi
    URL="https://github.com/$REPO/releases/download/$RESOLVED/$ASSET"
    info "Trying release asset $ASSET"
    if download "$URL" "$TMP_DIR/release.archive" 2>/dev/null; then
        extract_archive "$TMP_DIR/release.archive" "$TMP_DIR/release"
        ROOT="$(find_bin_root "$TMP_DIR/release" || true)"
        if [ -n "$ROOT" ]; then
            install_tree "$ROOT"
            INSTALLED=1
        fi
    fi
fi

if [ "$INSTALLED" -eq 0 ]; then
    if [ "$RESOLVED" = "main" ]; then
        SOURCE_URL="https://github.com/$REPO/archive/refs/heads/main.tar.gz"
    else
        SOURCE_URL="https://github.com/$REPO/archive/refs/tags/$RESOLVED.tar.gz"
    fi
    info "Downloading source archive..."
    if ! download "$SOURCE_URL" "$TMP_DIR/source.tar.gz"; then
        if [ "$RESOLVED" != "main" ]; then
            warn "Tag $RESOLVED not found, falling back to main"
            RESOLVED="main"
            download "https://github.com/$REPO/archive/refs/heads/main.tar.gz" "$TMP_DIR/source.tar.gz" || die "failed to download source archive"
        else
            die "failed to download source archive"
        fi
    fi
    extract_archive "$TMP_DIR/source.tar.gz" "$TMP_DIR/source"
    ROOT="$(find_source_root "$TMP_DIR/source" || true)"
    [ -n "$ROOT" ] || die "archive does not contain Zime sources"
    build_from_source "$ROOT"
    install_tree "$ROOT"
    INSTALLED=1
fi

ok "Zime $RESOLVED installed to $INSTALL_DIR"

case ":$PATH:" in
    *":$BIN_DIR:"*)
        printf 'Run: zime run main.zime\n'
        ;;
    *)
        printf 'Add %s to PATH:\n' "$BIN_DIR"
        printf '  export PATH="%s:$PATH"\n' "$BIN_DIR"
        printf 'Then run: zime run main.zime\n'
        ;;
esac
