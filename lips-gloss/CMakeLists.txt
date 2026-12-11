cmake_minimum_required(VERSION 3.22)
if(CMAKE_HOST_APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
  set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "")
endif()
project(LipsGloss VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(GlossVoice INTERFACE)
target_include_directories(GlossVoice INTERFACE source)
target_include_directories(GlossVoice SYSTEM INTERFACE third-party/stretch third-party/linear)

include(CTest)
add_executable(GlossEngineTest tests/EngineTest.cpp)
target_link_libraries(GlossEngineTest PRIVATE GlossVoice)
target_compile_options(GlossEngineTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_test(NAME moteur COMMAND GlossEngineTest "${CMAKE_BINARY_DIR}/RAPPORT-TESTS.md")
option(GLOSS_ENGINE_ONLY "Compiler uniquement les tests DSP" OFF)
if(GLOSS_ENGINE_ONLY)
  return()
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
set(formats VST3 Standalone)
if(APPLE)
  list(APPEND formats AU)
endif()
set(webview_options)
if(WIN32)
  list(APPEND webview_options NEEDS_WEBVIEW2 TRUE)
endif()
juce_add_plugin(LipsGloss
  COMPANY_NAME "Room Labs Audio" COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
  BUNDLE_ID com.roomlabsaudio.lipsgloss
  PLUGIN_MANUFACTURER_CODE Rmlb PLUGIN_CODE LpGl PLUGIN_NAME "Lips Gloss" PRODUCT_NAME "LipsGloss"
  AU_MAIN_TYPE kAudioUnitType_MusicEffect NEEDS_MIDI_INPUT TRUE
  FORMATS ${formats} NEEDS_WEB_BROWSER TRUE ${webview_options})
juce_add_binary_data(GlossAssets SOURCES
  ui/index.html
  ui/assets/xr_knob_a.webp
  ui/assets/xr_knob_b.webp
  ui/assets/xr_knob_c.webp
  ui/assets/lg_fermee.webp
  ui/assets/lg_ouverte.webp
  ui/assets/rl_eprouvette_mask.png)
include(../common/licensing/RoomLabsLicensing.cmake)
rl_add_licensing(LipsGloss "${CMAKE_CURRENT_SOURCE_DIR}/licensing.json")
target_sources(LipsGloss PRIVATE source/Plugin.cpp)
target_compile_definitions(LipsGloss PUBLIC JUCE_WEB_BROWSER=1 JUCE_USE_CURL=${RL_USE_CURL} JUCE_VST3_CAN_REPLACE_VST2=0
  $<$<PLATFORM_ID:Windows>:JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1>)
target_compile_options(LipsGloss PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_link_libraries(LipsGloss PRIVATE GlossVoice GlossAssets juce::juce_audio_utils juce::juce_gui_extra
  juce::juce_recommended_config_flags)
