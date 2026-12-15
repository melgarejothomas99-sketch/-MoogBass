cmake_minimum_required(VERSION 3.22)
project(MoogBass VERSION 1.0.0)
set(CMAKE_CXX_STANDARD 17)
include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(MoogBass
  PRODUCT_NAME "MoogBass" COMPANY_NAME "MiEstudio"
  PLUGIN_MANUFACTURER_CODE Mies PLUGIN_CODE Mgbs
  IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE
  VST3_CATEGORIES Instrument Synth
  FORMATS VST3 Standalone)
target_sources(MoogBass PRIVATE Source/Plugin.cpp)
target_compile_definitions(MoogBass PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(MoogBass PRIVATE juce::juce_audio_utils PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)
