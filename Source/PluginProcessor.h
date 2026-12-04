#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

class ChorusAudioProcessor : public juce::AudioProcessor
{
public:
    ChorusAudioProcessor();
    ~ChorusAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    juce::AudioProcessorValueTreeState apvts;

private:
    float readDelay (int channel, float delaySamples) const;

    // Parameters (raw pointers into the value tree, safe on the audio thread)
    std::atomic<float>* rateParam     = nullptr;
    std::atomic<float>* depthParam    = nullptr;
    std::atomic<float>* delayParam    = nullptr;
    std::atomic<float>* feedbackParam = nullptr;
    std::atomic<float>* widthParam    = nullptr;
    std::atomic<float>* mixParam      = nullptr;

    // Smoothed copies so knob moves don't click
    juce::SmoothedValue<float> rateS, depthS, delayS, feedbackS, widthS, mixS;

    std::vector<std::vector<float>> delayBuffers;
    int bufferSize = 0;
    int writePos   = 0;
    double sr      = 44100.0;
    double lfoPhase = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChorusAudioProcessor)
};
