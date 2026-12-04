#include "PluginEditor.h"

ChorusAudioProcessorEditor::ChorusAudioProcessorEditor (ChorusAudioProcessor& p)
    : AudioProcessorEditor (&p), chromaMap (p)
{
    const std::array<std::pair<const char*, const char*>, 6> params {{
        { "rate", "Rate" }, { "depth", "Depth" }, { "delay", "Delay" },
        { "feedback", "Feedback" }, { "width", "Width" }, { "mix", "Mix" }
    }};

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 20);
        k.slider.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xff4fc3f7));
        k.slider.setColour (juce::Slider::thumbColourId, juce::Colours::white);
        addAndMakeVisible (k.slider);

        k.label.setText (params[i].second, juce::dontSendNotification);
        k.label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (k.label);

        k.attachment = std::make_unique<Attachment> (p.apvts, params[i].first, k.slider);
    }

    addAndMakeVisible (chromaMap);

    setSize (560, 560);
}

void ChorusAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff1b1f2a));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (24.0f, juce::Font::bold));
    g.drawText ("Simple Chorus", getLocalBounds().removeFromTop (50), juce::Justification::centred);

    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("CHROMESTHESIA MAP", mapHeaderArea, juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (0.4f));
    g.drawText ("notes as colour, circle of fifths", mapHeaderArea, juce::Justification::centredRight);
}

void ChorusAudioProcessorEditor::resized()
{
    auto area = getLocalBounds().reduced (10);
    area.removeFromTop (45);

    auto mapArea = area.removeFromBottom (240);
    mapHeaderArea = mapArea.removeFromTop (20).reduced (4, 0);
    chromaMap.setBounds (mapArea);
    area.removeFromBottom (6);

    const int cols = 3;
    const int rowHeight = area.getHeight() / 2;
    const int colWidth  = area.getWidth() / cols;

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const int row = (int) i / cols;
        const int col = (int) i % cols;
        auto cell = juce::Rectangle<int> (area.getX() + col * colWidth,
                                          area.getY() + row * rowHeight,
                                          colWidth, rowHeight).reduced (6);
        knobs[i].label.setBounds (cell.removeFromTop (18));
        knobs[i].slider.setBounds (cell);
    }
}
