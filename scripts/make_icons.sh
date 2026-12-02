#!/usr/bin/env bash
# assets/branding/icon.svg から icon-1024.png と SONOVEIL.icns を生成する（macOS 標準ツールのみ。POLYBRISK と同じ手順）。
#   scripts/make_icons.sh
# アイコンの図柄は Source/UI/Common/Theme.cpp の drawLogoMark と同じ 3 本のヴェールの曲線。
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DIR="$ROOT/assets/branding"
ICONSET="$(mktemp -d)/SONOVEIL.iconset"
mkdir -p "$ICONSET"

sips -s format png "$DIR/icon.svg" --out "$DIR/icon-1024.png" >/dev/null

for SIZE in 16 32 128 256 512; do
    sips -z "$SIZE" "$SIZE" "$DIR/icon-1024.png" --out "$ICONSET/icon_${SIZE}x${SIZE}.png" >/dev/null
    DOUBLE=$((SIZE * 2))
    sips -z "$DOUBLE" "$DOUBLE" "$DIR/icon-1024.png" --out "$ICONSET/icon_${SIZE}x${SIZE}@2x.png" >/dev/null
done

iconutil -c icns "$ICONSET" -o "$DIR/SONOVEIL.icns"
sips -s format png "$DIR/logo-mark.svg" --out "$DIR/logo-mark.png" >/dev/null 2>&1 || true
cp "$DIR/logo-mark.svg" "$ROOT/site/assets/icon.svg"
echo "Generated: $DIR/icon-1024.png, $DIR/SONOVEIL.icns, $DIR/logo-mark.png, site/assets/icon.svg"
