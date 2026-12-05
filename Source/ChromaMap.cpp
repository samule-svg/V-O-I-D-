#include "ChromaMap.h"

namespace
{
    const juce::Colour panelTop    (0xff0b0c10);
    const juce::Colour panelBottom (0xff060709);
    const juce::Colour plotBack    (0xff020203);
    const juce::Colour hairline    (0x1affffff);
    constexpr float twoPi = juce::MathConstants<float>::twoPi;
    constexpr float cornerRadius = 8.0f;
}

ChromaMap::ChromaMap (ChorusAudioProcessor& p) : processor (p)
{
    setOpaque (false);
    analyzer.setSampleRate (processor.getVisualiserSampleRate());
    processor.discardVisualiserSamples();

    if (auto* param = processor.apvts.getParameter ("reference"))
    {
        referenceAttachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float hz)
        {
            referenceHz = hz;
            analyzer.setReferenceHz (hz);
            repaint();
        });
        referenceAttachment->sendInitialUpdate();
    }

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
    chromaticArea = area.removeFromRight (area.getHeight());
    area.removeFromRight (16);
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
    const int pc = analyzer.noteOf (analyzer.getPeakHzNear (hz));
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
    drawChromaticCircle (g);
}

// ---- Chromatic circle: tuning reference -----------------------------------------

namespace
{
    struct CircleGeometry
    {
        juce::Point<float> centre;
        float outerR = 0.0f, innerR = 0.0f;
    };

    CircleGeometry geometryFor (juce::Rectangle<int> area)
    {
        const auto a = area.toFloat();
        const float side = juce::jmin (a.getWidth(), a.getHeight());
        const auto square = a.withSizeKeepingCentre (side, side).reduced (10.0f);
        return { square.getCentre(), square.getWidth() * 0.5f, square.getWidth() * 0.5f * 0.6f };
    }
}

void ChromaMap::drawChromaticCircle (juce::Graphics& g) const
{
    const auto geo = geometryFor (chromaticArea);
    const auto centre = geo.centre;
    const float outerR = geo.outerR, innerR = geo.innerR;
    const float segment = twoPi / 12.0f;
    const float gap = 0.035f;
    const float cents = referenceCents();
    const float rotation = cents / 100.0f * segment;   // one segment per semitone
    auto polar = [centre] (float r, float angle) { return juce::Point<float> (centre.x + r * std::sin (angle), centre.y - r * std::cos (angle)); };

    g.setColour (juce::Colours::white.withAlpha (draggingCircle ? 0.07f : 0.035f));
    g.fillEllipse (juce::Rectangle<float> (outerR * 2.0f + 8.0f, outerR * 2.0f + 8.0f).withCentre (centre));

    // Fixed index mark at the top: C sits here at A4 = 440 Hz
    {
        juce::Path mark;
        const auto tip = polar (outerR + 2.0f, 0.0f);
        mark.addTriangle (tip.x, tip.y, tip.x - 5.0f, tip.y - 8.0f, tip.x + 5.0f, tip.y - 8.0f);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.fillPath (mark);
    }

    // Segments in chromatic order, rotated by the reference offset
    g.setFont (juce::FontOptions (juce::jmax (9.0f, outerR * 0.12f), juce::Font::bold));
    for (int pc = 0; pc < 12; ++pc)
    {
        const float level = analyzer.getChroma (pc);
        const float start = ((float) pc - 0.5f) * segment + rotation + gap * 0.5f;
        const float end = start + segment - gap;

        juce::Path slice;
        slice.addPieSegment (juce::Rectangle<float> (outerR * 2.0f, outerR * 2.0f).withCentre (centre), start, end, innerR / outerR);
        const float v = 0.13f + 0.87f * level;
        const auto rim = polar (outerR, (start + end) * 0.5f);
        g.setGradientFill (juce::ColourGradient (colourForNote (pc, v * 0.55f), centre.x, centre.y,
                                                 colourForNote (pc, v), rim.x, rim.y, true));
        g.fillPath (slice);

        g.setColour (level > 0.65f ? juce::Colours::black.withAlpha (0.75f) : juce::Colours::white.withAlpha (0.55f + 0.4f * level));
        g.drawText (ChromaAnalyzer::noteName (pc),
                    juce::Rectangle<float> (40.0f, 20.0f).withCentre (polar ((outerR + innerR) * 0.5f, (start + end) * 0.5f)),
                    juce::Justification::centred);
    }

    // Needle: where the strongest note actually sits against the reference
    const int dominant = analyzer.getDominantPitchClass();
    const float noteCents = analyzer.getDominantCents();
    const bool hasReading = std::isfinite (noteCents);
    if (hasReading)
    {
        const float angle = ((float) dominant + noteCents / 100.0f) * segment + rotation;
        const bool inTune = std::abs (noteCents) < 5.0f;
        const auto needleColour = inTune ? juce::Colour (0xff5ee08a) : juce::Colours::white;
        g.setColour (needleColour);
        g.drawLine ({ polar (innerR - 4.0f, angle), polar (outerR + 6.0f, angle) }, 2.0f);
        g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (polar (outerR + 6.0f, angle)));
    }

    // Centre readout
    const float coreR = innerR * 0.92f;
    const auto core = juce::Rectangle<float> (coreR * 2.0f, coreR * 2.0f).withCentre (centre);
    g.setColour (juce::Colour (0xff040506));
    g.fillEllipse (core);
    g.setColour (juce::Colours::white.withAlpha (draggingCircle ? 0.35f : 0.12f));
    g.drawEllipse (core.reduced (1.0f), 1.5f);

    auto lines = core.reduced (coreR * 0.18f, coreR * 0.28f);
    const float lineH = lines.getHeight() / 4.0f;
    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.setFont (juce::FontOptions (juce::jmax (8.0f, coreR * 0.17f), juce::Font::bold));
    g.drawText ("A4", lines.removeFromTop (lineH), juce::Justification::centred);

    g.setColour (juce::Colour (0xffe8ecf4));
    g.setFont (juce::FontOptions (juce::jmax (11.0f, coreR * 0.3f), juce::Font::bold));
    g.drawText (juce::String (referenceHz, 1) + " Hz", lines.removeFromTop (lineH * 1.3f), juce::Justification::centred);

    const juce::String centSign = juce::String::fromUTF8 ("\xc2\xa2");
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.setFont (juce::FontOptions (juce::jmax (8.0f, coreR * 0.17f)));
    const int roundedCents = juce::roundToInt (cents);
    g.drawText ((roundedCents > 0 ? "+" : "") + juce::String (roundedCents) + " " + centSign,
                lines.removeFromTop (lineH * 0.85f), juce::Justification::centred);

    if (hasReading)
    {
        const int c = juce::roundToInt (noteCents);
        g.setColour (colourForNote (dominant, 0.95f, 0.6f));
        g.setFont (juce::FontOptions (juce::jmax (8.0f, coreR * 0.18f), juce::Font::bold));
        g.drawText (juce::String (ChromaAnalyzer::noteName (dominant)) + "  " + (c > 0 ? "+" : "") + juce::String (c) + centSign,
                    lines, juce::Justification::centred);
    }
}

