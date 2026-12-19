cmake_minimum_required(VERSION 3.22)
project(PeerkRave VERSION 0.1.0 LANGUAGES C CXX)
include(FetchContent)
FetchContent_Declare(JUCE URL "${CMAKE_CURRENT_SOURCE_DIR}/JUCE-7.0.12.tar.gz")
FetchContent_MakeAvailable(JUCE)
juce_add_plugin(PeerkRave COMPANY_NAME "Peerk" BUNDLE_ID "audio.peerk.rave"
 PLUGIN_MANUFACTURER_CODE Perk PLUGIN_CODE Prv1 FORMATS VST3
 PRODUCT_NAME "Peerk Rave" IS_SYNTH TRUE NEEDS_MIDI_INPUT TRUE
 EDITOR_WANTS_KEYBOARD_FOCUS TRUE VST3_CATEGORIES Instrument Sampler)
target_sources(PeerkRave PRIVATE Plugin.cpp)
target_compile_features(PeerkRave PRIVATE cxx_std_17)
target_compile_definitions(PeerkRave PUBLIC JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_REPORT_APP_USAGE=0 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0 JUCE_USE_MP3AUDIOFORMAT=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(PeerkRave PRIVATE juce::juce_audio_processors juce::juce_audio_formats juce::juce_gui_extra)
