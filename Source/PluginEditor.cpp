#include "PluginEditor.h"
#include "BinaryData.h"

namespace Palette
{
    const juce::Colour background  (0xff000000);   // black
    const juce::Colour panel       (0xff0b0c10);
    const juce::Colour hairline    (0x14ffffff);
    const juce::Colour textBright  (0xffe8ecf4);
    const juce::Colour textDim     (0xff8a93a6);
    const juce::Colour track       (0xff20232b);
    const juce::Colour modulation  (0xff4fc3f7);   // cyan
    const juce::Colour tone        (0xffffb74d);   // amber
    const juce::Colour unison      (0xffb388ff);   // violet
    const juce::Colour output      (0xffcfd8dc);   // light grey
    const juce::Colour propagation (0xff76e08a);   // green
    const juce::Colour shapiro     (0xfff06292);   // pink
}

// ---- Look and feel ------------------------------------------------------------

ChorusLookAndFeel::ChorusLookAndFeel()
{
    setColour (juce::Slider::textBoxTextColourId, Palette::textBright);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxHighlightColourId, Palette::modulation.withAlpha (0.35f));
    setColour (juce::Label::textColourId, Palette::textDim);
    setColour (juce::TextEditor::textColourId, Palette::textBright);
    setColour (juce::TextEditor::backgroundColourId, Palette::panel.brighter (0.1f));
    setColour (juce::TextEditor::outlineColourId, Palette::hairline);
    setColour (juce::TextEditor::focusedOutlineColourId, Palette::modulation.withAlpha (0.6f));
    setColour (juce::CaretComponent::caretColourId, Palette::textBright);
    setColour (juce::ComboBox::backgroundColourId, Palette::panel);
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff2a2e37));
    setColour (juce::ComboBox::textColourId, Palette::textBright);
    setColour (juce::ComboBox::arrowColourId, Palette::textDim);
    setColour (juce::ComboBox::focusedOutlineColourId, Palette::modulation.withAlpha (0.6f));
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff0b0c10));
    setColour (juce::PopupMenu::textColourId, Palette::textBright);
    setColour (juce::PopupMenu::headerTextColourId, Palette::textDim);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::modulation.withAlpha (0.25f));
    setColour (juce::PopupMenu::highlightedTextColourId, Palette::textBright);
    setColour (juce::TextButton::buttonColourId, Palette::panel);
    setColour (juce::TextButton::buttonOnColourId, Palette::panel.brighter (0.2f));
    setColour (juce::TextButton::textColourOffId, Palette::textDim);
    setColour (juce::TextButton::textColourOnId, Palette::textBright);
}

void ChorusLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float sliderPos,
                                          float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f - 8.0f;   // room for the tick scale
    const auto centre = bounds.getCentre();
    const float angle = startAngle + sliderPos * (endAngle - startAngle);
    const float arcWidth = juce::jmax (2.5f, radius * 0.085f);
    const auto accent = juce::Colour ((juce::uint32) (juce::int64) slider.getProperties().getWithDefault ("accent", (juce::int64) Palette::modulation.getARGB()));
    const bool bipolar = (bool) slider.getProperties().getWithDefault ("bipolar", false);
    const bool enabled = slider.isEnabled();
    const bool hot = slider.isMouseOverOrDragging();
    auto onCircle = [centre] (float r, float a) { return centre + juce::Point<float> (std::sin (a), -std::cos (a)) * r; };

    // Tick scale: 11 fine ticks, longer at the ends and the middle
    for (int i = 0; i <= 10; ++i)
    {
        const float a = startAngle + (float) i / 10.0f * (endAngle - startAngle);
        const bool major = i == 0 || i == 5 || i == 10;
        const float r0 = radius + arcWidth * 0.5f + 2.0f;
        g.setColour (juce::Colours::white.withAlpha (major ? 0.38f : 0.16f));
        g.drawLine ({ onCircle (r0, a), onCircle (r0 + (major ? 5.0f : 3.0f), a) }, 1.0f);
    }

    // Track and value arc with square (sharp) ends
    const juce::PathStrokeType arcStroke (arcWidth, juce::PathStrokeType::curved, juce::PathStrokeType::butt);
    juce::Path track;
    track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
    g.setColour (Palette::track);
    g.strokePath (track, arcStroke);

    const float from = bipolar ? (startAngle + endAngle) * 0.5f : startAngle;   // Feedback grows from the middle
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path value;
        value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (enabled ? accent : accent.withSaturation (0.0f));
        g.strokePath (value, arcStroke);
    }

    // Body: flat dark face with a crisp rim (no soft shadow)
    const float bodyR = radius * 0.70f;
    const auto body = juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f).withCentre (centre);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1c1f26), centre.x, body.getY(),
                                             juce::Colour (0xff101216), centre.x, body.getBottom(), false));
    g.fillEllipse (body);
    g.setColour (hot ? juce::Colour (0xff4a505c) : juce::Colour (0xff30343d));
    g.drawEllipse (body.reduced (0.6f), 1.2f);

    // Pointer: a sharp tapered needle from near the centre to the rim, tipped in the accent colour
    const juce::Point<float> dir (std::sin (angle), -std::cos (angle));
    const juce::Point<float> side (-dir.y, dir.x);
    const float baseHalf = juce::jmax (1.6f, bodyR * 0.085f);
    const auto tip = centre + dir * (bodyR * 0.94f);
    const auto base = centre + dir * (bodyR * 0.22f);
    juce::Path needle;
    needle.addTriangle (tip, base + side * baseHalf, base - side * baseHalf);
    g.setColour (Palette::textBright);
    g.fillPath (needle);
    g.setColour (enabled ? accent : accent.withSaturation (0.0f));
    g.drawLine ({ centre + dir * (bodyR * 0.72f), tip }, juce::jmax (1.4f, baseHalf * 0.55f));
}

