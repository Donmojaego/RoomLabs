cmake_minimum_required(VERSION 3.22)
project(SunsetSampler VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(CTest)
add_executable(SunsetEngineTest tests/EngineTest.cpp)
target_include_directories(SunsetEngineTest PRIVATE source)
add_test(NAME moteur COMMAND SunsetEngineTest "${CMAKE_BINARY_DIR}/RAPPORT-TESTS.md")
option(SUNSET_ENGINE_ONLY "Tester le moteur seul" OFF)
if(SUNSET_ENGINE_ONLY)
  return()
endif()
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
set(formats VST3 Standalone)
if(APPLE)
  list(APPEND formats AU)
endif()
juce_add_plugin(SunsetSampler
  COMPANY_NAME "Room Labs Audio" COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
  BUNDLE_ID com.roomlabsaudio.sunsetsampler PLUGIN_MANUFACTURER_CODE Rmlb PLUGIN_CODE SnSm
  PRODUCT_NAME SunsetSampler PLUGIN_NAME "Sunset Sampler"
  IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE AU_MAIN_TYPE kAudioUnitType_MusicDevice
  FORMATS ${formats})
juce_add_binary_data(SunsetArt SOURCES art/panel_a.png art/panel_b.png art/panel_c.png
  art/knob_a_base.png art/knob_a_needle.png art/knob_b_base.png art/knob_b_needle.png art/knob_c_base.png art/knob_c_needle.png
  art/pad_a_rest.png art/pad_a_selected.png art/pad_a_triggered.png
  art/pad_b_rest.png art/pad_b_selected.png art/pad_b_triggered.png
  art/pad_c_rest.png art/pad_c_selected.png art/pad_c_triggered.png
  ../common/brand/rl_eprouvette_mask.png)
include(../common/licensing/RoomLabsLicensing.cmake)
rl_add_licensing(SunsetSampler "${CMAKE_CURRENT_SOURCE_DIR}/licensing.json")
target_sources(SunsetSampler PRIVATE source/Plugin.cpp)
target_compile_definitions(SunsetSampler PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=${RL_USE_CURL} JUCE_VST3_CAN_REPLACE_VST2=0)
target_compile_options(SunsetSampler PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_link_libraries(SunsetSampler PRIVATE SunsetArt juce::juce_audio_utils juce::juce_recommended_config_flags)
option(RENDER_SKINS "Capturer les trois interfaces" OFF)
if(RENDER_SKINS)
  add_executable(RenderSkins tests/RenderSkins.cpp)
  target_link_libraries(RenderSkins PRIVATE SunsetSampler juce::juce_audio_utils)
endif()
