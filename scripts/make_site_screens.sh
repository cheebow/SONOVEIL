#!/usr/bin/env bash
# 製品ページ（site/）の画面画像とデモ音声を作り直す。
#   scripts/make_site_screens.sh
# 画面: 製品版の名前（DEV の印なし）で sonoveil_tests を build/Site にビルドし、工場音色 Deep Meadow を読み込んで
#       --snapshot で撮る。デモ: sonoveil_render で和音進行 develop_100（Fmaj7 - G - Em7 - Am7、100 BPM）を
#       書き出し、AAC に変換する（ほかのエフェクトや音量の調整はしない）。
# 画面の見た目を変えたら、これを実行してから scripts/make_og_image.sh で OGP 画像も作り直す。
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
cd "$ROOT"
TMP="$(mktemp -d)"

cmake -S . -B build/Site -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release -DSONOVEIL_DEV_IDENTITY=OFF > /dev/null
cmake --build build/Site --target sonoveil_tests sonoveil_render -j 10 > /dev/null

SONOVEIL_SNAPSHOT_PRESET="Deep Meadow" build/Site/sonoveil_tests_artefacts/Release/sonoveil_tests --snapshot "$TMP/screens" 1 > /dev/null
mkdir -p site/assets/screens site/assets/audio
for pair in simple_playing:simple advanced_layers_fm:layers_fm advanced_space:space advanced_modulation:modulation \
            advanced_motion:motion advanced_fx:fx advanced_macros:macros browser:browser browser_explore:explore; do
    cp "$TMP/screens/${pair%%:*}.png" "site/assets/screens/sonoveil_${pair##*:}.png"
done

for name in "Frozen Glass" "Warm Linen" "Distant Memory" "Open Horizon" "Thin Air" "Turning Tide" "Night Drive" "Ghost Station" "Velvet Pulse"; do
    SONOVEIL_RENDER_FIXTURE=develop_100 build/Site/sonoveil_render_artefacts/Release/sonoveil_render "$TMP/audio" "$name" > /dev/null 2>&1
done
find "$TMP/audio" -name develop_100.wav | while read -r f; do
    base="$(basename "$(dirname "$f")" | sed 's/^[0-9]* //' | tr 'A-Z ' 'a-z_')"
    afconvert -f m4af -d aac -b 192000 "$f" "site/assets/audio/$base.m4a"
done
rm -rf "$TMP"
echo "==> site/assets/screens, site/assets/audio"
