#!/bin/sh
set -eu

REPO="${ZIME_REPO:-bulba2280/zime}"
BRANCH="${ZIME_BRANCH:-main}"
INSTALL_DIR="${ZIME_INSTALL_DIR:-$HOME/.local/share/zime}"
BIN_DIR="${ZIME_BIN_DIR:-$HOME/.local/bin}"
URL="${ZIME_URL:-https://github.com/$REPO/archive/refs/heads/$BRANCH.tar.gz}"

tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT

if command -v curl >/dev/null 2>&1; then
    curl -fsSL "$URL" -o "$tmp/zime.tar.gz"
elif command -v wget >/dev/null 2>&1; then
    wget -qO "$tmp/zime.tar.gz" "$URL"
else
    echo "Нужен curl или wget" >&2
    exit 1
fi

mkdir -p "$tmp/src"
tar -xzf "$tmp/zime.tar.gz" -C "$tmp/src"
src="$(find "$tmp/src" -mindepth 1 -maxdepth 1 -type d | head -n 1)"
if [ -z "$src" ] || [ ! -f "$src/install.sh" ]; then
    echo "Не удалось распаковать архив zime" >&2
    exit 1
fi

if command -v make >/dev/null 2>&1 && command -v gcc >/dev/null 2>&1; then
    (cd "$src" && make >/dev/null 2>&1) || true
fi

mkdir -p "$INSTALL_DIR" "$BIN_DIR"
cp -R "$src"/. "$INSTALL_DIR"/
chmod +x "$INSTALL_DIR/bin/zime"
ln -sf "$INSTALL_DIR/bin/zime" "$BIN_DIR/zime"

echo "zime установлен: $INSTALL_DIR"
case ":$PATH:" in
    *":$BIN_DIR:"*)
        echo "Запускай: zime run main.zime"
        ;;
    *)
        echo "Добавь в PATH: export PATH=\"$BIN_DIR:\$PATH\""
        echo "И запускай: zime run main.zime"
        ;;
esac
