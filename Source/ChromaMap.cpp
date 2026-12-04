#include "ChromaMap.h"

namespace
{
    const juce::Colour background (0xff12151d);
    constexpr float twoPi = juce::MathConstants<float>::twoPi;
}

ChromaMap::ChromaMap (ChorusAudioProcessor& p) : processor (p)
{
    setOpaque (true);
    analyzer.setSampleRate (processor.getVisualiserSampleRate());
    processor.discardVisualiserSamples();
    startTimerHz (framesPerSecond);
}

ChromaMap::~ChromaMap()
{
    stopTimer();
}

juce::Colour ChromaMap::colourForNote (int pitchClass, float brightness)
{
    return juce::Colour::fromHSV (ChromaAnalyzer::hueOf (pitchClass), 0.85f,
                                  juce::jlimit (0.0f, 1.0f, brightness), 1.0f);
}

void ChromaMap::resized()
{
    auto area = getLocalBounds().reduced (8);
    wheelArea = area.removeFromLeft (area.getHeight());
    area.removeFromLeft (10);
    spectroArea = area;

    // Fresh, black spectrogram at the new size
    if (spectroArea.getWidth() > 0 && spectroArea.getHeight() > 1)
    {
        spectrogram = juce::Image (juce::Image::RGB, spectroArea.getWidth(), spectroArea.getHeight(), true);

        // Pre-compute each row's frequency and note colour (they never change)
        const int h = spectroArea.getHeight();
        rowHz.resize ((size_t) h);
        rowColours.resize ((size_t) h);
        for (int y = 0; y < h; ++y)
        {
            const float proportion = 1.0f - (float) y / (float) (h - 1);   // 0 = bottom
            const float hz = specMinHz * std::pow (specMaxHz / specMinHz, proportion);
            rowHz[(size_t) y] = hz;
            rowColours[(size_t) y] = colourForNote (ChromaAnalyzer::pitchClassOf (hz), 1.0f);
        }
    }
    else
    {
        spectrogram = {};
        rowHz.clear();
        rowColours.clear();
    }
}

void ChromaMap::timerCallback()
{
    analyzer.setSampleRate (processor.getVisualiserSampleRate());

    int got = 0;
    while ((got = processor.readVisualiserSamples (scratch.data(), (int) scratch.size())) > 0)
        analyzer.pushSamples (scratch.data(), got);

    analyzer.analyse();
    addSpectrogramColumns (pixelsPerFrame);
    repaint();
}

void ChromaMap::addSpectrogramColumns (int count)
{
    if (! spectrogram.isValid())
        return;

    const int w = spectrogram.getWidth(), h = spectrogram.getHeight();
    count = juce::jlimit (1, w, count);

    // Scroll left, then paint the new columns on the right
    if (w > count)
        spectrogram.moveImageSection (0, 0, count, 0, w - count, h);

    juce::Image::BitmapData pixels (spectrogram, w - count, 0, count, h, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y)
    {
        const float db = analyzer.getLevelDbAt (rowHz[(size_t) y]);
        const float level = juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 80.0f);   // -90 dB dark .. -10 dB full
        const auto colour = juce::Colours::black.interpolatedWith (rowColours[(size_t) y], level * level);
        for (int x = 0; x < count; ++x)
            pixels.setPixelColour (x, y, colour);
    }
}

float ChromaMap::yForHz (float hz) const
{
    const float proportion = std::log (hz / specMinHz) / std::log (specMaxHz / specMinHz);
    return (float) spectroArea.getBottom() - proportion * (float) (spectroArea.getHeight() - 1);
}

void ChromaMap::paint (juce::Graphics& g)
{
    g.fillAll (background);

    if (spectrogram.isValid())
        g.drawImageAt (spectrogram, spectroArea.getX(), spectroArea.getY());

    drawSpectrogramGrid (g);
    drawWheel (g, wheelArea.toFloat());
}

void ChromaMap::drawSpectrogramGrid (juce::Graphics& g) const
{
    // A faint line at every C, labelled with its octave (C1 ... C9)
    g.setFont (juce::FontOptions (11.0f));
    for (int octave = 1; octave <= 9; ++octave)
    {
        const float hz = 16.3516f * std::pow (2.0f, (float) octave);
        if (hz < specMinHz || hz > specMaxHz)
            continue;

        const float y = yForHz (hz);
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawHorizontalLine ((int) y, (float) spectroArea.getX(), (float) spectroArea.getRight());
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawText ("C" + juce::String (octave), spectroArea.getX() + 3, (int) y - 13, 30, 12,
                    juce::Justification::left);
    }

    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.drawRect (spectroArea);
}

void ChromaMap::drawWheel (juce::Graphics& g, juce::Rectangle<float> area) const
{
    const auto square = area.withSizeKeepingCentre (juce::jmin (area.getWidth(), area.getHeight()),
                                                    juce::jmin (area.getWidth(), area.getHeight())).reduced (2.0f);
    const auto centre = square.getCentre();
    const float outerR = square.getWidth() * 0.5f;
    const float innerR = outerR * 0.52f;
    const float labelR = (outerR + innerR) * 0.5f;
    const float segment = twoPi / 12.0f;

    g.setFont (juce::FontOptions (juce::jmax (9.0f, outerR * 0.14f), juce::Font::bold));

    // Walk the circle of fifths clockwise from C at the top: C G D A E B F# C# G# D# A# F
    for (int step = 0; step < 12; ++step)
    {
        const int pc = (step * 7) % 12;
        const float level = analyzer.getChroma (pc);
        const float start = ((float) step - 0.5f) * segment;

        juce::Path slice;
        slice.addPieSegment (square, start, start + segment, innerR / outerR);

        g.setColour (colourForNote (pc, 0.16f + 0.84f * level));
        g.fillPath (slice);
        g.setColour (background);
        g.strokePath (slice, juce::PathStrokeType (1.5f));

        const float mid = start + segment * 0.5f;
        const juce::Point<float> labelPos (centre.x + labelR * std::sin (mid), centre.y - labelR * std::cos (mid));
        g.setColour (level > 0.6f ? juce::Colours::black.withAlpha (0.8f) : juce::Colours::white.withAlpha (0.75f));
        g.drawText (ChromaAnalyzer::noteName (pc),
                    juce::Rectangle<float> (40.0f, 20.0f).withCentre (labelPos),
                    juce::Justification::centred);
    }

    // Centre: the strongest note right now
    const int dominant = analyzer.getDominantPitchClass();
    const float strength = analyzer.getChroma (dominant);
    const auto core = juce::Rectangle<float> (innerR * 1.8f, innerR * 1.8f).withCentre (centre);

    g.setColour (strength > 0.05f ? colourForNote (dominant, 0.2f + 0.8f * strength)
                                  : juce::Colour (0xff1e2230));
    g.fillEllipse (core);

    g.setColour (strength > 0.6f ? juce::Colours::black.withAlpha (0.85f) : juce::Colours::white);
    g.setFont (juce::FontOptions (innerR * 0.6f, juce::Font::bold));
    g.drawText (strength > 0.05f ? juce::String (ChromaAnalyzer::noteName (dominant)) : juce::String ("-"),
                core, juce::Justification::centred);
}
