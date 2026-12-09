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
    const juce::Colour thermo      (0xffff7a45);   // ember orange
    const juce::Colour phonon      (0xff4db6ac);   // teal
    const juce::Colour quantum     (0xff8c9eff);   // indigo
    const juce::Colour heisenberg  (0xffffe082);   // pale gold
    const juce::Colour strings     (0xff80deea);   // pale cyan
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

ThesiaBody::ThesiaBody (ChorusAudioProcessor& p)
    : unisonOn ("Unison On", Palette::unison),
      propagationOn ("Propagation On", Palette::propagation), shapiroOn ("Shapiro On", Palette::shapiro),
      thermoOn ("Thermodynamics On", Palette::thermo), phononOn ("Phonons On", Palette::phonon),
      quantumOn ("Quantum Jumps On", Palette::quantum), heisOn ("Heisenberg On", Palette::heisenberg),
      stringOn ("String Theory On", Palette::strings),
      stringView (p), uncertaintyView (p), dispersionView (p), levelView (p),
      particleView (p), propagationView (p), lensView (p),
      chromaMap (p), harmonyPanel (p), processorRef (p)
{
    setLookAndFeel (&lookAndFeel);

    struct Spec { const char* id; const char* name; juce::Colour accent; bool bipolar; };
    const auto mod = Palette::modulation, tone = Palette::tone, uni = Palette::unison, out = Palette::output;
    const auto prop = Palette::propagation, shap = Palette::shapiro, heat = Palette::thermo;
    const auto phon = Palette::phonon, quan = Palette::quantum, heis = Palette::heisenberg, strg = Palette::strings;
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
        { "shapiromix", "Mix", shap, false },
        { "thermotemp", "Temperature", heat, false }, { "thermodamping", "Damping", heat, false },
        { "thermospring", "Spring", heat, false },    { "thermoparticles", "Particles", heat, false },
        { "thermomix", "Mix", heat, false },
        { "phonontop", "Frequency", phon, false },   { "phononratio", "Mass Ratio", phon, false },
        { "phonontemp", "Temperature", phon, false }, { "phononlife", "Lifetime", phon, false },
        { "phononmix", "Mix", phon, false },
        { "quantumstep", "Step", quan, false },      { "quantumrate", "Rate", quan, false },
        { "quantumpump", "Pump", quan, false },      { "quantumphoton", "Photon", quan, false },
        { "quantummix", "Mix", quan, false },
        { "heisfocus", "Focus", heis, true },        { "heisplanck", "Planck", heis, false },
        { "heisdensity", "Density", heis, false },   { "heisspread", "Spread", heis, false },
        { "heismix", "Mix", heis, false },
        { "stringtension", "Tension", strg, false },  { "stringradius", "Radius", strg, false },
        { "stringdims", "Dimensions", strg, false },  { "stringdecay", "Decay", strg, false },
        { "stringmix", "Mix", strg, false }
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
    addAndMakeVisible (thermoOn);
    thermoOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "thermo", thermoOn);
    addAndMakeVisible (particleView);
    addAndMakeVisible (propagationView);
    addAndMakeVisible (lensView);
    addAndMakeVisible (phononOn);
    phononOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "phonon", phononOn);
    addAndMakeVisible (quantumOn);
    quantumOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "quantum", quantumOn);
    addAndMakeVisible (heisOn);
    heisOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "heis", heisOn);
    addAndMakeVisible (uncertaintyView);
    addAndMakeVisible (stringOn);
    stringOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "string", stringOn);
    addAndMakeVisible (stringView);
    addAndMakeVisible (dispersionView);
    addAndMakeVisible (levelView);
    atomBox.addItemList ({ "Oscillator", "Hydrogen", "Box" }, 1);
    atomBox.setTooltip ("The atom's energy ladder: evenly spaced (oscillator), Rydberg 1 - 1/n^2 (hydrogen), or n^2 (particle in a box)");
    addAndMakeVisible (atomBox);
    atomAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "quantumatom", atomBox);

    // Page tabs (header, centre)
    for (auto* tab : { &soundTab, &physicsTab, &quantumTab, &theoryTab })
    {
        tab->setClickingTogglesState (true);
        tab->setRadioGroupId (1);
        tab->setColour (juce::TextButton::buttonColourId, Palette::panel);
        tab->setColour (juce::TextButton::buttonOnColourId, juce::Colour (0xff1c2029));
        tab->setColour (juce::TextButton::textColourOffId, Palette::textDim);
        tab->setColour (juce::TextButton::textColourOnId, Palette::textBright);
        tab->setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff2a2e37));
        tab->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        addAndMakeVisible (*tab);
    }
    soundTab.setTooltip ("Modulation, Tone, Unison, Harmony, Output");
    physicsTab.setTooltip ("Thermodynamics, Propagation, Shapiro Delay");
    soundTab.onClick = [this] { if (soundTab.getToggleState()) setPage (soundPage); };
    physicsTab.onClick = [this] { if (physicsTab.getToggleState()) setPage (physicsPage); };
    quantumTab.setTooltip ("Phonons, Quantum Jumps, Heisenberg");
    quantumTab.onClick = [this] { if (quantumTab.getToggleState()) setPage (quantumPage); };
    theoryTab.setTooltip ("String Theory");
    theoryTab.onClick = [this] { if (theoryTab.getToggleState()) setPage (theoryPage); };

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

    setSize (designWidth, designHeight);
    setPage (p.getUiPage());
}

void ThesiaBody::setPage (int newPage)
{
    page = juce::jlimit (0, numPages - 1, newPage);
    auto pageOfKnob = [] (int i)
    {
        return i < soundPageKnobs ? soundPage : i < soundPageKnobs + physicsPageKnobs ? physicsPage
             : i < soundPageKnobs + physicsPageKnobs + quantumPageKnobs ? quantumPage : theoryPage;
    };
    for (int i = 0; i < totalKnobs; ++i)
    {
        const bool show = pageOfKnob (i) == page;
        knobs[(size_t) i].slider.setVisible (show);
        knobs[(size_t) i].label.setVisible (show);
    }
    unisonOn.setVisible (page == soundPage);
    harmonyPanel.setVisible (page == soundPage);
    for (juce::Component* c : { (juce::Component*) &propagationOn, (juce::Component*) &shapiroOn, (juce::Component*) &thermoOn,
                                (juce::Component*) &particleView, (juce::Component*) &propagationView, (juce::Component*) &lensView })
        c->setVisible (page == physicsPage);
    for (juce::Component* c : { (juce::Component*) &phononOn, (juce::Component*) &quantumOn, (juce::Component*) &atomBox,
                                (juce::Component*) &dispersionView, (juce::Component*) &levelView,
                                (juce::Component*) &heisOn, (juce::Component*) &uncertaintyView })
        c->setVisible (page == quantumPage);
    stringOn.setVisible (page == theoryPage);
    stringView.setVisible (page == theoryPage);

    soundTab.setToggleState (page == soundPage, juce::dontSendNotification);
    physicsTab.setToggleState (page == physicsPage, juce::dontSendNotification);
    quantumTab.setToggleState (page == quantumPage, juce::dontSendNotification);
    theoryTab.setToggleState (page == theoryPage, juce::dontSendNotification);
    if (processorRef.getUiPage() != page)
        processorRef.setUiPage (page);
    repaint();
}

