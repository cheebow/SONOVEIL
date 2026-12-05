#!/bin/bash
# CMake の構成の検査 (docs/DECISIONS.md D-078)。CI と手元で実行する。プラグインはビルドしない (構成だけ)。
#   scripts/test_cmake_guards.sh [作業フォルダー]
# 確かめること:
#   - 自動コピー OFF の開発用の構成が、CheebowAudioKit SDK を固定したコミットで取得して確かめ (kind=sdk)、コピーの手順を作らない
#   - 配布用ビルド (scripts/package.sh と同じ引数) が、固定した SDK だけで通る
#   - 配布用ビルドが、手元の Kit (キャッシュに残ったものを含む)、FetchContent の切り離し、開発用の識別子、自動コピーを拒否する
# 環境変数:
#   SONOVEIL_KIT_SDK_REPOSITORY=<URL>  SDK をそこから取得する (例: 公開前の file://<ローカルの SDK のリポジトリー>)。すべての構成で使う
#   SONOVEIL_KIT_DIR=<CheebowAudioKit> 開発用の構成で、手元の開発用のリポジトリーを使う場合も確かめる (配布用の構成では使わない)
# JUCE は取得済みのもの (external/_deps/juce-src) があれば使う。
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
WORK="${1:-}"
OWN_WORK=0
if [ -z "$WORK" ]; then
    WORK="$(mktemp -d "${TMPDIR:-/tmp}/sonoveil-cmake-guards.XXXXXX")"
    OWN_WORK=1
fi
mkdir -p "$WORK"
DIST_ARGS=()
[ -n "${SONOVEIL_KIT_SDK_REPOSITORY:-}" ] && DIST_ARGS=("-DSONOVEIL_KIT_SDK_REPOSITORY=$SONOVEIL_KIT_SDK_REPOSITORY")
OVERRIDE="${SONOVEIL_KIT_DIR:-/nonexistent/CheebowAudioKit}"
common=(-G "Unix Makefiles")
[ -d "$ROOT/external/_deps/juce-src" ] && common+=("-DFETCHCONTENT_SOURCE_DIR_JUCE=$ROOT/external/_deps/juce-src")
count=0
failures=0

# expect <stop|pass> <説明> <出力に含まれるべき文> <cmake の引数...>
expect() {
    local want="$1" label="$2" says="$3"; shift 3
    count=$((count + 1))
    local build="$WORK/cmake-guard-$count"
    rm -rf "$build"
    cmake -S "$ROOT" -B "$build" "${common[@]}" -DFETCHCONTENT_BASE_DIR="$build/_deps" "$@" > "$build.log" 2>&1
    local code=$?
    local copies=0
    if grep -rlq -e 'copyDir.cmake' -e 'Audio/Plug-Ins' "$build" --include='*.make' --include='Makefile' 2>/dev/null; then
        copies=1
    fi
    if [ -n "$says" ] && ! grep -qF -- "$says" "$build.log"; then
        echo "FAIL  the output does not say \"$says\": $label"; tail -5 "$build.log"; failures=$((failures + 1))
    elif [ "$want" = stop ]; then
        if [ $code -ne 0 ] && [ $copies -eq 0 ]; then echo "ok    stopped: $label"
        else echo "FAIL  not stopped: $label"; failures=$((failures + 1)); fi
    else
        if [ $code -eq 0 ] && [ $copies -eq 0 ] && grep -qx 'SONOVEIL_COPY_PLUGIN:BOOL=OFF' "$build/CMakeCache.txt"; then echo "ok    passed:  $label"
        else echo "FAIL  did not pass cleanly (exit $code, copy steps $copies): $label"; tail -5 "$build.log"; failures=$((failures + 1)); fi
    fi
    rm -rf "$build" "$build.log"
}

PACKAGE=(-DCMAKE_BUILD_TYPE=Release "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64" -DSONOVEIL_DISTRIBUTION_BUILD=ON -DSONOVEIL_DEV_IDENTITY=OFF -DSONOVEIL_COPY_PLUGIN=OFF -DSONOVEIL_BUILD_TESTS=OFF)

expect pass "development build, auto-copy OFF (the pinned SDK, verified)" "the pinned SDK" \
    -DCMAKE_BUILD_TYPE=Release -DSONOVEIL_COPY_PLUGIN=OFF -DSONOVEIL_BUILD_TESTS=OFF ${DIST_ARGS[@]+"${DIST_ARGS[@]}"}
