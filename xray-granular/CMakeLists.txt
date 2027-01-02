cmake_minimum_required(VERSION 3.22)
if(CMAKE_HOST_APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
  set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "")
endif()
project(XRayCrystalizer VERSION 0.1.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(XRayEngine INTERFACE)
target_include_directories(XRayEngine INTERFACE source)

include(CTest)
add_executable(XRayEngineTest tests/EngineTest.cpp)
target_link_libraries(XRayEngineTest PRIVATE XRayEngine)
target_compile_options(XRayEngineTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_test(NAME moteur COMMAND XRayEngineTest "${CMAKE_BINARY_DIR}/RAPPORT-TESTS.md")
option(XRAY_ENGINE_ONLY "Compiler uniquement les tests DSP" OFF)
if(XRAY_ENGINE_ONLY)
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
juce_add_plugin(XRayCrystalizer
  COMPANY_NAME "Room Labs Audio" COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
  BUNDLE_ID com.roomlabsaudio.xraycrystalizer
  PLUGIN_MANUFACTURER_CODE Rmlb PLUGIN_CODE XrCy PLUGIN_NAME "X-Ray Granular" PRODUCT_NAME "XRayCrystalizer"
  DESCRIPTION "Écho granulaire inversé avec pitch shifting"
  AU_MAIN_TYPE kAudioUnitType_MusicEffect NEEDS_MIDI_INPUT TRUE
  FORMATS ${formats} NEEDS_WEB_BROWSER TRUE ${webview_options})
juce_add_binary_data(XRayAssets SOURCES
  ui/index.html
  ui/assets/xr_knob_a.webp
  ui/assets/xr_knob_b.webp
  ui/assets/xr_knob_c.webp
  ui/assets/xr_cadre.webp
  ui/assets/xr_lumiere.webp
  ui/assets/xr_profil.webp
  ui/assets/xr_fond.webp
  ui/assets/rl_eprouvette_mask.png)
include(../common/licensing/RoomLabsLicensing.cmake)
rl_add_licensing(XRayCrystalizer "${CMAKE_CURRENT_SOURCE_DIR}/licensing.json")
target_sources(XRayCrystalizer PRIVATE source/Plugin.cpp)
target_compile_definitions(XRayCrystalizer PUBLIC JUCE_WEB_BROWSER=1 JUCE_USE_CURL=${RL_USE_CURL} JUCE_VST3_CAN_REPLACE_VST2=0
  $<$<PLATFORM_ID:Windows>:JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1>)
target_compile_options(XRayCrystalizer PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_link_libraries(XRayCrystalizer PRIVATE XRayEngine XRayAssets juce::juce_audio_utils juce::juce_gui_extra
  juce::juce_recommended_config_flags)
