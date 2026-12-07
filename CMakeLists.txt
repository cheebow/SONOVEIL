cmake_minimum_required(VERSION 3.25)

# 対象環境 (SPEC §2 / docs/DECISIONS.md D-003)。project() より前に設定する。
# 開発用のビルドは arm64 のみ。Intel / Universal は将来検討 (SPEC §2)。
set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS version")
set(CMAKE_OSX_ARCHITECTURES "arm64" CACHE STRING "Target architectures")

project(SONOVEIL VERSION 0.1.1 LANGUAGES C CXX)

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
set(SONOVEIL_KIT_SDK_VERSION "0.11.0")
set(SONOVEIL_KIT_SDK_COMMIT "f14bdfa9110244aa5ad7723ca2236e686ded6295")
set(SONOVEIL_KIT_SOURCE_COMMIT "24d9741bedfaa1cc561954799add925c3c04f8ab")
# The public repository was renamed from CheebowAudioKit-SDK to CheebowAudioKit-Shared (2026-12-07); the old URL
# redirects, history, tags and commit SHAs are the same. The name inside SDK-MANIFEST.json ("CheebowAudioKit-SDK",
# checked below) identifies the manifest and was not renamed.
set(SONOVEIL_KIT_SDK_REPOSITORY "https://github.com/cheebow/CheebowAudioKit-Shared.git" CACHE STRING
    "Git URL of the CheebowAudioKit SDK (the pinned commit decides the content)")
option(SONOVEIL_DISTRIBUTION_BUILD "Distribution build (scripts/package.sh): release identity, no auto-copy, the pinned SDK only" OFF)

set(_sonoveil_kit_override "")
if(DEFINED FETCHCONTENT_SOURCE_DIR_CHEEBOWAUDIOKIT AND NOT "${FETCHCONTENT_SOURCE_DIR_CHEEBOWAUDIOKIT}" STREQUAL "")
    set(_sonoveil_kit_override "${FETCHCONTENT_SOURCE_DIR_CHEEBOWAUDIOKIT}")
endif()
if(SONOVEIL_DISTRIBUTION_BUILD)
    if(SONOVEIL_DEV_IDENTITY)
        message(FATAL_ERROR "SONOVEIL_DISTRIBUTION_BUILD=ON needs SONOVEIL_DEV_IDENTITY=OFF (the release identity)")
    endif()
    if(NOT SONOVEIL_COPY_PLUGIN STREQUAL "OFF")
        message(FATAL_ERROR "SONOVEIL_DISTRIBUTION_BUILD=ON needs SONOVEIL_COPY_PLUGIN=OFF")
    endif()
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
# CheebowAudioKit SDK の取得と検証 (固定と配布用ビルドの前提の検査は、JUCE の取得より前。上)
# ---------------------------------------------------------------------------
# Core と共通 UI (CheebowAudioKit::juce_ui)、ホストへの通知の中継 (CheebowAudioKit::juce_host。D-083)。JUCE は上で取得した SONOVEIL のものを Kit が検証して使う (二重に取得しない)
set(CHEEBOW_KIT_WITH_JUCE ON CACHE BOOL "SONOVEIL uses the Kit's Core and common UI (with SONOVEIL's JUCE)" FORCE)
FetchContent_Declare(CheebowAudioKit GIT_REPOSITORY "${SONOVEIL_KIT_SDK_REPOSITORY}" GIT_TAG "${SONOVEIL_KIT_SDK_COMMIT}" EXCLUDE_FROM_ALL)
FetchContent_MakeAvailable(CheebowAudioKit)
find_package(Git REQUIRED)

