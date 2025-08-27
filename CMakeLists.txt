cmake_minimum_required(VERSION 3.19)
project(KeyDetector VERSION 0.1.0)

# Enable JUCE via submodule or a preinstalled path. If you use a submodule, do:
#   git submodule add https://github.com/juce-framework/JUCE.git
#   set(JUCE_DIR ${CMAKE_SOURCE_DIR}/JUCE)
# If JUCE is installed elsewhere, set JUCE_DIR accordingly.

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Option 1: JUCE as subdirectory
set(JUCE_DIR ${CMAKE_SOURCE_DIR}/JUCE)
add_subdirectory(${JUCE_DIR} JUCE-build)

juce_add_plugin(KeyDetector
    COMPANY_NAME "Fishco"
    BUNDLE_ID com.fishco.keydetector
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Ycmp
    PLUGIN_CODE Kydt
    FORMATS VST3 AU
    PRODUCT_NAME "KeyDetector")

# Prevent the VST3↔VST2 automation-compat check from tripping
target_compile_definitions(KeyDetector PRIVATE
    JucePlugin_VST3CanReplaceVST2=0
    JUCE_FORCE_USE_LEGACY_PARAM_IDS=0
)

juce_generate_juce_header(KeyDetector)

target_sources(KeyDetector PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/KeyDetector.cpp
    Source/KeyDetector.h
)

# Disable VST2↔VST3 replacement/legacy param IDs to avoid the automation conflict
target_compile_definitions(KeyDetector PRIVATE
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_FORCE_USE_LEGACY_PARAM_IDS=0
)


# JUCE modules

target_link_libraries(KeyDetector PRIVATE
    juce::juce_core
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_gui_basics
    juce::juce_gui_extra
)

# On Windows, set runtime to static if desired (optional)
if (MSVC)
    target_compile_options(KeyDetector PRIVATE /permissive- /EHsc /Zc:__cplusplus)
endif()