void ThesiaBody::stepPreset (int delta)
{
    const int n = processorRef.getNumPrograms();
    processorRef.setCurrentProgram ((processorRef.getCurrentProgram() + delta + n) % n);
    presetBox.setSelectedId (processorRef.getCurrentProgram() + 1, juce::dontSendNotification);
}

void ThesiaBody::timerCallback()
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
    if (changed (r.thermoParticleK, shownReadout.thermoParticleK, 0.5f))
        repaint (thermoReadoutArea);
    if (processorRef.getQuantumScene().jumps != shownJumps)
        repaint (quantumReadoutArea);
    if (page == theoryPage)
    {
        repaint (stringReadoutArea);
        repaint (dualityArea);
    }
    if (page == quantumPage)
    {
        repaint (phononReadoutArea);   // cheap: one line of text each
        repaint (heisReadoutArea);
    }
}

ThesiaBody::~ThesiaBody()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ThesiaBody::paint (juce::Graphics& g)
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
    // Map caption (shown on both pages)
    g.setColour (Palette::textDim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("CHROMESTHESIA MAP", mapHeaderArea, juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (11.0f));
    g.setColour (Palette::textDim.withAlpha (0.7f));
    g.drawText ("circle of fifths  |  output notes as colour  |  chromatic circle: drag to set A4", mapHeaderArea, juce::Justification::centredRight);

    if (page == soundPage)
    {
        section (modulationArea, "MODULATION", Palette::modulation);
        section (toneArea, "TONE", Palette::tone);
        section (unisonArea, "UNISON", Palette::unison);
        section (harmonyArea, "HARMONY", HarmonyPanel::accent);
        section (outputArea, "OUTPUT", Palette::output);
        return;
    }

    // Live readouts in the panel title rows: what the physics is doing right now
    shownReadout = processorRef.getPhysicsReadout();
    auto readout = [&g] (juce::Rectangle<int> area, const juce::String& text, bool on)
    {
        g.setColour (Palette::textDim.withAlpha (on ? 0.95f : 0.45f));
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (text, area, juce::Justification::centredRight);
    };
    auto ms = [] (float v) { return v < 100.0f ? juce::String (v, 1) + " ms" : juce::String (juce::roundToInt (v)) + " ms"; };

    if (page == theoryPage)
    {
        section (stringArea, "STRING THEORY", Palette::strings);
        const auto sc = processorRef.getStringScene();
        const float R = processorRef.apvts.getRawParameterValue ("stringradius")->load();
        const int dims = juce::roundToInt (processorRef.apvts.getRawParameterValue ("stringdims")->load());
        int ringing = 0;
        for (float hz : sc.hz) ringing += hz > 0.0f;
        const int massless = StringEngine::masslessStates (R, dims), atOne = StringEngine::masslessStates (1.0, dims);
        readout (stringReadoutArea,
                 juce::String (ringing) + " notes  |  massless states: " + juce::String (massless)
                     + (std::abs (R - 1.0f) < 1.0e-3f ? juce::String (" (self-dual radius)") : " (" + juce::String (atOne) + " at R = 1)"),
                 stringOn.getToggleState());

        // T-duality, spelled out under the knobs
        auto text = dualityArea.toFloat();
        g.setColour (Palette::strings.withAlpha (stringOn.getToggleState() ? 0.9f : 0.45f));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("T-DUALITY", text.removeFromTop (18.0f), juce::Justification::centredLeft);
        g.setColour (Palette::textDim);
        g.setFont (juce::FontOptions (12.0f));
        const juce::String lines = "Radius " + juce::String (R, 3) + " sounds exactly like radius " + juce::String (1.0f / R, 3)
            + ": momentum around the extra dimensions and winding around them swap places, and nothing changes.\n"
              "At the self-dual radius R = 1, extra states become massless and drop out of the sound.";
        g.drawFittedText (lines, text.toNearestInt(), juce::Justification::topLeft, 4, 1.0f);
        return;
    }

    if (page == quantumPage)
    {
        section (phononArea, "PHONONS", Palette::phonon);
        section (quantumArea, "QUANTUM JUMPS", Palette::quantum);
        section (heisArea, "HEISENBERG", Palette::heisenberg);
        {
            const float focus = processorRef.apvts.getRawParameterValue ("heisfocus")->load() * 0.01f;
            const float planck = processorRef.apvts.getRawParameterValue ("heisplanck")->load();
            const double dt = HeisenbergEngine::timeSpread (focus, planck), dv = HeisenbergEngine::speedSpread (focus, planck);
            readout (heisReadoutArea,
                     "time spread " + (dt < 0.01 ? juce::String (dt * 1000.0, 2) : juce::String (dt * 1000.0, 1)) + " ms  |  pitch spread "
                         + juce::String (juce::roundToInt (1200.0 * std::log2 (1.0 + dv))) + " cents  |  product "
                         + juce::String (planck, 1) + " x hbar/2",
                     heisOn.getToggleState());
        }

        const auto ph = processorRef.getPhononScene();
        const double lo = PhononEngine::gapLow (ph.topHz, ph.massRatio), hi = PhononEngine::gapHigh (ph.topHz, ph.massRatio);
        auto hzText = [] (double f) { return f >= 1000.0 ? juce::String (f / 1000.0, 2) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz"; };
        int ringing = 0;
        float loudest = 0.0f;
        for (float l : ph.level) loudest = juce::jmax (loudest, l);
        for (float l : ph.level) ringing += l > 0.1f * loudest && loudest > 1.0e-5f;
        readout (phononReadoutArea,
                 (hi - lo < 1.0 ? juce::String ("no band gap") : "band gap " + hzText (lo) + " - " + hzText (hi))
                     + "  |  " + juce::String (ringing) + " of " + juce::String (PhononEngine::numModes) + " modes ringing",
                 phononOn.getToggleState());

        const auto q = processorRef.getQuantumScene();
        shownJumps = q.jumps;
        readout (quantumReadoutArea,
                 "level " + juce::String (q.level + 1) + " of " + juce::String (QuantumEngine::numLevels) + "  |  +"
                     + juce::String (q.pitchSemitones, 1) + " semitones  |  " + juce::String (q.jumps) + " jumps",
                 quantumOn.getToggleState());
        return;
    }

    section (thermoArea, "THERMODYNAMICS", Palette::thermo);
    section (propagationArea, "PROPAGATION", Palette::propagation);
    section (shapiroArea, "SHAPIRO DELAY", Palette::shapiro);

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
    {
        const float bath = processorRef.apvts.getRawParameterValue ("thermotemp")->load();
        readout (thermoReadoutArea,
                 "bath " + juce::String (juce::roundToInt (bath)) + " K  |  particles "
                     + juce::String (juce::roundToInt (shownReadout.thermoParticleK)) + " K  |  drift "
                     + juce::String (ThermoEngine::rmsCents (bath), 1) + " cents rms  |  air molecules "
                     + juce::String (juce::roundToInt (ThermoEngine::airMoleculeSpeed (bath))) + " m/s",
                 thermoOn.getToggleState());
    }
}

void ThesiaBody::resized()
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

        // Page tabs in the gap between the logo (left) and the preset browser (right, 360 wide)
        const int gapLeft = headerArea.getX() + 226, gapRight = headerArea.getRight() - 360 - 12;
        auto tabs = headerArea.withTrimmedBottom (6).withSizeKeepingCentre (384, 30)
                              .withX (gapLeft + juce::jmax (0, (gapRight - gapLeft - 384) / 2));
        soundTab.setBounds (tabs.removeFromLeft (91));
        tabs.removeFromLeft (6);
        physicsTab.setBounds (tabs.removeFromLeft (91));
        tabs.removeFromLeft (6);
        quantumTab.setBounds (tabs.removeFromLeft (91));
        tabs.removeFromLeft (6);
        theoryTab.setBounds (tabs);
    }
    area.removeFromTop (12);
    const auto pageArea = area.withHeight (138 * 3 + 10 * 2);   // both pages share this space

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
    area.removeFromTop (12);

    // Physics page: one row each, in signal-flow order. Knobs on the left, a live view on the right.
    {
        auto rows = pageArea;
        thermoArea = rows.removeFromTop (138);
        rows.removeFromTop (10);
        propagationArea = rows.removeFromTop (138);
        rows.removeFromTop (10);
        shapiroArea = rows.removeFromTop (138);
    }
    const int knobPart = (pageArea.getWidth() - 10) / 2;   // the knobs keep their earlier spacing

    auto placeSwitch = [] (LedToggle& button, juce::Rectangle<int> panel)
    {
        button.setBounds (panel.getRight() - 14 - 76, panel.getY() + 3, 76, 20);
    };
    placeSwitch (propagationOn, propagationArea);
    placeSwitch (shapiroOn, shapiroArea);
    placeSwitch (thermoOn, thermoArea);

    // Quantum page: three rows, like the Physics page
    {
        auto rows = pageArea;
        phononArea = rows.removeFromTop (138);
        rows.removeFromTop (10);
        quantumArea = rows.removeFromTop (138);
        rows.removeFromTop (10);
        heisArea = rows.removeFromTop (138);
    }
    placeSwitch (phononOn, phononArea);
    placeSwitch (quantumOn, quantumArea);
    placeSwitch (heisOn, heisArea);

    // Theory page: one tall panel; knobs and the T-duality note on the left, a large view on the right
    stringArea = pageArea;
    placeSwitch (stringOn, stringArea);
    atomBox.setBounds (quantumArea.getRight() - 14 - 76 - 10 - 120, quantumArea.getY() + 3, 120, 20);
    // Readouts sit in the title row, between the title and the On switch
    auto readoutIn = [] (juce::Rectangle<int> panel)
    {
        return panel.withHeight (24).withTrimmedLeft (130).withTrimmedRight (14 + 76 + 10);
    };
    propagationReadoutArea = readoutIn (propagationArea);
    shapiroReadoutArea = readoutIn (shapiroArea);
    thermoReadoutArea = readoutIn (thermoArea);
    phononReadoutArea = readoutIn (phononArea);
    quantumReadoutArea = readoutIn (quantumArea).withTrimmedRight (130);
    heisReadoutArea = readoutIn (heisArea);
    stringReadoutArea = readoutIn (stringArea);
    auto viewIn = [knobPart] (juce::Rectangle<int> panel)
    {
        return panel.withTrimmedLeft (knobPart + 10).withTrimmedRight (14).withTrimmedTop (28).withTrimmedBottom (10);
    };
    particleView.setBounds (viewIn (thermoArea));
    propagationView.setBounds (viewIn (propagationArea));
    lensView.setBounds (viewIn (shapiroArea));
    dispersionView.setBounds (viewIn (phononArea));
    levelView.setBounds (viewIn (quantumArea));
    uncertaintyView.setBounds (viewIn (heisArea));
    stringView.setBounds (viewIn (stringArea));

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
    layoutPanel (propagationArea.withWidth (knobPart), firstPhysics, propagationKnobs);
    layoutPanel (shapiroArea.withWidth (knobPart), firstPhysics + (size_t) propagationKnobs, shapiroKnobs);
    layoutPanel (thermoArea.withWidth (knobPart), firstPhysics + (size_t) (propagationKnobs + shapiroKnobs), thermoKnobs);

    const size_t firstQuantum = (size_t) (soundPageKnobs + physicsPageKnobs);
    layoutPanel (phononArea.withWidth (knobPart), firstQuantum, phononKnobs);
    layoutPanel (quantumArea.withWidth (knobPart), firstQuantum + (size_t) phononKnobs, quantumKnobs);
    layoutPanel (heisArea.withWidth (knobPart), firstQuantum + (size_t) (phononKnobs + quantumKnobs), heisKnobs);

    const auto stringKnobRow = stringArea.withWidth (knobPart).withY (stringArea.getY() + 40).withHeight (138);
    layoutPanel (stringKnobRow, firstQuantum + (size_t) quantumPageKnobs, stringKnobs);
    dualityArea = stringArea.withWidth (knobPart).withY (stringKnobRow.getBottom() + 30)
                            .withBottom (stringArea.getBottom() - 20).reduced (22, 0);
}

