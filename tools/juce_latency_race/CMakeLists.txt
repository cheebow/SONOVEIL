# Minimal reproduction of the JUCE latency data race (docs/JUCE_LATENCY_THREAD_SAFETY.md). Not part of the product build.
#   cmake -S tools/juce_latency_race -B <new folder> -DJUCE_DIR_FOR_REPRO=<JUCE checkout> \
#         "-DCMAKE_CXX_FLAGS=-fsanitize=thread -fno-omit-frame-pointer" -DCMAKE_C_FLAGS=-fsanitize=thread \
#         -DCMAKE_EXE_LINKER_FLAGS=-fsanitize=thread -DCMAKE_BUILD_TYPE=RelWithDebInfo
#   cmake --build <new folder> && <new folder>/juce_latency_race_artefacts/RelWithDebInfo/juce_latency_race
cmake_minimum_required(VERSION 3.25)
project(juce_latency_race VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(JUCE_DIR_FOR_REPRO "" CACHE PATH "An unmodified JUCE checkout")
if(NOT JUCE_DIR_FOR_REPRO)
    message(FATAL_ERROR "Pass -DJUCE_DIR_FOR_REPRO=<JUCE checkout>")
endif()
add_subdirectory("${JUCE_DIR_FOR_REPRO}" juce EXCLUDE_FROM_ALL)
juce_add_console_app(juce_latency_race PRODUCT_NAME "juce_latency_race")
target_sources(juce_latency_race PRIVATE main.cpp)
target_compile_definitions(juce_latency_race PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(juce_latency_race PRIVATE juce::juce_audio_processors juce::juce_recommended_config_flags)
