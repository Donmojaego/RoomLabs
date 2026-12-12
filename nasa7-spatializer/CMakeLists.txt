cmake_minimum_required(VERSION 3.22)
if(CMAKE_HOST_APPLE)
  set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "")
  set(CMAKE_OSX_DEPLOYMENT_TARGET 11.0 CACHE STRING "")
endif()
project(NASA7Spatializer VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(N7sEngine INTERFACE)
target_include_directories(N7sEngine INTERFACE source)

include(CTest)
add_executable(N7sEngineTest tests/EngineTest.cpp)
target_link_libraries(N7sEngineTest PRIVATE N7sEngine)
target_compile_options(N7sEngineTest PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
add_test(NAME moteur COMMAND N7sEngineTest "${CMAKE_BINARY_DIR}/RAPPORT-TESTS.md")
option(N7S_ENGINE_ONLY "Compiler uniquement les tests DSP" OFF)
if(N7S_ENGINE_ONLY)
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
juce_add_plugin(NASA7Spatializer
  COMPANY_NAME "Room Labs Audio" COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
  BUNDLE_ID com.roomlabsaudio.nasa7spatializer
  PLUGIN_MANUFACTURER_CODE Rmlb PLUGIN_CODE NsSp PLUGIN_NAME "NASA7 Spatializer" PRODUCT_NAME "NASA7Spatializer"
  AU_MAIN_TYPE kAudioUnitType_Effect
  FORMATS ${formats} NEEDS_WEB_BROWSER TRUE ${webview_options})
file(GLOB media CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/ui/assets/*.*")
juce_add_binary_data(N7sAssets SOURCES ui/index.html ${media})
include(../common/licensing/RoomLabsLicensing.cmake)
rl_add_licensing(NASA7Spatializer "${CMAKE_CURRENT_SOURCE_DIR}/licensing.json")
target_sources(NASA7Spatializer PRIVATE source/Plugin.cpp)
target_compile_definitions(NASA7Spatializer PUBLIC JUCE_WEB_BROWSER=1 JUCE_USE_CURL=${RL_USE_CURL} JUCE_VST3_CAN_REPLACE_VST2=0
  $<$<PLATFORM_ID:Windows>:JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1>)
target_compile_options(NASA7Spatializer PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_link_libraries(NASA7Spatializer PRIVATE N7sEngine N7sAssets juce::juce_audio_utils juce::juce_gui_extra
  juce::juce_recommended_config_flags)