// ---- Thermodynamics particle view --------------------------------------------

ParticleView::ParticleView (ChorusAudioProcessor& p) : processor (p)
{
    startTimerHz (30);
}

juce::Colour ParticleView::blackbody (float kelvin)
{
    // Tanner Helland's fit to the CIE blackbody colours, faded towards black below ~800 K,
    // where a body no longer glows visibly
    const double t = juce::jlimit (1000.0, 40000.0, (double) juce::jmax (kelvin, 1000.0f)) / 100.0;
    const double r = t <= 66.0 ? 255.0 : 329.698727446 * std::pow (t - 60.0, -0.1332047592);
    const double g = t <= 66.0 ? 99.4708025861 * std::log (t) - 161.1195681661 : 288.1221695283 * std::pow (t - 60.0, -0.0755148492);
    const double b = t >= 66.0 ? 255.0 : (t <= 19.0 ? 0.0 : 138.5177312231 * std::log (t - 10.0) - 305.0447927307);
    auto c = juce::Colour ((juce::uint8) juce::jlimit (0.0, 255.0, r), (juce::uint8) juce::jlimit (0.0, 255.0, g),
                           (juce::uint8) juce::jlimit (0.0, 255.0, b));
    const float glow = juce::jlimit (0.0f, 1.0f, (kelvin - 200.0f) / 800.0f);   // cold particles are dim embers
    return c.interpolatedWith (juce::Colour (0xff3a1a10), 1.0f - glow).withAlpha (1.0f);
}

void ParticleView::timerCallback()
{
    const auto pos = processor.getParticlePositions (active);
    head = (head + 1) % trail;
    for (size_t k = 0; k < pos.size(); ++k)
        history[k][(size_t) head] = pos[k];
    repaint();
}

