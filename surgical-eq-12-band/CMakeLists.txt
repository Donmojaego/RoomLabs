cmake_minimum_required(VERSION 3.22)
project(SurgicalEQ12Band VERSION 0.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include(CTest)
if(BUILD_TESTING)
    add_executable(EngineTest EngineTest.cpp)
    add_test(NAME engine COMMAND EngineTest)
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)
set(formats VST3 Standalone)
if(APPLE)
    list(APPEND formats AU)
endif()
juce_add_plugin(SurgicalEQ12Band
    COMPANY_NAME "Room Labs Audio"
    COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
    COMPANY_COPYRIGHT "(C) 2026 Room Labs Audio - (P) 2026 Room Labs Audio"
    DESCRIPTION "Surgical EQ 12-Band - Egaliseur dynamique 12 bandes Room Labs Audio / ToonToy"
    PLUGIN_MANUFACTURER_CODE Rmlb PLUGIN_CODE SEqT
    BUNDLE_ID com.roomlabsaudio.surgical-eq-12-band
    PRODUCT_NAME SurgicalEQ12Band PLUGIN_NAME "Surgical EQ 12-Band"
    AU_MAIN_TYPE kAudioUnitType_Effect
    IS_SYNTH FALSE NEEDS_MIDI_INPUT FALSE FORMATS ${formats})
file(GLOB art CONFIGURE_DEPENDS art/*-chassis.png art/*-cap.png art/*-led-*.png)
juce_add_binary_data(SurgicalEQ12BandArt SOURCES ${art} art/layout.json ../common/brand/rl_eprouvette_mask.png)
target_sources(SurgicalEQ12Band PRIVATE Plugin.cpp)
target_compile_definitions(SurgicalEQ12Band PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(SurgicalEQ12Band PRIVATE SurgicalEQ12BandArt juce::juce_audio_utils juce::juce_dsp)

option(RENDER_SKINS "Build the native editor preview tool" OFF)
if(RENDER_SKINS)
    add_executable(RenderSkins RenderSkins.cpp)
    target_include_directories(RenderSkins PRIVATE "${juce_SOURCE_DIR}/modules")
    target_compile_definitions(RenderSkins PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
    target_link_libraries(RenderSkins PRIVATE SurgicalEQ12Band)
endif()
