#include "PluginProcessor.h"
#include "PluginEditor.h"

ChorusAudioProcessor::ChorusAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    rateParam     = apvts.getRawParameterValue ("rate");
    depthParam    = apvts.getRawParameterValue ("depth");
    delayParam    = apvts.getRawParameterValue ("delay");
    feedbackParam = apvts.getRawParameterValue ("feedback");
    widthParam    = apvts.getRawParameterValue ("width");
    mixParam      = apvts.getRawParameterValue ("mix");
}

juce::AudioProcessorValueTreeState::ParameterLayout ChorusAudioProcessor::createLayout()
{
    using namespace juce;
    using E = ChorusEngine;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    auto pct = [] (float v, int) { return String (v * 100.0f, 0) + " %"; };
    auto fromPct = [] (const String& t) { return t.getFloatValue() / 100.0f; };

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "rate", 1 }, "Rate",
        NormalisableRange<float> (E::minRateHz, E::maxRateHz, 0.01f, 0.5f), 0.8f,
        AudioParameterFloatAttributes().withLabel ("Hz")));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "depth", 1 }, "Depth",
        NormalisableRange<float> (0.0f, E::maxDepthMs, 0.01f), 3.0f,
        AudioParameterFloatAttributes().withLabel ("ms")));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "delay", 1 }, "Delay",
        NormalisableRange<float> (E::minBaseDelayMs, E::maxBaseDelayMs, 0.01f), 12.0f,
        AudioParameterFloatAttributes().withLabel ("ms")));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "feedback", 1 }, "Feedback",
        NormalisableRange<float> (-E::maxFeedback, E::maxFeedback, 0.01f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction (pct)
                                       .withValueFromStringFunction (fromPct)));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "width", 1 }, "Width",
        NormalisableRange<float> (0.0f, 180.0f, 1.0f), 90.0f,
        AudioParameterFloatAttributes().withLabel ("deg")));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
        AudioParameterFloatAttributes().withLabel ("%")));

    return { p.begin(), p.end() };
}

bool ChorusAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in  = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();

    // mono->mono, stereo->stereo, and mono->stereo (widens a mono source)
    return (in == mono && out == mono)
        || (in == stereo && out == stereo)
        || (in == mono && out == stereo);
}

ChorusEngine::Params ChorusAudioProcessor::readParams() const
{
    ChorusEngine::Params p;
    p.rateHz   = rateParam->load();
    p.depthMs  = depthParam->load();
    p.delayMs  = delayParam->load();
    p.feedback = feedbackParam->load();
    p.widthDeg = widthParam->load();
    p.mix      = mixParam->load() * 0.01f;   // knob is 0-100 %
    return p;
}

void ChorusAudioProcessor::prepareToPlay (double sampleRate, int)
{
    engine.setParams (readParams());
    engine.prepare (sampleRate, getTotalNumOutputChannels());
}

void ChorusAudioProcessor::reset()
{
    engine.reset();
}

void ChorusAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = juce::jmin (getTotalNumOutputChannels(), buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();

    if (numIn == 1 && numOut >= 2)
    {
        // Mono in, stereo out: feed the mono signal to both sides so the chorus can widen it
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);
    }
    else
    {
        for (int ch = numIn; ch < numOut; ++ch)
            buffer.clear (ch, 0, numSamples);
    }

    engine.setParams (readParams());
    if (snapPending.exchange (false))
        engine.snapToTarget();
    engine.process (buffer.getArrayOfWritePointers(), juce::jmin (numOut, 2), numSamples);
}

void ChorusAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void ChorusAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            // Loaded presets should apply instantly, not glide from the old settings.
            // This runs on the UI thread, so ask the audio thread to do it.
            snapPending.store (true);
        }
}

juce::AudioProcessorEditor* ChorusAudioProcessor::createEditor()
{
    return new ChorusAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChorusAudioProcessor();
}
