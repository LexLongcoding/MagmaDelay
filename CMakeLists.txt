cmake_minimum_required(VERSION 3.22)
project(MagmaDelay VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

option(MAGMA_BUILD_TESTS   "Build the offline DSP test"                  ON)
option(MAGMA_BUILD_PREVIEW "Build the UI preview renderer (dev tool)"    OFF)

# Use a local JUCE checkout with -DJUCE_DIR=/path/to/JUCE, otherwise download JUCE 8.
if(DEFINED JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.4
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(MAGMA_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND MAGMA_FORMATS AU)
endif()

juce_add_plugin(MagmaDelay
    COMPANY_NAME               "Magma Audio"
    BUNDLE_ID                  com.magmaaudio.magmadelay
    PLUGIN_MANUFACTURER_CODE   Mgma
    PLUGIN_CODE                MgDl
    FORMATS                    ${MAGMA_FORMATS}
    PRODUCT_NAME               "Magma Delay"
    IS_SYNTH                   FALSE
    NEEDS_MIDI_INPUT           FALSE
    NEEDS_MIDI_OUTPUT          FALSE
    IS_MIDI_EFFECT             FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD    FALSE
    AU_MAIN_TYPE               kAudioUnitType_Effect
    VST3_CATEGORIES            Fx Delay)

set(MAGMA_UI_SOURCES
    Source/PluginEditor.cpp
    Source/ui/LavaLamp.cpp
    Source/ui/UVPoster.cpp
    Source/ui/MagmaLookAndFeel.cpp)

target_sources(MagmaDelay PRIVATE Source/PluginProcessor.cpp ${MAGMA_UI_SOURCES})
target_include_directories(MagmaDelay PRIVATE Source)

target_compile_definitions(MagmaDelay PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(MagmaDelay
    PRIVATE
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(MAGMA_BUILD_TESTS)
    add_executable(MagmaDspTest tests/DspTest.cpp)
    target_include_directories(MagmaDspTest PRIVATE Source)
endif()

# Renders the editor (poster, lamp, controls) to PNG files without opening a window.
if(MAGMA_BUILD_PREVIEW)
    juce_add_console_app(MagmaPreview PRODUCT_NAME "MagmaPreview")
    target_sources(MagmaPreview PRIVATE tools/Preview.cpp Source/PluginProcessor.cpp ${MAGMA_UI_SOURCES})
    target_include_directories(MagmaPreview PRIVATE Source)
    target_compile_definitions(MagmaPreview PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0
        JucePlugin_Name="Magma Delay" MAGMA_PREVIEW=1)
    target_link_libraries(MagmaPreview PRIVATE juce::juce_audio_utils juce::juce_recommended_config_flags)
endif()