void ParticleView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff050607));
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (juce::Colour (0x14ffffff));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);

    const bool on = processor.apvts.getRawParameterValue ("thermo")->load() >= 0.5f;
    const float bath = processor.apvts.getRawParameterValue ("thermotemp")->load();
    const auto colour = blackbody (bath);
    const int n = juce::jlimit (1, ThermoEngine::maxParticles, active);

    auto inner = bounds.reduced (12.0f, 6.0f);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.setColour (juce::Colour (0xff8a93a6).withAlpha (0.8f));
    g.drawText ("BROWNIAN MOTION", inner.removeFromTop (12.0f), juce::Justification::centredLeft);

    const float laneH = inner.getHeight() / (float) n;
    for (int k = 0; k < n; ++k)
    {
        const auto lane = inner.withY (inner.getY() + laneH * (float) k).withHeight (laneH);
        const float cy = lane.getCentreY();
        // the trap: a faint line with a tick at its centre
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine (juce::roundToInt (cy), lane.getX(), lane.getRight());
        g.fillRect (lane.getCentreX() - 0.5f, cy - 3.0f, 1.0f, 6.0f);

        auto xAt = [&lane] (float p) { return lane.getCentreX() + juce::jlimit (-1.0f, 1.0f, p) * lane.getWidth() * 0.5f; };
        // fading trail, newest brightest
        for (int age = trail - 1; age >= 1; --age)
        {
            const float p = history[(size_t) k][(size_t) ((head - age + trail) % trail)];
            const float alpha = (1.0f - (float) age / (float) trail) * (on ? 0.35f : 0.12f);
            g.setColour (colour.withAlpha (alpha));
            g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre ({ xAt (p), cy }));
        }
        const float p = history[(size_t) k][(size_t) head];
        const float r = juce::jmin (5.0f, laneH * 0.35f);
        g.setColour (colour.withAlpha (on ? 0.25f : 0.08f));
        g.fillEllipse (juce::Rectangle<float> (r * 4.0f, r * 4.0f).withCentre ({ xAt (p), cy }));   // glow
        g.setColour (on ? colour : colour.withAlpha (0.35f));
        g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre ({ xAt (p), cy }));
    }
}

// ---- Window ---------------------------------------------------------------------

float ChorusAudioProcessorEditor::defaultScale()
{
    if (auto* display = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = display->userArea;
        const float fit = juce::jmin ((float) (area.getHeight() - 60) / (float) ThesiaBody::designHeight,
                                      (float) (area.getWidth() - 40) / (float) ThesiaBody::designWidth);
        return juce::jlimit (minScale, 1.0f, fit);
    }
    return 1.0f;
}

ChorusAudioProcessorEditor::ChorusAudioProcessorEditor (ChorusAudioProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p), body (p)
{
    addAndMakeVisible (body);   // added before the resize corner, so the corner stays on top

    const float saved = p.getUiScale();
    const float scale = saved >= minScale && saved <= maxScale ? saved : defaultScale();

    setResizable (true, true);
    setResizeLimits (juce::roundToInt ((float) ThesiaBody::designWidth * minScale), juce::roundToInt ((float) ThesiaBody::designHeight * minScale),
                     juce::roundToInt ((float) ThesiaBody::designWidth * maxScale), juce::roundToInt ((float) ThesiaBody::designHeight * maxScale));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) ThesiaBody::designWidth / (double) ThesiaBody::designHeight);
    setSize (juce::roundToInt ((float) ThesiaBody::designWidth * scale), juce::roundToInt ((float) ThesiaBody::designHeight * scale));
}

void ChorusAudioProcessorEditor::resized()
{
    const float scale = (float) getWidth() / (float) ThesiaBody::designWidth;
    body.setTransform (juce::AffineTransform::scale (scale));
    if (std::abs (scale - processorRef.getUiScale()) > 1.0e-3f)
        processorRef.setUiScale (scale);
}

// ---- Shared look for the physics views ------------------------------------------

namespace
{
    void drawViewBackground (juce::Graphics& g, juce::Rectangle<float> bounds, const char* title)
    {
        g.setColour (juce::Colour (0xff050607));
        g.fillRoundedRectangle (bounds, 6.0f);
        g.setColour (juce::Colour (0x14ffffff));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.setColour (juce::Colour (0xff8a93a6).withAlpha (0.8f));
        g.drawText (title, bounds.reduced (12.0f, 6.0f).removeFromTop (12.0f), juce::Justification::centredLeft);
    }

    void drawLegend (juce::Graphics& g, juce::Rectangle<float> area, const juce::String& text)
    {
        g.setFont (juce::FontOptions (10.0f));
        g.setColour (juce::Colour (0xff8a93a6).withAlpha (0.7f));
        g.drawText (text, area, juce::Justification::topRight);
    }
}

// ---- Propagation map --------------------------------------------------------------

PropagationView::PropagationView (ChorusAudioProcessor& p) : processor (p)
{
    startTimerHz (30);
}

void PropagationView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawViewBackground (g, bounds, "TOP VIEW");
    drawLegend (g, bounds.reduced (12.0f, 6.0f), "filled: where the source is now   |   ring: where the sound you hear left it");

    const auto sc = processor.getPhysicsScene();
    const bool on = processor.apvts.getRawParameterValue ("propagation")->load() >= 0.5f;
    const auto accent = Palette::propagation.withAlpha (on ? 1.0f : 0.35f);

    // World (metres): x along the source's path, y from the listeners (0) to the path (Distance).
    // One scale for both axes, so angles and distances look right.
    auto area = bounds.reduced (16.0f, 8.0f).withTrimmedTop (16.0f);
    const float halfWidth = juce::jmax (sc.travel, 1.5f) + 2.0f;
    const float scale = juce::jmin (area.getWidth() / (2.0f * halfWidth), area.getHeight() / juce::jmax (sc.distance, 0.5f));
    const float baseY = area.getCentreY() + 0.5f * sc.distance * scale;   // centred vertically
    auto toScreen = [&area, scale, baseY] (float x, float y) { return juce::Point<float> (area.getCentreX() + x * scale, baseY - y * scale); };

    // The source's path
    const auto pathL = toScreen (-sc.travel, sc.distance), pathR = toScreen (sc.travel, sc.distance);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    const float dashes[] = { 4.0f, 4.0f };
    g.drawDashedLine ({ pathL.translated (-4.0f, 0.0f), pathR.translated (4.0f, 0.0f) }, dashes, 2, 1.0f);

    // Listening points
    const float ears[2] = { sc.stereo ? -0.5f * PropagationEngine::micSpacingM : 0.0f, sc.stereo ? 0.5f * PropagationEngine::micSpacingM : 0.0f };
    const float heard[2] = { sc.heardFromL, sc.heardFromR };
    const int count = sc.stereo ? 2 : 1;
    for (int e = 0; e < count; ++e)
    {
        const auto ear = toScreen (ears[e], 0.0f), from = toScreen (heard[e], sc.distance);
        g.setColour (accent.withAlpha (on ? 0.35f : 0.12f));
        g.drawLine ({ from, ear }, 1.0f);   // the path the sound you're hearing took
        g.setColour (accent.withAlpha (on ? 0.9f : 0.3f));
        g.drawEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (from), 1.4f);
        g.setColour (juce::Colours::white.withAlpha (on ? 0.85f : 0.35f));
        g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (ear));
    }

    // The source, where it is now
    const auto now = toScreen (sc.sourceX, sc.distance);
    g.setColour (accent.withAlpha (on ? 0.25f : 0.08f));
    g.fillEllipse (juce::Rectangle<float> (16.0f, 16.0f).withCentre (now));
    g.setColour (accent);
    g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (now));

    g.setFont (juce::FontOptions (10.0f));
    g.setColour (juce::Colour (0xff8a93a6).withAlpha (0.7f));
    g.drawText ("you", juce::Rectangle<float> (40.0f, 12.0f).withCentre (toScreen (0.0f, 0.0f).translated (0.0f, -10.0f)),
                juce::Justification::centred);
}

