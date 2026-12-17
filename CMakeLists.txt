cmake_minimum_required(VERSION 3.22)

# Runs on macOS 11 Big Sur and later (including Monterey)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(StutteringStanley VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Use a local JUCE checkout if given (-DJUCE_SOURCE_DIR=...), otherwise download it.
if(DEFINED JUCE_SOURCE_DIR)
    add_subdirectory(${JUCE_SOURCE_DIR} juce)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(StutterSampler
    COMPANY_NAME "Wilko"
    BUNDLE_ID "com.wilko.stutteringstanley"
    PLUGIN_MANUFACTURER_CODE Wlko
    PLUGIN_CODE Stsm
    PRODUCT_NAME "Stuttering Stanley"
    VERSION 1.0.0
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Instrument Sampler
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    FORMATS VST3 AU Standalone)

# Fonts/images compiled into the plugin
juce_add_binary_data(StanleyAssets SOURCES Resources/Chewy-Regular.ttf)
set_target_properties(StanleyAssets PROPERTIES POSITION_INDEPENDENT_CODE TRUE)

target_sources(StutterSampler PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/StutterVoice.cpp)

target_compile_definitions(StutterSampler PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(StutterSampler
    PRIVATE
        StanleyAssets
        juce::juce_audio_utils
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Offline render test (Linux/CI only): renders MIDI through the processor to a WAV.
option(STUTTER_BUILD_TESTS "Build the offline render test" OFF)
if(STUTTER_BUILD_TESTS)
    juce_add_console_app(RenderTest PRODUCT_NAME "RenderTest")
    target_sources(RenderTest PRIVATE Tests/RenderTest.cpp Source/PluginProcessor.cpp Source/StutterVoice.cpp)
    target_compile_definitions(RenderTest PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 STUTTER_NO_EDITOR=1
        JucePlugin_Name="Stuttering Stanley")
    target_link_libraries(RenderTest PRIVATE juce::juce_audio_utils juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
endif()
