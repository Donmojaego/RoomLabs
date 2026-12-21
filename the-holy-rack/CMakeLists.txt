cmake_minimum_required(VERSION 3.22)

project(TheHolyRack VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS minimum")
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
endif()

# Tests moteur sans JUCE (obligatoire, bloquant)
add_executable(TheHolyRackEngineTest
    tests/EngineTest.cpp
    source/engine/RackEngine.cpp)
target_include_directories(TheHolyRackEngineTest PRIVATE source)
if(MSVC)
    target_compile_options(TheHolyRackEngineTest PRIVATE /utf-8)
endif()

option(RL_DSP_TEST_ONLY "Ne construire que les tests DSP" OFF)
if(RL_DSP_TEST_ONLY)
    return()
endif()

if(DEFINED RL_JUCE_DIR AND EXISTS "${RL_JUCE_DIR}/CMakeLists.txt")
    add_subdirectory("${RL_JUCE_DIR}" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/common/licensing/RoomLabsLicensing.cmake")
    set(RL_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/common")
else()
    set(RL_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../common")
endif()

include(${RL_COMMON_DIR}/licensing/RoomLabsLicensing.cmake)

juce_add_plugin(TheHolyRack
    COMPANY_NAME "Room Labs Audio"
    COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
    COMPANY_COPYRIGHT "(C) 2026 Room Labs Audio - (P) 2026 Room Labs Audio"
    BUNDLE_ID com.roomlabsaudio.theholyrack
    PLUGIN_NAME "The Holy Rack"
    PRODUCT_NAME "The Holy Rack"
    DESCRIPTION "The Holy Rack - Chainer & Rack Modulaire 19 pouces par Room Labs Audio"
    VERSION ${PROJECT_VERSION}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Rmlb
    PLUGIN_CODE ThRk
    FORMATS VST3 AU Standalone
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_MusicEffect)

file(GLOB THR_ASSETS CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/skins/*.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/RoomLabsRegistry.json
    ${RL_COMMON_DIR}/brand/rl_eprouvette_mask.png
    ${RL_COMMON_DIR}/licensing/rl_license_ui.js)

juce_add_binary_data(TheHolyRackData SOURCES ${THR_ASSETS})

rl_add_licensing(TheHolyRack ${CMAKE_CURRENT_SOURCE_DIR}/licensing.json)

target_sources(TheHolyRack PRIVATE
    source/PluginProcessor.cpp
    source/PluginEditor.cpp
    source/engine/RackEngine.cpp
    source/host/SkinRegistry.cpp)

target_include_directories(TheHolyRack PRIVATE
    source
    ${RL_COMMON_DIR}/brand)

if(MSVC)
    target_compile_options(TheHolyRack PRIVATE /utf-8 $<$<CONFIG:Release>:/Zi>)
    target_link_options(TheHolyRack PRIVATE $<$<CONFIG:Release>:/DEBUG> $<$<CONFIG:Release>:/OPT:REF> $<$<CONFIG:Release>:/OPT:ICF>)
endif()

if(APPLE)
    set(RL_HOST_AU 1)
else()
    set(RL_HOST_AU 0)
endif()

target_compile_definitions(TheHolyRack PUBLIC
    JUCE_USE_CURL=${RL_USE_CURL}
    JUCE_PLUGINHOST_VST3=1
    JUCE_PLUGINHOST_AU=${RL_HOST_AU}
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_WEB_BROWSER=0
    RL_VERSION_STRING="${PROJECT_VERSION}")

target_link_libraries(TheHolyRack
    PRIVATE
        TheHolyRackData
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