// ---- Shapiro lens diagram -----------------------------------------------------------

LensView::LensView (ChorusAudioProcessor& p) : processor (p)
{
    startTimerHz (30);
}

void LensView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawViewBackground (g, bounds, "SKY VIEW THROUGH THE LENS");
    drawLegend (g, bounds.reduced (12.0f, 6.0f), "dashed: Einstein ring   |   dot: source   |   pink: its two images (size = brightness)");

    const auto sc = processor.getPhysicsScene();
    const bool on = processor.apvts.getRawParameterValue ("shapiro")->load() >= 0.5f;
    const float second = processor.apvts.getRawParameterValue ("shapirolens")->load() * 0.01f;
    const auto accent = Palette::shapiro.withAlpha (on ? 1.0f : 0.35f);

    // Sky coordinates in Einstein radii, centred on the mass. The mass drifts across (x);
    // Impact is how far above it the line of sight passes (y).
    auto area = bounds.reduced (16.0f, 8.0f).withTrimmedTop (16.0f);
    const float scale = area.getHeight() / (2.0f * 1.5f);   // +-1.5 Einstein radii fit the height
    const auto centre = area.getCentre();
    g.reduceClipRegion (bounds.reduced (2.0f).toNearestInt());   // far images simply leave the view
    auto toScreen = [centre, scale] (double x, double y) { return centre + juce::Point<float> ((float) x * scale, (float) -y * scale); };

    // Einstein ring
    g.setColour (accent.withAlpha (on ? 0.35f : 0.12f));
    juce::Path ring;
    ring.addEllipse (juce::Rectangle<float> (2.0f * scale, 2.0f * scale).withCentre (centre));
    juce::Path dashed;
    const float dashes[] = { 3.0f, 3.0f };
    juce::PathStrokeType (1.0f).createDashedStroke (dashed, ring, dashes, 2);
    g.fillPath (dashed);

    // The mass
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillEllipse (juce::Rectangle<float> (18.0f, 18.0f).withCentre (centre));
    g.setColour (juce::Colour (0xff20232b));
    g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (centre));
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.drawEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (centre), 1.0f);

    // Source and its two images, on the line through the mass (the point-lens solution)
    const double ux = (double) sc.drift, uy = (double) sc.impact;
    const double u = std::sqrt (ux * ux + uy * uy);
    const double dx = u > 1.0e-9 ? ux / u : 1.0, dy = u > 1.0e-9 ? uy / u : 0.0;
    const auto img = ShapiroEngine::lens (u);
    auto dot = [&g] (juce::Point<float> at, float radius, juce::Colour c)
    {
        g.setColour (c.withMultipliedAlpha (0.25f));
        g.fillEllipse (juce::Rectangle<float> (radius * 4.0f, radius * 4.0f).withCentre (at));
        g.setColour (c);
        g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (at));
    };
    auto sizeFor = [] (double magnification) { return (float) juce::jlimit (1.0, 9.0, 3.0 * std::sqrt (magnification)); };

    const double tp = ShapiroEngine::imagePlus (u), tm = ShapiroEngine::imageMinus (u);
    dot (toScreen (tm * dx, tm * dy), sizeFor (img.minusGain), accent.withMultipliedAlpha (0.25f + 0.75f * second));
    dot (toScreen (tp * dx, tp * dy), sizeFor (img.plusGain), accent);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.8f : 0.3f));
    g.drawEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (toScreen (ux, uy)), 1.2f);
}

// ---- Phonon dispersion --------------------------------------------------------------

DispersionView::DispersionView (ChorusAudioProcessor& p) : processor (p)
{
    startTimerHz (30);
}

void DispersionView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawViewBackground (g, bounds, "DISPERSION");
    drawLegend (g, bounds.reduced (12.0f, 6.0f), "lower curve: acoustic   |   upper: optical   |   dots: modes, bright = ringing");

    const auto sc = processor.getPhononScene();
    const bool on = processor.apvts.getRawParameterValue ("phonon")->load() >= 0.5f;
    const auto accent = Palette::phonon.withAlpha (on ? 1.0f : 0.35f);

    auto plot = bounds.reduced (16.0f, 8.0f).withTrimmedTop (18.0f).withTrimmedLeft (40.0f).withTrimmedBottom (14.0f);
    const double top = sc.topHz, ratio = sc.massRatio;
    auto toScreen = [&plot, top] (double ka, double f)
    {
        return juce::Point<float> (plot.getX() + (float) (ka / 3.141592653589793) * plot.getWidth(),
                                   plot.getBottom() - (float) (f / top) * plot.getHeight());
    };

    // Axes and labels
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawHorizontalLine (juce::roundToInt (plot.getBottom()), plot.getX(), plot.getRight());
    g.drawVerticalLine (juce::roundToInt (plot.getX()), plot.getY(), plot.getBottom());
    g.setFont (juce::FontOptions (10.0f));
    g.setColour (juce::Colour (0xff8a93a6).withAlpha (0.7f));
    auto hzText = [] (double f) { return f >= 1000.0 ? juce::String (f / 1000.0, 1) + "k" : juce::String (juce::roundToInt (f)); };
    g.drawText (hzText (top), juce::Rectangle<float> (plot.getX() - 40.0f, plot.getY() - 6.0f, 36.0f, 12.0f), juce::Justification::centredRight);
    g.drawText ("0", juce::Rectangle<float> (plot.getX() - 40.0f, plot.getBottom() - 6.0f, 36.0f, 12.0f), juce::Justification::centredRight);
    g.drawText ("k = 0", juce::Rectangle<float> (plot.getX(), plot.getBottom() + 2.0f, 60.0f, 12.0f), juce::Justification::centredLeft);
    g.drawText ("zone edge", juce::Rectangle<float> (plot.getRight() - 80.0f, plot.getBottom() + 2.0f, 80.0f, 12.0f), juce::Justification::centredRight);

    // The band gap: frequencies the crystal can't carry
    const double lo = PhononEngine::gapLow (top, ratio), hi = PhononEngine::gapHigh (top, ratio);
    if (hi - lo > 1.0)
    {
        const auto gapTop = toScreen (0.0, hi).y, gapBottom = toScreen (0.0, lo).y;
        g.setColour (accent.withAlpha (0.06f));
        g.fillRect (juce::Rectangle<float> (plot.getX(), gapTop, plot.getWidth(), gapBottom - gapTop));
        g.setColour (juce::Colour (0xff8a93a6).withAlpha (0.6f));
        g.drawText ("band gap", juce::Rectangle<float> (plot.getX() + 6.0f, gapTop, 80.0f, gapBottom - gapTop),
                    juce::Justification::centredLeft);
    }

    // The two branches
    for (bool optical : { false, true })
    {
        juce::Path branch;
        for (int i = 0; i <= 64; ++i)
        {
            const double ka = 3.141592653589793 * i / 64.0;
            const auto pt = toScreen (ka, PhononEngine::dispersion (ka, top, ratio, optical));
            if (i == 0) branch.startNewSubPath (pt); else branch.lineTo (pt);
        }
        g.setColour (accent.withAlpha (on ? 0.35f : 0.15f));
        g.strokePath (branch, juce::PathStrokeType (1.2f));
    }

    // The modes, lit by how strongly they ring right now
    float loudest = 1.0e-9f;
    for (float l : sc.level) loudest = juce::jmax (loudest, l);
    for (int m = 0; m < PhononEngine::numModes; ++m)
    {
        const bool optical = m >= PhononEngine::cells;
        const double ka = PhononEngine::wavenumber ((optical ? m - PhononEngine::cells : m) + 1);
        const auto pt = toScreen (ka, PhononEngine::dispersion (ka, top, ratio, optical));
        const float glow = juce::jlimit (0.0f, 1.0f, std::sqrt (sc.level[(size_t) m] / loudest));
        g.setColour (accent.withAlpha ((on ? 0.15f : 0.05f) + (on ? 0.7f : 0.2f) * glow));
        g.fillEllipse (juce::Rectangle<float> (3.0f + 5.0f * glow, 3.0f + 5.0f * glow).withCentre (pt));
    }
}

