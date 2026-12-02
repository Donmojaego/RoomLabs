cmake_minimum_required(VERSION 3.22)

project(EQ7 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS minimum")
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
endif()
if(MSVC)
    add_compile_options($<$<CONFIG:Release>:/Zi>)
    add_link_options($<$<CONFIG:Release>:/DEBUG> $<$<CONFIG:Release>:/OPT:REF> $<$<CONFIG:Release>:/OPT:ICF>)
endif()

# Test du moteur sans JUCE
add_executable(Eq7EngineTest tests/EngineTest.cpp source/engine/EqEngine.cpp)
target_include_directories(Eq7EngineTest PRIVATE source)
if(MSVC)
    target_compile_options(Eq7EngineTest PRIVATE /utf-8)
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(EQ7
    COMPANY_NAME "Room Labs Audio"
    COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
    COMPANY_COPYRIGHT "(C) 2026 Room Labs Audio - (P) 2026 Room Labs Audio"
    BUNDLE_ID com.roomlabsaudio.eq7
    PLUGIN_NAME "EQ7"
    PRODUCT_NAME "EQ7"
    DESCRIPTION "EQ7 - vocal and mix equalizer by Room Labs Audio"
    VERSION ${PROJECT_VERSION}
    ICON_BIG ${CMAKE_CURRENT_SOURCE_DIR}/ui/assets/icon-1024.png
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Rmlb
    PLUGIN_CODE Eq7R
    FORMATS VST3 AU Standalone
    VST3_CATEGORIES Fx EQ
    AU_MAIN_TYPE kAudioUnitType_Effect
    NEEDS_WEB_BROWSER TRUE
    NEEDS_WEBVIEW2 TRUE)

file(GLOB EQ7_UI CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/ui/index.html ${CMAKE_CURRENT_SOURCE_DIR}/ui/assets/*.webp
    ${CMAKE_CURRENT_SOURCE_DIR}/../common/licensing/rl_license_ui.js)
juce_add_binary_data(Eq7Data SOURCES ${EQ7_UI})

include(${CMAKE_CURRENT_SOURCE_DIR}/../common/licensing/RoomLabsLicensing.cmake)
rl_add_licensing(EQ7 ${CMAKE_CURRENT_SOURCE_DIR}/licensing.json)

target_sources(EQ7 PRIVATE source/PluginProcessor.cpp source/PluginEditor.cpp source/engine/EqEngine.cpp)
target_include_directories(EQ7 PRIVATE source)
if(MSVC)
    target_compile_options(EQ7 PRIVATE /utf-8)
endif()
target_compile_definitions(EQ7 PUBLIC
    JUCE_USE_CURL=${RL_USE_CURL}
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    EQ7_VERSION_STRING="${PROJECT_VERSION}")
target_link_libraries(EQ7
    PRIVATE Eq7Data juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
