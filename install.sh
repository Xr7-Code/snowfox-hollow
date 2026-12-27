#!/usr/bin/env bash
# Fox Hollow - installer (for `snowfox stash` and standalone use)
set -euo pipefail

SRC_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BIN_DIR="${SNOWFOX_BIN_DIR:-/usr/local/bin}"
APP_DIR="/usr/local/share/applications"

if [[ $EUID -ne 0 ]]; then
    echo "Please run as root: sudo ./install.sh" >&2
    exit 1
fi

need=()
for p in gcc make libc6-dev libsdl2-dev libsdl2-ttf-dev fonts-dejavu-core; do
    dpkg-query -W -f='${Status}' "$p" 2>/dev/null | grep -q "install ok installed" || need+=("$p")
done
if [[ ${#need[@]} -gt 0 ]]; then
    echo "Installing: ${need[*]}"
    apt-get update -qq
    DEBIAN_FRONTEND=noninteractive apt-get install -y "${need[@]}"
fi

make -B -C "$SRC_DIR"
install -D -m 0755 "$SRC_DIR/snowfox-hollow" "$BIN_DIR/snowfox-hollow"

mkdir -p "$APP_DIR"
cat > "$APP_DIR/snowfox-hollow.desktop" <<DESKTOP
[Desktop Entry]
Name=Fox Hollow
Comment=Build a fox civilisation among mountains and valleys (1-4 players)
Exec=$BIN_DIR/snowfox-hollow
Icon=applications-games
Type=Application
Categories=Game;
Keywords=fox;hollow;game;build;strategy;
DESKTOP
chmod 0644 "$APP_DIR/snowfox-hollow.desktop"
echo "Installed. Start with: snowfox hollow  (or Rofi: Fox Hollow)"
