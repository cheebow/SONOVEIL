#!/usr/bin/env bash
# Configure + build. scripts/build.sh [debug|release]   (default: debug)
# Builds AU / VST3 / Standalone ("SONOVEIL Dev"). Nothing is copied unless asked:
#   SONOVEIL_COPY_PLUGIN=ON scripts/build.sh   also copies AU/VST3 into ~/Library/Audio/Plug-Ins (the default is OFF)
set -euo pipefail
cd "$(dirname "$0")/.."
PRESET="${1:-debug}"
cmake --preset "$PRESET" "-DSONOVEIL_COPY_PLUGIN=${SONOVEIL_COPY_PLUGIN:-OFF}"
cmake --build --preset "$PRESET"
