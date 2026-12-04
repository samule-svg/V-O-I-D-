#include "ChromaMap.h"

namespace
{
    const juce::Colour panelTop    (0xff151a25);
    const juce::Colour panelBottom (0xff0c0f15);
    const juce::Colour plotBack    (0xff07090d);
    const juce::Colour hairline    (0x1affffff);
    constexpr float twoPi = juce::MathConstants<float>::twoPi;
    constexpr float cornerRadius = 8.0f;
}

ChromaMap::ChromaMap (ChorusAudioProcessor& p) : processor (p)
{
    setOpaque (false);
    analyzer.setSampleRate (processor.getVisualiserSampleRate());
    processor.discardVisualiserSamples();
    startTimerHz (framesPerSecond);
}

ChromaMap::~ChromaMap()
{
    stopTimer();
}

juce::Colour ChromaMap::colourForNote (int pitchClass, float brightness, float saturation)
{
    return juce::Colour::fromHSV (ChromaAnalyzer::hueOf (pitchClass), juce::jlimit (0.0f, 1.0f, saturation),
                                  juce::jlimit (0.0f, 1.0f, brightness), 1.0f);
}

void ChromaMap::resized()
{
    auto area = getLocalBounds().reduced (12);
    wheelArea = area.removeFromLeft (area.getHeight());
    area.removeFromLeft (16);
    area.removeFromLeft (26);           // gutter for the note labels
    spectroArea = area;

    if (spectroArea.getWidth() > 0 && spectroArea.getHeight() > 1)
    {
        spectrogram = juce::Image (juce::Image::RGB, spectroArea.getWidth(), spectroArea.getHeight(), true);
        spectrogram.clear (spectrogram.getBounds(), plotBack);

        const int h = spectroArea.getHeight();
        rowHz.resize ((size_t) h);
        for (int y = 0; y < h; ++y)
        {
            const float proportion = 1.0f - (float) y / (float) (h - 1);   // 0 = bottom
            rowHz[(size_t) y] = specMinHz * std::pow (specMaxHz / specMinHz, proportion);
        }
    }
    else
    {
        spectrogram = {};
        rowHz.clear();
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

juce::Colour ChromaMap::pixelColour (float hz) const
{
    // -84 dB is black, -18 dB and up is full brightness
    const float level = juce::jlimit (0.0f, 1.0f, (analyzer.getLevelDbAt (hz) + 84.0f) / 66.0f);
    const float v = std::pow (level, 1.6f);
    if (v <= 0.002f)
        return plotBack;

    // Colour comes from the note this pixel's peak belongs to; the loudest spots
    // lose some saturation so they bloom toward white, like a light source.
    const int pc = ChromaAnalyzer::pitchClassOf (analyzer.getPeakHzNear (hz));
    const auto c = colourForNote (pc, v, 0.95f - 0.55f * v * v * v);
    return plotBack.interpolatedWith (c, juce::jmin (1.0f, v * 1.4f));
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
        const auto colour = pixelColour (rowHz[(size_t) y]);
        for (int x = 0; x < count; ++x)
            pixels.setPixelColour (x, y, colour);
    }
}

float ChromaMap::yForHz (float hz) const
{
    const float proportion = std::log (hz / specMinHz) / std::log (specMaxHz / specMinHz);
    return (float) spectroArea.getBottom() - 1.0f - proportion * (float) (spectroArea.getHeight() - 1);
}

void ChromaMap::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();

    // Panel with a soft vertical gradient and a hairline border
    g.setGradientFill (juce::ColourGradient (panelTop, 0.0f, bounds.getY(), panelBottom, 0.0f, bounds.getBottom(), false));
    g.fillRoundedRectangle (bounds, cornerRadius);
    g.setColour (hairline);
    g.drawRoundedRectangle (bounds.reduced (0.5f), cornerRadius, 1.0f);

    drawSpectrogramFrame (g);
    drawWheel (g, wheelArea.toFloat());
}

void ChromaMap::drawSpectrogramFrame (juce::Graphics& g) const
{
    const auto plot = spectroArea.toFloat();

    {
        // Spectrogram clipped to rounded corners
        juce::Graphics::ScopedSaveState state (g);
        juce::Path clip;
        clip.addRoundedRectangle (plot, 5.0f);
        g.reduceClipRegion (clip);

        g.setColour (plotBack);
        g.fillRect (plot);
        if (spectrogram.isValid())
            g.drawImageAt (spectrogram, spectroArea.getX(), spectroArea.getY());

        // Older history fades away to the left
        g.setGradientFill (juce::ColourGradient (plotBack, plot.getX(), 0.0f,
                                                 plotBack.withAlpha (0.0f), plot.getX() + plot.getWidth() * 0.3f, 0.0f, false));
        g.fillRect (plot.withWidth (plot.getWidth() * 0.3f));

        // Octave grid
        for (int octave = 2; octave <= 7; ++octave)
        {
            const float y = yForHz (16.3516f * std::pow (2.0f, (float) octave));
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
        }

        // "Now" edge
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.0f), plot.getRight() - 14.0f, 0.0f,
                                                 juce::Colours::white.withAlpha (0.10f), plot.getRight(), 0.0f, false));
        g.fillRect (plot.withLeft (plot.getRight() - 14.0f));
    }

    g.setColour (hairline);
    g.drawRoundedRectangle (plot.expanded (0.5f), 5.5f, 1.0f);

    // Octave labels in the gutter, each tinted with C's colour
    g.setFont (juce::FontOptions (10.5f));
    for (int octave = 1; octave <= 8; ++octave)
    {
        const float y = yForHz (16.3516f * std::pow (2.0f, (float) octave));
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawText ("C" + juce::String (octave),
                    juce::Rectangle<float> (plot.getX() - 28.0f, y - 7.0f, 24.0f, 14.0f),
                    juce::Justification::centredRight);
    }
}

