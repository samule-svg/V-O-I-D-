#include "HarmonyPanel.h"

const juce::Colour HarmonyPanel::accent (0xffff4d5e);   // pedal red

namespace
{
    const juce::Colour pill       (0xff15171d);   // a step above the black panel
    const juce::Colour textBright (0xffe8ecf4);
    const juce::Colour textDim    (0xff8a93a6);
    const juce::Colour ledOff     (0xff3a1a1f);
    const juce::Colour ledDim     (0xff7a2630);

    // Narrow up/down triangle like the pedal's interval arrows
    void drawArrow (juce::Graphics& g, juce::Rectangle<float> box, bool up)
    {
        juce::Path p;
        if (up) p.addTriangle (box.getCentreX(), box.getY(), box.getRight(), box.getBottom(), box.getX(), box.getBottom());
        else    p.addTriangle (box.getX(), box.getY(), box.getRight(), box.getY(), box.getCentreX(), box.getBottom());
        g.fillPath (p);
    }

    // A flat sign (like the pedal's "b3RD") at x, vertically centred on centreY, sized to
    // sit with text of the given height. Uses the current colour; returns its width.
    float drawFlat (juce::Graphics& g, float x, float centreY, float fontHeight)
    {
        const float w = fontHeight * 0.5f, stroke = fontHeight * 0.12f;
        const float stemX = x + w * 0.18f;
        const float top = centreY - fontHeight * 0.46f, bottom = centreY + fontHeight * 0.34f;

        juce::Path flat;
        flat.startNewSubPath (stemX, top);
        flat.lineTo (stemX, bottom);
        flat.cubicTo (stemX + w * 1.05f, bottom - fontHeight * 0.08f,      // bowl out to the right...
                      stemX + w * 0.95f, centreY - fontHeight * 0.38f,
                      stemX, centreY - fontHeight * 0.06f);                 // ...and back to the stem
        g.strokePath (flat, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return w;
    }

    void drawLed (juce::Graphics& g, juce::Point<float> centre, float radius, juce::Colour colour, bool glow)
    {
        if (glow)
        {
            g.setColour (colour.withAlpha (0.28f));
            g.fillEllipse (juce::Rectangle<float> (radius * 4.0f, radius * 4.0f).withCentre (centre));
        }
        g.setColour (colour);
        g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (centre));
        g.setColour (juce::Colours::white.withAlpha (glow ? 0.55f : 0.12f));   // little highlight
        g.fillEllipse (juce::Rectangle<float> (radius * 0.8f, radius * 0.8f).withCentre (centre.translated (-radius * 0.3f, -radius * 0.3f)));
    }
}

// ---- LED switch -----------------------------------------------------------------

LedToggle::LedToggle (const juce::String& name, juce::Colour accentColour)
    : juce::Button (name), accent (accentColour)
{
    setClickingTogglesState (true);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void LedToggle::paintButton (juce::Graphics& g, bool isMouseOver, bool)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = getToggleState();
    g.setColour (pill);
    g.fillRoundedRectangle (b, b.getHeight() * 0.5f);
    g.setColour (on ? accent.withAlpha (0.8f) : juce::Colours::white.withAlpha (isMouseOver ? 0.18f : 0.08f));
    g.drawRoundedRectangle (b, b.getHeight() * 0.5f, 1.0f);

    drawLed (g, { b.getX() + b.getHeight() * 0.5f + 2.0f, b.getCentreY() }, 4.5f,
             on ? accent : accent.withMultipliedSaturation (0.6f).withMultipliedBrightness (0.25f), on);

    g.setColour (on ? textBright : textDim);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (on ? "ON" : "OFF", b.withTrimmedLeft (b.getHeight()), juce::Justification::centred);
}

// ---- Panel ----------------------------------------------------------------------

HarmonyPanel::HarmonyPanel (ChorusAudioProcessor& p) : processor (p), onButton ("Harmony On", accent)
{
    // Interval rows: driven by the choice parameter, set by clicking a row
    if (auto* param = processor.apvts.getParameter ("harmonyinterval"))
    {
        intervalAttachment = std::make_unique<juce::ParameterAttachment> (*param, [this] (float v)
        {
            selected = juce::jlimit (0, HarmonyEngine::numIntervals - 1, juce::roundToInt (v));
            repaint();
        });
        intervalAttachment->sendInitialUpdate();
    }

    addAndMakeVisible (onButton);
    onButton.onStateChange = [this] { repaint(); };
    onAttachment = std::make_unique<ButtonAttachment> (processor.apvts, "harmony", onButton);

    pedal.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    pedal.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
    pedal.setMouseDragSensitivity (220);
    pedal.getProperties().set ("accent", (juce::int64) accent.getARGB());
    pedal.onValueChange = [this] { repaint(); };
    addAndMakeVisible (pedal);
    pedalAttachment = std::make_unique<SliderAttachment> (processor.apvts, "harmonypedal", pedal);
    pedal.setDoubleClickReturnValue (true, 0.0);

    pedalLabel.setText ("PEDAL", juce::dontSendNotification);
    pedalLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    pedalLabel.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (pedalLabel);
}

HarmonyPanel::~HarmonyPanel() = default;

