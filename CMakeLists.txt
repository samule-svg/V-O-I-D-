cmake_minimum_required(VERSION 3.22)
project(SimpleChorus VERSION 1.0.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Downloads JUCE automatically the first time you configure.
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.4
    GIT_SHALLOW    ON
)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(SimpleChorus
    COMPANY_NAME              "MyPlugins"
    PLUGIN_MANUFACTURER_CODE  Mypl
    PLUGIN_CODE               Chr1
    FORMATS                   VST3 AU Standalone   # AU is only built on Mac
    PRODUCT_NAME              "Simple Chorus"
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    COPY_PLUGIN_AFTER_BUILD   FALSE
)

# Images compiled into the plugin: the hand-drawn logo at normal and high-DPI sizes
juce_add_binary_data(SimpleChorusAssets SOURCES assets/logo_1x.png assets/logo_2x.png)

target_sources(SimpleChorus PRIVATE
    Source/ChorusEngine.h
    Source/Oversampler2x.h
    Source/ChromaAnalyzer.h
    Source/ChromaMap.h
    Source/ChromaMap.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(SimpleChorus PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(SimpleChorus
    PRIVATE
        SimpleChorusAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# DSP unit tests (no JUCE needed). Run with: ctest --test-dir build -C Release
option(SIMPLECHORUS_BUILD_TESTS "Build the DSP unit tests" ON)
if(SIMPLECHORUS_BUILD_TESTS)
    enable_testing()
    add_executable(ChorusEngineTests tests/ChorusEngineTests.cpp)
    target_include_directories(ChorusEngineTests PRIVATE Source)
    add_test(NAME ChorusEngineTests COMMAND ChorusEngineTests)

    add_executable(ChromaAnalyzerTests tests/ChromaAnalyzerTests.cpp)
    target_include_directories(ChromaAnalyzerTests PRIVATE Source)
    add_test(NAME ChromaAnalyzerTests COMMAND ChromaAnalyzerTests)
endif()

# Renders a screenshot of the plugin window (used by the GitHub build on macOS)
option(SIMPLECHORUS_BUILD_PREVIEW "Build the UI screenshot tool" OFF)
if(SIMPLECHORUS_BUILD_PREVIEW)
    juce_add_console_app(SimpleChorusPreview PRODUCT_NAME "SimpleChorusPreview")
    target_sources(SimpleChorusPreview PRIVATE
        tools/Preview.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/ChromaMap.cpp)
    target_compile_definitions(SimpleChorusPreview PRIVATE
        "JucePlugin_Name=\"Simple Chorus\""
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(SimpleChorusPreview
        PRIVATE SimpleChorusAssets juce::juce_audio_utils
        PUBLIC  juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
