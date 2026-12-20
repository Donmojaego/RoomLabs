cmake_minimum_required(VERSION 3.22)

project(BurgerTronic VERSION 0.1.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS minimum")
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
endif()

add_executable(BurgerEngineTest tests/EngineTest.cpp source/engine/BurgerEngine.cpp)
target_include_directories(BurgerEngineTest PRIVATE source)
if(MSVC)
    target_compile_options(BurgerEngineTest PRIVATE /utf-8)
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
include(${CMAKE_CURRENT_SOURCE_DIR}/../common/licensing/RoomLabsLicensing.cmake)

juce_add_plugin(BurgerTronic
    COMPANY_NAME "Room Labs Audio"
    COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
    COMPANY_COPYRIGHT "(C) 2026 Room Labs Audio - (P) 2026 Room Labs Audio"
    BUNDLE_ID com.roomlabsaudio.burgertronic
    PLUGIN_NAME "BURGER TRONIC"
    PRODUCT_NAME "BURGER TRONIC"
    DESCRIPTION "BURGER TRONIC - Instrument by Room Labs Audio"
    VERSION ${PROJECT_VERSION}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Rmlb
    PLUGIN_CODE BgTr
    FORMATS VST3 AU Standalone
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    NEEDS_WEB_BROWSER TRUE
    NEEDS_WEBVIEW2 TRUE)

file(GLOB BL_UI CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/ui/index.html ${CMAKE_CURRENT_SOURCE_DIR}/ui/assets/*.webp ${CMAKE_CURRENT_SOURCE_DIR}/ui/assets/*.svg ${CMAKE_CURRENT_SOURCE_DIR}/ui/assets/*.png
    ${CMAKE_CURRENT_SOURCE_DIR}/../common/licensing/rl_license_ui.js)
juce_add_binary_data(BurgerTronicData SOURCES ${BL_UI})
rl_add_licensing(BurgerTronic ${CMAKE_CURRENT_SOURCE_DIR}/licensing.json)

target_sources(BurgerTronic PRIVATE source/PluginProcessor.cpp source/PluginEditor.cpp source/engine/BurgerEngine.cpp)
target_include_directories(BurgerTronic PRIVATE source)
if(MSVC)
    target_compile_options(BurgerTronic PRIVATE /utf-8)
endif()
target_compile_definitions(BurgerTronic PUBLIC
    JUCE_USE_CURL=${RL_USE_CURL}
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    RL_VERSION_STRING="${PROJECT_VERSION}")
target_link_libraries(BurgerTronic
    PRIVATE BurgerTronicData juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags juce::juce_recommended_warning_flags)
