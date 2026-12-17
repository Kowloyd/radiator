cmake_minimum_required(VERSION 3.22)

# macOS: universal binary (Apple Silicon + Intel). These must be set BEFORE
# project(), otherwise CMake ignores them. (No effect on Windows / Linux.)
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal binary")
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")

project(RADIATOR VERSION 2.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

# ---- JUCE: use a local checkout (-DJUCE_DIR=...) or download automatically
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Formats: VST3 everywhere, AU on macOS, plus a Standalone app for quick testing
set(RADIATOR_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND RADIATOR_FORMATS AU)
endif()

juce_add_plugin(RADIATOR
    COMPANY_NAME "Radiator Audio"
    COMPANY_WEBSITE ""
    BUNDLE_ID com.radiatoraudio.radiator
    PLUGIN_MANUFACTURER_CODE Rdtr
    PLUGIN_CODE Rdt1
    FORMATS ${RADIATOR_FORMATS}
    PRODUCT_NAME "RADIATOR"
    DESCRIPTION "Ring Modulator / Frequency Shifter"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx Modulation
    AU_MAIN_TYPE kAudioUnitType_MusicEffect
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(RADIATOR)

juce_add_binary_data(RadiatorData SOURCES
    Resources/logo.png
    Resources/Montserrat-ExtraBold.ttf
    Resources/Montserrat-Regular.ttf
    Resources/Montserrat-SemiBold.ttf
    Resources/Inter-Medium.otf
    Resources/Inter-SemiBold.otf)

target_sources(RADIATOR PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/PedalLookAndFeel.cpp
    Source/Presets.cpp)

target_include_directories(RADIATOR PRIVATE Source)
if(MSVC)
    target_compile_options(RADIATOR PRIVATE /utf-8)
endif()

target_compile_definitions(RADIATOR PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(RADIATOR
    PRIVATE
        RadiatorData
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