bool ChromaMap::isOverChromaticCircle (juce::Point<float> p) const
{
    const auto geo = geometryFor (chromaticArea);
    return p.getDistanceFrom (geo.centre) <= geo.outerR + 8.0f;
}

float ChromaMap::angleAt (juce::Point<float> p) const
{
    const auto c = geometryFor (chromaticArea).centre;
    return std::atan2 (p.x - c.x, c.y - p.y);   // 0 at 12 o'clock, clockwise
}

void ChromaMap::setReferenceFromCents (float cents, bool asCompleteGesture)
{
    if (referenceAttachment == nullptr)
        return;
    const float hz = juce::jlimit (ChromaAnalyzer::minReferenceHz, ChromaAnalyzer::maxReferenceHz,
                                   440.0f * std::pow (2.0f, cents / 1200.0f));
    if (asCompleteGesture)
        referenceAttachment->setValueAsCompleteGesture (hz);
    else
        referenceAttachment->setValueAsPartOfGesture (hz);
}

void ChromaMap::mouseDown (const juce::MouseEvent& e)
{
    if (referenceAttachment == nullptr || ! isOverChromaticCircle (e.position))
        return;
    draggingCircle = true;
    lastDragAngle = angleAt (e.position);
    dragCents = referenceCents();
    referenceAttachment->beginGesture();
    repaint();
}

void ChromaMap::mouseDrag (const juce::MouseEvent& e)
{
    if (! draggingCircle)
        return;
    const float angle = angleAt (e.position);
    const float delta = std::remainder (angle - lastDragAngle, twoPi);   // shortest way round
    lastDragAngle = angle;

    // One segment (30 degrees) = 100 cents; Shift = 10x finer
    const float centsPerRadian = 100.0f / (twoPi / 12.0f);
    dragCents += delta * centsPerRadian * (e.mods.isShiftDown() ? 0.1f : 1.0f);
    const float maxCents = 1200.0f * std::log2 (ChromaAnalyzer::maxReferenceHz / 440.0f);
    const float minCents = 1200.0f * std::log2 (ChromaAnalyzer::minReferenceHz / 440.0f);
    dragCents = juce::jlimit (minCents, maxCents, dragCents);
    setReferenceFromCents (dragCents, false);
}

void ChromaMap::mouseUp (const juce::MouseEvent&)
{
    if (! draggingCircle)
        return;
    draggingCircle = false;
    if (referenceAttachment != nullptr)
        referenceAttachment->endGesture();
    repaint();
}

void ChromaMap::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (isOverChromaticCircle (e.position))
        setReferenceFromCents (0.0f, true);   // back to A4 = 440 Hz
}

void ChromaMap::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (isOverChromaticCircle (e.position) ? juce::MouseCursor::DraggingHandCursor
                                                        : juce::MouseCursor::NormalCursor);
}

void ChromaMap::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    if (! isOverChromaticCircle (e.position))
        return;
    // About 1 Hz per wheel notch at 440 (Shift: 0.1 Hz)
    const float step = (wheel.isReversed ? -wheel.deltaY : wheel.deltaY) * 4.0f * 3.93f * (e.mods.isShiftDown() ? 0.1f : 1.0f);
    setReferenceFromCents (referenceCents() + step, true);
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
            const float hz = ChromaAnalyzer::cFrequency (octave, referenceHz);
            if (hz < specMinHz || hz > specMaxHz)
                continue;
            const float y = yForHz (hz);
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
        const float hz = ChromaAnalyzer::cFrequency (octave, referenceHz);
        if (hz < specMinHz * 0.97f || hz > specMaxHz * 1.03f)
            continue;
        const float y = yForHz (hz);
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

    g.setColour (juce::Colour (0xff040506));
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
