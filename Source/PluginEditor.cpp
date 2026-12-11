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
    const juce::Colour qed         (0xffe040fb);   // electric magenta
    const juce::Colour sabine      (0xffe6c88a);   // warm sand
    const juce::Colour bohr        (0xffff8fb8);   // the pink glow of hydrogen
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
      stringOn ("String Theory On", Palette::strings), qedOn ("QED On", Palette::qed),
      sabineOn ("Sabine On", Palette::sabine), bohrOn ("Bohr On", Palette::bohr),
      qedView (p), sabineView (p), bohrView (p), stringView (p), uncertaintyView (p), dispersionView (p), levelView (p),
      particleView (p), propagationView (p), lensView (p),
      chromaMap (p), harmonyPanel (p), processorRef (p)
{
    setLookAndFeel (&lookAndFeel);

    struct Spec { const char* id; const char* name; juce::Colour accent; bool bipolar; };
    const auto mod = Palette::modulation, tone = Palette::tone, uni = Palette::unison, out = Palette::output;
    const auto prop = Palette::propagation, shap = Palette::shapiro, heat = Palette::thermo;
    const auto phon = Palette::phonon, quan = Palette::quantum, heis = Palette::heisenberg, strg = Palette::strings, qedc = Palette::qed, sab = Palette::sabine, bohr = Palette::bohr;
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
        { "stringmix", "Mix", strg, false },
        { "qedmass", "Mass", qedc, false },        { "qedangle", "Angle", qedc, false },
        { "qedaperture", "Aperture", qedc, false }, { "qedcoupling", "Coupling", qedc, false },
        { "qedmix", "Mix", qedc, false },
        { "sabinelength", "Length", sab, false },   { "sabinewidth", "Width", sab, false },
        { "sabineheight", "Height", sab, false },   { "sabinedistance", "Distance", sab, false },
        { "sabinehumidity", "Humidity", sab, false }, { "sabinetemp", "Temperature", sab, false },
        { "sabinemix", "Mix", sab, false },
        { "bohrcharge", "Charge", bohr, false },     { "bohrrydberg", "Rydberg", bohr, false },
        { "bohrtemp", "Temperature", bohr, false },  { "bohrdecay", "Decay", bohr, false },
        { "bohrmix", "Mix", bohr, false }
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
    addAndMakeVisible (qedOn);
    qedOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "qed", qedOn);
    addAndMakeVisible (qedView);
    addAndMakeVisible (sabineOn);
    sabineOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "sabine", sabineOn);
    addAndMakeVisible (sabineView);
    addAndMakeVisible (bohrOn);
    bohrOnAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "bohr", bohrOn);
    addAndMakeVisible (bohrView);
    for (int n1 = 1; n1 <= BohrEngine::numSeries; ++n1)
        seriesBox.addItem (BohrEngine::seriesName (n1), n1);
    seriesBox.setTooltip ("Which lower level the jumps end on: Lyman (1, ultraviolet), Balmer (2, visible), Paschen, Brackett, Pfund (infrared)");
    addAndMakeVisible (seriesBox);
    seriesAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "bohrseries", seriesBox);
    {
        const char* ids[3] = { "sabinewalls", "sabinefloor", "sabineceiling" };
        const char* names[3] = { "WALLS", "FLOOR", "CEILING" };
        juce::StringArray materialNames;
        for (const auto& m : SabineEngine::materials())
            materialNames.add (m.name);
        for (size_t k = 0; k < 3; ++k)
        {
            materialBoxes[k].addItemList (materialNames, 1);
            materialBoxes[k].setTooltip ("What this surface is made of: its absorption coefficient in each octave band comes from standard tables");
            addAndMakeVisible (materialBoxes[k]);
            materialAttachments[k] = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, ids[k], materialBoxes[k]);
            materialLabels[k].setText (names[k], juce::dontSendNotification);
            materialLabels[k].setFont (juce::FontOptions (10.5f, juce::Font::bold));
            materialLabels[k].setColour (juce::Label::textColourId, Palette::textDim);
            materialLabels[k].setJustificationType (juce::Justification::centredLeft);
            addAndMakeVisible (materialLabels[k]);
        }
    }
    addAndMakeVisible (dispersionView);
    addAndMakeVisible (levelView);
    atomBox.addItemList ({ "Oscillator", "Hydrogen", "Box" }, 1);
    atomBox.setTooltip ("The atom's energy ladder: evenly spaced (oscillator), Rydberg 1 - 1/n^2 (hydrogen), or n^2 (particle in a box)");
    addAndMakeVisible (atomBox);
    atomAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, "quantumatom", atomBox);

    // Page tabs (header, centre)
    for (auto* tab : { &soundTab, &physicsTab, &quantumTab, &theoryTab, &roomTab, &atomTab })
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
    theoryTab.setTooltip ("String Theory, QED");
    theoryTab.onClick = [this] { if (theoryTab.getToggleState()) setPage (theoryPage); };
    roomTab.setTooltip ("Sabine: a real room's reverberation");
    roomTab.onClick = [this] { if (roomTab.getToggleState()) setPage (roomPage); };
    atomTab.setTooltip ("Bohr: the atom's spectral lines");
    atomTab.onClick = [this] { if (atomTab.getToggleState()) setPage (atomPage); };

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
             : i < soundPageKnobs + physicsPageKnobs + quantumPageKnobs ? quantumPage
             : i < soundPageKnobs + physicsPageKnobs + quantumPageKnobs + stringKnobs + qedKnobs ? theoryPage
             : i < soundPageKnobs + physicsPageKnobs + quantumPageKnobs + stringKnobs + qedKnobs + sabineKnobs ? roomPage : atomPage;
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
    qedOn.setVisible (page == theoryPage);
    qedView.setVisible (page == theoryPage);
    sabineOn.setVisible (page == roomPage);
    bohrOn.setVisible (page == atomPage);
    bohrView.setVisible (page == atomPage);
    seriesBox.setVisible (page == atomPage);
    sabineView.setVisible (page == roomPage);
    for (size_t k = 0; k < 3; ++k)
    {
        materialBoxes[k].setVisible (page == roomPage);
        materialLabels[k].setVisible (page == roomPage);
    }

    soundTab.setToggleState (page == soundPage, juce::dontSendNotification);
    physicsTab.setToggleState (page == physicsPage, juce::dontSendNotification);
    quantumTab.setToggleState (page == quantumPage, juce::dontSendNotification);
    theoryTab.setToggleState (page == theoryPage, juce::dontSendNotification);
    roomTab.setToggleState (page == roomPage, juce::dontSendNotification);
    atomTab.setToggleState (page == atomPage, juce::dontSendNotification);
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
        repaint (qedReadoutArea);
    }
    if (page == roomPage)
    {
        repaint (sabineReadoutArea);
        repaint (equationArea);
    }
    if (page == atomPage)
    {
        repaint (bohrReadoutArea);
        repaint (bohrTextArea);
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

    if (page == atomPage)
    {
        section (bohrArea, "BOHR MODEL", Palette::bohr);
        const bool bOn = bohrOn.getToggleState();
        auto value = [this] (const char* id) { return processorRef.apvts.getRawParameterValue (id)->load(); };
        const int Z = juce::roundToInt (value ("bohrcharge")), n1 = juce::roundToInt (value ("bohrseries")) + 1;
        const double ry = value ("bohrrydberg"), kelvin = value ("bohrtemp"), decay = value ("bohrdecay");
        const auto ls = BohrEngine::lines (Z, n1, ry, kelvin, decay);
        auto hzText = [] (double f) { return f >= 1000.0 ? juce::String (f / 1000.0, 2) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz"; };
        auto sci = [] (double v)
        {
            const int e = (int) std::floor (std::log10 (v));
            return juce::String (v / std::pow (10.0, e), 2) + "e" + juce::String (e);
        };
        readout (bohrReadoutArea,
                 juce::String (BohrEngine::elementName (Z)) + "  |  " + BohrEngine::seriesName (n1) + " " + juce::String::fromUTF8 ("\xce\xb1")
                     + " " + juce::String (ls[0].nm, 1) + " nm -> " + hzText (ls[0].hz) + "  |  limit " + hzText (ry * Z * Z / (n1 * n1)),
                 bOn);

        auto text = bohrTextArea.toFloat();
        const auto hbar = juce::String::fromUTF8 ("\xc4\xa7"), alpha = juce::String::fromUTF8 ("\xce\xb1"), a0 = juce::String::fromUTF8 ("a\xe2\x82\x80");
        const auto sq = juce::String::fromUTF8 ("\xc2\xb2"), cube = juce::String::fromUTF8 ("\xc2\xb3"), nu = juce::String::fromUTF8 ("\xce\xbd");
        g.setColour (Palette::bohr.withAlpha (bOn ? 0.9f : 0.45f));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("BOHR'S ATOM: " + juce::String (BohrEngine::elementName (Z)) + " (Z = " + juce::String (Z) + "), " + juce::String (BohrEngine::seriesName (n1)).toUpperCase()
                        + " SERIES (JUMPS DOWN TO n = " + juce::String (n1) + ")", text.removeFromTop (17.0f), juce::Justification::centredLeft);
        const int nHigh = n1 + BohrEngine::numLines;
        const juce::String lines[] = {
            "m v r = n " + hbar + "   ->   r = n" + sq + " " + a0 + " / Z = " + juce::String (BohrEngine::radiusNm (1, Z), 4) + " n" + sq + " nm,   v = Z "
                + alpha + " c / n = " + juce::String (juce::roundToInt (BohrEngine::speedKmPerS (1, Z))) + " km/s / n",
            "E = -13.6 Z" + sq + " / n" + sq + " eV:   E1 = " + juce::String (BohrEngine::energyEv (1, Z), 1) + ",  E" + juce::String (n1) + " = "
                + juce::String (BohrEngine::energyEv (n1, Z), 2) + ",  E" + juce::String (n1 + 1) + " = " + juce::String (BohrEngine::energyEv (n1 + 1, Z), 2) + " eV",
            "h" + nu + " = E(upper) - E(lower)   ->   1/" + juce::String::fromUTF8 ("\xce\xbb") + " = R Z" + sq + " (1/n1" + sq + " - 1/n2" + sq + "),   R = "
                + juce::String (BohrEngine::rydbergFor (Z) * 1.0e-7, 5) + " x 10^7 /m (with the nucleus's recoil)",
            "orbit n = " + juce::String (nHigh) + " goes round " + sci (BohrEngine::orbitalHz (nHigh, Z)) + " times a second; its jump to "
                + juce::String (nHigh - 1) + " is " + juce::String (BohrEngine::rydbergInfinity * BohrEngine::lightSpeed * Z * Z
                    * (1.0 / ((nHigh - 1.0) * (nHigh - 1.0)) - 1.0 / ((double) nHigh * nHigh)) / BohrEngine::orbitalHz (nHigh, Z), 3)
                + " x that (correspondence)",
        };
        g.setFont (juce::FontOptions (11.0f));
        for (const auto& l : lines)
        {
            g.setColour (Palette::textDim);
            g.drawFittedText (l, text.removeFromTop (15.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        }
        text.removeFromTop (3.0f);
        // The lines, one row each: wavelength and its colour, pitch, Kramers strength, Einstein A, brightness
        const float cols[] = { 0.0f, 0.13f, 0.30f, 0.37f, 0.53f, 0.68f, 0.84f };
        const char* heads[] = { "jump", "wavelength", "", "sound", "strength f", "A (1/s)", "brightness" };
        auto cell = [&] (juce::Rectangle<float> row, int c) { return row.withX (row.getX() + row.getWidth() * cols[c]).withWidth (row.getWidth() * ((c < 6 ? cols[c + 1] : 1.0f) - cols[c])); };
        g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
        g.setColour (Palette::textDim.withAlpha (0.8f));
        auto headRow = text.removeFromTop (14.0f);
        for (int c = 0; c < 7; ++c) g.drawText (heads[c], cell (headRow, c), juce::Justification::centredLeft);
        double brightest = 1.0e-300;
        for (const auto& l : ls) brightest = std::max (brightest, l.power);
        g.setFont (juce::FontOptions (10.5f));
        const float rowHeight = std::min (13.5f, text.getHeight() / (float) BohrEngine::numLines);
        for (const auto& l : ls)
        {
            auto row = text.removeFromTop (rowHeight);
            const bool audible = l.hz >= 20.0 && l.hz < 20000.0;
            g.setColour (Palette::textBright.withAlpha (bOn ? (audible ? 0.9f : 0.4f) : 0.4f));
            g.drawText (juce::String (l.upper) + " -> " + juce::String (n1), cell (row, 0), juce::Justification::centredLeft);
            g.drawText (l.nm < 1000.0 ? juce::String (l.nm, 1) + " nm" : juce::String (l.nm / 1000.0, 3) + " um", cell (row, 1), juce::Justification::centredLeft);
            g.setColour (BohrView::wavelengthColour (l.nm));
            g.fillRoundedRectangle (cell (row, 2).withSizeKeepingCentre (18.0f, 7.0f), 2.0f);
            g.setColour (Palette::textBright.withAlpha (bOn ? (audible ? 0.9f : 0.4f) : 0.4f));
            g.drawText (audible ? hzText (l.hz) : juce::String ("inaudible"), cell (row, 3), juce::Justification::centredLeft);
            g.drawText (juce::String (l.strength, l.strength < 0.01 ? 5 : 4), cell (row, 4), juce::Justification::centredLeft);
            g.drawText (sci (l.a), cell (row, 5), juce::Justification::centredLeft);
            const auto bar = cell (row, 6).withSizeKeepingCentre (cell (row, 6).getWidth(), 6.0f);
            const float frac = (float) juce::jlimit (0.0, 1.0, 1.0 + std::log10 (l.power / brightest) / 4.0);   // 4 decades
            g.setColour (Palette::bohr.withAlpha (0.15f));
            g.fillRect (bar);
            g.setColour (Palette::bohr.withAlpha (bOn ? 0.85f : 0.35f));
            g.fillRect (bar.withWidth (bar.getWidth() * frac));
        }
        return;
    }

    if (page == roomPage)
    {
        section (sabineArea, "SABINE", Palette::sabine);
        const bool sOn = sabineOn.getToggleState();
        auto value = [this] (const char* id) { return processorRef.apvts.getRawParameterValue (id)->load(); };
        const double L = value ("sabinelength"), W = value ("sabinewidth"), H = value ("sabineheight");
        const double T = value ("sabinetemp"), RH = value ("sabinehumidity"), r = value ("sabinedistance");
        const int walls = juce::roundToInt (value ("sabinewalls")), floor = juce::roundToInt (value ("sabinefloor")),
                  ceiling = juce::roundToInt (value ("sabineceiling"));
        const auto a = SabineEngine::analyse (L, W, H, SabineEngine::alphasOf (walls), SabineEngine::alphasOf (floor),
                                              SabineEngine::alphasOf (ceiling), T, RH);
        const int b = SabineEngine::referenceBand;
        auto num = [] (double v, int places) { return places == 0 ? juce::String (juce::roundToInt (v)) : juce::String (v, places); };
        auto secs = [] (double v) { return v < 1.0 ? juce::String (juce::roundToInt (v * 1000.0)) + " ms" : juce::String (v, 2) + " s"; };
        readout (sabineReadoutArea,
                 "T60 at 1 kHz " + secs (a.sabine[(size_t) b]) + "  |  125 Hz " + secs (a.sabine[0]) + "  |  4 kHz " + secs (a.sabine[5])
                     + "  |  A = " + num (a.totalA[(size_t) b], 1) + " sabins",
                 sOn);

        // The equation, worked through with this room's numbers (at 1 kHz)
        auto text = equationArea.toFloat();
        g.setColour (Palette::sabine.withAlpha (sOn ? 0.9f : 0.45f));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("SABINE'S EQUATION, AT 1 kHz", text.removeFromTop (18.0f), juce::Justification::centredLeft);
        const auto deg = juce::String::fromUTF8 ("\xc2\xb0"), cube = juce::String::fromUTF8 ("\xc2\xb3"), sq = juce::String::fromUTF8 ("\xc2\xb2");
        const auto times = juce::String::fromUTF8 ("\xc3\x97"), sum = juce::String::fromUTF8 ("\xce\xa3"), alpha = juce::String::fromUTF8 ("\xce\xb1");
        const auto& wa = SabineEngine::alphasOf (walls), & fa = SabineEngine::alphasOf (floor), & ca = SabineEngine::alphasOf (ceiling);
        double direct = 0.0, reverberant = 0.0;
        SabineEngine::Point src, lis;
        SabineEngine::positions (L, W, H, r, src, lis);
        const double d0 = SabineEngine::distanceBetween (src, lis);
        SabineEngine::directAndReverberant (d0, a.totalA[(size_t) b], direct, reverberant);
        const juce::String lines[] = {
            "T60 = (24 ln 10 / c) " + times + " V / A,   A = " + sum + " S" + alpha + " + 4 m V",
            "c = 331.3 " + juce::String::fromUTF8 ("\xe2\x88\x9a") + "(1 + T/273.15) = " + num (a.c, 1) + " m/s at " + num (T, 1) + " " + deg
                + "C,  so 24 ln 10 / c = " + num (a.constant, 4) + " s/m",
            "V = " + num (L, 1) + " " + times + " " + num (W, 1) + " " + times + " " + num (H, 1) + " = " + num (a.volume, 0) + " m" + cube
                + ",   S = " + num (a.surface, 0) + " m" + sq + ",   mean free path 4V/S = " + num (a.meanFreePath, 2) + " m",
            "A = walls " + num (a.wallArea, 0) + " " + times + " " + num (wa[(size_t) b], 3) + " + floor " + num (a.floorArea, 0) + " " + times + " "
                + num (fa[(size_t) b], 3) + " + ceiling " + num (a.ceilingArea, 0) + " " + times + " " + num (ca[(size_t) b], 3)
                + " + air 4 " + times + " " + num (a.airM[(size_t) b], 5) + " " + times + " " + num (a.volume, 0),
            "   = " + num (a.wallsA[(size_t) b], 2) + " + " + num (a.floorA[(size_t) b], 2) + " + " + num (a.ceilingA[(size_t) b], 2) + " + "
                + num (a.airA[(size_t) b], 2) + " = " + num (a.totalA[(size_t) b], 2) + " m" + sq + " (sabins)   [air: " + num (RH, 0) + " % RH, ISO 9613-1]",
            "T60 = " + num (a.constant, 4) + " " + times + " " + num (a.volume, 0) + " / " + num (a.totalA[(size_t) b], 2) + " = "
                + secs (a.sabine[(size_t) b]) + "     (Eyring, for absorbent rooms: " + secs (a.eyring[(size_t) b]) + ")",
            "critical distance " + juce::String::fromUTF8 ("\xe2\x88\x9a") + "(A / 16" + juce::String::fromUTF8 ("\xcf\x80") + ") = "
                + num (a.criticalDistance, 2) + " m;  you listen at " + num (d0, 1) + " m: direct / room = "
                + num (20.0 * std::log10 (direct / reverberant), 1) + " dB",
            "Schroeder frequency 2000 " + juce::String::fromUTF8 ("\xe2\x88\x9a") + "(T60 / V) = " + num (a.schroederHz, 0)
                + " Hz: below it single room modes ring, above it the field is diffuse",
        };
        g.setFont (juce::FontOptions (11.5f));
        for (size_t k = 0; k < std::size (lines); ++k)
        {
            g.setColour (k == 0 || k == 5 ? Palette::textBright.withAlpha (sOn ? 0.95f : 0.5f) : Palette::textDim);
            g.drawFittedText (lines[k], text.removeFromTop (17.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        }
        return;
    }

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
        g.drawFittedText (lines, text.toNearestInt(), juce::Justification::topLeft, 3, 1.0f);

        // QED: what the loudest partial becomes, and how much light still scatters at its energy
        section (qedArea, "QED", Palette::qed);
        const auto q = processorRef.getQEDScene();
        const bool qOn = qedOn.getToggleState();
        const double theta = q.angleDeg * QEDEngine::pi / 180.0;
        const double f = q.count > 0 ? (double) q.hz[0] : 1000.0;
        const double f1 = QEDEngine::scatteredHz (f, q.massHz, theta);
        auto hzText = [] (double v) { return v >= 1000.0 ? juce::String (v / 1000.0, 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
        readout (qedReadoutArea,
                 hzText (f) + " -> " + hzText (f1) + " (" + juce::String (juce::roundToInt (1200.0 * std::log2 (f1 / f))) + " cents)  |  cross-section "
                     + juce::String (juce::roundToInt (100.0 * QEDEngine::totalCrossSection (f / q.massHz))) + " % of classical",
                 qOn);

        auto qt = comptonArea.toFloat();
        g.setColour (Palette::qed.withAlpha (qOn ? 0.9f : 0.45f));
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText ("COMPTON SCATTERING", qt.removeFromTop (18.0f), juce::Justification::centredLeft);
        g.setColour (Palette::textDim);
        g.setFont (juce::FontOptions (12.0f));
        g.drawFittedText ("Every photon hands energy to the electron it hits: 1/f' = 1/f + (1 - cos " + juce::String::fromUTF8 ("\xce\xb8")
                              + ") / Mass. High notes fall furthest, never above Mass / (1 - cos " + juce::String::fromUTF8 ("\xce\xb8")
                              + "). Klein-Nishina: hard light scatters less, mostly forward.",
                          qt.toNearestInt(), juce::Justification::topLeft, 3, 1.0f);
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
        auto row = headerArea.withTrimmedBottom (6).removeFromRight (300).withSizeKeepingCentre (300, 30);
        versionArea = row.withY (row.getY() - 24).withHeight (18);
        nextPreset.setBounds (row.removeFromRight (30).reduced (8, 9));
        row.removeFromRight (6);
        prevPreset.setBounds (row.removeFromLeft (30).reduced (8, 9));
        row.removeFromLeft (6);
        presetBox.setBounds (row);

        // Page tabs in the gap between the logo (left) and the preset browser (right, 300 wide)
        const int gapLeft = headerArea.getX() + 226, gapRight = headerArea.getRight() - 300 - 12;
        const int tabsWidth = juce::jmin (504, gapRight - gapLeft), tabWidth = (tabsWidth - 5 * 6) / 6;
        auto tabs = headerArea.withTrimmedBottom (6).withSizeKeepingCentre (tabsWidth, 30)
                              .withX (gapLeft + juce::jmax (0, (gapRight - gapLeft - tabsWidth) / 2));
        for (auto* tab : { &soundTab, &physicsTab, &quantumTab, &theoryTab, &roomTab, &atomTab })
        {
            tab->setBounds (tabs.removeFromLeft (tabWidth));
            tabs.removeFromLeft (6);
        }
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

    // Theory page: two tall rows; knobs and a note on the left, a large view on the right
    {
        auto rows = pageArea;
        stringArea = rows.removeFromTop ((rows.getHeight() - 10) / 2);
        rows.removeFromTop (10);
        qedArea = rows;
    }
    placeSwitch (stringOn, stringArea);
    placeSwitch (qedOn, qedArea);

    // Room page: one tall panel. Two rows of knobs and the materials on the left, the equation
    // worked through underneath them; the views on the right
    sabineArea = pageArea;
    placeSwitch (sabineOn, sabineArea);
    bohrArea = pageArea;
    placeSwitch (bohrOn, bohrArea);
    seriesBox.setBounds (bohrArea.getRight() - 14 - 76 - 10 - 120, bohrArea.getY() + 3, 120, 20);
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
    qedReadoutArea = readoutIn (qedArea);
    sabineReadoutArea = readoutIn (sabineArea);
    bohrReadoutArea = readoutIn (bohrArea).withTrimmedRight (130);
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
    qedView.setBounds (viewIn (qedArea));
    sabineView.setBounds (viewIn (sabineArea));
    bohrView.setBounds (viewIn (bohrArea));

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

    const auto stringKnobRow = stringArea.withWidth (knobPart).withHeight (138);
    layoutPanel (stringKnobRow, firstQuantum + (size_t) quantumPageKnobs, stringKnobs);
    dualityArea = stringArea.withWidth (knobPart).withY (stringKnobRow.getBottom() - 2)
                            .withBottom (stringArea.getBottom() - 8).reduced (22, 0);
    const auto qedKnobRow = qedArea.withWidth (knobPart).withHeight (138);
    layoutPanel (qedKnobRow, firstQuantum + (size_t) (quantumPageKnobs + stringKnobs), qedKnobs);
    comptonArea = qedArea.withWidth (knobPart).withY (qedKnobRow.getBottom() - 2)
                         .withBottom (qedArea.getBottom() - 8).reduced (22, 0);

    {
        const size_t firstRoom = (size_t) (soundPageKnobs + physicsPageKnobs + quantumPageKnobs + stringKnobs + qedKnobs);
        const auto row1 = sabineArea.withWidth (knobPart).withHeight (24 + 112);
        layoutPanel (row1, firstRoom, 4);   // Length, Width, Height, Distance
        // Second row: Humidity, Temperature, Mix in the first three columns, the materials in the fourth
        auto row2 = sabineArea.withWidth (knobPart).withY (row1.getBottom() - 24).withHeight (24 + 112);
        const int column = (row2.getWidth() - 16) / 4;
        layoutPanel (row2.withWidth (8 + 3 * column + 8), firstRoom + 4, 3);
        auto materials = row2.withTrimmedTop (24).withTrimmedBottom (4).withX (row2.getX() + 8 + 3 * column).withWidth (column).reduced (4, 0);
        for (size_t k = 0; k < 3; ++k)
        {
            auto cell = materials.removeFromTop (materials.getHeight() / (3 - (int) k));
            materialLabels[k].setBounds (cell.removeFromTop (13));
            materialBoxes[k].setBounds (cell.removeFromTop (22));
        }
        equationArea = sabineArea.withWidth (knobPart).withY (row2.getBottom() + 2).withBottom (sabineArea.getBottom() - 8).reduced (22, 0);
    }
    {
        const size_t firstAtom = (size_t) (soundPageKnobs + physicsPageKnobs + quantumPageKnobs + stringKnobs + qedKnobs + sabineKnobs);
        const auto row = bohrArea.withWidth (knobPart).withHeight (24 + 112);
        layoutPanel (row, firstAtom, bohrKnobs);
        bohrTextArea = bohrArea.withWidth (knobPart).withY (row.getBottom() + 2).withBottom (bohrArea.getBottom() - 6).reduced (22, 0);
    }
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

// ---- QED: Compton scattering -------------------------------------------------------

QEDView::QEDView (ChorusAudioProcessor& p) : processor (p)
{
    startTimerHz (30);
}

void QEDView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawViewBackground (g, bounds, "COMPTON SCATTERING");

    const auto sc = processor.getQEDScene();
    const bool on = processor.apvts.getRawParameterValue ("qed")->load() >= 0.5f;
    const float a = on ? 1.0f : 0.35f;
    const double pi = QEDEngine::pi, theta = sc.angleDeg * pi / 180.0, mass = sc.massHz;
    const double f = sc.count > 0 ? (double) sc.hz[0] : 1000.0;   // the loudest partial, or 1 kHz in silence
    const auto magenta = Palette::qed, cyan = juce::Colour (0xff01e0ed), dim = juce::Colour (0xff8a93a6);

    auto inner = bounds.reduced (12.0f, 6.0f).withTrimmedTop (14.0f);
    auto left = inner.removeFromLeft (juce::jmin (210.0f, inner.getWidth() * 0.42f));
    inner.removeFromLeft (14.0f);

    // ---- Left: the scattering, seen from the side -------------------------------------------
    {
        const juce::Point<float> e (left.getX() + left.getWidth() * 0.5f, left.getCentreY() + 8.0f);
        const float reach = juce::jmin (left.getWidth() * 0.5f - 4.0f, left.getHeight() * 0.5f - 12.0f);
        auto dir = [] (double ang) { return juce::Point<float> ((float) std::cos (ang), (float) -std::sin (ang)); };

        // Klein-Nishina pattern for this photon (number of photons per solid angle, 1 straight ahead)
        juce::Path lobe;
        for (int i = 0; i <= 180; ++i)
        {
            const double ang = 2.0 * pi * i / 180.0, P = QEDEngine::scatteredHz (f, mass, ang) / f;
            const double s2 = std::sin (ang) * std::sin (ang);
            const float r = reach * (float) (0.5 * P * P * (P + 1.0 / P - s2));
            const auto pt = e + dir (ang) * r;
            if (i == 0) lobe.startNewSubPath (pt); else lobe.lineTo (pt);
        }
        lobe.closeSubPath();
        g.setColour (magenta.withAlpha (0.10f * a));
        g.fillPath (lobe);
        g.setColour (magenta.withAlpha (0.35f * a));
        g.strokePath (lobe, juce::PathStrokeType (1.0f));

        // A wave along a ray, with this wavelength (pixels), drifting outwards
        auto wave = [&] (juce::Point<float> from, juce::Point<float> to, float lambda, juce::Colour c, float amp)
        {
            const auto d = to - from;
            const float len = d.getDistanceFromOrigin();
            if (len < 1.0f) return;
            const juce::Point<float> u (d.x / len, d.y / len), n (-u.y, u.x);
            juce::Path p;
            const int steps = (int) len;
            for (int i = 0; i <= steps; ++i)
            {
                const float s = (float) i;
                const float y = amp * std::sin (6.2831853f * s / lambda - phase);
                const auto pt = from + u * s + n * y;
                if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
            }
            g.setColour (c.withAlpha (0.12f * a));
            g.strokePath (p, juce::PathStrokeType (5.0f));
            g.setColour (c.withAlpha (0.85f * a));
            g.strokePath (p, juce::PathStrokeType (1.3f));
        };
        const float lambda = 10.0f;
        wave ({ left.getX(), e.y }, e, lambda, cyan, 3.5f);

        // The detectors: one at Angle (mono), or left and right at Angle -+ Aperture
        const int detectors = sc.stereo ? 2 : 1;
        for (int ch = 0; ch < detectors; ++ch)
        {
            const double ang = QEDEngine::detectorAngle (sc.angleDeg, sc.apertureDeg, ch, detectors);
            const double ratio = f / QEDEngine::scatteredHz (f, mass, ang);   // lambda' / lambda
            const auto end = e + dir (ang) * reach;
            wave (e, end, lambda * (float) ratio, magenta.interpolatedWith (cyan, (float) juce::jlimit (0.0, 1.0, 1.0 / ratio) * 0.5f), 3.0f);
            g.setColour (juce::Colours::white.withAlpha (0.8f * a));
            g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (end));
            if (detectors == 2)
            {
                g.setFont (juce::FontOptions (9.0f, juce::Font::bold));
                g.setColour (dim);
                g.drawText (ch == 0 ? "L" : "R", juce::Rectangle<float> (12.0f, 10.0f).withCentre (end + dir (ang) * 9.0f), juce::Justification::centred);
            }
        }

        // The electron recoils below the axis: cot phi = (1 + f/Mass) tan(theta / 2)
        if (theta > 1.0e-3)
        {
            const double phi = std::atan2 (1.0, (1.0 + f / mass) * std::tan (0.5 * theta));
            const auto end = e + juce::Point<float> ((float) std::cos (phi), (float) std::sin (phi)) * reach * 0.75f;
            const float dashes[] = { 3.0f, 3.0f };
            g.setColour (dim.withAlpha (0.7f * a));
            g.drawDashedLine ({ e, end }, dashes, 2, 1.2f);
            g.setFont (juce::FontOptions (9.0f));
            g.drawText ("recoil", juce::Rectangle<float> (40.0f, 10.0f).withCentre (end + juce::Point<float> (0.0f, 7.0f)), juce::Justification::centred);
        }
        g.setColour (juce::Colours::white.withAlpha (0.25f * a));
        g.fillEllipse (juce::Rectangle<float> (14.0f, 14.0f).withCentre (e));
        g.setColour (juce::Colours::white.withAlpha (0.95f * a));
        g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre (e));
    }

    // ---- Right: where every pitch lands, after 1..4 scatterings ---------------------------------
    drawLegend (g, bounds.reduced (12.0f, 6.0f), "pitch in (across) -> pitch out (up), 1 to 4 scatterings");
    auto plot = inner.withTrimmedTop (16.0f).withTrimmedLeft (24.0f).withTrimmedBottom (12.0f);
    const double lo = 50.0, hi = 12000.0;
    auto toX = [&] (double hz) { return plot.getX() + plot.getWidth() * (float) (std::log (hz / lo) / std::log (hi / lo)); };
    auto toY = [&] (double hz) { return plot.getBottom() - plot.getHeight() * (float) (std::log (hz / lo) / std::log (hi / lo)); };

    g.setFont (juce::FontOptions (9.5f));
    g.setColour (dim.withAlpha (0.7f));
    for (double t : { 100.0, 1000.0, 10000.0 })
    {
        const auto label = t >= 1000.0 ? juce::String (juce::roundToInt (t / 1000.0)) + "k" : juce::String (juce::roundToInt (t));
        g.drawText (label, juce::Rectangle<float> (toX (t) - 15.0f, plot.getBottom() + 1.0f, 30.0f, 11.0f), juce::Justification::centred);
        g.drawText (label, juce::Rectangle<float> (plot.getX() - 26.0f, toY (t) - 5.5f, 22.0f, 11.0f), juce::Justification::centredRight);
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.drawVerticalLine (juce::roundToInt (toX (t)), plot.getY(), plot.getBottom());
        g.drawHorizontalLine (juce::roundToInt (toY (t)), plot.getX(), plot.getRight());
        g.setColour (dim.withAlpha (0.7f));
    }

    juce::Graphics::ScopedSaveState clip (g);
    g.reduceClipRegion (plot.toNearestInt());
    const float dashes[] = { 3.0f, 4.0f };
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.drawDashedLine ({ toX (lo), toY (lo), toX (hi), toY (hi) }, dashes, 2, 1.0f);   // no scattering: pitch unchanged
    if (theta > 1.0e-3)
    {
        const double ceiling = mass / (1.0 - std::cos (theta));   // no pitch can come out above this
        if (ceiling < hi)
        {
            g.setColour (magenta.withAlpha (0.4f * a));
            g.drawDashedLine ({ plot.getX(), toY (ceiling), plot.getRight(), toY (ceiling) }, dashes, 2, 1.0f);
            g.setFont (juce::FontOptions (9.0f));
            g.drawText ("ceiling", juce::Rectangle<float> (plot.getX() + 3.0f, toY (ceiling) - 12.0f, 60.0f, 11.0f), juce::Justification::centredLeft);
        }
    }
    double heaviest = 0.0;
    for (int n = 1; n <= QEDEngine::maxOrder; ++n) heaviest = juce::jmax (heaviest, QEDEngine::orderWeight (n, sc.coupling));
    for (int n = QEDEngine::maxOrder; n >= 1; --n)
    {
        const float w = (float) (QEDEngine::orderWeight (n, sc.coupling) / heaviest);
        const auto colour = magenta.interpolatedWith (cyan, (float) (n - 1) / (float) (QEDEngine::maxOrder - 1));
        juce::Path curve;
        for (int i = 0; i <= 160; ++i)
        {
            const double in = lo * std::pow (hi / lo, i / 160.0);
            const auto pt = juce::Point<float> (toX (in), toY (juce::jmax (lo * 0.5, QEDEngine::scatteredHz (in, mass, theta, n))));
            if (i == 0) curve.startNewSubPath (pt); else curve.lineTo (pt);
        }
        g.setColour (colour.withAlpha ((0.06f + 0.10f * w) * a));
        g.strokePath (curve, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (colour.withAlpha ((0.25f + 0.7f * w) * a));
        g.strokePath (curve, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // The partials playing now, on this order's curve
        if (! on)
            continue;
        for (int k = 0; k < sc.count; ++k)
        {
            const double in = sc.hz[(size_t) k];
            if (in < lo || in > hi)
                continue;
            const float glow = juce::jlimit (0.0f, 1.0f, 1.0f + 20.0f * std::log10 (juce::jmax (1.0e-6f, sc.level[(size_t) k])) / 60.0f);
            const float size = (2.0f + 5.0f * glow) * (0.5f + 0.5f * w);
            const juce::Point<float> pt (toX (in), toY (juce::jmax (lo * 0.5, QEDEngine::scatteredHz (in, mass, theta, n))));
            g.setColour (colour.withAlpha (0.25f * glow * w));
            g.fillEllipse (juce::Rectangle<float> (size * 3.0f, size * 3.0f).withCentre (pt));
            g.setColour (colour.withAlpha ((0.4f + 0.6f * glow) * w));
            g.fillEllipse (juce::Rectangle<float> (size, size).withCentre (pt));
        }
    }
}

// ---- Sabine: the room, its decay, its reverberation times and its absorption ---------------

SabineView::SabineView (ChorusAudioProcessor& p) : processor (p)
{
    history.fill (-120.0f);
    startTimerHz (30);
}

void SabineView::timerCallback()
{
    history[(size_t) head] = processor.getRoomLevelDb();
    head = (head + 1) % historyLength;
    phase += 0.05f;
    repaint();
}

namespace
{
    const juce::Colour wallColour (0xffe6c88a), floorColour (0xfff16b1f), ceilingColour (0xff01e0ed), airColour (0xff93dc1a);

    juce::String bandLabel (double hz) { return hz >= 1000.0 ? juce::String (juce::roundToInt (hz / 1000.0)) + "k" : juce::String (juce::roundToInt (hz)); }
}

void SabineView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawViewBackground (g, bounds, "THE ROOM");
    auto value = [this] (const char* id) { return processor.apvts.getRawParameterValue (id)->load(); };
    const bool on = value ("sabine") >= 0.5f;
    SabineEngine::Params p;
    p.length = value ("sabinelength"); p.width = value ("sabinewidth"); p.height = value ("sabineheight");
    p.walls = juce::roundToInt (value ("sabinewalls")); p.floor = juce::roundToInt (value ("sabinefloor"));
    p.ceiling = juce::roundToInt (value ("sabineceiling"));
    p.temperature = value ("sabinetemp"); p.humidity = value ("sabinehumidity"); p.distance = value ("sabinedistance");
    const auto a = SabineEngine::analyse (p.length, p.width, p.height, SabineEngine::alphasOf (p.walls), SabineEngine::alphasOf (p.floor),
                                          SabineEngine::alphasOf (p.ceiling), p.temperature, p.humidity);

    auto area = bounds.reduced (12.0f, 6.0f).withTrimmedTop (14.0f);
    auto top = area.removeFromTop (area.getHeight() * 0.52f);
    area.removeFromTop (6.0f);
    drawRoom (g, top.removeFromLeft (top.getWidth() * 0.55f), p, a, on);
    top.removeFromLeft (10.0f);
    drawDecay (g, top, a, on);
    drawBands (g, area.removeFromLeft (area.getWidth() * 0.5f - 5.0f), a, on);
    area.removeFromLeft (10.0f);
    drawAbsorption (g, area, a, on);
}

void SabineView::drawRoom (juce::Graphics& g, juce::Rectangle<float> area, const SabineEngine::Params& p,
                           const SabineEngine::Acoustics& a, bool on) const
{
    const float alphaOn = on ? 1.0f : 0.4f;
    const double L = p.length, W = p.width, H = p.height;
    // Isometric projection, scaled to fit
    const double c30 = std::cos (juce::MathConstants<double>::pi / 6.0), s30 = 0.5;
    // Raw projection extents: x - y runs from -W to L, (x + y)/2 - z from -H to (L + W)/2
    const double minX = -W * c30, maxX = L * c30, minY = -H, maxY = (L + W) * s30;
    auto fit = area.withTrimmedTop (16.0f).withTrimmedBottom (14.0f).reduced (4.0f, 0.0f);
    const float s = (float) std::min (fit.getWidth() / (maxX - minX), fit.getHeight() / (maxY - minY));
    const float ox = fit.getCentreX() - (float) (0.5 * (minX + maxX)) * s;
    const float oy = fit.getCentreY() - (float) (0.5 * (minY + maxY)) * s;
    auto proj = [&] (double x, double y, double z)
    {
        return juce::Point<float> (ox + (float) ((x - y) * c30) * s, oy + (float) ((x + y) * s30 - z) * s);
    };
    auto face = [&] (std::initializer_list<juce::Point<float>> pts, juce::Colour c, float fill)
    {
        juce::Path path;
        bool first = true;
        for (auto pt : pts) { if (first) path.startNewSubPath (pt); else path.lineTo (pt); first = false; }
        path.closeSubPath();
        g.setColour (c.withAlpha (fill * alphaOn));
        g.fillPath (path);
        g.setColour (c.withAlpha (0.55f * alphaOn));
        g.strokePath (path, juce::PathStrokeType (1.0f));
    };
    auto absorb = [] (int m) { double s2 = 0.0; for (double v : SabineEngine::alphasOf (m)) s2 += v; return (float) (s2 / SabineEngine::numBands); };
    // Back walls and the floor, tinted by how absorbent they are; the ceiling as an outline
    face ({ proj (0, 0, 0), proj (L, 0, 0), proj (L, 0, H), proj (0, 0, H) }, wallColour, 0.05f + 0.25f * absorb (p.walls));
    face ({ proj (0, 0, 0), proj (0, W, 0), proj (0, W, H), proj (0, 0, H) }, wallColour, 0.05f + 0.25f * absorb (p.walls));
    face ({ proj (0, 0, 0), proj (L, 0, 0), proj (L, W, 0), proj (0, W, 0) }, floorColour, 0.06f + 0.30f * absorb (p.floor));
    {
        juce::Path ceilingEdge;
        ceilingEdge.startNewSubPath (proj (0, W, H)); ceilingEdge.lineTo (proj (L, W, H)); ceilingEdge.lineTo (proj (L, 0, H));
        ceilingEdge.startNewSubPath (proj (L, W, H)); ceilingEdge.lineTo (proj (L, W, 0));
        ceilingEdge.startNewSubPath (proj (0, W, 0)); ceilingEdge.lineTo (proj (0, W, H));
        ceilingEdge.startNewSubPath (proj (L, 0, 0)); ceilingEdge.lineTo (proj (L, 0, H));
        g.setColour (ceilingColour.withAlpha ((0.25f + 0.5f * absorb (p.ceiling)) * alphaOn));
        const float dashes[] = { 3.0f, 3.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (ceilingEdge, ceilingEdge, dashes, 2);
        g.fillPath (ceilingEdge);
    }

    // Source, listener, the direct path, and the six first reflections (each bent at its surface)
    SabineEngine::Point src, lis;
    SabineEngine::positions (L, W, H, p.distance, src, lis);
    for (const auto& im : SabineEngine::images())
    {
        if (std::abs (im.nx) + std::abs (im.ny) + std::abs (im.nz) != 1)
            continue;
        const auto img = SabineEngine::imageOf (im, src, L, W, H);
        // where the line from the image to the listener crosses the reflecting surface
        double t = 0.5;
        if (im.nx != 0) { const double plane = im.nx > 0 ? L : 0.0; t = (plane - img.x) / (lis.x - img.x); }
        if (im.ny != 0) { const double plane = im.ny > 0 ? W : 0.0; t = (plane - img.y) / (lis.y - img.y); }
        if (im.nz != 0) { const double plane = im.nz > 0 ? H : 0.0; t = (plane - img.z) / (lis.z - img.z); }
        const SabineEngine::Point hit { img.x + t * (lis.x - img.x), img.y + t * (lis.y - img.y), img.z + t * (lis.z - img.z) };
        const auto colour = im.nz < 0 ? floorColour : im.nz > 0 ? ceilingColour : wallColour;
        juce::Path ray;
        ray.startNewSubPath (proj (src.x, src.y, src.z));
        ray.lineTo (proj (hit.x, hit.y, hit.z));
        ray.lineTo (proj (lis.x, lis.y, lis.z));
        juce::Path dashed;
        const float dashes[] = { 4.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dashed, ray, dashes, 2);
        g.setColour (colour.withAlpha (0.55f * alphaOn));
        g.fillPath (dashed);
        g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (proj (hit.x, hit.y, hit.z)));
    }
    g.setColour (juce::Colours::white.withAlpha (0.85f * alphaOn));
    g.drawLine ({ proj (src.x, src.y, src.z), proj (lis.x, lis.y, lis.z) }, 1.4f);
    // Sound spreading from the source: rings growing at the speed of sound (slowed down a lot)
    for (int k = 0; k < 3; ++k)
    {
        const float rr = std::fmod (phase * 14.0f + (float) k * 14.0f, 42.0f);
        g.setColour (juce::Colours::white.withAlpha ((1.0f - rr / 42.0f) * 0.35f * alphaOn));
        g.drawEllipse (juce::Rectangle<float> (rr * 2.0f, rr).withCentre (proj (src.x, src.y, src.z)), 1.0f);
    }
    g.setColour (juce::Colours::white.withAlpha (alphaOn));
    g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (proj (src.x, src.y, src.z)));
    g.setColour (Palette::sabine.withAlpha (alphaOn));
    g.fillEllipse (juce::Rectangle<float> (8.0f, 8.0f).withCentre (proj (lis.x, lis.y, lis.z)));
    g.setFont (juce::FontOptions (9.0f));
    g.setColour (juce::Colour (0xff8a93a6));
    g.drawText ("source", juce::Rectangle<float> (50.0f, 10.0f).withCentre (proj (src.x, src.y, src.z) + juce::Point<float> (0.0f, 10.0f)), juce::Justification::centred);
    g.drawText ("you", juce::Rectangle<float> (40.0f, 10.0f).withCentre (proj (lis.x, lis.y, lis.z) + juce::Point<float> (0.0f, 10.0f)), juce::Justification::centred);
    g.drawText (juce::String (p.length, 1) + " x " + juce::String (p.width, 1) + " x " + juce::String (p.height, 1) + " m  |  "
                    + juce::String (juce::roundToInt (a.volume)) + " m" + juce::String::fromUTF8 ("\xc2\xb3"),
                area.removeFromBottom (11.0f), juce::Justification::centredLeft);
}

void SabineView::drawDecay (juce::Graphics& g, juce::Rectangle<float> area, const SabineEngine::Acoustics& a, bool on) const
{
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    g.setColour (juce::Colour (0xff8a93a6));
    g.drawText ("REVERBERATION, LIVE (last 5 s)", area.removeFromTop (12.0f), juce::Justification::centredLeft);
    auto plot = area.withTrimmedLeft (22.0f).withTrimmedBottom (11.0f).withTrimmedTop (4.0f);
    g.setColour (juce::Colours::white.withAlpha (0.04f));
    g.fillRect (plot);
    const float range = 70.0f;
    float top = -120.0f;
    for (float v : history) top = std::max (top, v);
    top = std::ceil (top / 10.0f) * 10.0f;
    auto toY = [&] (float db) { return plot.getY() + plot.getHeight() * juce::jlimit (0.0f, 1.0f, (top - db) / range); };
    g.setFont (juce::FontOptions (9.0f));
    for (int d = 0; d <= 60; d += 20)
    {
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine (juce::roundToInt (toY (top - (float) d)), plot.getX(), plot.getRight());
        g.setColour (juce::Colour (0xff8a93a6).withAlpha (0.7f));
        g.drawText ("-" + juce::String (d), juce::Rectangle<float> (plot.getX() - 22.0f, toY (top - (float) d) - 5.0f, 19.0f, 10.0f), juce::Justification::centredRight);
    }
    // Sabine's slope: 60 dB in one T60 (at 1 kHz), drawn from the top-left as a guide
    const double seconds = historyLength / 30.0;
    const float x60 = plot.getX() + plot.getWidth() * (float) std::min (1.0, a.sabine[3] / seconds);
    g.setColour (Palette::sabine.withAlpha (on ? 0.6f : 0.25f));
    const float dashes[] = { 4.0f, 3.0f };
    const float endX = std::min (plot.getRight(), x60);
    g.drawDashedLine ({ plot.getX(), toY (top), endX, toY (top - 60.0f * (endX - plot.getX()) / std::max (1.0f, x60 - plot.getX())) }, dashes, 2, 1.2f);
    g.drawText ("Sabine slope", juce::Rectangle<float> (plot.getX() + 4.0f, toY (top) + 2.0f, 70.0f, 10.0f), juce::Justification::centredLeft);

    juce::Path curve;
    for (int i = 0; i < historyLength; ++i)
    {
        const float v = history[(size_t) ((head + i) % historyLength)];
        const juce::Point<float> pt (plot.getX() + plot.getWidth() * (float) i / (float) (historyLength - 1), toY (v));
        if (i == 0) curve.startNewSubPath (pt); else curve.lineTo (pt);
    }
    g.setColour (juce::Colours::white.withAlpha (on ? 0.85f : 0.3f));
    g.strokePath (curve, juce::PathStrokeType (1.2f));
    g.setColour (juce::Colour (0xff8a93a6).withAlpha (0.7f));
    g.drawText ("dB", juce::Rectangle<float> (plot.getX() - 22.0f, plot.getBottom() + 1.0f, 20.0f, 10.0f), juce::Justification::centredRight);
    g.drawText ("now", juce::Rectangle<float> (plot.getRight() - 30.0f, plot.getBottom() + 1.0f, 30.0f, 10.0f), juce::Justification::centredRight);
}

void SabineView::drawBands (juce::Graphics& g, juce::Rectangle<float> area, const SabineEngine::Acoustics& a, bool on) const
{
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    g.setColour (juce::Colour (0xff8a93a6));
    g.drawText ("T60 BY OCTAVE: SABINE (bars), EYRING (lines)", area.removeFromTop (12.0f), juce::Justification::centredLeft);
    auto plot = area.withTrimmedBottom (12.0f).withTrimmedTop (12.0f);
    double most = 0.1;
    for (double t : a.sabine) most = std::max (most, t);
    const float w = plot.getWidth() / SabineEngine::numBands;
    for (int b = 0; b < SabineEngine::numBands; ++b)
    {
        const auto col = plot.withX (plot.getX() + w * (float) b).withWidth (w).reduced (w * 0.18f, 0.0f);
        const float hs = (float) (a.sabine[(size_t) b] / most) * col.getHeight(), he = (float) (a.eyring[(size_t) b] / most) * col.getHeight();
        const auto colour = StringView::paletteAt (0.05f + 0.8f * (float) b / 5.0f);
        g.setColour (colour.withAlpha (on ? 0.75f : 0.3f));
        g.fillRoundedRectangle (col.withTop (col.getBottom() - hs), 2.0f);
        g.setColour (juce::Colours::white.withAlpha (on ? 0.9f : 0.35f));
        g.drawLine (col.getX() - 2.0f, col.getBottom() - he, col.getRight() + 2.0f, col.getBottom() - he, 1.4f);
        g.setFont (juce::FontOptions (9.0f));
        g.setColour (juce::Colour (0xffe8ecf4).withAlpha (on ? 0.9f : 0.4f));
        const double t = a.sabine[(size_t) b];
        g.drawText (t < 1.0 ? juce::String (t, 2) : juce::String (t, 1), juce::Rectangle<float> (col.getX() - 6.0f, col.getBottom() - hs - 11.0f, col.getWidth() + 12.0f, 10.0f),
                    juce::Justification::centred);
        g.setColour (juce::Colour (0xff8a93a6));
        g.drawText (bandLabel (SabineEngine::bandHz[(size_t) b]), juce::Rectangle<float> (col.getX() - 6.0f, plot.getBottom() + 1.0f, col.getWidth() + 12.0f, 10.0f),
                    juce::Justification::centred);
    }
}

void SabineView::drawAbsorption (juce::Graphics& g, juce::Rectangle<float> area, const SabineEngine::Acoustics& a, bool on) const
{
    g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
    g.setColour (juce::Colour (0xff8a93a6));
    g.drawText ("WHERE THE ABSORPTION A COMES FROM (sabins)", area.removeFromTop (12.0f), juce::Justification::centredLeft);
    auto legend = area.removeFromBottom (11.0f);
    auto plot = area.withTrimmedBottom (12.0f).withTrimmedTop (12.0f);
    double most = 1.0e-6;
    for (double t : a.totalA) most = std::max (most, t);
    const float w = plot.getWidth() / SabineEngine::numBands;
    for (int b = 0; b < SabineEngine::numBands; ++b)
    {
        const auto col = plot.withX (plot.getX() + w * (float) b).withWidth (w).reduced (w * 0.18f, 0.0f);
        float y = col.getBottom();
        const double parts[4] = { a.wallsA[(size_t) b], a.floorA[(size_t) b], a.ceilingA[(size_t) b], a.airA[(size_t) b] };
        const juce::Colour colours[4] = { wallColour, floorColour, ceilingColour, airColour };
        for (int k = 0; k < 4; ++k)
        {
            const float h = (float) (parts[k] / most) * col.getHeight();
            g.setColour (colours[k].withAlpha (on ? 0.8f : 0.3f));
            g.fillRect (col.withTop (y - h).withBottom (y));
            y -= h;
        }
        g.setFont (juce::FontOptions (9.0f));
        g.setColour (juce::Colour (0xffe8ecf4).withAlpha (on ? 0.9f : 0.4f));
        const double t = a.totalA[(size_t) b];
        g.drawText (t < 10.0 ? juce::String (t, 1) : juce::String (juce::roundToInt (t)), juce::Rectangle<float> (col.getX() - 6.0f, y - 11.0f, col.getWidth() + 12.0f, 10.0f),
                    juce::Justification::centred);
        g.setColour (juce::Colour (0xff8a93a6));
        g.drawText (bandLabel (SabineEngine::bandHz[(size_t) b]), juce::Rectangle<float> (col.getX() - 6.0f, plot.getBottom() + 1.0f, col.getWidth() + 12.0f, 10.0f),
                    juce::Justification::centred);
    }
    const char* names[4] = { "walls", "floor", "ceiling", "air" };
    const juce::Colour colours[4] = { wallColour, floorColour, ceilingColour, airColour };
    const float step = legend.getWidth() / 4.0f;
    g.setFont (juce::FontOptions (9.0f));
    for (int k = 0; k < 4; ++k)
    {
        auto cell = legend.withX (legend.getX() + step * (float) k).withWidth (step);
        g.setColour (colours[k]);
        g.fillRect (cell.removeFromLeft (8.0f).withSizeKeepingCentre (8.0f, 8.0f));
        cell.removeFromLeft (3.0f);
        g.setColour (juce::Colour (0xff8a93a6));
        g.drawText (names[k], cell, juce::Justification::centredLeft);
    }
}

// ---- Bohr: the atom, its energy ladder and its spectrum ----------------------------------------

BohrView::BohrView (ChorusAudioProcessor& p) : processor (p)
{
    startTimerHz (30);
}

juce::Colour BohrView::wavelengthColour (double nm)
{
    // Piecewise approximation of the visible spectrum (after Dan Bruton), dimmed at the edges
    if (nm < 380.0) return juce::Colour (0xff7c4dff).withAlpha (0.55f);   // ultraviolet: shown as a dim violet
    if (nm > 750.0) return juce::Colour (0xffb71c1c).withAlpha (0.55f);   // infrared: a dim deep red
    double r = 0.0, g = 0.0, b = 0.0;
    if (nm < 440.0)      { r = (440.0 - nm) / 60.0; b = 1.0; }
    else if (nm < 490.0) { g = (nm - 440.0) / 50.0; b = 1.0; }
    else if (nm < 510.0) { g = 1.0; b = (510.0 - nm) / 20.0; }
    else if (nm < 580.0) { r = (nm - 510.0) / 70.0; g = 1.0; }
    else if (nm < 645.0) { r = 1.0; g = (645.0 - nm) / 65.0; }
    else                 { r = 1.0; }
    const double edge = nm < 420.0 ? 0.3 + 0.7 * (nm - 380.0) / 40.0 : nm > 700.0 ? 0.3 + 0.7 * (750.0 - nm) / 50.0 : 1.0;
    auto c = [edge] (double v) { return (juce::uint8) juce::jlimit (0.0, 255.0, 255.0 * std::pow (v * edge, 0.8)); };
    return juce::Colour (c (r), c (g), c (b));
}

void BohrView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    drawViewBackground (g, bounds, "THE ATOM");
    auto value = [this] (const char* id) { return processor.apvts.getRawParameterValue (id)->load(); };
    const bool on = value ("bohr") >= 0.5f;
    const float a = on ? 1.0f : 0.4f;
    const int Z = juce::roundToInt (value ("bohrcharge")), n1 = juce::roundToInt (value ("bohrseries")) + 1;
    const double ry = value ("bohrrydberg");
    const auto ls = BohrEngine::lines (Z, n1, ry, value ("bohrtemp"), value ("bohrdecay"));
    const auto sc = processor.getBohrScene();
    float loudest = 1.0e-9f;
    for (float l : sc.level) loudest = std::max (loudest, l);
    auto glowOf = [&] (int k) { return on ? juce::jlimit (0.0f, 1.0f, std::sqrt (sc.level[(size_t) k] / loudest)) : 0.0f; };
    const auto dim = juce::Colour (0xff8a93a6);

    auto area = bounds.reduced (12.0f, 6.0f).withTrimmedTop (14.0f);
    auto top = area.removeFromTop (area.getHeight() * 0.64f);
    area.removeFromTop (4.0f);
    auto atomArea = top.removeFromLeft (top.getWidth() * 0.55f);
    top.removeFromLeft (8.0f);

    // ---- The atom: orbits r ~ n^2, electrons going round at 1/n^3 --------------------------------
    {
        const int nMax = std::min (n1 + 5, 9);
        const auto centre = atomArea.getCentre();
        const float rMax = std::min (atomArea.getWidth(), atomArea.getHeight()) * 0.5f - 6.0f;
        auto radius = [&] (int n) { return rMax * (float) (n * n) / (float) (nMax * nMax); };
        for (int n = 1; n <= nMax; ++n)
        {
            const bool lower = n == n1;
            g.setColour ((lower ? Palette::bohr : juce::Colours::white).withAlpha ((lower ? 0.5f : 0.14f) * a));
            g.drawEllipse (juce::Rectangle<float> (2.0f * radius (n), 2.0f * radius (n)).withCentre (centre), lower ? 1.3f : 1.0f);
            // the electron's place on this orbit: angular speed falls as 1/n^3
            const float angle = phase * 6.0f / (float) (n * n * n) + (float) n * 1.7f;
            const juce::Point<float> e (centre.x + radius (n) * std::cos (angle), centre.y + radius (n) * std::sin (angle));
            g.setColour (juce::Colour (0xff80deea).withAlpha ((n <= n1 + 1 ? 0.8f : 0.35f) * a));
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre (e));
            if (n == nMax || n <= 3 || lower)
            {
                g.setFont (juce::FontOptions (8.5f));
                g.setColour (dim.withAlpha (0.8f));
                g.drawText ("n=" + juce::String (n), juce::Rectangle<float> (30.0f, 10.0f).withCentre ({ centre.x + radius (n) * 0.7071f + 12.0f, centre.y - radius (n) * 0.7071f - 4.0f }),
                            juce::Justification::centred);
            }
        }
        // Photons from the jumps ringing now: a wave leaving from the upper orbit, in the line's colour
        for (int k = 0; k < BohrEngine::numLines; ++k)
        {
            const float glow = glowOf (k);
            const int up = ls[(size_t) k].upper;
            if (glow < 0.08f || up > nMax)
                continue;
            const float ang = -0.6f + 0.42f * (float) k;
            const juce::Point<float> u (std::cos (ang), std::sin (ang));
            const auto from = centre + u * radius (up), to = centre + u * radius (n1);
            const auto colour = wavelengthColour (ls[(size_t) k].nm);
            g.setColour (colour.withAlpha (0.8f * glow));
            g.drawArrow ({ from, to }, 1.2f, 5.0f, 5.0f);
            juce::Path wave;
            const juce::Point<float> nrm (-u.y, u.x);
            const float start = radius (up) + 4.0f, len = 34.0f, lambda = 4.0f + 0.8f * (float) k;
            for (int i = 0; i <= 40; ++i)
            {
                const float s = start + len * (float) i / 40.0f;
                const auto pt = centre + u * s + nrm * (2.5f * std::sin (6.2831853f * s / lambda - phase * 12.0f));
                if (i == 0) wave.startNewSubPath (pt); else wave.lineTo (pt);
            }
            g.strokePath (wave, juce::PathStrokeType (1.2f));
        }
        // The nucleus: Z protons
        for (int p = 0; p < Z; ++p)
        {
            const float ang = 6.2831853f * (float) p / (float) Z;
            const float rr = Z == 1 ? 0.0f : 3.0f + 0.4f * (float) Z;
            g.setColour (juce::Colour (0xfff44820).withAlpha (a));
            g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre ({ centre.x + rr * std::cos (ang), centre.y + rr * std::sin (ang) }));
        }
        g.setFont (juce::FontOptions (9.0f));
        g.setColour (dim);
        g.drawText ("radius ~ n" + juce::String::fromUTF8 ("\xc2\xb2") + ", speed round ~ 1/n" + juce::String::fromUTF8 ("\xc2\xb3"),
                    atomArea.removeFromBottom (11.0f), juce::Justification::centredLeft);
    }

    // ---- The energy ladder: E_n = -13.6 Z^2 / n^2 eV, the jumps ringing now ----------------------
    {
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.setColour (dim);
        g.drawText ("ENERGY LEVELS (eV)", top.removeFromTop (12.0f), juce::Justification::centredLeft);
        auto plot = top.reduced (0.0f, 4.0f).withTrimmedLeft (34.0f);
        const double eLow = BohrEngine::energyEv (n1, Z);
        auto toY = [&] (double e) { return plot.getY() + plot.getHeight() * (float) (e / eLow); };   // 0 at the top, E(n1) at the bottom
        g.setFont (juce::FontOptions (8.5f));
        const float dashes[] = { 3.0f, 3.0f };
        g.setColour (juce::Colours::white.withAlpha (0.3f * a));
        g.drawDashedLine ({ plot.getX(), toY (0.0), plot.getRight(), toY (0.0) }, dashes, 2, 1.0f);
        g.setColour (dim);
        g.drawText ("ionised", juce::Rectangle<float> (plot.getRight() - 40.0f, toY (0.0) - 11.0f, 40.0f, 10.0f), juce::Justification::centredRight);
        for (int n = n1; n <= n1 + BohrEngine::numLines; ++n)
        {
            const float y = toY (BohrEngine::energyEv (n, Z));
            g.setColour (juce::Colours::white.withAlpha ((n == n1 ? 0.7f : 0.25f) * a));
            g.drawHorizontalLine (juce::roundToInt (y), plot.getX(), plot.getRight());
            if (n <= n1 + 3 || n == n1 + BohrEngine::numLines)
            {
                g.setColour (dim);
                g.drawText ("n=" + juce::String (n) + "  " + juce::String (BohrEngine::energyEv (n, Z), std::abs (BohrEngine::energyEv (n, Z)) < 10.0 ? 2 : 0),
                            juce::Rectangle<float> (plot.getX() - 34.0f, y - 5.0f, 70.0f, 10.0f).withX (top.getX()), juce::Justification::centredLeft);
            }
        }
        for (int k = 0; k < BohrEngine::numLines; ++k)
        {
            const float x = plot.getX() + 36.0f + (plot.getWidth() - 44.0f) * (float) k / (float) (BohrEngine::numLines - 1);
            const auto colour = wavelengthColour (ls[(size_t) k].nm);
            const float glow = glowOf (k);
            const juce::Point<float> from (x, toY (BohrEngine::energyEv (ls[(size_t) k].upper, Z))), to (x, toY (eLow));
            g.setColour (colour.withAlpha ((0.25f + 0.75f * glow) * a));
            g.drawArrow ({ from, to }, 0.8f + 2.0f * glow, 4.0f, 4.0f);
        }
    }

    // ---- The spectrum in sound: each line in its real colour, the orbit frequencies marked -------
    {
        g.setFont (juce::FontOptions (9.5f, juce::Font::bold));
        g.setColour (dim);
        g.drawText ("THE LINES IN SOUND (colour: the real light)   |   ticks: orbit frequencies, where the lines crowd",
                    area.removeFromTop (12.0f), juce::Justification::centredLeft);
        auto plot = area.withTrimmedBottom (12.0f).withTrimmedTop (4.0f);
        const double lo = 20.0, hi = 20000.0;
        auto toX = [&] (double f) { return plot.getX() + plot.getWidth() * (float) (std::log (f / lo) / std::log (hi / lo)); };
        g.setColour (juce::Colours::white.withAlpha (0.04f));
        g.fillRect (plot);
        g.setFont (juce::FontOptions (9.0f));
        for (double t : { 20.0, 100.0, 1000.0, 10000.0 })
        {
            g.setColour (dim.withAlpha (0.7f));
            g.drawText (t >= 1000.0 ? juce::String (juce::roundToInt (t / 1000.0)) + "k" : juce::String (juce::roundToInt (t)),
                        juce::Rectangle<float> (toX (t) - 15.0f, plot.getBottom() + 1.0f, 30.0f, 10.0f), juce::Justification::centred);
        }
        // the series limit, where the lines end
        const double limit = ry * Z * Z / (n1 * n1);
        const float dashes[] = { 3.0f, 3.0f };
        if (limit > lo && limit < hi)
        {
            g.setColour (juce::Colours::white.withAlpha (0.35f * a));
            g.drawDashedLine ({ toX (limit), plot.getY(), toX (limit), plot.getBottom() }, dashes, 2, 1.0f);
            g.setColour (dim);
            g.drawText ("limit", juce::Rectangle<float> (toX (limit) + 2.0f, plot.getY(), 30.0f, 10.0f), juce::Justification::centredLeft);
        }
        for (int k = 0; k < BohrEngine::numLines; ++k)
        {
            const auto& l = ls[(size_t) k];
            // the orbit frequency of the upper level, in the same units (2 Ry Z^2 / n^3)
            const double orbit = 2.0 * ry * Z * Z / std::pow ((double) l.upper, 3.0);
            if (orbit > lo && orbit < hi)
            {
                g.setColour (juce::Colours::white.withAlpha (0.3f * a));
                g.drawVerticalLine (juce::roundToInt (toX (orbit)), plot.getBottom() - 6.0f, plot.getBottom());
            }
            if (l.hz < lo || l.hz > hi)
                continue;
            const float x = toX (l.hz), glow = glowOf (k);
            const auto colour = wavelengthColour (l.nm);
            g.setColour (colour.withAlpha (0.18f * a));
            g.fillRect (juce::Rectangle<float> (x - 0.75f, plot.getY(), 1.5f, plot.getHeight()));
            const float h = plot.getHeight() * (0.15f + 0.85f * glow);
            g.setColour (colour.withAlpha (0.25f * glow));
            g.fillRect (juce::Rectangle<float> (x - 3.5f, plot.getBottom() - h, 7.0f, h));
            g.setColour (colour.withAlpha ((0.5f + 0.5f * glow) * a));
            g.fillRect (juce::Rectangle<float> (x - 1.0f, plot.getBottom() - h, 2.0f, h));
        }
    }
}