// ---- Quantum levels -------------------------------------------------------------------

LevelView::LevelView (ChorusAudioProcessor& p) : processor (p)
{
    startTimerHz (30);
}

void LevelView::timerCallback()
{
    const auto q = processor.getQuantumScene();
    head = (head + 1) % historyLength;
    history[(size_t) head] = q.level;
    fell[(size_t) head] = q.jumps != lastJumps && q.lastTo < q.lastFrom;
    lastJumps = q.jumps;
    repaint();
}

void LevelView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawViewBackground (g, bounds, "ENERGY LEVELS  (last 5 seconds)");
    drawLegend (g, bounds.reduced (12.0f, 6.0f), "line: the level the atom is in   |   sparks: photons emitted on the way down");

    const auto q = processor.getQuantumScene();
    const bool on = processor.apvts.getRawParameterValue ("quantum")->load() >= 0.5f;
    const float step = processor.apvts.getRawParameterValue ("quantumstep")->load();
    const auto accent = Palette::quantum.withAlpha (on ? 1.0f : 0.35f);

    auto plot = bounds.reduced (16.0f, 10.0f).withTrimmedTop (28.0f);
    auto labels = plot.removeFromLeft (92.0f);
    auto yOf = [&plot, &q] (int level)
    {
        return plot.getBottom() - (float) QuantumEngine::energy (q.atom, level) * plot.getHeight();
    };

    g.setFont (juce::FontOptions (10.0f));
    float previousLabel = -1.0e9f;   // levels can crowd together (hydrogen): keep their labels 11 px apart
    for (int n = QuantumEngine::numLevels - 1; n >= 0; --n)   // from the top down
    {
        const float y = yOf (n);
        const bool here = n == q.level;
        g.setColour (juce::Colours::white.withAlpha (here ? 0.25f : 0.08f));
        g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
        const float labelY = juce::jmax (y, previousLabel + 11.0f);
        previousLabel = labelY;
        g.setColour (here ? accent : juce::Colour (0xff8a93a6).withAlpha (0.7f));
        g.drawText ("n=" + juce::String (n + 1) + "  +" + juce::String (step * (float) QuantumEngine::energy (q.atom, n), 1) + " st",
                    juce::Rectangle<float> (labels.getX(), labelY - 6.0f, labels.getWidth() - 6.0f, 12.0f), juce::Justification::centredLeft);
        if (labelY > y + 1.0f)   // a faint tick linking a moved label to its line
        {
            g.setColour (juce::Colours::white.withAlpha (0.12f));
            g.drawLine (labels.getRight() - 4.0f, labelY, plot.getX(), y, 1.0f);
        }
    }

    // The telegraph signal: which level the atom was in, frame by frame, newest on the right
    juce::Path trace;
    const float dx = plot.getWidth() / (float) (historyLength - 1);
    for (int i = 0; i < historyLength; ++i)
    {
        const int idx = (head + 1 + i) % historyLength;
        const float x = plot.getX() + (float) i * dx, y = yOf (history[(size_t) idx]);
        if (i == 0) trace.startNewSubPath (x, y);
        else { trace.lineTo (x, trace.getCurrentPosition().y); trace.lineTo (x, y); }
        if (fell[(size_t) idx])
        {
            g.setColour (accent.withAlpha (on ? 0.6f : 0.2f));
            for (int s = 0; s < 3; ++s)   // a little spark: the photon leaving
                g.drawLine (x, y, x + 5.0f + 2.0f * (float) s, y - 7.0f + 6.0f * (float) s, 1.0f);
        }
    }
    g.setColour (accent.withAlpha (on ? 0.9f : 0.3f));
    g.strokePath (trace, juce::PathStrokeType (1.5f));
    const juce::Point<float> now (plot.getRight(), yOf (q.level));
    g.setColour (accent.withAlpha (on ? 0.25f : 0.08f));
    g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre (now));
    g.setColour (accent);
    g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre (now));
}

// ---- Heisenberg phase space ---------------------------------------------------------

UncertaintyView::UncertaintyView (ChorusAudioProcessor& p) : processor (p)
{
    startTimerHz (30);
}

void UncertaintyView::timerCallback()
{
    const auto sc = processor.getHeisenbergScene();
    for (auto& a : age) a += 1.0f;
    if (sc.emitted != lastEmitted)
    {
        lastEmitted = sc.emitted;
        const float planck = processor.apvts.getRawParameterValue ("heisplanck")->load();
        const float root = (float) std::sqrt (HeisenbergEngine::product (planck));
        head = (head + 1) % dots;
        recent[(size_t) head] = { sc.timeOffset / root, (sc.speed - 1.0f) / root };
        age[(size_t) head] = 0.0f;
    }
    repaint();
}

