#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ChorusEngine.h"
#include "HarmonyEngine.h"
#include "ChromaAnalyzer.h"
#include "UnisonEngine.h"
#include "OutputStage.h"
#include "PropagationEngine.h"
#include "ShapiroEngine.h"
#include "ThermoEngine.h"
#include "ParamInfo.h"
#include "FactoryPresets.h"

class ChorusAudioProcessor : public juce::AudioProcessor
{
public:
    ChorusAudioProcessor();
    ~ChorusAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void reset() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // Echoes can still arrive this long after the input stops (the longest Propagation and Shapiro delays)
    double getTailLengthSeconds() const override
    {
        return ChorusEngine::tailSeconds() + ThermoEngine::maxDelaySeconds()
             + PropagationEngine::maxDelaySeconds() + ShapiroEngine::maxDelaySeconds();
    }

    // Factory presets: program 0 is "Init" (all defaults), then the 100 presets
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    juce::String getProgramCategory (int index) const;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

    // For the chromesthesia map (UI thread only): copies out audio the plugin has
    // played since the last call. Returns how many samples were copied.
    int readVisualiserSamples (float* dest, int maxSamples);
    void discardVisualiserSamples();
    double getVisualiserSampleRate() const { return vizSampleRate.load(); }

    // Live physics readouts for the Propagation and Shapiro panels (any thread)
    struct PhysicsReadout
    {
        float propagationDelayMs = 0.0f, propagationPitchCents = 0.0f;
        float shapiroDelayMs = 0.0f, shapiroGapMs = 0.0f, shapiroMiss = 0.0f;
        float thermoParticleK = 0.0f;   // the particles' own (kinetic) temperature
    };
    PhysicsReadout getPhysicsReadout() const;

    // The Thermodynamics view: each particle's position (about +-1 = three typical swings at 3000 K) and how many are active
    std::array<float, ThermoEngine::maxParticles> getParticlePositions (int& activeCount) const;

    // Window size chosen by the user, as a fraction of the full design size (0 = not set yet).
    // Saved with the project. Message thread only.
    float getUiScale() const { return (float) apvts.state.getProperty ("uiScale", 0.0f); }
    void setUiScale (float scale) { apvts.state.setProperty ("uiScale", scale, nullptr); }

private:
    ChorusEngine::Params readParams() const;

    std::array<std::atomic<float>*, ParamInfo::count> raw {};   // value pointers, in ParamInfo order
    int currentProgram = 0;
    ParamInfo::Values currentValues() const;

    void pushVisualiserSamples (const juce::AudioBuffer<float>& buffer, int numChannels);

    HarmonyEngine::Params readHarmonyParams() const;

    ChorusEngine engine;
    HarmonyEngine harmony;   // runs before the chorus, so the chorus thickens the harmony too
    UnisonEngine unison;     // after harmony, before the chorus
    OutputStage output;      // global Mix (against the untouched input) and Master
    juce::AudioBuffer<float> dryCopy;   // the untouched input, for the global Mix

    UnisonEngine::Params readUnisonParams() const;
    OutputStage::Params readOutputParams() const;

    PropagationEngine propagation;   // after the chorus: the sound travels to you
    ShapiroEngine shapiro;           // then passes a heavy mass on the way
    ThermoEngine thermo;             // after the chorus, before Propagation: Brownian motion
    std::atomic<float> thermoKelvin { 0.0f };
    std::array<std::atomic<float>, ThermoEngine::maxParticles> particlePos {};
    std::atomic<int> particleCount { 0 };
    std::atomic<float> propDelayMs { 0.0f }, propPitchCents { 0.0f }, shapDelayMs { 0.0f }, shapGapMs { 0.0f }, shapMiss { 0.0f };

    // Lock-free hand-off of output audio from the audio thread to the UI
    static constexpr int vizFifoSize = 1 << 16;
    juce::AbstractFifo vizFifo { vizFifoSize };
    std::vector<float> vizBuffer = std::vector<float> ((size_t) vizFifoSize, 0.0f);
    std::atomic<double> vizSampleRate { 44100.0 };
    std::atomic<bool> snapPending { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChorusAudioProcessor)
};
