cmake_minimum_required(VERSION 3.22)
project(DKCChords VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

if(APPLE)
    set(DKCC_FORMATS VST3 AU)
else()
    set(DKCC_FORMATS VST3)
endif()

juce_add_plugin(DKCChords
    COMPANY_NAME "DKC"
    PRODUCT_NAME "DKC CHORDS"
    PLUGIN_MANUFACTURER_CODE Dkcl
    PLUGIN_CODE Dkch
    FORMATS ${DKCC_FORMATS}
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Analyzer
    VST3_AUTO_MANIFEST FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(DKCChords PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(DKCChords PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(DKCChords
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

if(MINGW)
    target_link_options(DKCChords_VST3 PRIVATE -static -static-libgcc -static-libstdc++)
endif()
