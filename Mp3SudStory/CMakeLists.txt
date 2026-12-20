cmake_minimum_required(VERSION 3.22)
project(Mp3SudStory VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(COPY_AFTER_BUILD "Copia il VST3 nella cartella di sistema dopo la build" OFF)
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.6
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# NB: il formato VST3 limita il nome del plugin a 63 caratteri e Windows non ammette ":"
# nei nomi file, quindi il titolo completo sta solo nella GUI (PluginEditor.h).
juce_add_plugin(Mp3SudStory
    COMPANY_NAME "Sud Story Audio"
    PLUGIN_MANUFACTURER_CODE SudS
    PLUGIN_CODE Mp3S
    FORMATS VST3
    PRODUCT_NAME "mp3 sud story"
    PLUGIN_NAME "mp3 sud story"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Fx Distortion
    COPY_PLUGIN_AFTER_BUILD ${COPY_AFTER_BUILD})

target_sources(Mp3SudStory PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.h)

target_compile_definitions(Mp3SudStory PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(Mp3SudStory
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
