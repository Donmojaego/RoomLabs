cmake_minimum_required(VERSION 3.22)

project(SuiteAmpli7 VERSION 0.1.2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "macOS minimum")
if(APPLE)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
endif()

# Tests moteur DSP sans JUCE (bloquant)
add_executable(Ampli7EngineTest
    tests/EngineTest.cpp
    source/engine/Ampli7Engine.cpp)
target_include_directories(Ampli7EngineTest PRIVATE source)
if(MSVC)
    target_compile_options(Ampli7EngineTest PRIVATE /utf-8)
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
        GIT_TAG 9.0.7
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/common/licensing/RoomLabsLicensing.cmake")
    set(RL_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/common")
else()
    set(RL_COMMON_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../common")
endif()
include(${RL_COMMON_DIR}/licensing/RoomLabsLicensing.cmake)

# Assets partages embarques en BinaryData (noms uniques, sans doublons)
file(GLOB A7_MODULAR_ASSETS CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/amps_modular/header_01.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/amps_modular/amp_head_0*.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/amps_modular/knob_0*.png)

file(GLOB A7_FX_ASSETS CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/amps/fx_clean/fx_clean_0*.png)

file(GLOB A7_PEDAL_ASSETS CONFIGURE_DEPENDS
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/pedals/pedal_*.png)

set(A7_RACK_ASSETS
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/rack_fx3/rack_5slot_chassis.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/rack_fx3/rack_tuner_3u.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/rack_fx3/rack_amp_3u.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/rack_fx3/rack_global_strip_clean.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/rack_fx3/rack_pedal_fx_drawer_bg.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/rack_fx3/rack_knob.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/rack_fx3/rack_empty_pedal.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/rack_fx3/pknob_cream.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/rack_fx3/pknob_orange.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/rack_fx3/pknob_silver.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/rack_fx3/pknob_black.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/rack_fx3/pknob_copper.png
    ${CMAKE_CURRENT_SOURCE_DIR}/assets/rack_fx3/pknob_pointer.png
    ${RL_COMMON_DIR}/brand/rl_eprouvette_mask.png
    ${RL_COMMON_DIR}/licensing/rl_license_ui.js)

juce_add_binary_data(SuiteAmpli7Data SOURCES
    ${A7_MODULAR_ASSETS}
    ${A7_FX_ASSETS}
    ${A7_PEDAL_ASSETS}
    ${A7_RACK_ASSETS})

# -----------------------------------------------------------------------------
# Plugin 1 : Ampli 7 Solo
# -----------------------------------------------------------------------------
juce_add_plugin(Ampli7Solo
    COMPANY_NAME "Room Labs Audio"
    COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
    COMPANY_COPYRIGHT "(C) 2026 Room Labs Audio - (P) 2026 Room Labs Audio"
    BUNDLE_ID com.roomlabsaudio.ampli7solo
    PLUGIN_NAME "Ampli 7 Solo"
    PRODUCT_NAME "Ampli 7 Solo"
    DESCRIPTION "Ampli 7 Solo - Tete d'ampli a lampes + 3 slots FX par Room Labs Audio"
    VERSION ${PROJECT_VERSION}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Rmlb
    PLUGIN_CODE Am7S
    FORMATS VST3 AU Standalone
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_Effect)

rl_add_licensing(Ampli7Solo ${CMAKE_CURRENT_SOURCE_DIR}/ampli7-solo/licensing.json)

target_sources(Ampli7Solo PRIVATE
    ampli7-solo/SoloProcessor.cpp
    ampli7-solo/SoloEditor.cpp
    source/engine/Ampli7Engine.cpp)

target_include_directories(Ampli7Solo PRIVATE
    source
    ${RL_COMMON_DIR}/brand)

target_compile_definitions(Ampli7Solo PUBLIC
    JUCE_USE_CURL=${RL_USE_CURL}
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_WEB_BROWSER=0
    RL_VERSION_STRING="${PROJECT_VERSION}")

target_link_libraries(Ampli7Solo
    PRIVATE
        SuiteAmpli7Data
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# -----------------------------------------------------------------------------
# Plugin 2 : Ampli 7 Rack FX 3
# -----------------------------------------------------------------------------
juce_add_plugin(Ampli7RackFX3
    COMPANY_NAME "Room Labs Audio"
    COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
    COMPANY_COPYRIGHT "(C) 2026 Room Labs Audio - (P) 2026 Room Labs Audio"
    BUNDLE_ID com.roomlabsaudio.ampli7rackfx3
    PLUGIN_NAME "Ampli 7 Rack FX 3"
    PRODUCT_NAME "Ampli 7 Rack FX 3"
    DESCRIPTION "Ampli 7 Rack FX 3 - Rack 19 pouces 3 vues par Room Labs Audio"
    VERSION ${PROJECT_VERSION}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Rmlb
    PLUGIN_CODE Am7R
    FORMATS VST3 AU Standalone
    VST3_CATEGORIES Fx
    AU_MAIN_TYPE kAudioUnitType_Effect)

rl_add_licensing(Ampli7RackFX3 ${CMAKE_CURRENT_SOURCE_DIR}/ampli7-rack-fx3/licensing.json)

target_sources(Ampli7RackFX3 PRIVATE
    ampli7-rack-fx3/RackFX3Processor.cpp
    ampli7-rack-fx3/RackFX3Editor.cpp
    source/engine/Ampli7Engine.cpp)

target_include_directories(Ampli7RackFX3 PRIVATE
    source
    ${RL_COMMON_DIR}/brand)

target_compile_definitions(Ampli7RackFX3 PUBLIC
    JUCE_USE_CURL=${RL_USE_CURL}
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_WEB_BROWSER=0
    RL_VERSION_STRING="${PROJECT_VERSION}")

target_link_libraries(Ampli7RackFX3
    PRIVATE
        SuiteAmpli7Data
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MSVC)
    foreach(tgt Ampli7Solo Ampli7RackFX3)
        target_compile_options(${tgt} PRIVATE /utf-8 $<$<CONFIG:Release>:/Zi>)
        target_link_options(${tgt} PRIVATE $<$<CONFIG:Release>:/DEBUG> $<$<CONFIG:Release>:/OPT:REF> $<$<CONFIG:Release>:/OPT:ICF>)
    endforeach()
endif()

option(RENDER_SKINS "Outils de capture hors-ecran Ampli 7" OFF)
if(RENDER_SKINS)
    add_executable(RenderSolo tests/RenderSkins.cpp)
    target_compile_definitions(RenderSolo PRIVATE AMPLI7_RENDER_RACK=0 JUCE_USE_CURL=0)
    target_include_directories(RenderSolo PRIVATE ampli7-solo source ${RL_COMMON_DIR}/licensing ${RL_COMMON_DIR}/brand)
    target_link_libraries(RenderSolo PRIVATE Ampli7Solo SuiteAmpli7Data juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra)

    add_executable(RenderRackFX3 tests/RenderSkins.cpp)
    target_compile_definitions(RenderRackFX3 PRIVATE AMPLI7_RENDER_RACK=1 JUCE_USE_CURL=0)
    target_include_directories(RenderRackFX3 PRIVATE ampli7-rack-fx3 source ${RL_COMMON_DIR}/licensing ${RL_COMMON_DIR}/brand)
    target_link_libraries(RenderRackFX3 PRIVATE Ampli7RackFX3 SuiteAmpli7Data juce::juce_audio_utils juce::juce_dsp juce::juce_gui_extra)
endif()