# <dir> は、SDK-MANIFEST.json が記述するとおりの、SONOVEIL_KIT_SOURCE_COMMIT から書き出した SDK か
function(sonoveil_check_sdk dir out_problem)
    set(_problem "")
    file(READ "${dir}/SDK-MANIFEST.json" _manifest)
    string(JSON _name GET "${_manifest}" name)
    string(JSON _version GET "${_manifest}" version)
    string(JSON _source GET "${_manifest}" source commit)
    if(NOT _name STREQUAL "CheebowAudioKit-SDK" OR NOT _version STREQUAL SONOVEIL_KIT_SDK_VERSION OR NOT _source STREQUAL SONOVEIL_KIT_SOURCE_COMMIT)
        set(_problem "it is ${_name} ${_version} from ${_source}, not CheebowAudioKit-SDK ${SONOVEIL_KIT_SDK_VERSION} from ${SONOVEIL_KIT_SOURCE_COMMIT}")
    endif()
    set(_listed "SDK-MANIFEST.json")
    string(JSON _count LENGTH "${_manifest}" files)
    math(EXPR _last "${_count} - 1")
    foreach(_i RANGE ${_last})
        string(JSON _path GET "${_manifest}" files ${_i} path)
        string(JSON _sha GET "${_manifest}" files ${_i} sha256)
        list(APPEND _listed "${_path}")
        if(NOT EXISTS "${dir}/${_path}")
            string(APPEND _problem " ${_path} is missing;")
        else()
            file(SHA256 "${dir}/${_path}" _actual)
            if(NOT _actual STREQUAL _sha)
                string(APPEND _problem " ${_path} differs from SDK-MANIFEST.json;")
            endif()
        endif()
    endforeach()
    file(GLOB_RECURSE _present LIST_DIRECTORIES false RELATIVE "${dir}" "${dir}/*")
    list(FILTER _present EXCLUDE REGEX "^\\.git/")
    list(REMOVE_ITEM _present ".git")
    list(REMOVE_ITEM _present ${_listed})
    if(_present)
        string(APPEND _problem " files that are not part of the SDK: ${_present};")
    endif()
    set(${out_problem} "${_problem}" PARENT_SCOPE)
endfunction()

set(_sonoveil_kit_dir "${cheebowaudiokit_SOURCE_DIR}")
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${_sonoveil_kit_dir}" rev-parse HEAD
                OUTPUT_VARIABLE _sonoveil_kit_head OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${_sonoveil_kit_dir}" status --porcelain --untracked-files=all
                OUTPUT_VARIABLE _sonoveil_kit_status OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
if(EXISTS "${_sonoveil_kit_dir}/SDK-MANIFEST.json")
    sonoveil_check_sdk("${_sonoveil_kit_dir}" _sonoveil_sdk_problem)
    if(NOT _sonoveil_kit_head STREQUAL SONOVEIL_KIT_SDK_COMMIT)
        string(APPEND _sonoveil_sdk_problem " the commit is ${_sonoveil_kit_head}, not the pinned ${SONOVEIL_KIT_SDK_COMMIT};")
    endif()
    if(NOT _sonoveil_kit_status STREQUAL "")
        string(APPEND _sonoveil_sdk_problem " it has uncommitted changes;")
    endif()
    if(_sonoveil_sdk_problem STREQUAL "")
        set(SONOVEIL_KIT_SOURCE_KIND "sdk")
        message(STATUS "CheebowAudioKit: the pinned SDK ${SONOVEIL_KIT_SDK_VERSION} (${SONOVEIL_KIT_SDK_COMMIT}, from CheebowAudioKit ${SONOVEIL_KIT_SOURCE_COMMIT}), verified")
    elseif(SONOVEIL_DISTRIBUTION_BUILD)
        message(FATAL_ERROR "The CheebowAudioKit SDK in ${_sonoveil_kit_dir} is not the pinned one:${_sonoveil_sdk_problem}")
    else()
        set(SONOVEIL_KIT_SOURCE_KIND "other-sdk")
        message(WARNING "CheebowAudioKit: ${_sonoveil_kit_dir} is not the pinned SDK:${_sonoveil_sdk_problem} (development only)")
    endif()
elseif(SONOVEIL_DISTRIBUTION_BUILD)
    message(FATAL_ERROR "A distribution build needs the CheebowAudioKit SDK, but ${_sonoveil_kit_dir} is not an SDK (no SDK-MANIFEST.json)")