void HarmonyPanel::resized()
{
    auto area = getLocalBounds();
    auto right = area.removeFromRight (juce::jmin (112, area.getWidth() / 3));
    area.removeFromRight (10);

    // Nine rows, like the pedal
    const int rowHeight = area.getHeight() / HarmonyEngine::numIntervals;
    for (int i = 0; i < HarmonyEngine::numIntervals; ++i)
        rows[(size_t) i] = area.withY (area.getY() + i * rowHeight).withHeight (rowHeight).reduced (0, 2);

    onButton.setBounds (right.removeFromBottom (28).reduced (6, 0));
    right.removeFromBottom (8);

    // Label, knob (square, plus its value box) and HEEL/TOE caption as one group,
    // centred in the space above the switch, so the knob doesn't float in a gap
    const int knobHeight = right.getWidth() + 20;
    auto group = right.withSizeKeepingCentre (right.getWidth(), juce::jmin (right.getHeight(), 18 + knobHeight + 14));
    pedalLabel.setBounds (group.removeFromTop (18));
    heelToeCaption = group.removeFromBottom (14);
    pedal.setBounds (group);
}

void HarmonyPanel::paint (juce::Graphics& g)
{
    for (int i = 0; i < HarmonyEngine::numIntervals; ++i)
        drawRow (g, i);

    // Heel / toe under the knob, like the pedal's treadle picture
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.setColour (accent.withAlpha (0.8f));
    g.drawText ("HEEL", heelToeCaption.withTrimmedLeft (6), juce::Justification::centredLeft);
    g.setColour (textBright.withAlpha (0.8f));
    g.drawText ("TOE", heelToeCaption.withTrimmedRight (6), juce::Justification::centredRight);
}

void HarmonyPanel::drawRow (juce::Graphics& g, int index) const
{
    const auto r = rows[(size_t) index].toFloat();
    const auto& iv = HarmonyEngine::intervals()[(size_t) index];
    const bool isSelected = index == selected;
    const bool on = onButton.getToggleState();
    const float pos = (float) (pedal.getValue() / 100.0);

    g.setColour (pill.brighter (index == hovered ? 0.15f : 0.0f));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    if (isSelected)
    {
        g.setColour (accent.withAlpha (on ? 0.7f : 0.3f));
        g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
    }

    // LED: lit on the selected row (bright when Harmony is on)
    const float ledR = juce::jmin (4.5f, r.getHeight() * 0.22f);
    drawLed (g, { r.getX() + r.getHeight() * 0.5f + 2.0f, r.getCentreY() }, ledR,
             isSelected ? (on ? accent : ledDim) : ledOff, isSelected && on);

    // Heel interval (red) and toe interval (white). On the selected row the pedal
    // position fades brightness from one to the other.
    const float heelAlpha = isSelected ? 1.0f - 0.55f * pos : 0.75f;
    const float toeAlpha  = isSelected ? 0.45f + 0.55f * pos : 0.85f;
    auto content = r.withTrimmedLeft (r.getHeight() + 4.0f).withTrimmedRight (8.0f);
    const float half = content.getWidth() * 0.5f;
    const float arrowH = r.getHeight() * 0.48f, arrowW = arrowH * 0.5f;
    g.setFont (juce::FontOptions (r.getHeight() * 0.56f, juce::Font::bold));

    const float fontHeight = r.getHeight() * 0.56f;
    auto drawInterval = [&] (juce::Rectangle<float> box, int semis, const char* name, juce::Colour colour)
    {
        g.setColour (colour);
        drawArrow (g, juce::Rectangle<float> (arrowW, arrowH).withPosition (box.getX(), box.getCentreY() - arrowH * 0.5f), semis > 0);
        auto textBox = box.withTrimmedLeft (arrowW + 3.0f);

        // "b3RD": the flat sign is drawn as a shape, not a font character, so it shows
        // on every system (many default fonts have no flat glyph and draw nothing)
        if (name[0] == 'b')
        {
            const float w = drawFlat (g, textBox.getX(), textBox.getCentreY(), fontHeight);
            textBox = textBox.withTrimmedLeft (w + 1.5f);
            ++name;
        }
        g.drawText (name, textBox, juce::Justification::centredLeft);
    };
    drawInterval (content.withWidth (half), iv.heelSemitones, iv.heelName, accent.withAlpha (heelAlpha));
    drawInterval (content.withTrimmedLeft (half), iv.toeSemitones, iv.toeName, textBright.withAlpha (toeAlpha));
}

int HarmonyPanel::rowAt (juce::Point<int> p) const
{
    for (int i = 0; i < HarmonyEngine::numIntervals; ++i)
        if (rows[(size_t) i].contains (p))
            return i;
    return -1;
}

void HarmonyPanel::mouseDown (const juce::MouseEvent& e)
{
    const int row = rowAt (e.getPosition());
    if (row >= 0 && intervalAttachment != nullptr)
        intervalAttachment->setValueAsCompleteGesture ((float) row);
}

void HarmonyPanel::mouseMove (const juce::MouseEvent& e)
{
    const int row = rowAt (e.getPosition());
    setMouseCursor (row >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    if (row != hovered)
    {
        hovered = row;
        repaint();
    }
}

void HarmonyPanel::mouseExit (const juce::MouseEvent&)
{
    hovered = -1;
    repaint();
}
