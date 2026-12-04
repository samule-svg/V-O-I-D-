#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    constexpr float maxBaseDelayMs = 30.0f;
    constexpr float maxDepthMs     = 10.0f;
    constexpr float minDelayMs     = 1.0f;
}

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
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "rate", 1 }, "Rate",
        NormalisableRange<float> (0.05f, 5.0f, 0.01f, 0.5f), 0.8f,
        AudioParameterFloatAttributes().withLabel ("Hz")));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "depth", 1 }, "Depth",
        NormalisableRange<float> (0.0f, maxDepthMs, 0.01f), 3.0f,
        AudioParameterFloatAttributes().withLabel ("ms")));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "delay", 1 }, "Delay",
        NormalisableRange<float> (5.0f, maxBaseDelayMs, 0.01f), 12.0f,
        AudioParameterFloatAttributes().withLabel ("ms")));

    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "feedback", 1 }, "Feedback",
        NormalisableRange<float> (-0.9f, 0.9f, 0.01f), 0.0f));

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
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void ChorusAudioProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    bufferSize = (int) std::ceil ((maxBaseDelayMs + maxDepthMs + 5.0f) * 0.001 * sr) + 4;

    delayBuffers.assign ((size_t) juce::jmax (2, getTotalNumOutputChannels()),
                         std::vector<float> ((size_t) bufferSize, 0.0f));
    writePos = 0;
    lfoPhase = 0.0;

    auto init = [this] (juce::SmoothedValue<float>& s, std::atomic<float>* p)
    {
        s.reset (sr, 0.05);
        s.setCurrentAndTargetValue (p->load());
    };
    init (rateS, rateParam);
    init (depthS, depthParam);
    init (delayS, delayParam);
    init (feedbackS, feedbackParam);
    init (widthS, widthParam);
    init (mixS, mixParam);
}

float ChorusAudioProcessor::readDelay (int channel, float delaySamples) const
{
    // Linear interpolation between the two nearest stored samples
    float readPos = (float) writePos - delaySamples;
    while (readPos < 0.0f)
        readPos += (float) bufferSize;

    const int   i0   = (int) readPos % bufferSize;
    const int   i1   = (i0 + 1) % bufferSize;
    const float frac = readPos - std::floor (readPos);

    const auto& buf = delayBuffers[(size_t) channel];
    return buf[(size_t) i0] + frac * (buf[(size_t) i1] - buf[(size_t) i0]);
}

void ChorusAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = juce::jmin (getTotalNumInputChannels(), (int) delayBuffers.size());
    const int numSamples  = buffer.getNumSamples();

    for (int ch = numChannels; ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, numSamples);

    rateS.setTargetValue     (rateParam->load());
    depthS.setTargetValue    (depthParam->load());
    delayS.setTargetValue    (delayParam->load());
    feedbackS.setTargetValue (feedbackParam->load());
    widthS.setTargetValue    (widthParam->load());
    mixS.setTargetValue      (mixParam->load());

    const double twoPi = juce::MathConstants<double>::twoPi;
    const float  msToSamples = (float) (0.001 * sr);

    for (int i = 0; i < numSamples; ++i)
    {
        const float rate     = rateS.getNextValue();
        const float depthMs  = depthS.getNextValue();
        const float baseMs   = delayS.getNextValue();
        const float feedback = feedbackS.getNextValue();
        const float widthRad = juce::degreesToRadians (widthS.getNextValue());
        const float mix      = mixS.getNextValue() * 0.01f;

        for (int ch = 0; ch < numChannels; ++ch)
        {
            float* data = buffer.getWritePointer (ch);
            const float in = data[i];

            // Right channel's LFO is offset by "Width" for a wide stereo image
            const float offset = (ch == 1) ? widthRad : 0.0f;
            const float lfo = (float) std::sin (lfoPhase + offset);

            const float delayMs = juce::jmax (minDelayMs, baseMs + depthMs * 0.5f * (1.0f + lfo));
            const float wet = readDelay (ch, delayMs * msToSamples);

            delayBuffers[(size_t) ch][(size_t) writePos] = in + feedback * wet;
            data[i] = in * (1.0f - mix) + wet * mix;
        }

        if (++writePos >= bufferSize)
            writePos = 0;

        lfoPhase += twoPi * rate / sr;
        if (lfoPhase >= twoPi)
            lfoPhase -= twoPi;
    }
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
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* ChorusAudioProcessor::createEditor()
{
    return new ChorusAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ChorusAudioProcessor();
}
