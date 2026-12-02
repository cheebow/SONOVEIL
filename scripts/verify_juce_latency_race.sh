#!/usr/bin/env bash
# KNOWN ISSUE L-1 (unsolved): JUCE's latency (a plain int) is read and written from different threads.
# docs/JUCE_LATENCY_THREAD_SAFETY.md. This is NOT a regression test and is not run by scripts/test.sh:
# with JUCE 9.0.6 ThreadSanitizer is expected to report a race in every case below. Run it again after a
# JUCE update; when every case is clean, the read can go back into the "hostnotify" several-threads test
# (Tests/HostNotificationTests.cpp, sonoveilHostNotifyStressReadsLatency).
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

racy=0
run() { # name, command...
    local name="$1"; shift
    HOME="$BUILD/home" CFFIXED_USER_HOME="$BUILD/home" TSAN_OPTIONS="halt_on_error=0 abort_on_error=0" "$@" > "$BUILD/logs/$name.log" 2>&1
    local warnings latency
    warnings=$(grep -c 'WARNING: ThreadSanitizer' "$BUILD/logs/$name.log")
    latency=$(grep -c 'SUMMARY: ThreadSanitizer: data race.*\(setLatencySamples\|getLatencySamples\)' "$BUILD/logs/$name.log")
    echo "$name: ThreadSanitizer warnings $warnings (latency: $latency)"
    [ "$warnings" -gt 0 ] && racy=$((racy + 1))
}
for c in wrapper-read host-read-restore host-read-message; do run "$c" "$EXE" --known-issue "$c"; done
# (the several-threads test of "hostnotify" runs for 1.5 s: whether the two threads meet depends on timing, so three runs)
for i in 1 2 3; do run "latency-race-hostnotify-$i" "$EXE" --known-issue latency-race-hostnotify; done

if [ -d "$JUCE" ]; then # the JUCE-only reproduction
    rargs=(-S "$ROOT/tools/juce_latency_race" -B "$BUILD/minimal" "${common[@]}" "-DJUCE_DIR_FOR_REPRO=$JUCE")
    if cmake "${rargs[@]}" > "$BUILD/logs/minimal-configure.log" 2>&1 && cmake --build "$BUILD/minimal" -j 8 > "$BUILD/logs/minimal-build.log" 2>&1; then
        run minimal "$(find "$BUILD/minimal" -name juce_latency_race -type f -perm +111 | head -1)"
    else
        echo "minimal: not built ($BUILD/logs/minimal-build.log)"
    fi
fi
echo "runs with a ThreadSanitizer report: $racy (JUCE 9.0.6: the three cases and the minimal one always, the hostnotify runs depending on timing; 0 would mean the race is gone)"
echo "logs: $BUILD/logs"