juce::Label* ChorusLookAndFeel::createSliderTextBox (juce::Slider& slider)
{
    auto* label = LookAndFeel_V4::createSliderTextBox (slider);
    label->setFont (juce::FontOptions (12.5f));
    label->setJustificationType (juce::Justification::centred);
    return label;
}

// ---- Editor -------------------------------------------------------------------

ChorusAudioProcessorEditor::ChorusAudioProcessorEditor (ChorusAudioProcessor& p)
    : AudioProcessorEditor (&p), unisonOn ("Unison On", Palette::unison),
      propagationOn ("Propagation On", Palette::propagation), shapiroOn ("Shapiro On", Palette::shapiro),
      chromaMap (p), harmonyPanel (p), processorRef (p)
{
    setLookAndFeel (&lookAndFeel);

    struct Spec { const char* id; const char* name; juce::Colour accent; bool bipolar; };
    const auto mod = Palette::modulation, tone = Palette::tone, uni = Palette::unison, out = Palette::output;
    const auto prop = Palette::propagation, shap = Palette::shapiro;
    const std::array<Spec, totalKnobs> specs {{
        { "rate", "Rate", mod, false },       { "depth", "Depth", mod, false },
        { "delay", "Delay", mod, false },     { "feedback", "Feedback", mod, true },
        { "width", "Width", mod, false },
        { "drive", "Drive", tone, false },    { "lowcut", "Low Cut", tone, false },
        { "midcut", "Mid Cut", tone, false }, { "midfreq", "Mid Freq", tone, false },
        { "highcut", "High Cut", tone, false }, { "mix", "Mix", tone, false },
        { "unisonvoices", "Voices", uni, false }, { "unisondetune", "Detune", uni, false },
        { "unisonspread", "Spread", uni, false }, { "unisonblend", "Blend", uni, false },
        { "master", "Master", out, false },   { "globalmix", "Mix", out, false },
        { "propdistance", "Distance", prop, false }, { "propspeed", "Speed", prop, false },
        { "proptravel", "Travel", prop, false },     { "proprate", "Rate", prop, false },
        { "propmix", "Mix", prop, false },
        { "shapiromass", "Mass", shap, false },      { "shapiroimpact", "Impact", shap, false },
        { "shapirorate", "Drift", shap, false },     { "shapirolens", "2nd Image", shap, false },
        { "shapiromix", "Mix", shap, false }
    }};

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        const auto& s = specs[i];

        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 90, 20);
        k.slider.setMouseDragSensitivity (220);
        k.slider.getProperties().set ("accent", (juce::int64) s.accent.getARGB());
        k.slider.getProperties().set ("bipolar", s.bipolar);
        addAndMakeVisible (k.slider);

        k.label.setText (juce::String (s.name).toUpperCase(), juce::dontSendNotification);
        k.label.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        k.label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (k.label);

        // Attaching also sets each knob's double-click-to-reset value to the parameter default
        k.attachment = std::make_unique<Attachment> (p.apvts, s.id, k.slider);
        if (auto* param = p.apvts.getParameter (s.id))
            k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    }

    logo1x = juce::ImageCache::getFromMemory (BinaryData::logo_1x_png, BinaryData::logo_1x_pngSize);
    logo2x = juce::ImageCache::getFromMemory (BinaryData::logo_2x_png, BinaryData::logo_2x_pngSize);

    addAndMakeVisible (chromaMap);
    addAndMakeVisible (harmonyPanel);
    addAndMakeVisible (unisonOn);
    unisonOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "unison", unisonOn);
    addAndMakeVisible (propagationOn);
    propagationOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "propagation", propagationOn);
    addAndMakeVisible (shapiroOn);
    shapiroOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "shapiro", shapiroOn);

    // Preset browser: Init, then the presets grouped by category
    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.addItem ("Init", 1);
    juce::String lastCategory;
    for (int i = 1; i < p.getNumPrograms(); ++i)
    {
        const auto category = p.getProgramCategory (i);
        if (category != lastCategory)
        {
            presetBox.addSeparator();
            presetBox.addSectionHeading (category == "Full" ? "FULL PLUGIN" : category.toUpperCase());
            lastCategory = category;
        }
        presetBox.addItem (p.getProgramName (i), i + 1);
    }
    presetBox.setSelectedId (p.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0 && id - 1 != processorRef.getCurrentProgram())
            processorRef.setCurrentProgram (id - 1);
    };
    prevPreset.setTooltip ("Previous preset");
    nextPreset.setTooltip ("Next preset");
    prevPreset.onClick = [this] { stepPreset (-1); };
    nextPreset.onClick = [this] { stepPreset (+1); };
    addAndMakeVisible (presetBox);
    addAndMakeVisible (prevPreset);
    addAndMakeVisible (nextPreset);
    startTimerHz (10);   // keeps the menu in step when the DAW changes preset

    setSize (1070, 980);
}