void UncertaintyView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawViewBackground (g, bounds, "PHASE SPACE");
    drawLegend (g, bounds.reduced (12.0f, 6.0f), "across: time   |   up: pitch   |   the ellipse keeps its area: dt x dv = hbar/2 x Planck");

    const bool on = processor.apvts.getRawParameterValue ("heis")->load() >= 0.5f;
    const float focus = processor.apvts.getRawParameterValue ("heisfocus")->load() * 0.01f;
    const float planck = processor.apvts.getRawParameterValue ("heisplanck")->load();
    const auto accent = Palette::heisenberg.withAlpha (on ? 1.0f : 0.35f);

    // Units of sqrt(product): at Balanced focus the ellipse is a circle of radius R
    auto area = bounds.reduced (16.0f, 8.0f).withTrimmedTop (16.0f);
    const auto centre = area.getCentre();
    const float R = area.getHeight() * 0.3f;
    const float root = (float) std::sqrt (HeisenbergEngine::product (planck));
    const float a = R * (float) HeisenbergEngine::timeSpread (focus, planck) / root;
    const float b = R * (float) HeisenbergEngine::speedSpread (focus, planck) / root;

    g.saveState();
    g.reduceClipRegion (area.toNearestInt());
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawHorizontalLine (juce::roundToInt (centre.y), area.getX(), area.getRight());
    g.drawVerticalLine (juce::roundToInt (centre.x), area.getY(), area.getBottom());

    // The uncertainty ellipse (one sigma) and a faint two-sigma halo
    g.setColour (accent.withAlpha (on ? 0.08f : 0.03f));
    g.fillEllipse (juce::Rectangle<float> (4.0f * a, 4.0f * b).withCentre (centre));
    g.setColour (accent.withAlpha (on ? 0.18f : 0.06f));
    g.fillEllipse (juce::Rectangle<float> (2.0f * a, 2.0f * b).withCentre (centre));
    g.setColour (accent.withAlpha (on ? 0.7f : 0.25f));
    g.drawEllipse (juce::Rectangle<float> (2.0f * a, 2.0f * b).withCentre (centre), 1.2f);

    // Recent grains, where the measurement threw them
    for (int i = 0; i < dots; ++i)
    {
        const float fade = juce::jlimit (0.0f, 1.0f, 1.0f - age[(size_t) i] / 60.0f);
        if (fade <= 0.0f)
            continue;
        const auto& d = recent[(size_t) i];
        g.setColour (accent.withAlpha ((on ? 0.8f : 0.25f) * fade));
        g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (centre + juce::Point<float> (d.x * R, -d.y * R)));
    }
    g.restoreState();

    g.setFont (juce::FontOptions (10.0f));
    g.setColour (juce::Colour (0xff8a93a6).withAlpha (0.7f));
    g.drawText ("time", juce::Rectangle<float> (area.getRight() - 40.0f, centre.y + 2.0f, 40.0f, 12.0f), juce::Justification::centredRight);
    g.drawText ("pitch", juce::Rectangle<float> (centre.x + 4.0f, area.getY(), 40.0f, 12.0f), juce::Justification::centredLeft);
}

// ---- String Theory spectrum against radius -------------------------------------------

StringView::StringView (ChorusAudioProcessor& p) : processor (p)
{
    startTimerHz (30);
}

namespace
{
    constexpr float stringMaxMass = 5.5f;   // the view shows notes up to 5.5 x Tension
    float radiusToX (juce::Rectangle<float> plot, double radius)
    {
        const double t = (std::log2 (radius) - std::log2 ((double) StringEngine::minRadius))
                       / (std::log2 ((double) StringEngine::maxRadius) - std::log2 ((double) StringEngine::minRadius));
        return plot.getX() + (float) t * plot.getWidth();
    }
    float massToY (juce::Rectangle<float> plot, double mass) { return plot.getBottom() - (float) (mass / stringMaxMass) * plot.getHeight(); }
}

const std::array<juce::Colour, 8>& StringView::palette()
{
    // Measured from the artwork (hue bands, brightest 10 % of their saturated pixels):
    // red-orange, orange, amber, yellow, lime, neon green, cyan, rose
    static const std::array<juce::Colour, 8> colours {{
        juce::Colour (0xfff44820), juce::Colour (0xfff16b1f), juce::Colour (0xfff3a017), juce::Colour (0xfff1c913),
        juce::Colour (0xff93dc1a), juce::Colour (0xff02df22), juce::Colour (0xff01e0ed), juce::Colour (0xffec344a),
    }};
    return colours;
}

juce::Colour StringView::paletteAt (float t)
{
    const auto& c = palette();
    const float x = (t - std::floor (t)) * (float) c.size();   // wraps around, so the ends blend too
    const int i = (int) x % (int) c.size();
    return c[(size_t) i].interpolatedWith (c[(size_t) ((i + 1) % (int) c.size())], x - std::floor (x));
}

