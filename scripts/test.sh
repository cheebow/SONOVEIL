#!/usr/bin/env bash
# Build and run the unit tests. scripts/test.sh [debug|release]   (default: debug)
set -euo pipefail
cd "$(dirname "$0")/.."
PRESET="${1:-debug}"
cmake --preset "$PRESET" > /dev/null
cmake --build --preset "$PRESET" --target sonoveil_tests
ctest --preset "$PRESET"
