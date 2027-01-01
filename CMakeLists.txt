cmake_minimum_required(VERSION 3.25)

# 対象環境 (SPEC §2 / docs/DECISIONS.md D-003)。project() より前に設定する。
# 開発用のビルドは arm64 のみ。Intel / Universal は将来検討 (SPEC §2)。
set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Target architectures")

project(SONOVEIL VERSION 0.2.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(MSVC)
    # ソースは BOM なしの UTF-8。指定しないと、MSVC はシステムのコードページ (日本語の Windows では 932) で読む。
    # ここより後に追加する JUCE と CheebowAudioKit-Shared のソースにも付く。
    add_compile_options(/utf-8)
endif()

option(SONOVEIL_COPY_PLUGIN "Development builds only: copy the built AU/VST3 into ~/Library/Audio/Plug-Ins (the default is OFF)" OFF)
# 開発用ビルドは製品版とは別のプラグイン「SONOVEIL Dev」(D-004)。
# 製品版の識別子は予約のみで未確定 (SPEC §17)。外部製品との衝突確認前に配布しない。
option(SONOVEIL_DEV_IDENTITY "Build as the separate plugin 'SONOVEIL Dev'" ON)
option(SONOVEIL_BUILD_TESTS "Build the unit test runner" ON)

# ビルド後のコピーの可否 (開発用の「SONOVEIL Dev」を、明示したときだけ) は、共有ライブラリーの検査が決める (下の cheebow_product_check_copy)。

# ---------------------------------------------------------------------------
# CheebowAudioKit SDK (Core だけ。docs/DECISIONS.md D-078)
# ---------------------------------------------------------------------------
# パラメーターの記述子と値の変換 (ParameterDescriptor)、保存した状態の検証 (StateValidation)、JUCE の JSON パーサーへ渡す前の
# 数値の検査 (jsonHasUnsafeNumber) は、CheebowAudioKit の Core を使う (JUCE に依存しない。JUCE は下のものだけ)。CheebowAudioKit は
# 非公開のリポジトリーで開発され、製品が使う部分は、そこから生成した CheebowAudioKit SDK として公開されている
# (SDK の 1 つのコミット = Kit の 1 つのコミットの書き出し。SDK-MANIFEST.json に記録)。SONOVEIL は SDK の完全なコミットに固定する。
#   SONOVEIL_KIT_SDK_COMMIT    SDK のコミット (SDK のリポジトリーのコミット)
#   SONOVEIL_KIT_SOURCE_COMMIT 書き出しの元の CheebowAudioKit のコミット (別のリポジトリー、別の SHA)
# リポジトリーの URL は変えられる (例: 公開前のローカルの SDK のリポジトリー)。内容を決めるのは、固定したコミットの SHA だけ。
#
# 開発: -DFETCHCONTENT_SOURCE_DIR_CHEEBOWAUDIOKIT=<手元の CheebowAudioKit> で、開発用のリポジトリーを使える (SDK を書き出さずに、
# Kit と SONOVEIL を一緒に変えるため)。構成のときに、それが SONOVEIL_KIT_SOURCE_COMMIT と同じかを表示する (違えば警告)。
# 配布 (-DSONOVEIL_DISTRIBUTION_BUILD=ON、scripts/package.sh): 手元の Kit を使わない (キャッシュに残ったものも)、FetchContent の
# 切り離しを使わない、製品版の識別子、自動コピーなし。取得したあと、固定した SDK のコミットそのもので、変更・追加・欠けがないこと
# (SDK-MANIFEST.json) を確かめる。
# 0.18.0: the file layer for Windows (SafeFile, FolderLock; since 0.17.0), and an About and update check that know Windows (D-107).
set(SONOVEIL_KIT_SDK_VERSION "0.18.0")
set(SONOVEIL_KIT_SDK_COMMIT "4addbaed33e6206f3584ee6d977cac66530a5f57")
set(SONOVEIL_KIT_SOURCE_COMMIT "1a3c16af4ba7d5b632411fc843ff1104c89ba0c4")
# The public repository was renamed from CheebowAudioKit-SDK to CheebowAudioKit-Shared (2026-12-07); the old URL
# redirects, history, tags and commit SHAs are the same. The name inside SDK-MANIFEST.json ("CheebowAudioKit-SDK",
# checked below) identifies the manifest and was not renamed.
set(SONOVEIL_KIT_SDK_REPOSITORY "https://github.com/cheebow/CheebowAudioKit-Shared.git" CACHE STRING
    "Git URL of the CheebowAudioKit SDK (the pinned commit decides the content)")
option(SONOVEIL_DISTRIBUTION_BUILD "Distribution build (scripts/package.sh): release identity, no auto-copy, the pinned SDK only" OFF)

# Before the shared library is fetched (so these cannot come from it): a distribution build does not use a local
# CheebowAudioKit (also not one left in the cache) and does not skip the fetch of the pinned commit.
set(_sonoveil_kit_override "")
if(DEFINED FETCHCONTENT_SOURCE_DIR_CHEEBOWAUDIOKIT AND NOT "${FETCHCONTENT_SOURCE_DIR_CHEEBOWAUDIOKIT}" STREQUAL "")
    set(_sonoveil_kit_override "${FETCHCONTENT_SOURCE_DIR_CHEEBOWAUDIOKIT}")
endif()
if(SONOVEIL_DISTRIBUTION_BUILD)
    if(NOT _sonoveil_kit_override STREQUAL "")
        message(FATAL_ERROR "A distribution build does not accept the local CheebowAudioKit FETCHCONTENT_SOURCE_DIR_CHEEBOWAUDIOKIT="
                            "\"${_sonoveil_kit_override}\" (possibly left in the CMake cache): it builds from the pinned SDK only. "
                            "Use a new build folder without it.")
    endif()
    foreach(_sonoveil_disconnected FETCHCONTENT_FULLY_DISCONNECTED FETCHCONTENT_UPDATES_DISCONNECTED FETCHCONTENT_UPDATES_DISCONNECTED_CHEEBOWAUDIOKIT)
        if(${_sonoveil_disconnected})
            message(FATAL_ERROR "A distribution build does not accept ${_sonoveil_disconnected}=ON: the SDK must be fetched at the pinned commit")
        endif()
    endforeach()
endif()

# ---------------------------------------------------------------------------
# CheebowAudioKit-Shared: fetch, the build checks it brings (cmake/CheebowProductBuild.cmake), and the dependencies
# ---------------------------------------------------------------------------
# The shared library is fetched here and added further down, after JUCE (SOURCE_SUBDIR names a folder without a
# CMakeLists.txt, so FetchContent_MakeAvailable fetches and does not add it): its checks run before anything else
# is fetched or configured. The checks are the same for every product of the series:
#   - the auto-copy of built plug-ins is OFF unless an explicit development build asks for it (never a
#     distribution build, CI, or a build with -DCHEEBOW_FORBID_PLUGIN_COPY=ON); values that are not exactly
#     ON / OFF, several -D options in one string and contradicting settings stop the configuration
#   - the fetched library is the pinned export (SDK-MANIFEST.json), or it says what it is instead
#   - the dependencies are the pinned ones
# 依存のソースの取得先 (ビルドフォルダーの間で共有: 取得は 1 回)。include(FetchContent) より前に設定する。
# 共有するのはソースだけ: 依存のビルド (オブジェクト、ライブラリー) は、それぞれのビルドフォルダーの _deps/<名前>-build に作る
# (構成の違うビルドの生成物が混ざらない)。配布用ビルドと検証用ビルドは、共有のソースの中身を固定のハッシュと照合する。
set(FETCHCONTENT_BASE_DIR "${CMAKE_SOURCE_DIR}/external/_deps" CACHE PATH "")
include(FetchContent)
FetchContent_Declare(CheebowAudioKit GIT_REPOSITORY "${SONOVEIL_KIT_SDK_REPOSITORY}" GIT_TAG "${SONOVEIL_KIT_SDK_COMMIT}" SOURCE_SUBDIR cmake)
FetchContent_MakeAvailable(CheebowAudioKit)
if(SONOVEIL_DISTRIBUTION_BUILD)
    # Before any code of the fetched tree runs: it is the pinned commit, with nothing changed or added.
    find_package(Git REQUIRED)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${cheebowaudiokit_SOURCE_DIR}" rev-parse HEAD
                    OUTPUT_VARIABLE _sonoveil_kit_head OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${cheebowaudiokit_SOURCE_DIR}" status --porcelain --untracked-files=all
                    OUTPUT_VARIABLE _sonoveil_kit_status OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
    if(NOT _sonoveil_kit_head STREQUAL SONOVEIL_KIT_SDK_COMMIT OR NOT _sonoveil_kit_status STREQUAL "")
        message(FATAL_ERROR "The CheebowAudioKit SDK in ${cheebowaudiokit_SOURCE_DIR} is not the pinned commit ${SONOVEIL_KIT_SDK_COMMIT}: "
                            "it is at \"${_sonoveil_kit_head}\", changed or added files: \"${_sonoveil_kit_status}\"")
    endif()
endif()
if(NOT EXISTS "${cheebowaudiokit_SOURCE_DIR}/cmake/CheebowProductBuild.cmake")
    message(FATAL_ERROR "SONOVEIL needs CheebowAudioKit-Shared 0.13.0 or later (cmake/CheebowProductBuild.cmake), "
                        "which ${cheebowaudiokit_SOURCE_DIR} does not have")
endif()
include("${cheebowaudiokit_SOURCE_DIR}/cmake/CheebowProductBuild.cmake")
cheebow_product_check_copy(PREFIX SONOVEIL COPY_VARIABLE SONOVEIL_COPY_PLUGIN DEV_VARIABLE SONOVEIL_DEV_IDENTITY DISTRIBUTION_VARIABLE SONOVEIL_DISTRIBUTION_BUILD)
# SOURCE_PATHS: 下で file(GLOB) が読むフォルダー。配布用ビルドは、そこに Git が無視するファイルがあれば止まる
# (作業ツリーに未コミット・未追跡のファイルがあっても止まる): 1 つのコミットのファイルだけから作る。
cheebow_product_verify_shared(PREFIX SONOVEIL DISTRIBUTION_VARIABLE SONOVEIL_DISTRIBUTION_BUILD SOURCE_PATHS Resources)

# ---------------------------------------------------------------------------
# JUCE 9.0.6 (コミット固定。POLYBRISK / FMLUME と同一。D-001)
# オフライン時は -DFETCHCONTENT_SOURCE_DIR_JUCE=<既存の JUCE 9.0.6 チェックアウト> で上書き可。
# ---------------------------------------------------------------------------
set(SONOVEIL_JUCE_TAG "9.0.6")
set(SONOVEIL_JUCE_COMMIT "654bdbc7a9db0dae90849b44abe91f339e9f0768")
# アーカイブの SHA-256 (2026-11-30 に取得済みのものから計算。CheebowAudioKit の記録と同じ値)。
# 取得したものが違えば、黙って別の JUCE でビルドせずに止まる。
set(SONOVEIL_JUCE_ARCHIVE_SHA256 "152ac7a137bf738454ee49309ae969d0ae3abdeef7ebf1fb0c479c1f9ccc39b9")
# そのコミットの中身のハッシュ (modules、extras/Build、CMakeLists.txt。共有ライブラリーの cmake/CheebowJuce.cmake と同じ値)。
# 配布用ビルド、検証用ビルド (-DCHEEBOW_VERIFY_DEPENDENCY_CONTENT=ON)、Git の作業ツリーでない手元のソースで照合する。
set(SONOVEIL_JUCE_TREE_SHA256 "2a6559e25b08315e07b6740c33613bc31edd4c864f2c5b05fa5113c5803b299b")
# 手元の JUCE (-DFETCHCONTENT_SOURCE_DIR_JUCE) を使うときも、固定した版 (Git の作業ツリーならコミットも) でなければ止まる。
cheebow_product_fetch_dependency(NAME JUCE REPOSITORY https://github.com/juce-framework/JUCE VERSION "${SONOVEIL_JUCE_TAG}"
    COMMIT "${SONOVEIL_JUCE_COMMIT}" SHA256 "${SONOVEIL_JUCE_ARCHIVE_SHA256}"
    TREE_SHA256 "${SONOVEIL_JUCE_TREE_SHA256}" TREE_PATHS modules extras/Build)

# The shared library itself: Core, and the parts built with this product's JUCE (added above).
set(CHEEBOW_KIT_WITH_JUCE ON CACHE BOOL "SONOVEIL uses the Kit's Core and the parts built with SONOVEIL's JUCE" FORCE)
# このビルドフォルダーの中でビルドする (ほかのビルドフォルダーと共有する場所ではビルドしない)。
add_subdirectory("${cheebowaudiokit_SOURCE_DIR}" "${CMAKE_BINARY_DIR}/_deps/cheebowaudiokit-build" EXCLUDE_FROM_ALL)


# ---------------------------------------------------------------------------
# sonoveil_core: JUCE / UI / I/O に依存しない C++ (SPEC §13: Core は上位に依存しない)
# ---------------------------------------------------------------------------
add_library(sonoveil_core STATIC
    Source/Core/ParameterRegistry.cpp
    Source/Core/StateValidation.cpp
    Source/Core/ValueText.cpp
    Source/Core/ModRouting.cpp
    Source/Core/FxTypes.cpp
    Source/Core/FxMigration.cpp
    Source/Core/ModData.cpp
    Source/Core/FxData.cpp
    Source/DSP/FX/FxRack.cpp
    Source/DSP/EngineParams.cpp
    Source/DSP/Engine.cpp
    Source/DSP/Voice/Envelope.cpp
    Source/DSP/Voice/Filter.cpp
    Source/DSP/Voice/Wavetables.cpp)
target_include_directories(sonoveil_core PUBLIC Source)
# Core の ParameterDescriptor・StateValidation・JsonSafety は CheebowAudioKit SDK のもの (D-078)。注入口のない Core だけ
target_link_libraries(sonoveil_core PUBLIC CheebowAudioKit::core)
if(MSVC)
    # MSVC は GCC / Clang の形式の警告オプションを受け付けない (-Wall は /Wall になり、標準ヘッダーの警告まで出る)
    target_compile_options(sonoveil_core PRIVATE /W4)
else()
    target_compile_options(sonoveil_core PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
endif()
set_target_properties(sonoveil_core PROPERTIES POSITION_INDEPENDENT_CODE ON)

# ---------------------------------------------------------------------------
# プラグインとテストが共有する JUCE 依存ソース
# ---------------------------------------------------------------------------
# Factory presets (JSON) embedded as read-only resources (SPEC §12)
file(GLOB SONOVEIL_FACTORY_PRESETS CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/Resources/Presets/Factory/*.json"
                                                  "${CMAKE_SOURCE_DIR}/Resources/Presets/Space/*.json"
                                                  "${CMAKE_SOURCE_DIR}/Resources/Presets/Motion/*.json"
                                                  "${CMAKE_SOURCE_DIR}/Resources/Presets/Chains/*.json"
                                                  "${CMAKE_SOURCE_DIR}/Resources/Presets/FX/*.json")
juce_add_binary_data(SonoveilFactoryPresets
    HEADER_NAME "SonoveilFactoryPresets.h"
    NAMESPACE SonoveilFactoryPresets
    SOURCES ${SONOVEIL_FACTORY_PRESETS})
set_target_properties(SonoveilFactoryPresets PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(SONOVEIL_SHARED_SOURCES
    Source/Presets/PresetLibrary.cpp
    Source/Presets/Search.cpp
    Source/Presets/Explorer.cpp
    Source/Presets/ModDataJson.cpp
    Source/Presets/FxDataJson.cpp
    Source/Plugin/StateIO.cpp
    Source/UI/Common/Theme.cpp
    Source/UI/Common/Widgets.cpp
    Source/UI/Common/Header.cpp
    Source/UI/AdvancedPages.cpp
    Source/UI/LayerGraphs.cpp
    Source/UI/FxViz.cpp
    Source/UI/FxVizMore.cpp
    Source/UI/SimpleViews.cpp
    Source/UI/Browser.cpp
    Source/UI/ModAssign.cpp
    Source/UI/ModRoutes.cpp
    Source/UI/SavePrompt.cpp
    Source/UI/Pages.cpp Source/UI/SpacePage.cpp Source/UI/FxPage.cpp Source/UI/ModPage.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

set(SONOVEIL_JUCE_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=0)

# ---------------------------------------------------------------------------
# Plugin: AU / VST3 / Standalone
# ---------------------------------------------------------------------------
# メーカーコード Chbw は CHEEBOW の他製品と共通。プラグインコードは先頭のみ大文字。
if(SONOVEIL_DEV_IDENTITY)
    set(SONOVEIL_PRODUCT_NAME "SONOVEIL Dev")
    set(SONOVEIL_BUNDLE_ID "info.cheebow.sonoveil.dev")
    set(SONOVEIL_PLUGIN_CODE Snvd)
else()
    # 製品版のID。2026-11-28に確定 (docs/DECISIONS.md D-004 / D-060)。変更しない
    set(SONOVEIL_PRODUCT_NAME "SONOVEIL")
    set(SONOVEIL_BUNDLE_ID "info.cheebow.sonoveil")
    set(SONOVEIL_PLUGIN_CODE Snvl)
endif()

juce_add_plugin(SONOVEIL
    PRODUCT_NAME "${SONOVEIL_PRODUCT_NAME}"
    COMPANY_NAME "CHEEBOW"
    BUNDLE_ID "${SONOVEIL_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE Chbw
    PLUGIN_CODE ${SONOVEIL_PLUGIN_CODE}
    ICON_BIG "${CMAKE_SOURCE_DIR}/assets/branding/icon-1024.png"  # scripts/make_icons.sh
    FORMATS AU VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD ${SONOVEIL_COPY_PLUGIN})
# What JUCE will do agrees with SONOVEIL_COPY_PLUGIN (also for each format target)
cheebow_product_verify_copy_targets(SONOVEIL COPY_VARIABLE SONOVEIL_COPY_PLUGIN)

# About panel: version, build kind (Release / Trial / Dev) and commit (CheebowBuildInfo.h). The version is project(VERSION);
# the kind is -DCHEEBOW_BUILD_KIND (empty: Release for a distribution build, Dev otherwise; Release only for a distribution
# build). Every target that compiles the editor links this.
add_library(sonoveil_build_info INTERFACE)
cheebow_product_build_info(TARGET sonoveil_build_info DISTRIBUTION_VARIABLE SONOVEIL_DISTRIBUTION_BUILD)

target_sources(SONOVEIL PRIVATE ${SONOVEIL_SHARED_SOURCES})
target_include_directories(SONOVEIL PRIVATE Source)
target_compile_definitions(SONOVEIL PUBLIC ${SONOVEIL_JUCE_DEFINITIONS}
    SONOVEIL_DEV_IDENTITY=$<BOOL:${SONOVEIL_DEV_IDENTITY}>)
# Linked into the plug-in as static libraries: their symbols are not exported from it (the plug-in exports only the
# entry points of its formats), so that two plug-ins in one host cannot share, or clash over, a copy (review S-1).
cheebow_hide_symbols(sonoveil_core SonoveilFactoryPresets)
target_link_libraries(SONOVEIL
    PRIVATE
        sonoveil_core
        SonoveilFactoryPresets
        CheebowAudioKit::juce_ui
        sonoveil_build_info
        CheebowAudioKit::juce_parameters
        CheebowAudioKit::juce_host
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Tests: JUCE UnitTest ランナー (CTest に登録)
# ---------------------------------------------------------------------------
if(SONOVEIL_BUILD_TESTS)
    enable_testing()
    # テストが使う OS の操作 (ロック、ほかのソフトが開いているファイル、コマンドライン) は、OS ごとに 1 ファイル (Tests/TestOs.h)
    if(WIN32)
        # ヒープの操作の検出は、Windows では CheebowAudioKit のもの (macOS は、それぞれのテストが持つ malloc_logger)
        set(SONOVEIL_TEST_OS_SOURCES Tests/TestOsWindows.cpp "${cheebowaudiokit_SOURCE_DIR}/testing/core/src/AllocationWatch.cpp")
    else()
        set(SONOVEIL_TEST_OS_SOURCES Tests/TestOsPosix.cpp)
    endif()
    juce_add_console_app(sonoveil_tests PRODUCT_NAME "sonoveil_tests")
    target_sources(sonoveil_tests PRIVATE
        ${SONOVEIL_SHARED_SOURCES}
        Tests/TestMain.cpp
        ${SONOVEIL_TEST_OS_SOURCES}
        Tests/ParameterRegistryTests.cpp
        Tests/StateTests.cpp
        Tests/ProcessorTests.cpp
        Tests/MidiOverflowTests.cpp
        Tests/SidechainBlockTests.cpp
        Tests/EngineTests.cpp
        Tests/ModulationTests.cpp
        Tests/PresetTests.cpp
        Tests/PresetLevelTests.cpp
        Tests/SearchTests.cpp
        Tests/SpaceTests.cpp
        Tests/FxTests.cpp
        Tests/Mod4BTests.cpp
        Tests/Fx5Tests.cpp
        Tests/Fx55Tests.cpp
        Tests/Fx56Tests.cpp
        Tests/ZeroLatencyTests.cpp
        Tests/Fx58Tests.cpp
        Tests/Phase6Tests.cpp
        Tests/UiTests.cpp
        Tests/UiKitTests.cpp
        Tests/ModUiTests.cpp
        Tests/ConcurrencyTests.cpp
        Tests/ValueTextTests.cpp
        Tests/StateSafetyTests.cpp
        Tests/StateOrderTests.cpp
        Tests/PresetSafetyTests.cpp
        Tests/PresetGuardTests.cpp
        Tests/PresetWindowsTests.cpp
        Tests/ExploreLifecycleTests.cpp
        Tests/RealtimeTests.cpp
        Tests/HostNotificationTests.cpp
        Tests/KitCoreTests.cpp
        # ユーザープリセットのフォルダーの書き込みは CheebowAudioKit の SafeFile (Kit 段階 6F-7、D-082)。テストのプログラムだけが、
        # それを失敗の注入口つき (CHEEBOW_AUDIO_FILE_FAULTS=1) でコンパイルして持つ: プログラム自身のオブジェクトが先に使われ、
        # CheebowAudioKit::core (注入口なし) の SafeFile は取り込まれない。注入が効いていることは PresetGuardTests が確かめる
        ${CHEEBOW_CORE_SAFEFILE_SOURCES})
    target_include_directories(sonoveil_tests PRIVATE Source Tests "${cheebowaudiokit_SOURCE_DIR}/testing/core/include")
    target_compile_definitions(sonoveil_tests PRIVATE
        ${SONOVEIL_JUCE_DEFINITIONS}
        SONOVEIL_DEV_IDENTITY=$<BOOL:${SONOVEIL_DEV_IDENTITY}>
        SONOVEIL_SOURCE_DIR="${CMAKE_SOURCE_DIR}"
        SONOVEIL_TEST_VERSION="${PROJECT_VERSION}"
        CHEEBOW_AUDIO_FILE_FAULTS=1)
    target_link_libraries(sonoveil_tests
        PRIVATE
            sonoveil_core
            SonoveilFactoryPresets
            CheebowAudioKit::juce_ui
            sonoveil_build_info
            CheebowAudioKit::juce_parameters
            CheebowAudioKit::juce_host
            juce::juce_audio_utils
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    if(MSVC)
        # テストは、プロセッサーなどの大きなものを、1 つの関数にいくつも変数として置く。MSVC は、別々の範囲の変数にも
        # 別々の場所を割り当てるので、1 つの関数で 10 MB を超える (メインスレッドのスタックは、Windows の既定で 1 MB、macOS で 8 MB)。
        # テストのプログラムだけを広げる (プラグインには関係しない)
        target_link_options(sonoveil_tests PRIVATE /STACK:67108864)
    endif()
    add_test(NAME sonoveil_tests COMMAND sonoveil_tests)
    # 製品のバイナリーに CheebowAudioKit のテストの注入口がないこと (D-078。注入口を持つのは sonoveil_tests だけ、D-082)。
    # プラグインのターゲットもビルドしたフォルダーで実行する
    if(WIN32)
        # AU はない。同じ確認を CMake のスクリプトで行う (bash を前提にしない)。ビルドして検証する形式は VST3 だけ (D-107)
        add_test(NAME sonoveil_no_test_hooks
            COMMAND "${CMAKE_COMMAND}" "-DCONTROL=$<TARGET_FILE:sonoveil_tests>"
                    "-DBINARIES=$<TARGET_FILE:SONOVEIL_VST3>|$<TARGET_FILE:sonoveil_render>"
                    -P "${CMAKE_SOURCE_DIR}/Tests/no_test_hooks.cmake")
    else()
        add_test(NAME sonoveil_no_test_hooks
            COMMAND "${CMAKE_SOURCE_DIR}/Tests/no_test_hooks.sh" "${cheebowaudiokit_SOURCE_DIR}"
                    "$<TARGET_FILE:SONOVEIL_VST3>" "$<TARGET_FILE:SONOVEIL_AU>" "$<TARGET_FILE:SONOVEIL_Standalone>"
                    "$<TARGET_FILE:sonoveil_render>")
    endif()

    # Performance reference (SPEC §14)
    juce_add_console_app(sonoveil_bench PRODUCT_NAME "sonoveil_bench")
    target_sources(sonoveil_bench PRIVATE ${SONOVEIL_SHARED_SOURCES} tools/Bench.cpp)
    target_include_directories(sonoveil_bench PRIVATE Source tools)
    target_compile_definitions(sonoveil_bench PRIVATE ${SONOVEIL_JUCE_DEFINITIONS} SONOVEIL_DEV_IDENTITY=$<BOOL:${SONOVEIL_DEV_IDENTITY}>)
    target_link_libraries(sonoveil_bench PRIVATE sonoveil_core SonoveilFactoryPresets CheebowAudioKit::juce_ui sonoveil_build_info CheebowAudioKit::juce_parameters CheebowAudioKit::juce_host juce::juce_audio_utils
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

    # Offline renderer for listening tests (SPEC §18: WAV export of every audition patch).
    juce_add_console_app(sonoveil_render PRODUCT_NAME "sonoveil_render")
    target_sources(sonoveil_render PRIVATE ${SONOVEIL_SHARED_SOURCES} tools/Render.cpp)
    target_include_directories(sonoveil_render PRIVATE Source tools)
    target_compile_definitions(sonoveil_render PRIVATE ${SONOVEIL_JUCE_DEFINITIONS}
        SONOVEIL_DEV_IDENTITY=$<BOOL:${SONOVEIL_DEV_IDENTITY}>)
    target_link_libraries(sonoveil_render
        PRIVATE
            sonoveil_core
            SonoveilFactoryPresets
            CheebowAudioKit::juce_ui
            sonoveil_build_info
            CheebowAudioKit::juce_parameters
            CheebowAudioKit::juce_host
            juce::juce_audio_utils
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    # Phase 7-1 regression check: every factory preset rendered and compared with the checked-in metrics.
    # Release only (about 20 s there; far slower in Debug). Update with: sonoveil_render --regress <file> --update
    if(CMAKE_BUILD_TYPE STREQUAL "Release")
        add_test(NAME render_regression
            COMMAND sonoveil_render --regress "${CMAKE_SOURCE_DIR}/Tests/baselines/render_metrics.json")
    endif()

    # Helper for tools/make_fx_presets.py: FX type ids and normalised slot values (Phase 5-8)
    add_executable(sonoveil_fxnorm tools/fxnorm/fxnorm.cpp)
    target_include_directories(sonoveil_fxnorm PRIVATE Source)
    target_link_libraries(sonoveil_fxnorm PRIVATE sonoveil_core)
endif()