void StringView::drawCurves (juce::Graphics& g, juce::Rectangle<float> plot, int dimensions) const
{
    g.reduceClipRegion (plot.expanded (2.0f).toNearestInt());   // ribbons stay inside the plot
    const auto& families = StringEngine::families (dimensions);
    auto curveOf = [&plot] (const StringEngine::Family& f, juce::Path& path, std::vector<juce::Point<float>>& points)
    {
        points.clear();
        bool drawing = false;
        for (int i = 0; i <= 200; ++i)
        {
            const double radius = StringEngine::minRadius * std::pow ((double) StringEngine::maxRadius / StringEngine::minRadius, i / 200.0);
            const double m2 = StringEngine::massSquared (f, radius);
            if (m2 <= 0.0 || std::sqrt (m2) > stringMaxMass + 0.6)
            {
                drawing = false;
                continue;
            }
            const juce::Point<float> pt (radiusToX (plot, radius), massToY (plot, std::sqrt (m2)));
            if (drawing) path.lineTo (pt); else path.startNewSubPath (pt);
            drawing = true;
            points.push_back (pt);
        }
    };
    // A family's colour: by its character (momentum-like, winding-like, or balanced) and its
    // oscillator level; mirrored families (n <-> w) get mirrored colours
    auto colourOf = [] (const StringEngine::Family& f)
    {
        const float balance = (float) (f.n2 - f.w2) / (float) (f.n2 + f.w2 + 1);   // -1 winding .. +1 momentum
        return paletteAt (0.5f + 0.18f * balance + 0.11f * (float) f.levels);
    };
    auto ribbonFill = [&plot] (juce::Colour edge, juce::Colour middle)
    {
        // Symmetric about R = 1, like the spectrum itself
        juce::ColourGradient grad (edge, plot.getX(), 0.0f, edge, plot.getRight(), 0.0f, false);
        grad.addColour ((radiusToX (plot, 1.0) - plot.getX()) / plot.getWidth(), middle);
        return grad;
    };

    // 1. Veils: translucent sheets between a family and the same state one oscillator level up
    std::vector<juce::Point<float>> lower, upper;
    for (const auto& f : families)
        for (const auto& h : families)
        {
            if (h.n2 != f.n2 || h.w2 != f.w2 || h.levels != f.levels + 1)
                continue;
            juce::Path a, b;
            curveOf (f, a, lower);
            curveOf (h, b, upper);
            if (lower.size() < 2 || upper.size() < 2)
                continue;
            juce::Path veil;
            veil.startNewSubPath (lower.front());
            for (auto& pt : lower) veil.lineTo (pt);
            for (auto it = upper.rbegin(); it != upper.rend(); ++it) veil.lineTo (*it);
            veil.closeSubPath();
            const auto c = colourOf (f);
            g.setGradientFill (ribbonFill (c.withAlpha (0.05f), paletteAt (0.62f + 0.07f * (float) f.levels).withAlpha (0.11f)));
            g.fillPath (veil);
        }

    // 2. Silk ribbons: a soft wide glow, a brighter body, and a thin bright core
    std::vector<juce::Point<float>> scratch;
    for (const auto& f : families)
    {
        juce::Path curve;
        curveOf (f, curve, scratch);
        if (scratch.size() < 2)
            continue;
        const auto edge = colourOf (f);
        const auto middle = paletteAt (0.5f + 0.11f * (float) f.levels + 0.25f);
        const float weight = 0.6f + 0.4f * (float) juce::jmin (f.count, 12) / 12.0f;   // shared notes glow brighter
        const struct { float width, alpha; } layers[] = { { 9.0f, 0.06f }, { 3.5f, 0.17f }, { 1.3f, 0.8f } };
        for (const auto& layer : layers)
        {
            g.setGradientFill (ribbonFill (edge.withAlpha (layer.alpha * weight), middle.withAlpha (layer.alpha * weight)));
            g.strokePath (curve, juce::PathStrokeType (layer.width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
}

void StringView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawViewBackground (g, bounds, "THE STRING'S NOTES AGAINST THE RADIUS OF THE EXTRA DIMENSIONS");
    drawLegend (g, bounds.reduced (12.0f, 6.0f).withTrimmedTop (14.0f), "a mirror image about R = 1: T-duality   |   waves: notes ringing now");

    const auto sc = processor.getStringScene();
    const bool on = processor.apvts.getRawParameterValue ("string")->load() >= 0.5f;
    const float R = processor.apvts.getRawParameterValue ("stringradius")->load();
    const int dims = juce::roundToInt (processor.apvts.getRawParameterValue ("stringdims")->load());

    auto plot = bounds.reduced (16.0f, 10.0f).withTrimmedTop (34.0f).withTrimmedLeft (36.0f).withTrimmedBottom (16.0f);

    // Ribbons and veils (cached)
    if (cachedDims != dims || curves.getWidth() != getWidth() || curves.getHeight() != getHeight())
    {
        curves = juce::Image (juce::Image::ARGB, juce::jmax (1, getWidth()), juce::jmax (1, getHeight()), true);
        juce::Graphics cg (curves);
        drawCurves (cg, plot, dims);
        cachedDims = dims;
    }
    g.setOpacity (on ? 1.0f : 0.45f);
    g.drawImageAt (curves, 0, 0);
    g.setOpacity (1.0f);

    // Axes
    g.setFont (juce::FontOptions (10.0f));
    g.setColour (juce::Colour (0xff8a93a6).withAlpha (0.7f));
    for (double r : { 0.25, 0.5, 1.0, 2.0, 4.0 })
    {
        const float x = radiusToX (plot, r);
        g.drawText ("R " + juce::String (r, r < 1.0 ? 2 : 0), juce::Rectangle<float> (x - 24.0f, plot.getBottom() + 2.0f, 48.0f, 12.0f),
                    juce::Justification::centred);
    }
    for (int m = 1; m <= 5; ++m)
        g.drawText (juce::String (m) + "x", juce::Rectangle<float> (plot.getX() - 36.0f, massToY (plot, m) - 6.0f, 30.0f, 12.0f),
                    juce::Justification::centredRight);

    // The notes ringing now, as vibrating strings across the plot: louder notes swing wider,
    // heavier ones wiggle more
    float loudest = 1.0e-9f;
    for (float l : sc.level) loudest = juce::jmax (loudest, l);
    {
        juce::Graphics::ScopedSaveState clip (g);
        g.reduceClipRegion (plot.toNearestInt());
        for (size_t m = 0; m < sc.hz.size(); ++m)
        {
            if (sc.hz[m] <= 0.0f)
                continue;
            const double mass = sc.hz[m] / sc.tensionHz;
            if (mass > stringMaxMass)
                continue;
            const float glow = juce::jlimit (0.0f, 1.0f, std::sqrt (sc.level[m] / loudest));
            if (glow < 0.05f || ! on)
                continue;
            const float y = massToY (plot, mass);
            const float amp = 7.0f * glow;
            const float waves = 1.5f + (float) mass * 1.2f;
            const float speed = 0.6f + 0.25f * (float) mass;
            const auto colour = paletteAt ((float) mass / stringMaxMass * 0.85f + 0.05f);
            juce::Path wave;
            for (int i = 0; i <= 120; ++i)
            {
                const float u = (float) i / 120.0f;
                // a standing wave on the closed string: two travelling waves, left- and right-moving
                const float s = std::sin (6.2831853f * waves * u + phase * speed) + std::sin (6.2831853f * waves * u - phase * speed * 1.13f);
                const juce::Point<float> pt (plot.getX() + u * plot.getWidth(), y + 0.5f * amp * s);
                if (i == 0) wave.startNewSubPath (pt); else wave.lineTo (pt);
            }
            g.setColour (colour.withAlpha (0.07f * glow));
            g.strokePath (wave, juce::PathStrokeType (6.0f));
            g.setColour (colour.withAlpha (0.55f * glow));
            g.strokePath (wave, juce::PathStrokeType (1.0f));
        }
    }

    // Self-dual radius, your radius and its dual
    const float xOne = radiusToX (plot, 1.0), xR = radiusToX (plot, R), xDual = radiusToX (plot, 1.0 / R);
    const float dashes[] = { 3.0f, 4.0f };
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.drawDashedLine ({ xOne, plot.getY(), xOne, plot.getBottom() }, dashes, 2, 1.0f);
    g.setColour (juce::Colour (0xff8a93a6).withAlpha (0.8f));
    g.drawText ("self-dual", juce::Rectangle<float> (xOne - 30.0f, plot.getY() - 14.0f, 60.0f, 12.0f), juce::Justification::centred);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.35f : 0.15f));
    g.drawDashedLine ({ xDual, plot.getY(), xDual, plot.getBottom() }, dashes, 2, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.75f : 0.3f));
    g.drawLine (xR, plot.getY(), xR, plot.getBottom(), 1.2f);

    // The ringing notes on your radius (and mirrored on its dual), with a coloured halo
    for (size_t m = 0; m < sc.hz.size(); ++m)
    {
        if (sc.hz[m] <= 0.0f)
            continue;
        const double mass = sc.hz[m] / sc.tensionHz;
        if (mass > stringMaxMass)
            continue;
        const float glow = juce::jlimit (0.0f, 1.0f, std::sqrt (sc.level[m] / loudest));
        const float y = massToY (plot, mass), size = 3.0f + 5.0f * glow;
        const auto colour = paletteAt ((float) mass / stringMaxMass * 0.85f + 0.05f);
        const float a = on ? 1.0f : 0.3f;
        g.setColour (colour.withAlpha (0.25f * glow * a));
        g.fillEllipse (juce::Rectangle<float> (size * 3.0f, size * 3.0f).withCentre ({ xR, y }));
        g.setColour (colour.withAlpha ((0.35f + 0.65f * glow) * a));
        g.fillEllipse (juce::Rectangle<float> (size, size).withCentre ({ xR, y }));
        g.setColour (colour.withAlpha ((0.15f + 0.35f * glow) * a));
        g.fillEllipse (juce::Rectangle<float> (size, size).withCentre ({ xDual, y }));
    }
}
