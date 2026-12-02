#!/usr/bin/env bash
# Configure + build. scripts/build.sh [debug|release]   (default: debug)
# Builds AU / VST3 / Standalone ("SONOVEIL Dev") and copies AU/VST3 into ~/Library/Audio/Plug-Ins.
set -euo pipefail
cd "$(dirname "$0")/.."
PRESET="${1:-debug}"
cmake --preset "$PRESET"
cmake --build --preset "$PRESET"
