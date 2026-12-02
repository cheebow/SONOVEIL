#!/usr/bin/env bash
# Host-independent validation of the built plug-ins (adapted from FMLUME scripts/validate.sh).
#   scripts/validate.sh [Debug|Release]     default: Debug
# - auval: the AU, by the ids read from the built component's Info.plist. Run right after a build
#   that copied the plug-ins into ~/Library/Audio/Plug-Ins.
# - pluginval (PATH or /Applications/pluginval.app): VST3 and AU.
#   Strictness via PLUGINVAL_STRICTNESS (1-10, default 5).
set -uo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
CONFIG="${1:-Debug}"
LOWER="$(echo "$CONFIG" | tr '[:upper:]' '[:lower:]')"
ARTEFACTS="$ROOT/build/$CONFIG/SONOVEIL_artefacts/$CONFIG"
[ -d "$ARTEFACTS" ] || ARTEFACTS="$ROOT/build/$LOWER/SONOVEIL_artefacts/$CONFIG"
STATUS=0

VST3_BUNDLE="$(ls -d "$ARTEFACTS"/VST3/*.vst3 2>/dev/null | head -1)"
AU_BUNDLE="$(ls -d "$ARTEFACTS"/AU/*.component 2>/dev/null | head -1)"
if [ -z "$VST3_BUNDLE" ] || [ -z "$AU_BUNDLE" ]; then
    echo "no plug-ins in $ARTEFACTS: build first (scripts/build.sh $LOWER)" >&2
    exit 1
fi

plist() { /usr/libexec/PlistBuddy -c "Print :AudioComponents:0:$1" "$AU_BUNDLE/Contents/Info.plist"; }
AU_TYPE="$(plist type)"; AU_SUBTYPE="$(plist subtype)"; AU_MANUFACTURER="$(plist manufacturer)"
echo "==> $(plist name)  ($AU_TYPE $AU_SUBTYPE $AU_MANUFACTURER)"

echo "==> auval -v $AU_TYPE $AU_SUBTYPE $AU_MANUFACTURER"
if auval -v "$AU_TYPE" "$AU_SUBTYPE" "$AU_MANUFACTURER" > "$ROOT/build/auval.log" 2>&1 && tail -3 "$ROOT/build/auval.log" | grep -q "AU VALIDATION SUCCEEDED"; then
    echo "auval: PASS"
else
    tail -20 "$ROOT/build/auval.log"; echo "auval: FAIL" >&2; STATUS=1
fi

PLUGINVAL_BIN="${PLUGINVAL:-}"
if [ -z "$PLUGINVAL_BIN" ]; then
    if command -v pluginval >/dev/null 2>&1; then PLUGINVAL_BIN="$(command -v pluginval)"
    elif [ -x "/Applications/pluginval.app/Contents/MacOS/pluginval" ]; then PLUGINVAL_BIN="/Applications/pluginval.app/Contents/MacOS/pluginval"; fi
fi
if [ -n "$PLUGINVAL_BIN" ]; then
    for PLUGIN in "$VST3_BUNDLE" "$AU_BUNDLE"; do
        NAME="$(basename "$PLUGIN")"
        echo "==> pluginval (strictness ${PLUGINVAL_STRICTNESS:-5}) $NAME"
        if "$PLUGINVAL_BIN" --strictness-level "${PLUGINVAL_STRICTNESS:-5}" --validate "$PLUGIN" > "$ROOT/build/pluginval-$NAME.log" 2>&1 \
            && tail -1 "$ROOT/build/pluginval-$NAME.log" | grep -q SUCCESS; then
            echo "pluginval: PASS"
        else
            tail -20 "$ROOT/build/pluginval-$NAME.log"; echo "pluginval: FAIL ($NAME)" >&2; STATUS=1
        fi
    done
else
    echo "==> pluginval: SKIPPED (not installed)"
fi
exit $STATUS
