#!/bin/sh
# 製品のバイナリーに CheebowAudioKit のテストの注入口 (CHEEBOW_AUDIO_FILE_FAULTS) がないことを確かめる (docs/DECISIONS.md D-078)。
#   no_test_hooks.sh <CheebowAudioKit SDK のフォルダー> <バイナリー>...
# 対照: 探す文字列が、SDK の注入口の定義に実際にあること (文字列が変わったら、この検査は失敗する)。
set -u
SDK="$1"; shift
MARKER=".cheebow-file-faults-collision.tmp"
if ! grep -qF "$MARKER" "$SDK/testing/core/include/cheebow/testing/FileFaults.h"; then
    echo "FAIL the marker \"$MARKER\" is not in the SDK's FileFaults.h: update this check"; exit 1
fi
failed=0
for binary in "$@"; do
    if [ ! -f "$binary" ]; then echo "FAIL missing: $binary"; failed=1
    elif LC_ALL=C grep -qaF "$MARKER" "$binary"; then echo "FAIL test hooks in $binary"; failed=1
    else echo "ok   no test hooks: $binary"; fi
done
exit $failed
