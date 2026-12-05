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

class ChorusAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit ChorusAudioProcessorEditor (ChorusAudioProcessor&);
    ~ChorusAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int modulationKnobs = 5;
    static constexpr int logoDisplayHeight = 100;   // big enough for the pen strokes to read
    static constexpr int toneKnobs = 6;
    static constexpr int unisonKnobs = 4;
    static constexpr int outputKnobs = 2;
    static constexpr int totalKnobs = modulationKnobs + toneKnobs + unisonKnobs + outputKnobs;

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
    LedToggle unisonOn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> unisonOnAttachment;
    ChromaMap chromaMap;
    HarmonyPanel harmonyPanel;

    juce::Rectangle<int> headerArea, modulationArea, toneArea, unisonArea, harmonyArea, outputArea, mapHeaderArea;
    juce::Image logo1x, logo2x;   // hand-drawn logo, traced from the pen drawing

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChorusAudioProcessorEditor)
};
