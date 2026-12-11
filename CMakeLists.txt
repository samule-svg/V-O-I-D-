cmake_minimum_required(VERSION 3.22)

# Windows: link the C++ runtime into the plugin, so it loads in FL Studio (or any DAW)
# on any PC without the Visual C++ Redistributable being installed.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

project(Thesia VERSION 1.11.0)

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

juce_add_plugin(Thesia
    COMPANY_NAME              "MyPlugins"
    PLUGIN_MANUFACTURER_CODE  Mypl
    PLUGIN_CODE               Chr1    # unchanged since "Simple Chorus": DAWs see Thesia as the same plugin
    FORMATS                   VST3 AU Standalone   # AU is only built on Mac
    PRODUCT_NAME              "Thesia"
    IS_SYNTH                  FALSE
    NEEDS_MIDI_INPUT          FALSE
    NEEDS_MIDI_OUTPUT         FALSE
    IS_MIDI_EFFECT            FALSE
    COPY_PLUGIN_AFTER_BUILD   FALSE
)

# Images compiled into the plugin: the hand-drawn logo at normal and high-DPI sizes
juce_add_binary_data(ThesiaAssets SOURCES assets/logo_1x.png assets/logo_2x.png)

target_sources(Thesia PRIVATE
    Source/ChorusEngine.h
    Source/Oversampler2x.h
    Source/ChromaAnalyzer.h
    Source/ChromaMap.h
    Source/ChromaMap.cpp
    Source/HarmonyEngine.h
    Source/UnisonEngine.h
    Source/OutputStage.h
    Source/PropagationEngine.h
    Source/ShapiroEngine.h
    Source/ThermoEngine.h
    Source/PhononEngine.h
    Source/QuantumEngine.h
    Source/HeisenbergEngine.h
    Source/StringEngine.h
    Source/QEDEngine.h
    Source/SabineEngine.h
    Source/BohrEngine.h
    Source/ParamInfo.h
    Source/FactoryPresets.h
    Source/HarmonyPanel.h
    Source/HarmonyPanel.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
)

