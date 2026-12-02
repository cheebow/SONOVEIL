cmake_minimum_required(VERSION 3.25)

# 対象環境 (SPEC §2 / docs/DECISIONS.md D-003)。project() より前に設定する。
# 開発用のビルドは arm64 のみ。Intel / Universal は将来検討 (SPEC §2)。
set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Target architectures")

project(SONOVEIL VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(SONOVEIL_COPY_PLUGIN "Copy built AU/VST3 into ~/Library/Audio/Plug-Ins" ON)
# 開発用ビルドは製品版とは別のプラグイン「SONOVEIL Dev」(D-004)。
# 製品版の識別子は予約のみで未確定 (SPEC §17)。外部製品との衝突確認前に配布しない。
option(SONOVEIL_DEV_IDENTITY "Build as the separate plugin 'SONOVEIL Dev'" ON)
option(SONOVEIL_BUILD_TESTS "Build the unit test runner" ON)

# ビルド後のコピーは開発用の「SONOVEIL Dev」だけ。製品版のID (SONOVEIL_DEV_IDENTITY=OFF) では、
# SONOVEIL_COPY_PLUGIN がONのまま (既定値、またはキャッシュに残った値) でもコピーしない。
# 製品版はインストーラー (scripts/package.sh) で入れるもので、ビルドのついでに
# ~/Library/Audio/Plug-Ins へ入ると、インストール済みの製品版と入れ替わってしまう。
set(SONOVEIL_COPY_AFTER_BUILD ${SONOVEIL_COPY_PLUGIN})
if(NOT SONOVEIL_DEV_IDENTITY AND SONOVEIL_COPY_PLUGIN)
    message(STATUS "SONOVEIL: product identity - built plug-ins are not copied into ~/Library/Audio/Plug-Ins")
    set(SONOVEIL_COPY_AFTER_BUILD OFF)
endif()

# ---------------------------------------------------------------------------
# JUCE 9.0.6 (コミット固定。POLYBRISK / FMLUME と同一。D-001)
# オフライン時は -DFETCHCONTENT_SOURCE_DIR_JUCE=<既存の JUCE 9.0.6 チェックアウト> で上書き可。
# ---------------------------------------------------------------------------
set(FETCHCONTENT_BASE_DIR "${CMAKE_SOURCE_DIR}/external/_deps" CACHE PATH "")
include(FetchContent)
set(SONOVEIL_JUCE_TAG "9.0.6")
set(SONOVEIL_JUCE_COMMIT "654bdbc7a9db0dae90849b44abe91f339e9f0768")
# アーカイブの SHA-256 (2026-11-30 に取得済みのものから計算。CheebowAudioKit の記録と同じ値)。
# 取得したものが違えば、黙って別の JUCE でビルドせずに止まる。
set(SONOVEIL_JUCE_ARCHIVE_SHA256 "152ac7a137bf738454ee49309ae969d0ae3abdeef7ebf1fb0c479c1f9ccc39b9")
FetchContent_Declare(JUCE
    URL "https://github.com/juce-framework/JUCE/archive/${SONOVEIL_JUCE_COMMIT}.tar.gz"
    URL_HASH "SHA256=${SONOVEIL_JUCE_ARCHIVE_SHA256}"
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
FetchContent_MakeAvailable(JUCE)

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
target_compile_options(sonoveil_core PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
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
    Source/Plugin/HostNotifier.cpp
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
    COPY_PLUGIN_AFTER_BUILD ${SONOVEIL_COPY_AFTER_BUILD})

target_sources(SONOVEIL PRIVATE ${SONOVEIL_SHARED_SOURCES})
target_include_directories(SONOVEIL PRIVATE Source)
target_compile_definitions(SONOVEIL PUBLIC ${SONOVEIL_JUCE_DEFINITIONS}
    SONOVEIL_DEV_IDENTITY=$<BOOL:${SONOVEIL_DEV_IDENTITY}>)
target_link_libraries(SONOVEIL
    PRIVATE
        sonoveil_core
        SonoveilFactoryPresets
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
    juce_add_console_app(sonoveil_tests PRODUCT_NAME "sonoveil_tests")
    target_sources(sonoveil_tests PRIVATE
        ${SONOVEIL_SHARED_SOURCES}
        Tests/TestMain.cpp
        Tests/ParameterRegistryTests.cpp
        Tests/StateTests.cpp
        Tests/ProcessorTests.cpp
        Tests/EngineTests.cpp
        Tests/ModulationTests.cpp
        Tests/PresetTests.cpp
        Tests/SearchTests.cpp
        Tests/SpaceTests.cpp
        Tests/FxTests.cpp
        Tests/Mod4BTests.cpp
        Tests/Fx5Tests.cpp
        Tests/Fx55Tests.cpp
        Tests/Fx56Tests.cpp
        Tests/Fx57Tests.cpp
        Tests/Fx58Tests.cpp
        Tests/Phase6Tests.cpp
        Tests/UiTests.cpp
        Tests/ConcurrencyTests.cpp
        Tests/ValueTextTests.cpp
        Tests/StateSafetyTests.cpp
        Tests/StateOrderTests.cpp
        Tests/PresetSafetyTests.cpp
        Tests/PresetGuardTests.cpp
        Tests/ExploreLifecycleTests.cpp
        Tests/RealtimeTests.cpp
        Tests/HostNotificationTests.cpp
        Tests/KnownIssueLatencyRace.cpp)   # not a test: `--known-issue` only (JUCE's latency race, L-1)
    target_include_directories(sonoveil_tests PRIVATE Source Tests)
    target_compile_definitions(sonoveil_tests PRIVATE
        ${SONOVEIL_JUCE_DEFINITIONS}
        SONOVEIL_DEV_IDENTITY=$<BOOL:${SONOVEIL_DEV_IDENTITY}>
        SONOVEIL_SOURCE_DIR="${CMAKE_SOURCE_DIR}")
    target_link_libraries(sonoveil_tests
        PRIVATE
            sonoveil_core
            SonoveilFactoryPresets
            juce::juce_audio_utils
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME sonoveil_tests COMMAND sonoveil_tests)

    # Performance reference (SPEC §14)
    juce_add_console_app(sonoveil_bench PRODUCT_NAME "sonoveil_bench")
    target_sources(sonoveil_bench PRIVATE ${SONOVEIL_SHARED_SOURCES} tools/Bench.cpp)
    target_include_directories(sonoveil_bench PRIVATE Source tools)
    target_compile_definitions(sonoveil_bench PRIVATE ${SONOVEIL_JUCE_DEFINITIONS} SONOVEIL_DEV_IDENTITY=$<BOOL:${SONOVEIL_DEV_IDENTITY}>)
    target_link_libraries(sonoveil_bench PRIVATE sonoveil_core SonoveilFactoryPresets juce::juce_audio_utils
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
