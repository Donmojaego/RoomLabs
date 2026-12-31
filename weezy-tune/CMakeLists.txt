cmake_minimum_required(VERSION 3.22)
project(WeezyTune VERSION 0.1.1 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(CTest)
add_executable(EngineTest EngineTest.cpp)
add_test(NAME moteur COMMAND EngineTest "${CMAKE_BINARY_DIR}/RAPPORT-TESTS.md")
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
set(formats VST3 Standalone)
if(APPLE)
  list(APPEND formats AU)
endif()
juce_add_plugin(WeezyTune
  COMPANY_NAME "Room Labs Audio" COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
  COMPANY_COPYRIGHT "(C) 2026 Room Labs Audio - (P) 2026 Room Labs Audio"
  DESCRIPTION "Weezy Tune - Correcteur vocal monophonique Room Labs Audio / ToonToy"
  PLUGIN_MANUFACTURER_CODE Rmlb PLUGIN_CODE WzT7 BUNDLE_ID com.roomlabsaudio.weezy-tune
  PRODUCT_NAME WeezyTune PLUGIN_NAME "Weezy Tune" IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE
  AU_MAIN_TYPE kAudioUnitType_Effect FORMATS ${formats})
juce_add_binary_data(WeezyTuneArt SOURCES
  art/panel0.png art/panel1.png
  art/rack0.png art/rack1.png
  art/cap0.png art/cap1.png
  art/needle0.png art/needle1.png
  art/socle0.png art/socle1.png
  art/button0.png art/button1.png
  art/seg0.png art/seg1.png
  art/gear0.png art/gear1.png
  art/toggle_off0.png art/toggle_off1.png
  art/toggle_on0.png art/toggle_on1.png
  art/lock.png art/lock_tip0.png art/lock_tip1.png
  art/sphere0.png art/sphere1.png
  ../common/brand/rl_eprouvette_mask.png)
target_sources(WeezyTune PRIVATE Plugin.cpp)
target_compile_definitions(WeezyTune PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_compile_options(WeezyTune PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_link_libraries(WeezyTune PRIVATE WeezyTuneArt juce::juce_audio_utils juce::juce_recommended_config_flags)
if(BUILD_TESTING)
  add_executable(SessionTest SessionTest.cpp)
  target_include_directories(SessionTest PRIVATE "${juce_SOURCE_DIR}/modules")
  target_compile_definitions(SessionTest PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
  target_link_libraries(SessionTest PRIVATE WeezyTune)
  add_test(NAME session COMMAND SessionTest "${CMAKE_BINARY_DIR}/RAPPORT-SESSION.md")
endif()
option(RENDER_SKINS "Compiler l'outil d'aperçu" OFF)
if(RENDER_SKINS)
  add_executable(RenderSkins RenderSkins.cpp)
  target_include_directories(RenderSkins PRIVATE "${juce_SOURCE_DIR}/modules")
  target_compile_definitions(RenderSkins PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
  target_link_libraries(RenderSkins PRIVATE WeezyTune)
endif()