target_compile_definitions(Thesia PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Thesia
    PRIVATE
        ThesiaAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# DSP unit tests (no JUCE needed). Run with: ctest --test-dir build -C Release
option(THESIA_BUILD_TESTS "Build the DSP unit tests" ON)
if(THESIA_BUILD_TESTS)
    enable_testing()
    add_executable(ChorusEngineTests tests/ChorusEngineTests.cpp)
    target_include_directories(ChorusEngineTests PRIVATE Source)
    add_test(NAME ChorusEngineTests COMMAND ChorusEngineTests)

    add_executable(UnisonEngineTests tests/UnisonEngineTests.cpp)
    target_include_directories(UnisonEngineTests PRIVATE Source)
    add_test(NAME UnisonEngineTests COMMAND UnisonEngineTests)

    add_executable(OutputStageTests tests/OutputStageTests.cpp)
    target_include_directories(OutputStageTests PRIVATE Source)
    add_test(NAME OutputStageTests COMMAND OutputStageTests)

    add_executable(FactoryPresetTests tests/FactoryPresetTests.cpp)
    target_include_directories(FactoryPresetTests PRIVATE Source)
    add_test(NAME FactoryPresetTests COMMAND FactoryPresetTests)

    add_executable(SignalChainTests tests/SignalChainTests.cpp)
    target_include_directories(SignalChainTests PRIVATE Source)
    add_test(NAME SignalChainTests COMMAND SignalChainTests)

    add_executable(HarmonyEngineTests tests/HarmonyEngineTests.cpp)
    target_include_directories(HarmonyEngineTests PRIVATE Source)
    add_test(NAME HarmonyEngineTests COMMAND HarmonyEngineTests)

    add_executable(ChromaAnalyzerTests tests/ChromaAnalyzerTests.cpp)
    target_include_directories(ChromaAnalyzerTests PRIVATE Source)
    add_test(NAME ChromaAnalyzerTests COMMAND ChromaAnalyzerTests)

    add_executable(PropagationEngineTests tests/PropagationEngineTests.cpp)
    target_include_directories(PropagationEngineTests PRIVATE Source)
    add_test(NAME PropagationEngineTests COMMAND PropagationEngineTests)

    add_executable(ShapiroEngineTests tests/ShapiroEngineTests.cpp)
    target_include_directories(ShapiroEngineTests PRIVATE Source)
    add_test(NAME ShapiroEngineTests COMMAND ShapiroEngineTests)

    add_executable(ThermoEngineTests tests/ThermoEngineTests.cpp)
    target_include_directories(ThermoEngineTests PRIVATE Source)
    add_test(NAME ThermoEngineTests COMMAND ThermoEngineTests)

    add_executable(PhononEngineTests tests/PhononEngineTests.cpp)
    target_include_directories(PhononEngineTests PRIVATE Source)
    add_test(NAME PhononEngineTests COMMAND PhononEngineTests)

    add_executable(QuantumEngineTests tests/QuantumEngineTests.cpp)
    target_include_directories(QuantumEngineTests PRIVATE Source)
    add_test(NAME QuantumEngineTests COMMAND QuantumEngineTests)

    add_executable(HeisenbergEngineTests tests/HeisenbergEngineTests.cpp)
    target_include_directories(HeisenbergEngineTests PRIVATE Source)
    add_test(NAME HeisenbergEngineTests COMMAND HeisenbergEngineTests)

    add_executable(StringEngineTests tests/StringEngineTests.cpp)
    target_include_directories(StringEngineTests PRIVATE Source)
    add_test(NAME StringEngineTests COMMAND StringEngineTests)

    add_executable(QEDEngineTests tests/QEDEngineTests.cpp)
    target_include_directories(QEDEngineTests PRIVATE Source)
    add_test(NAME QEDEngineTests COMMAND QEDEngineTests)

    add_executable(SabineEngineTests tests/SabineEngineTests.cpp)
    target_include_directories(SabineEngineTests PRIVATE Source)
    add_test(NAME SabineEngineTests COMMAND SabineEngineTests)

    add_executable(BohrEngineTests tests/BohrEngineTests.cpp)
    target_include_directories(BohrEngineTests PRIVATE Source)
    add_test(NAME BohrEngineTests COMMAND BohrEngineTests)
endif()

# Whole-plugin tests (JUCE): every parameter, sample rate, block size and bus layout,
# all presets, automation fuzz, save/recall, the editor, and the built VST3 loaded the
# way a DAW loads it. The GitHub build runs it on Linux:
#   cmake -B build -DTHESIA_BUILD_HOST_TESTS=ON && cmake --build build
#   build/ThesiaHostTests_artefacts/Release/ThesiaHostTests build/Thesia_artefacts/Release/VST3/Thesia.vst3 editor.png
option(THESIA_BUILD_HOST_TESTS "Build the whole-plugin and hosted-VST3 tests" OFF)
if(THESIA_BUILD_HOST_TESTS)
    juce_add_console_app(ThesiaHostTests PRODUCT_NAME "ThesiaHostTests")
    target_sources(ThesiaHostTests PRIVATE
        tests/PluginHostTests.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/ChromaMap.cpp
        Source/HarmonyPanel.cpp)
    target_include_directories(ThesiaHostTests PRIVATE Source)
    target_compile_definitions(ThesiaHostTests PRIVATE
        "JucePlugin_Name=\"Thesia\""
        "JucePlugin_VersionString=\"${PROJECT_VERSION}\""
        JUCE_PLUGINHOST_VST3=1
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(ThesiaHostTests
        PRIVATE ThesiaAssets juce::juce_audio_utils
        PUBLIC  juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()

# Renders a screenshot of the plugin window (used by the GitHub build on macOS)
option(THESIA_BUILD_PREVIEW "Build the UI screenshot tool" OFF)
if(THESIA_BUILD_PREVIEW)
    juce_add_console_app(ThesiaPreview PRODUCT_NAME "ThesiaPreview")
    target_sources(ThesiaPreview PRIVATE
        tools/Preview.cpp
        Source/PluginProcessor.cpp
        Source/PluginEditor.cpp
        Source/ChromaMap.cpp
        Source/HarmonyPanel.cpp)
    target_compile_definitions(ThesiaPreview PRIVATE
        "JucePlugin_Name=\"Thesia\""
        "JucePlugin_VersionString=\"${PROJECT_VERSION}\""
        JUCE_MODAL_LOOPS_PERMITTED=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(ThesiaPreview
        PRIVATE ThesiaAssets juce::juce_audio_utils
        PUBLIC  juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
