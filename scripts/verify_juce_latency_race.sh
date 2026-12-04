#!/usr/bin/env bash
# L-1: JUCE's latency (a plain int in JUCE 9.0.6) is read and written from different threads without
# synchronisation (docs/JUCE_LATENCY_THREAD_SAFETY.md). JUCE's issue is NOT solved; SONOVEIL avoids it by
# design since D-076: it never writes the latency (always 0), so there is no write to race with.
#
# This runs, under ThreadSanitizer:
#   1. the former L-1 reproductions of SONOVEIL (now the "zerolatency" category: the same threads, the
#      latency read everywhere) and the "hostnotify" several-threads test (the read always in), 3 times:
#      expected CLEAN - a report there is a regression of D-076;
#   2. the JUCE-only minimal reproduction (tools/juce_latency_race): expected to REPORT the race while JUCE
#      has it - it shows that the check can still see the race, so (1) being clean means something.
# Before D-076 (commit bddff53 and earlier) case 1 was `--known-issue <case>` and reported the race.
#
#   scripts/verify_juce_latency_race.sh [build folder]     (default: build/juce-latency-race; must be a folder of its own)
#   JUCE_SOURCE_DIR=<checkout>  another JUCE than external/_deps/juce-src (it is only read)
#
# Nothing is installed or copied (SONOVEIL_COPY_PLUGIN=OFF); the runs use a temporary HOME.
set -uo pipefail
cd "$(dirname "$0")/.."
ROOT="$(pwd)"
BUILD="${1:-$ROOT/build/juce-latency-race}"
JUCE="${JUCE_SOURCE_DIR:-$ROOT/external/_deps/juce-src}"
mkdir -p "$BUILD/logs" "$BUILD/home"

common=(-G "Unix Makefiles" -DCMAKE_BUILD_TYPE=RelWithDebInfo
        "-DCMAKE_CXX_FLAGS=-fsanitize=thread -fno-omit-frame-pointer"
        -DCMAKE_C_FLAGS=-fsanitize=thread
        -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=thread)
args=(-S "$ROOT" -B "$BUILD/sonoveil" "${common[@]}"
      -DSONOVEIL_COPY_PLUGIN=OFF -DJUCE_COPY_PLUGIN_AFTER_BUILD=OFF -DSONOVEIL_BUILD_TESTS=ON
      "-DFETCHCONTENT_BASE_DIR=$BUILD/deps")
if [ -d "$JUCE" ]; then args+=("-DFETCHCONTENT_SOURCE_DIR_JUCE=$JUCE" -DFETCHCONTENT_FULLY_DISCONNECTED=ON); fi
cmake "${args[@]}" > "$BUILD/logs/configure.log" 2>&1 || { echo "configure failed: $BUILD/logs/configure.log"; exit 2; }
grep -E '^(SONOVEIL_COPY_PLUGIN|JUCE_COPY_PLUGIN_AFTER_BUILD):' "$BUILD/sonoveil/CMakeCache.txt"
cmake --build "$BUILD/sonoveil" --target sonoveil_tests -j 8 > "$BUILD/logs/build.log" 2>&1 || { echo "build failed: $BUILD/logs/build.log"; exit 2; }
EXE="$(find "$BUILD/sonoveil" -name sonoveil_tests -type f -perm +111 | head -1)"

racy=0; minimalRacy=-1
run() { # name, command...
    local name="$1"; shift
    HOME="$BUILD/home" CFFIXED_USER_HOME="$BUILD/home" TSAN_OPTIONS="halt_on_error=0 abort_on_error=0" "$@" > "$BUILD/logs/$name.log" 2>&1
    local warnings latency
    warnings=$(grep -c 'WARNING: ThreadSanitizer' "$BUILD/logs/$name.log")
    latency=$(grep -c 'SUMMARY: ThreadSanitizer: data race.*\(setLatencySamples\|getLatencySamples\)' "$BUILD/logs/$name.log")
    echo "$name: ThreadSanitizer warnings $warnings (latency: $latency)"
    lastWarnings=$warnings
}
# (the threaded tests run for about 1.5 s each: whether the threads meet depends on timing, so three runs)
for i in 1 2 3; do
    run "zerolatency-$i" "$EXE" zerolatency; [ "$lastWarnings" -gt 0 ] && racy=$((racy + 1))
    run "hostnotify-$i" "$EXE" hostnotify;   [ "$lastWarnings" -gt 0 ] && racy=$((racy + 1))
done

if [ -d "$JUCE" ]; then # the JUCE-only reproduction
    rargs=(-S "$ROOT/tools/juce_latency_race" -B "$BUILD/minimal" "${common[@]}" "-DJUCE_DIR_FOR_REPRO=$JUCE")
    if cmake "${rargs[@]}" > "$BUILD/logs/minimal-configure.log" 2>&1 && cmake --build "$BUILD/minimal" -j 8 > "$BUILD/logs/minimal-build.log" 2>&1; then
        run minimal "$(find "$BUILD/minimal" -name juce_latency_race -type f -perm +111 | head -1)"; minimalRacy=$lastWarnings
    else
        echo "minimal: not built ($BUILD/logs/minimal-build.log)"
    fi
fi
echo "SONOVEIL runs with a ThreadSanitizer report: $racy of 6 (expected 0 since D-076)"
echo "JUCE-only minimal reproduction: $minimalRacy warnings (-1: not run; > 0 while JUCE has the race: the check still sees it)"
echo "logs: $BUILD/logs"
[ "$racy" -eq 0 ] || exit 1
