#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "ChorusEngine.h"
#include "HarmonyEngine.h"
#include "ChromaAnalyzer.h"
#include "UnisonEngine.h"
#include "OutputStage.h"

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
    double getTailLengthSeconds() const override { return ChorusEngine::tailSeconds(); }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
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

private:
    ChorusEngine::Params readParams() const;

    std::atomic<float>* rateParam     = nullptr;
    std::atomic<float>* depthParam    = nullptr;
    std::atomic<float>* delayParam    = nullptr;
    std::atomic<float>* feedbackParam = nullptr;
    std::atomic<float>* widthParam    = nullptr;
    std::atomic<float>* mixParam      = nullptr;
    std::atomic<float>* driveParam    = nullptr;
    std::atomic<float>* lowCutParam   = nullptr;
    std::atomic<float>* midCutParam   = nullptr;
    std::atomic<float>* midFreqParam  = nullptr;
    std::atomic<float>* harmonyOnParam       = nullptr;
    std::atomic<float>* harmonyIntervalParam = nullptr;
    std::atomic<float>* harmonyPedalParam    = nullptr;
    std::atomic<float>* unisonOnParam        = nullptr;
    std::atomic<float>* unisonVoicesParam    = nullptr;
    std::atomic<float>* unisonDetuneParam    = nullptr;
    std::atomic<float>* unisonSpreadParam    = nullptr;
    std::atomic<float>* unisonBlendParam     = nullptr;
    std::atomic<float>* masterParam          = nullptr;
    std::atomic<float>* globalMixParam       = nullptr;
    std::atomic<float>* highCutParam  = nullptr;

    void pushVisualiserSamples (const juce::AudioBuffer<float>& buffer, int numChannels);

    HarmonyEngine::Params readHarmonyParams() const;

    ChorusEngine engine;
    HarmonyEngine harmony;   // runs before the chorus, so the chorus thickens the harmony too
    UnisonEngine unison;     // after harmony, before the chorus
    OutputStage output;      // global Mix (against the untouched input) and Master
    juce::AudioBuffer<float> dryCopy;   // the untouched input, for the global Mix

    UnisonEngine::Params readUnisonParams() const;
    OutputStage::Params readOutputParams() const;

    // Lock-free hand-off of output audio from the audio thread to the UI
    static constexpr int vizFifoSize = 1 << 16;
    juce::AbstractFifo vizFifo { vizFifoSize };
    std::vector<float> vizBuffer = std::vector<float> ((size_t) vizFifoSize, 0.0f);
    std::atomic<double> vizSampleRate { 44100.0 };
    std::atomic<bool> snapPending { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChorusAudioProcessor)
};
