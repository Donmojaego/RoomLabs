cmake_minimum_required(VERSION 3.22)
if(CMAKE_HOST_APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
  set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "")
endif()
project(ChopAndScrew VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(ChopVoice INTERFACE)
target_include_directories(ChopVoice INTERFACE source)
target_include_directories(ChopVoice SYSTEM INTERFACE third-party/stretch third-party/linear)

include(CTest)
add_executable(ChopEngineTest tests/EngineTest.cpp)
target_link_libraries(ChopEngineTest PRIVATE ChopVoice)
target_compile_options(ChopEngineTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_test(NAME moteur COMMAND ChopEngineTest "${CMAKE_BINARY_DIR}/RAPPORT-TESTS.md")
option(CHOP_ENGINE_ONLY "Compiler uniquement les tests DSP" OFF)
if(CHOP_ENGINE_ONLY)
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
juce_add_plugin(ChopAndScrew
  COMPANY_NAME "Room Labs Audio" COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
  BUNDLE_ID com.roomlabsaudio.chopandscrew
  PLUGIN_MANUFACTURER_CODE Rmlb PLUGIN_CODE CsRw PLUGIN_NAME "Chop & Screw" PRODUCT_NAME "ChopAndScrew"
  AU_MAIN_TYPE kAudioUnitType_Effect
  FORMATS ${formats} NEEDS_WEB_BROWSER TRUE ${webview_options})
juce_add_binary_data(ChopAssets SOURCES
  ui/index.html
  ui/assets/A_Lowrider_Bouton_Formant_1400.png
  ui/assets/A_Lowrider_Bouton_Pitch_1400.png
  ui/assets/Carrosserie_A_Lowrider_sans_roues_1400.png
  ui/assets/Fond_A_Lowrider_1400.png
  ui/assets/Roue_A_Lowrider_AR_1400.png
  ui/assets/Roue_A_Lowrider_AV_1400.png
  ui/assets/LipSync_Fermee.png
  ui/assets/LipSync_Laque.png
  ui/assets/XRay_Profil.png
  ui/assets/rl_eprouvette_mask.png)
include(../common/licensing/RoomLabsLicensing.cmake)
rl_add_licensing(ChopAndScrew "${CMAKE_CURRENT_SOURCE_DIR}/licensing.json")
target_sources(ChopAndScrew PRIVATE source/Plugin.cpp)
target_compile_definitions(ChopAndScrew PUBLIC JUCE_WEB_BROWSER=1 JUCE_USE_CURL=${RL_USE_CURL} JUCE_VST3_CAN_REPLACE_VST2=0
  $<$<PLATFORM_ID:Windows>:JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1>)
target_compile_options(ChopAndScrew PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_link_libraries(ChopAndScrew PRIVATE ChopVoice ChopAssets juce::juce_audio_utils juce::juce_gui_extra
  juce::juce_recommended_config_flags)
