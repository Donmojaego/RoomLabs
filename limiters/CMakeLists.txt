cmake_minimum_required(VERSION 3.22)

project(RoomLabsLimiters VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS minimum")
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
endif()

# Tests du moteur (sans JUCE)
add_executable(LimiterEngineTest tests/EngineTest.cpp source/engine/LimiterEngine.cpp)
target_include_directories(LimiterEngineTest PRIVATE source)
if(MSVC)
    target_compile_options(LimiterEngineTest PRIVATE /utf-8)
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
include(${CMAKE_CURRENT_SOURCE_DIR}/../common/licensing/RoomLabsLicensing.cmake)

file(GLOB LIM_UI CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/ui/index.html ${CMAKE_CURRENT_SOURCE_DIR}/ui/assets/*.webp
    ${CMAKE_CURRENT_SOURCE_DIR}/ui/assets/layouts.json ${CMAKE_CURRENT_SOURCE_DIR}/../common/licensing/rl_license_ui.js)
juce_add_binary_data(LimiterData SOURCES ${LIM_UI})

function(rl_limiter TARGET CODE IS701 BUNDLE DESC)
    juce_add_plugin(${TARGET}
        COMPANY_NAME "Room Labs Audio"
        COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
        COMPANY_COPYRIGHT "(C) 2026 Room Labs Audio - (P) 2026 Room Labs Audio"
        BUNDLE_ID com.roomlabsaudio.${BUNDLE}
        PLUGIN_NAME "${TARGET}"
        PRODUCT_NAME "${TARGET}"
        DESCRIPTION "${DESC}"
        VERSION ${PROJECT_VERSION}
        IS_SYNTH FALSE
        NEEDS_MIDI_INPUT FALSE
        NEEDS_MIDI_OUTPUT FALSE
        IS_MIDI_EFFECT FALSE
        EDITOR_WANTS_KEYBOARD_FOCUS FALSE
        COPY_PLUGIN_AFTER_BUILD FALSE
        PLUGIN_MANUFACTURER_CODE Rmlb
        PLUGIN_CODE ${CODE}
        FORMATS VST3 AU Standalone
        VST3_CATEGORIES Fx Dynamics
        AU_MAIN_TYPE kAudioUnitType_Effect
        NEEDS_WEB_BROWSER TRUE
        NEEDS_WEBVIEW2 TRUE)
    rl_add_licensing(${TARGET} ${CMAKE_CURRENT_SOURCE_DIR}/licensing_${BUNDLE}.json)
    target_sources(${TARGET} PRIVATE source/PluginProcessor.cpp source/PluginEditor.cpp source/engine/LimiterEngine.cpp)
    target_include_directories(${TARGET} PRIVATE source)
    if(MSVC)
        target_compile_options(${TARGET} PRIVATE /utf-8)
    endif()
    target_compile_definitions(${TARGET} PUBLIC
        RL_IS_L701=${IS701}
        JUCE_USE_CURL=${RL_USE_CURL}
        JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
        JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
        RL_VERSION_STRING="${PROJECT_VERSION}")
    target_link_libraries(${TARGET}
        PRIVATE LimiterData juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
endfunction()

rl_limiter(L7   L7Rl 0 l7   "L7 - true-peak limiter by Room Labs Audio")
rl_limiter(L701 L71R 1 l701 "L701 - loudness limiter by Room Labs Audio")
