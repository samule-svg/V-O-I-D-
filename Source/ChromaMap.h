#pragma once

#include "PluginProcessor.h"
#include "ChromaAnalyzer.h"

// The chromesthesia map: shows the plugin's output as colour.
//
//  Left:  a note wheel. Twelve segments, one per note, arranged around the
//         circle of fifths. A segment glows brighter the louder that note is;
//         the centre shows the strongest note.
//  Right: a scrolling spectrogram. Time runs left to right, pitch runs bottom
//         to top, brightness is loudness, and every pitch is painted in its
//         note's colour, so you can watch the chorus spread and shimmer notes.
class ChromaMap : public juce::Component, private juce::Timer
{
public:
    explicit ChromaMap (ChorusAudioProcessor&);
    ~ChromaMap() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static juce::Colour colourForNote (int pitchClass, float brightness);

private:
    void timerCallback() override;
    void drawWheel (juce::Graphics&, juce::Rectangle<float> area) const;
    void drawSpectrogramGrid (juce::Graphics&) const;
    void addSpectrogramColumns (int count);
    float yForHz (float hz) const;

    static constexpr float specMinHz = 40.0f;
    static constexpr float specMaxHz = 16000.0f;
    static constexpr int   framesPerSecond = 30;
    static constexpr int   pixelsPerFrame  = 2;

    ChorusAudioProcessor& processor;
    ChromaAnalyzer analyzer;
    std::vector<float> scratch = std::vector<float> (8192, 0.0f);
    juce::Image spectrogram;
    std::vector<juce::Colour> rowColours;   // colour of each spectrogram row's note
    std::vector<float> rowHz;
    juce::Rectangle<int> wheelArea, spectroArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChromaMap)
};
