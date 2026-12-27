#!/usr/bin/env bash
set -euo pipefail
BIN_DIR="${SNOWFOX_BIN_DIR:-/usr/local/bin}"
rm -f "$BIN_DIR/snowfox-hollow" /usr/local/share/applications/snowfox-hollow.desktop
echo "Fox Hollow removed. Your saves (~/.local/share/snowfox-hollow.*) were kept."