expect pass "distribution build as scripts/package.sh (the pinned SDK, verified)" "the pinned SDK" "${PACKAGE[@]}" ${DIST_ARGS[@]+"${DIST_ARGS[@]}"}
expect stop "distribution build with a local CheebowAudioKit" "does not accept the local CheebowAudioKit" \
    "${PACKAGE[@]}" ${DIST_ARGS[@]+"${DIST_ARGS[@]}"} "-DFETCHCONTENT_SOURCE_DIR_CHEEBOWAUDIOKIT=$OVERRIDE"
expect stop "distribution build with the development identity" "needs SONOVEIL_DEV_IDENTITY=OFF" \
    -DCMAKE_BUILD_TYPE=Release -DSONOVEIL_DISTRIBUTION_BUILD=ON -DSONOVEIL_COPY_PLUGIN=OFF ${DIST_ARGS[@]+"${DIST_ARGS[@]}"}
expect stop "distribution build with the default auto-copy (ON)" "needs SONOVEIL_COPY_PLUGIN=OFF" \
    -DCMAKE_BUILD_TYPE=Release -DSONOVEIL_DISTRIBUTION_BUILD=ON -DSONOVEIL_DEV_IDENTITY=OFF ${DIST_ARGS[@]+"${DIST_ARGS[@]}"}
expect stop "distribution build with FetchContent disconnected" "does not accept FETCHCONTENT_FULLY_DISCONNECTED" \
    "${PACKAGE[@]}" ${DIST_ARGS[@]+"${DIST_ARGS[@]}"} -DFETCHCONTENT_FULLY_DISCONNECTED=ON
expect stop "distribution build with the SDK's updates disconnected" "FETCHCONTENT_UPDATES_DISCONNECTED_CHEEBOWAUDIOKIT=ON: the SDK" \
    "${PACKAGE[@]}" ${DIST_ARGS[@]+"${DIST_ARGS[@]}"} -DFETCHCONTENT_UPDATES_DISCONNECTED_CHEEBOWAUDIOKIT=ON

# 手元の Kit がキャッシュに残ったビルドフォルダーを、配布用ビルドに使う
count=$((count + 1))
reuse="$WORK/cmake-guard-$count"
rm -rf "$reuse"
cmake -S "$ROOT" -B "$reuse" "${common[@]}" -DFETCHCONTENT_BASE_DIR="$reuse/_deps" -DCMAKE_BUILD_TYPE=Release -DSONOVEIL_COPY_PLUGIN=OFF \
      -DSONOVEIL_BUILD_TESTS=OFF ${DIST_ARGS[@]+"${DIST_ARGS[@]}"} "-DFETCHCONTENT_SOURCE_DIR_CHEEBOWAUDIOKIT=$OVERRIDE" > "$reuse.log" 2>&1
cmake -S "$ROOT" -B "$reuse" "${common[@]}" -DSONOVEIL_DISTRIBUTION_BUILD=ON -DSONOVEIL_DEV_IDENTITY=OFF -DSONOVEIL_COPY_PLUGIN=OFF >> "$reuse.log" 2>&1
if [ $? -ne 0 ] && grep -qF "possibly left in the CMake cache" "$reuse.log"; then
    echo "ok    stopped: distribution build in a folder whose cache still has a local CheebowAudioKit"
else
    echo "FAIL  not stopped: distribution build in a folder whose cache still has a local CheebowAudioKit"; failures=$((failures + 1))
fi
rm -rf "$reuse" "$reuse.log"

if [ -n "${SONOVEIL_KIT_DIR:-}" ]; then
    expect pass "development build with the local CheebowAudioKit (says so)" "local development checkout" \
        -DCMAKE_BUILD_TYPE=Release -DSONOVEIL_COPY_PLUGIN=OFF -DSONOVEIL_BUILD_TESTS=OFF ${DIST_ARGS[@]+"${DIST_ARGS[@]}"} "-DFETCHCONTENT_SOURCE_DIR_CHEEBOWAUDIOKIT=$SONOVEIL_KIT_DIR"
fi

[ $OWN_WORK -eq 1 ] && rmdir "$WORK" 2>/dev/null
if [ $failures -eq 0 ]; then echo "all $count checks passed"; exit 0; fi
echo "$failures of $count checks failed"; exit 1
