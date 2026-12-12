cmake_minimum_required(VERSION 3.22)
project(RetroTape VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(CTest)
add_executable(RetroSynthTest tests/SynthTest.cpp)
target_include_directories(RetroSynthTest PRIVATE source)
add_test(NAME banque COMMAND RetroSynthTest "${CMAKE_BINARY_DIR}/RAPPORT-TESTS.md")
option(RETRO_ENGINE_ONLY "Tester le moteur MIDI seul" OFF)
if(RETRO_ENGINE_ONLY)
  return()
endif()
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
set(formats VST3 Standalone)
if(APPLE)
  list(APPEND formats AU)
endif()
set(webview)
if(WIN32)
  list(APPEND webview NEEDS_WEBVIEW2 TRUE)
endif()
juce_add_plugin(RetroTape
  COMPANY_NAME "Room Labs Audio" COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
  BUNDLE_ID com.roomlabsaudio.retrotape PLUGIN_MANUFACTURER_CODE Rmlb PLUGIN_CODE RtTp
  PRODUCT_NAME RetroTape PLUGIN_NAME "Retro Tape"
  IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE AU_MAIN_TYPE kAudioUnitType_MusicDevice
  FORMATS ${formats} NEEDS_WEB_BROWSER TRUE ${webview})
juce_add_binary_data(RetroAssets SOURCES ui/index.html ui/games.js ui/assets/pocket.png ui/assets/turbo.png
  ui/assets/crystal.png ui/assets/rl_eprouvette_mask.png)
include(../common/licensing/RoomLabsLicensing.cmake)
rl_add_licensing(RetroTape "${CMAKE_CURRENT_SOURCE_DIR}/licensing.json")
target_sources(RetroTape PRIVATE source/Plugin.cpp)
target_compile_definitions(RetroTape PUBLIC JUCE_WEB_BROWSER=1 JUCE_USE_CURL=${RL_USE_CURL}
  JUCE_VST3_CAN_REPLACE_VST2=0 $<$<PLATFORM_ID:Windows>:JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1>)
target_compile_options(RetroTape PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_link_libraries(RetroTape PRIVATE RetroAssets juce::juce_audio_utils juce::juce_gui_extra juce::juce_recommended_config_flags)
