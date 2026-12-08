#pragma once

#include "PluginProcessor.h"
#include "ChromaMap.h"
#include "HarmonyPanel.h"
#include <array>

// Custom look for the knobs and their value boxes
class ChorusLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ChorusLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float sliderPos,
                           float startAngle, float endAngle, juce::Slider&) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

// Live view of the Thermodynamics particles: each jiggles in its own lane, glowing in the
// blackbody colour of the bath temperature
class ParticleView : public juce::Component, private juce::Timer
{
public:
    explicit ParticleView (ChorusAudioProcessor&);
    void paint (juce::Graphics&) override;

    // Approximate colour of a black body at this temperature (dull red at ~800 K, white at ~6500 K)
    static juce::Colour blackbody (float kelvin);

private:
    void timerCallback() override;
    ChorusAudioProcessor& processor;
    static constexpr int trail = 24;
    std::array<std::array<float, trail>, ThermoEngine::maxParticles> history {};
    int head = 0, active = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ParticleView)
};

// Propagation, seen from above: where the source is now, where it was when it made the
// sound each ear is hearing, and the two listening points
class PropagationView : public juce::Component, private juce::Timer
{
public:
    explicit PropagationView (ChorusAudioProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { repaint(); }
    ChorusAudioProcessor& processor;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PropagationView)
};

// Shapiro, as the sky looks through the lens: the mass, its Einstein ring, the source and
// its two images (sized by how bright they are)
class LensView : public juce::Component, private juce::Timer
{
public:
    explicit LensView (ChorusAudioProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { repaint(); }
    ChorusAudioProcessor& processor;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LensView)
};

// Phonons: the crystal's dispersion relation (frequency against wavenumber), with the band gap
// shaded and every mode lit up as strongly as it is ringing
class DispersionView : public juce::Component, private juce::Timer
{
public:
    explicit DispersionView (ChorusAudioProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override { repaint(); }
    ChorusAudioProcessor& processor;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DispersionView)
};

// Quantum Jumps: the atom's energy levels and, scrolling past, the level it has been in over
// the last few seconds (the "telegraph signal" of real quantum-jump experiments)
class LevelView : public juce::Component, private juce::Timer
{
public:
    explicit LevelView (ChorusAudioProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    ChorusAudioProcessor& processor;
    static constexpr int historyLength = 150;   // 5 s at 30 frames a second
    std::array<int, historyLength> history {};
    std::array<bool, historyLength> fell {};    // a photon was emitted in this frame
    int head = 0, lastJumps = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LevelView)
};

// Everything in the plugin window, laid out at a fixed design size. The window scales it.
class ThesiaBody : public juce::Component, private juce::Timer
{
public:
    explicit ThesiaBody (ChorusAudioProcessor&);
    ~ThesiaBody() override;

    static constexpr int designWidth = 1070;
    static constexpr int designHeight = 870;

    // Three pages: the sound-shaping sections, the physics panels, and the quantum ones
    enum Page { soundPage = 0, physicsPage = 1, quantumPage = 2, numPages = 3 };
    void setPage (int page);
    int getPage() const { return page; }

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int modulationKnobs = 5;
    static constexpr int logoDisplayHeight = 100;   // big enough for the pen strokes to read
    static constexpr int toneKnobs = 6;
    static constexpr int unisonKnobs = 4;
    static constexpr int outputKnobs = 2;
    static constexpr int propagationKnobs = 5;
    static constexpr int shapiroKnobs = 5;
    static constexpr int thermoKnobs = 5;
    static constexpr int phononKnobs = 5;
    static constexpr int quantumKnobs = 5;
    static constexpr int soundPageKnobs = modulationKnobs + toneKnobs + unisonKnobs + outputKnobs;
    static constexpr int physicsPageKnobs = propagationKnobs + shapiroKnobs + thermoKnobs;
    static constexpr int totalKnobs = soundPageKnobs + physicsPageKnobs + phononKnobs + quantumKnobs;

private:
    using Attachment = juce::AudioProcessorValueTreeState::SliderAttachment;

    struct Knob
    {
        juce::Slider slider;
        juce::Label  label;
        std::unique_ptr<Attachment> attachment;
    };

    ChorusLookAndFeel lookAndFeel;   // declared first so it outlives the knobs
    std::array<Knob, totalKnobs> knobs;
    LedToggle unisonOn, propagationOn, shapiroOn, thermoOn, phononOn, quantumOn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> unisonOnAttachment, propagationOnAttachment,
                                                                          shapiroOnAttachment, thermoOnAttachment,
                                                                          phononOnAttachment, quantumOnAttachment;
    juce::ComboBox atomBox;   // Quantum Jumps: which atom
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> atomAttachment;
    DispersionView dispersionView;
    LevelView levelView;
    ParticleView particleView;
    PropagationView propagationView;
    LensView lensView;
    juce::TextButton soundTab { "SOUND" }, physicsTab { "PHYSICS" }, quantumTab { "QUANTUM" };
    int page = soundPage;
    ChromaMap chromaMap;
    HarmonyPanel harmonyPanel;

    juce::Rectangle<int> headerArea, modulationArea, toneArea, unisonArea, harmonyArea, outputArea, mapHeaderArea;
    juce::Rectangle<int> propagationArea, shapiroArea, propagationReadoutArea, shapiroReadoutArea;
    juce::Rectangle<int> thermoArea, thermoReadoutArea;
    juce::Rectangle<int> phononArea, quantumArea, phononReadoutArea, quantumReadoutArea;
    int shownJumps = -1;
    ChorusAudioProcessor::PhysicsReadout shownReadout;   // what the panels show right now

    // Preset browser (header, right): previous / menu / next
    void timerCallback() override;
    void stepPreset (int delta);
    ChorusAudioProcessor& processorRef;
    juce::ComboBox presetBox;
    // Drawn arrows (not font characters, which some systems can't display)
    juce::ArrowButton prevPreset { "Previous preset", 0.5f, juce::Colour (0xff8a93a6) },
                      nextPreset { "Next preset", 0.0f, juce::Colour (0xff8a93a6) };
    juce::Rectangle<int> versionArea;
    juce::Image logo1x, logo2x;   // hand-drawn logo, traced from the pen drawing

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ThesiaBody)
};

// The plugin window: holds the body and scales it. Drag the bottom-right corner to resize
// (the shape stays the same); it first opens at a size that fits the screen, and the size
// you choose is saved with the project.
class ChorusAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit ChorusAudioProcessorEditor (ChorusAudioProcessor&);
    void resized() override;

    static constexpr float minScale = 0.5f, maxScale = 1.5f;
    static float defaultScale();   // the largest size up to 100 % that fits the main screen

    ThesiaBody& getBody() { return body; }

private:
    ChorusAudioProcessor& processorRef;
    ThesiaBody body;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChorusAudioProcessorEditor)
};
