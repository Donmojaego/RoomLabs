cmake_minimum_required(VERSION 3.22)
project(ToonToyCollection VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
include(CTest)
set(TOON_PLUGIN "headshot" CACHE STRING "Identifiant du plugin à compiler")
set(devices
  "1073|Preamp1073|1073|Nr73"
  "srl-7000|Srl7000|SRL 7000|Ss70"
  "srl-7q|Srl7Q|SRL 7Q|Sq70"
  "srl-g7|SrlG7|SRL G7|Sg70"
  "c7|C7Optical|C7|Co70"
  "tube7|Tube7|Tube7|Tu70"
  "7q-pro|SevenQPro|7Q Pro|Qp70"
  "spectrum-7|Spectrum7|Spectrum 7|Sp70"
  "spectrum-max|SpectrumMax|Spectrum Max|SpMx"
  "headshot|Headshot|Headshot|HdSt")
list(LENGTH devices deviceCount)
math(EXPR lastDevice "${deviceCount}-1")
foreach(index RANGE ${lastDevice})
  list(GET devices ${index} entry)
  string(REPLACE "|" ";" entry "${entry}")
  list(GET entry 0 slug)
  if(slug STREQUAL TOON_PLUGIN)
    set(id ${index})
    list(GET entry 1 binary)
    list(GET entry 2 label)
    list(GET entry 3 code)
  endif()
endforeach()
if(NOT DEFINED id)
  message(FATAL_ERROR "TOON_PLUGIN inconnu : ${TOON_PLUGIN}")
endif()
option(TOON_TEST_ONLY "Construire uniquement les moteurs de test" OFF)
if(TOON_TEST_ONLY)
  foreach(index RANGE ${lastDevice})
    add_executable(EngineTest${index} EngineTest.cpp)
    target_compile_definitions(EngineTest${index} PRIVATE TOON_DEVICE=${index})
    add_test(NAME EngineTest${index} COMMAND EngineTest${index} "${CMAKE_BINARY_DIR}/RAPPORT-${index}.md")
  endforeach()
  return()
endif()
add_executable(EngineTest EngineTest.cpp)
target_compile_definitions(EngineTest PRIVATE TOON_DEVICE=${id})
add_test(NAME moteur COMMAND EngineTest "${CMAKE_BINARY_DIR}/RAPPORT-TESTS.md")
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
set(formats VST3 Standalone)
if(APPLE)
  list(APPEND formats AU)
endif()
juce_add_plugin(ToonPlugin
  COMPANY_NAME "Room Labs Audio" COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
  PLUGIN_MANUFACTURER_CODE Rmlb PLUGIN_CODE ${code} BUNDLE_ID com.roomlabsaudio.${TOON_PLUGIN}
  PRODUCT_NAME "${binary}" PLUGIN_NAME "${label}"
  AU_MAIN_TYPE kAudioUnitType_Effect FORMATS ${formats})
file(GLOB art CONFIGURE_DEPENDS "art/${TOON_PLUGIN}/*.png")
juce_add_binary_data(ToonArt SOURCES art/prestige_eprouvette.png ${art})
include(../common/licensing/RoomLabsLicensing.cmake)
rl_add_licensing(ToonPlugin "${CMAKE_CURRENT_SOURCE_DIR}/licensing.json")
target_sources(ToonPlugin PRIVATE Plugin.cpp)
target_compile_definitions(ToonPlugin PUBLIC TOON_DEVICE=${id} JUCE_WEB_BROWSER=0
  JUCE_USE_CURL=${RL_USE_CURL} JUCE_VST3_CAN_REPLACE_VST2=0)
target_compile_options(ToonPlugin PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_link_libraries(ToonPlugin PRIVATE ToonArt juce::juce_audio_utils juce::juce_dsp juce::juce_recommended_config_flags)
option(RENDER_SKINS "Compiler l'outil d'aperçu" OFF)
if(RENDER_SKINS)
  add_executable(RenderSkins RenderSkins.cpp)
  target_include_directories(RenderSkins PRIVATE "${juce_SOURCE_DIR}/modules")
  target_compile_definitions(RenderSkins PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
  target_link_libraries(RenderSkins PRIVATE ToonPlugin)
endif()