else()
    # 開発用のリポジトリー (手元の override): 固定した SDK の元と同じソースか
    execute_process(COMMAND "${GIT_EXECUTABLE}" -C "${_sonoveil_kit_dir}" diff --quiet "${SONOVEIL_KIT_SOURCE_COMMIT}" --
                            core testing/core cmake CMakeLists.txt sdk/template sdk/sdk.json
                    RESULT_VARIABLE _sonoveil_kit_differs ERROR_QUIET)
    if(_sonoveil_kit_differs EQUAL 0)
        set(SONOVEIL_KIT_SOURCE_KIND "local-kit-matching")
        message(STATUS "CheebowAudioKit: local development checkout ${_sonoveil_kit_dir}; its core/, testing/core/, cmake/, sdk/template/, "
                       "sdk/sdk.json and CMakeLists.txt are those of ${SONOVEIL_KIT_SOURCE_COMMIT}, the source of the pinned SDK ${SONOVEIL_KIT_SDK_VERSION}")
    else()
        set(SONOVEIL_KIT_SOURCE_KIND "local-kit-different")
        message(WARNING "CheebowAudioKit: the local development checkout ${_sonoveil_kit_dir} differs from ${SONOVEIL_KIT_SOURCE_COMMIT}, the "
                        "source of the pinned SDK ${SONOVEIL_KIT_SDK_VERSION} (or does not have that commit). Fine while the Kit and SONOVEIL "
                        "are changed together; distribution builds use the pinned SDK only.")
    endif()
endif()
# このビルドフォルダーが使う CheebowAudioKit (人とスクリプトが読む。バイナリーには入らない)
file(WRITE "${CMAKE_BINARY_DIR}/sonoveil-kit-source.txt"
     "kind=${SONOVEIL_KIT_SOURCE_KIND}\npath=${_sonoveil_kit_dir}\nhead=${_sonoveil_kit_head}\n"
     "pinnedSdkVersion=${SONOVEIL_KIT_SDK_VERSION}\npinnedSdkCommit=${SONOVEIL_KIT_SDK_COMMIT}\nsourceCommit=${SONOVEIL_KIT_SOURCE_COMMIT}\n"
     "distribution=${SONOVEIL_DISTRIBUTION_BUILD}\n")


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
        CheebowAudioKit::juce_ui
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
        Tests/ZeroLatencyTests.cpp
        Tests/Fx58Tests.cpp
        Tests/Phase6Tests.cpp
        Tests/UiTests.cpp
        Tests/UiKitTests.cpp
        Tests/ConcurrencyTests.cpp
        Tests/ValueTextTests.cpp
        Tests/StateSafetyTests.cpp
        Tests/StateOrderTests.cpp
        Tests/PresetSafetyTests.cpp
        Tests/PresetGuardTests.cpp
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
        CHEEBOW_AUDIO_FILE_FAULTS=1)
    target_link_libraries(sonoveil_tests
        PRIVATE
            sonoveil_core
            SonoveilFactoryPresets
            CheebowAudioKit::juce_ui
            CheebowAudioKit::juce_parameters
            CheebowAudioKit::juce_host
            juce::juce_audio_utils
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
    add_test(NAME sonoveil_tests COMMAND sonoveil_tests)
    # 製品のバイナリーに CheebowAudioKit のテストの注入口がないこと (D-078。注入口を持つのは sonoveil_tests だけ、D-082)。
    # プラグインのターゲットもビルドしたフォルダーで実行する
    add_test(NAME sonoveil_no_test_hooks
        COMMAND "${CMAKE_SOURCE_DIR}/Tests/no_test_hooks.sh" "${cheebowaudiokit_SOURCE_DIR}"
                "$<TARGET_FILE:SONOVEIL_VST3>" "$<TARGET_FILE:SONOVEIL_AU>" "$<TARGET_FILE:SONOVEIL_Standalone>"
                "$<TARGET_FILE:sonoveil_render>")

    # Performance reference (SPEC §14)
    juce_add_console_app(sonoveil_bench PRODUCT_NAME "sonoveil_bench")
    target_sources(sonoveil_bench PRIVATE ${SONOVEIL_SHARED_SOURCES} tools/Bench.cpp)
    target_include_directories(sonoveil_bench PRIVATE Source tools)
    target_compile_definitions(sonoveil_bench PRIVATE ${SONOVEIL_JUCE_DEFINITIONS} SONOVEIL_DEV_IDENTITY=$<BOOL:${SONOVEIL_DEV_IDENTITY}>)
    target_link_libraries(sonoveil_bench PRIVATE sonoveil_core SonoveilFactoryPresets CheebowAudioKit::juce_ui CheebowAudioKit::juce_parameters CheebowAudioKit::juce_host juce::juce_audio_utils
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
