#pragma once

#include "PluginProcessor.h"

// On/off switch drawn as a pill with an LED in the section's accent colour
class LedToggle : public juce::Button
{
public:
    LedToggle (const juce::String& name, juce::Colour accentColour);
    void paintButton (juce::Graphics&, bool isMouseOver, bool isButtonDown) override;

private:
    juce::Colour accent;
};

// The HARMONY column of a Whammy-style pedal: nine interval pairs with LEDs
// (click one to select it), a Pedal knob that bends from the heel interval to
// the toe interval, and an On switch.
class HarmonyPanel : public juce::Component
{
public:
    explicit HarmonyPanel (ChorusAudioProcessor&);
    ~HarmonyPanel() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    static const juce::Colour accent;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    void drawRow (juce::Graphics&, int index) const;
    int rowAt (juce::Point<int>) const;

    ChorusAudioProcessor& processor;
    std::unique_ptr<juce::ParameterAttachment> intervalAttachment;
    int selected = 0, hovered = -1;

    LedToggle onButton;
    juce::Slider pedal;
    juce::Label pedalLabel;
    std::unique_ptr<ButtonAttachment> onAttachment;
    std::unique_ptr<SliderAttachment> pedalAttachment;

    std::array<juce::Rectangle<int>, HarmonyEngine::numIntervals> rows;
    juce::Rectangle<int> heelToeCaption;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarmonyPanel)
};