void ChorusAudioProcessorEditor::stepPreset (int delta)
{
    const int n = processorRef.getNumPrograms();
    processorRef.setCurrentProgram ((processorRef.getCurrentProgram() + delta + n) % n);
    presetBox.setSelectedId (processorRef.getCurrentProgram() + 1, juce::dontSendNotification);
}

void ChorusAudioProcessorEditor::timerCallback()
{
    const int id = processorRef.getCurrentProgram() + 1;
    if (presetBox.getSelectedId() != id)
        presetBox.setSelectedId (id, juce::dontSendNotification);

    // Live physics readouts (only repainted when the numbers shown actually change)
    const auto r = processorRef.getPhysicsReadout();
    auto changed = [] (float a, float b, float tolerance) { return std::abs (a - b) > tolerance; };
    if (changed (r.propagationDelayMs, shownReadout.propagationDelayMs, 0.05f)
        || changed (r.propagationPitchCents, shownReadout.propagationPitchCents, 0.5f))
        repaint (propagationReadoutArea);
    if (changed (r.shapiroDelayMs, shownReadout.shapiroDelayMs, 0.05f)
        || changed (r.shapiroGapMs, shownReadout.shapiroGapMs, 0.05f))
        repaint (shapiroReadoutArea);
}

ChorusAudioProcessorEditor::~ChorusAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ChorusAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (Palette::background);

    // Header: title, then the hand-drawn logo to its right
    auto header = headerArea.withTrimmedBottom (6);
    const juce::Font titleFont (juce::FontOptions (21.0f, juce::Font::bold));
    const juce::String titleText ("THESIA");
    g.setColour (Palette::textBright);
    g.setFont (titleFont);
    g.drawText (titleText, header, juce::Justification::centredLeft);

    // Pick the sharper copy on high-DPI screens; strokes keep the drawing's own weight
    const auto& logo = g.getInternalContext().getPhysicalPixelScaleFactor() >= 1.5f ? logo2x : logo1x;
    if (logo1x.isValid() && logo.isValid())
    {
        const float titleWidth = juce::GlyphArrangement::getStringWidth (titleFont, titleText);
        const float logoHeight = (float) logoDisplayHeight;
        const float logoWidth = logoHeight * (float) logo1x.getWidth() / (float) logo1x.getHeight();
        const juce::Rectangle<float> logoArea ((float) header.getX() + titleWidth + 18.0f,
                                               (float) header.getCentreY() - logoHeight * 0.5f,
                                               logoWidth, logoHeight);
        g.setColour (Palette::textBright);   // ink colour: the image only supplies the stroke shapes
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (logo, logoArea.toNearestInt().toFloat(), juce::RectanglePlacement::stretchToFit, true);
    }

    g.setColour (Palette::textDim);
    g.setFont (juce::FontOptions (12.0f));
    g.drawText ("stereo chorus  |  v" JucePlugin_VersionString, versionArea, juce::Justification::centredRight);
    g.setColour (Palette::hairline);
    g.fillRect (headerArea.withTop (headerArea.getBottom() - 1));

    // Section panels
    auto section = [&g] (juce::Rectangle<int> area, const char* title, juce::Colour accent)
    {
        g.setColour (Palette::panel);
        g.fillRoundedRectangle (area.toFloat(), 8.0f);
        g.setColour (Palette::hairline);
        g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 8.0f, 1.0f);

        auto titleArea = area.reduced (14, 0).removeFromTop (24);
        g.setColour (accent);
        g.fillRoundedRectangle (titleArea.removeFromLeft (3).withSizeKeepingCentre (3, 10).toFloat(), 1.5f);
        titleArea.removeFromLeft (7);
        g.setColour (Palette::textDim);
        g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
        g.drawText (title, titleArea, juce::Justification::centredLeft);
    };
    section (modulationArea, "MODULATION", Palette::modulation);
    section (toneArea, "TONE", Palette::tone);
    section (unisonArea, "UNISON", Palette::unison);
    section (harmonyArea, "HARMONY", HarmonyPanel::accent);
    section (outputArea, "OUTPUT", Palette::output);
    section (propagationArea, "PROPAGATION", Palette::propagation);
    section (shapiroArea, "SHAPIRO DELAY", Palette::shapiro);

    // Live readouts in the panel title rows: what the physics is doing right now
    shownReadout = processorRef.getPhysicsReadout();
    auto readout = [&g] (juce::Rectangle<int> area, const juce::String& text, bool on)
    {
        g.setColour (Palette::textDim.withAlpha (on ? 0.95f : 0.45f));
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (text, area, juce::Justification::centredRight);
    };
    auto ms = [] (float v) { return v < 100.0f ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms"; };
    {
        const int cents = juce::roundToInt (shownReadout.propagationPitchCents);
        readout (propagationReadoutArea,
                 "heard " + ms (shownReadout.propagationDelayMs) + " late  |  Doppler "
                     + (cents > 0 ? "+" : "") + juce::String (cents) + " cents",
                 propagationOn.getToggleState());
    }
    readout (shapiroReadoutArea,
             "delay " + ms (shownReadout.shapiroDelayMs) + "  |  2nd image +" + ms (shownReadout.shapiroGapMs),
             shapiroOn.getToggleState());

    // Map caption
    g.setColour (Palette::textDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("CHROMESTHESIA MAP", mapHeaderArea, juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (Palette::textDim.withAlpha (0.7f));
    g.drawText ("circle of fifths  |  output notes as colour  |  chromatic circle: drag to set A4", mapHeaderArea, juce::Justification::centredRight);
}

void ChorusAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (14);

    headerArea = area.removeFromTop (logoDisplayHeight + 12);
    {
        // Preset row on the right of the header, version text above it
        auto row = headerArea.withTrimmedBottom (6).removeFromRight (360).withSizeKeepingCentre (360, 30);
        versionArea = row.withY (row.getY() - 24).withHeight (18);
        nextPreset.setBounds (row.removeFromRight (30).reduced (8, 9));
        row.removeFromRight (6);
        prevPreset.setBounds (row.removeFromLeft (30).reduced (8, 9));
        row.removeFromLeft (6);
        presetBox.setBounds (row);
    }
    area.removeFromTop (12);

    // Left column: Modulation, Tone, Unison. Right column: Harmony (two rows tall), Output.
    auto controls = area.removeFromTop (138 * 3 + 10 * 2);
    auto left = controls.removeFromLeft (732);
    controls.removeFromLeft (10);
    harmonyArea = controls.removeFromTop (138 * 2 + 10);
    controls.removeFromTop (10);
    outputArea = controls;
    modulationArea = left.removeFromTop (138);
    left.removeFromTop (10);
    toneArea = left.removeFromTop (138);
    left.removeFromTop (10);
    unisonArea = left;
    area.removeFromTop (10);

    // Physics row: Propagation and Shapiro side by side
    {
        auto row = area.removeFromTop (138);
        propagationArea = row.removeFromLeft ((row.getWidth() - 10) / 2);
        row.removeFromLeft (10);
        shapiroArea = row;
    }
    area.removeFromTop (12);

    auto placeSwitch = [] (LedToggle& button, juce::Rectangle<int> panel)
    {
        button.setBounds (panel.getRight() - 14 - 76, panel.getY() + 3, 76, 20);
    };
    placeSwitch (propagationOn, propagationArea);
    placeSwitch (shapiroOn, shapiroArea);
    // Readouts sit in the title row, between the title and the On switch
    auto readoutIn = [] (juce::Rectangle<int> panel)
    {
        return panel.withHeight (24).withTrimmedLeft (130).withTrimmedRight (14 + 76 + 10);
    };
    propagationReadoutArea = readoutIn (propagationArea);
    shapiroReadoutArea = readoutIn (shapiroArea);

    unisonOn.setBounds (unisonArea.getRight() - 14 - 76, unisonArea.getY() + 3, 76, 20);
    harmonyPanel.setBounds (harmonyArea.reduced (14, 0).withTrimmedTop (28).withTrimmedBottom (10));

    mapHeaderArea = area.removeFromTop (22).reduced (2, 0);
    area.removeFromTop (4);
    chromaMap.setBounds (area);

    // Both rows use the same knob size; the 5-knob row is centred under the 6-knob row
    const int colWidth = (modulationArea.getWidth() - 16) / toneKnobs;
    auto layoutRow = [this, colWidth] (juce::Rectangle<int> row, size_t first, int count)
    {
        row = row.reduced (8, 0);
        row.removeFromTop (24);          // section title
        row.removeFromBottom (8);
        row = row.withSizeKeepingCentre (colWidth * count, row.getHeight());
        for (int i = 0; i < count; ++i)
        {
            auto cell = row.withX (row.getX() + i * colWidth).withWidth (colWidth);
            auto& k = knobs[first + (size_t) i];
            k.label.setBounds (cell.removeFromTop (16));
            k.slider.setBounds (cell);
        }
    };
    layoutRow (modulationArea, 0, modulationKnobs);
    layoutRow (toneArea, (size_t) modulationKnobs, toneKnobs);
    layoutRow (unisonArea, (size_t) (modulationKnobs + toneKnobs), unisonKnobs);
    layoutRow (outputArea, (size_t) (modulationKnobs + toneKnobs + unisonKnobs), outputKnobs);

    // The physics panels are narrower, so their five knobs sit in slightly narrower
    // columns (the knob itself stays the same size: it is limited by the row height)
    auto layoutPanel = [this] (juce::Rectangle<int> panel, size_t first, int count)
    {
        auto row = panel.reduced (8, 0);
        row.removeFromTop (24);
        row.removeFromBottom (8);
        const int width = row.getWidth() / count;
        row = row.withSizeKeepingCentre (width * count, row.getHeight());
        for (int i = 0; i < count; ++i)
        {
            auto cell = row.withX (row.getX() + i * width).withWidth (width);
            auto& k = knobs[first + (size_t) i];
            k.label.setBounds (cell.removeFromTop (16));
            k.slider.setBounds (cell);
        }
    };
    const size_t firstPhysics = (size_t) (modulationKnobs + toneKnobs + unisonKnobs + outputKnobs);
    layoutPanel (propagationArea, firstPhysics, propagationKnobs);
    layoutPanel (shapiroArea, firstPhysics + (size_t) propagationKnobs, shapiroKnobs);
}