void ChromaMap::drawWheel (juce::Graphics& g, juce::Rectangle<float> area) const
{
    const float side = juce::jmin (area.getWidth(), area.getHeight());
    const auto square = area.withSizeKeepingCentre (side, side).reduced (6.0f);
    const auto centre = square.getCentre();
    const float outerR = square.getWidth() * 0.5f;
    const float innerR = outerR * 0.56f;
    const float labelR = (outerR + innerR) * 0.5f;
    const float segment = twoPi / 12.0f;
    const float gap = 0.035f;   // radians between segments

    // Faint track behind everything
    g.setColour (juce::Colours::white.withAlpha (0.035f));
    g.fillEllipse (square.expanded (4.0f));

    g.setFont (juce::FontOptions (juce::jmax (9.0f, outerR * 0.13f), juce::Font::bold));

    // Walk the circle of fifths clockwise from C at the top: C G D A E B F# C# G# D# A# F
    for (int step = 0; step < 12; ++step)
    {
        const int pc = (step * 7) % 12;
        const float level = analyzer.getChroma (pc);
        const float start = ((float) step - 0.5f) * segment + gap * 0.5f;
        const float end = start + segment - gap;

        // Glow just outside the segment when the note is sounding
        if (level > 0.25f)
        {
            juce::Path halo;
            halo.addCentredArc (centre.x, centre.y, outerR + 3.0f, outerR + 3.0f, 0.0f, start, end, true);
            g.setColour (colourForNote (pc, 1.0f).withAlpha (0.45f * (level - 0.25f) / 0.75f));
            g.strokePath (halo, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        juce::Path slice;
        slice.addPieSegment (square, start, end, innerR / outerR);

        // Radial gradient: brighter toward the rim
        const float v = 0.13f + 0.87f * level;
        const juce::Point<float> rim (centre.x + outerR * std::sin ((start + end) * 0.5f),
                                      centre.y - outerR * std::cos ((start + end) * 0.5f));
        g.setGradientFill (juce::ColourGradient (colourForNote (pc, v * 0.55f), centre.x, centre.y,
                                                 colourForNote (pc, v), rim.x, rim.y, true));
        g.fillPath (slice);

        const float mid = (start + end) * 0.5f;
        const juce::Point<float> labelPos (centre.x + labelR * std::sin (mid), centre.y - labelR * std::cos (mid));
        g.setColour (level > 0.65f ? juce::Colours::black.withAlpha (0.75f) : juce::Colours::white.withAlpha (0.55f + 0.4f * level));
        g.drawText (ChromaAnalyzer::noteName (pc), juce::Rectangle<float> (40.0f, 20.0f).withCentre (labelPos),
                    juce::Justification::centred);
    }

    // Centre: dark disc, ring and name in the strongest note's colour
    const int dominant = analyzer.getDominantPitchClass();
    const float strength = analyzer.getChroma (dominant);
    const bool active = strength > 0.05f;
    const auto core = juce::Rectangle<float> (innerR * 1.84f, innerR * 1.84f).withCentre (centre);

    g.setColour (juce::Colour (0xff0b0e14));
    g.fillEllipse (core);
    g.setColour (active ? colourForNote (dominant, 0.35f + 0.65f * strength).withAlpha (0.9f)
                        : juce::Colours::white.withAlpha (0.08f));
    g.drawEllipse (core.reduced (1.5f), 2.5f);

    g.setColour (active ? colourForNote (dominant, 0.5f + 0.5f * strength, 0.75f) : juce::Colours::white.withAlpha (0.25f));
    g.setFont (juce::FontOptions (innerR * 0.62f, juce::Font::bold));
    g.drawText (active ? juce::String (ChromaAnalyzer::noteName (dominant)) : juce::String ("-"),
                core.translated (0.0f, -innerR * 0.08f), juce::Justification::centred);

    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.setFont (juce::FontOptions (juce::jmax (8.0f, innerR * 0.15f)));
    g.drawText ("DOMINANT", core.withTrimmedTop (core.getHeight() * 0.62f).withHeight (innerR * 0.22f),
                juce::Justification::centred);
}
