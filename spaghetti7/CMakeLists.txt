cmake_minimum_required(VERSION 3.22)
project(Spaghetti7 VERSION 0.2.1 LANGUAGES C CXX)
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
juce_add_plugin(Spaghetti7
  COMPANY_NAME "Room Labs Audio" COMPANY_WEBSITE "https://roomlabsaudio.com/plugins"
  PLUGIN_MANUFACTURER_CODE Rmlb PLUGIN_CODE SpgS BUNDLE_ID com.roomlabsaudio.spaghetti7
  PRODUCT_NAME Spaghetti7 PLUGIN_NAME "Spaghetti7" IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE
  AU_MAIN_TYPE kAudioUnitType_MusicDevice FORMATS ${formats})
juce_add_binary_data(Spaghetti7Art SOURCES art/recipe0.jpg art/recipe1.jpg art/recipe2.jpg art/recipe3.jpg art/recipe4.jpg art/recipe5.jpg art/recipe6.jpg art/recipe7.jpg art/Presets.json ../common/brand/rl_eprouvette_mask.png
  art/Console_Dock.png art/Socle_Prises.png art/Recipe_Pill_Rest.png art/Recipe_Pill_Selected.png
  art/Cadre.png art/Cadre_Chrome.png art/Bandeau.png art/Armature.png art/Ecran.png art/Fiche.png art/Fourchette.png art/Cuillere.png art/Potard.png
  art/A_Module.png art/B_Module.png art/C_Module.png art/D_Module.png art/E_Module.png art/F_Module.png art/G_Module.png art/H_Module.png
  art/A_Potard_Base.png art/B_Potard_Base.png art/C_Potard_Base.png art/D_Potard_Base.png art/E_Potard_Base.png art/F_Potard_Base.png art/G_Potard_Base.png art/H_Potard_Base.png
  art/A_Potard_Needle.png art/B_Potard_Needle.png art/C_Potard_Needle.png art/D_Potard_Needle.png art/E_Potard_Needle.png art/F_Potard_Needle.png art/G_Potard_Needle.png art/H_Potard_Needle.png
  art/A_Macro_Base.png art/B_Macro_Base.png art/C_Macro_Base.png art/D_Macro_Base.png art/E_Macro_Base.png art/F_Macro_Base.png art/G_Macro_Base.png art/H_Macro_Base.png
  art/A_Macro_Needle.png art/B_Macro_Needle.png art/C_Macro_Needle.png art/D_Macro_Needle.png art/E_Macro_Needle.png art/F_Macro_Needle.png art/G_Macro_Needle.png art/H_Macro_Needle.png
  art/A_Jack.png art/B_Jack.png art/C_Jack.png art/D_Jack.png art/E_Jack.png art/F_Jack.png art/G_Jack.png art/H_Jack.png
  art/A_LED.png art/B_LED.png art/C_LED.png art/D_LED.png art/E_LED.png art/F_LED.png art/G_LED.png art/H_LED.png
  art/Info_0.png art/Info_1.png art/Undo_0.png art/Undo_1.png art/Check_0.png art/Check_1.png art/Stop_0.png art/Stop_1.png art/Prev_0.png art/Prev_1.png art/Next_0.png art/Next_1.png art/Settings_0.png art/Settings_1.png art/Random_0.png art/Random_1.png art/Lock_0.png art/Lock_1.png art/Plus_0.png art/Plus_1.png)
include(../common/licensing/RoomLabsLicensing.cmake)
rl_add_licensing(Spaghetti7 "${CMAKE_CURRENT_SOURCE_DIR}/licensing.json")
target_sources(Spaghetti7 PRIVATE Plugin.cpp)
target_compile_definitions(Spaghetti7 PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=${RL_USE_CURL} JUCE_VST3_CAN_REPLACE_VST2=0)
target_compile_options(Spaghetti7 PRIVATE $<$<CXX_COMPILER_ID:MSVC>:/utf-8>)
target_link_libraries(Spaghetti7 PRIVATE Spaghetti7Art juce::juce_audio_utils juce::juce_recommended_config_flags)
option(RENDER_SKINS "Compiler l'outil d'aperçu" OFF)
if(RENDER_SKINS)
  add_executable(RenderSkins RenderSkins.cpp)
  target_include_directories(RenderSkins PRIVATE "${juce_SOURCE_DIR}/modules")
  target_compile_definitions(RenderSkins PRIVATE JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1)
  target_link_libraries(RenderSkins PRIVATE Spaghetti7)
endif()
