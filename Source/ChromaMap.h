#pragma once

#include "PluginProcessor.h"
#include "ChromaAnalyzer.h"

// The chromesthesia map: shows the plugin's output as colour.
//
//  Left:  a note wheel. Twelve segments, one per note, arranged around the
//         circle of fifths. A segment glows brighter the louder that note is;
//         the centre shows the strongest note.
//  Right: a scrolling spectrogram from C1 to C8. Time runs left to right, pitch
//         bottom to top, brightness is loudness, and every note line is painted
//         in its note's colour (hot spots bloom toward white).
class ChromaMap : public juce::Component, private juce::Timer
{
public:
    explicit ChromaMap (ChorusAudioProcessor&);
    ~ChromaMap() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static juce::Colour colourForNote (int pitchClass, float brightness, float saturation = 0.9f);

    // Spectrogram range: C1 .. C8, the musically useful part of the spectrum
    static constexpr float specMinHz = 32.7032f;
    static constexpr float specMaxHz = 4186.01f;

private:
    void timerCallback() override;
    void drawWheel (juce::Graphics&, juce::Rectangle<float> area) const;
    void drawSpectrogramFrame (juce::Graphics&) const;
    void addSpectrogramColumns (int count);
    float yForHz (float hz) const;
    juce::Colour pixelColour (float hz) const;

    static constexpr int framesPerSecond = 30;
    static constexpr int pixelsPerFrame  = 2;

    ChorusAudioProcessor& processor;
    ChromaAnalyzer analyzer;
    std::vector<float> scratch = std::vector<float> (8192, 0.0f);
    juce::Image spectrogram;
    std::vector<float> rowHz;
    juce::Rectangle<int> wheelArea, spectroArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChromaMap)
};
