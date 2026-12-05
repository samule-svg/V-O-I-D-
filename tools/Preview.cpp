// Renders a screenshot of the plugin window, with a chord progression played
// through the real plugin so the chromesthesia map is lit up.
// Built only when THESIA_BUILD_PREVIEW=ON (GitHub runs it on macOS).
//
//   ThesiaPreview out.png

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"

#include <cmath>
#include <cstdio>

namespace
{
    double midiToHz (int midi) { return 440.0 * std::pow (2.0, (midi - 69) / 12.0); }

    // A few harmonics so it sounds (and looks) like a real instrument, not pure sines
    float voice (double hz, double t)
    {
        const double w = juce::MathConstants<double>::twoPi * hz * t;
        return (float) (std::sin (w) + 0.5 * std::sin (2.0 * w) + 0.25 * std::sin (3.0 * w));
    }
}

int main (int argc, char* argv[])
{
    if (argc < 2)
    {
        std::puts ("usage: ThesiaPreview out.png");
        return 2;
    }

    juce::ScopedJuceInitialiser_GUI gui;

    constexpr double sampleRate = 48000.0;
    constexpr int blockSize = 1600;   // 1/30 s, matching the map's frame rate

    ChorusAudioProcessor processor;

    // Show the Tone section in use
    auto set = [&processor] (const char* id, float value)
    {
        if (auto* param = processor.apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
    };
    set ("drive", 35.0f);
    set ("lowcut", 120.0f);
    set ("midcut", 4.5f);
    set ("midfreq", 1200.0f);
    set ("highcut", 9000.0f);
    set ("feedback", 0.25f);
    set ("harmony", 1.0f);           // Harmony on: 4th up / 5th up, pedal at heel (a 4th above)
    set ("harmonyinterval", 5.0f);
    set ("harmonypedal", 0.0f);
    set ("unison", 1.0f);            // Unison on with its defaults (4 voices, 12 cents)

    processor.prepareToPlay (sampleRate, blockSize);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());

    // I - vi - IV - V in C: C major, A minor, F major, G major
    const std::vector<std::vector<int>> chords { { 60, 64, 67 }, { 57, 60, 64 }, { 53, 57, 60 }, { 55, 59, 62 } };
    constexpr double secondsPerChord = 1.5;

    juce::AudioBuffer<float> buffer (2, blockSize);
    juce::MidiBuffer midi;
    long long sampleIndex = 0;
    const int totalBlocks = (int) (secondsPerChord * (double) chords.size() * sampleRate / blockSize);

    for (int b = 0; b < totalBlocks; ++b)
    {
        for (int i = 0; i < blockSize; ++i, ++sampleIndex)
        {
            const double t = (double) sampleIndex / sampleRate;
            const auto& chord = chords[(size_t) (t / secondsPerChord) % chords.size()];
            float s = 0.0f;
            for (int note : chord)
                s += voice (midiToHz (note), t);
            s *= 0.12f;
            buffer.setSample (0, i, s);
            buffer.setSample (1, i, s);
        }

        processor.processBlock (buffer, midi);

        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < blockSize; ++i)
                if (! std::isfinite (buffer.getSample (ch, i)))
                {
                    std::puts ("ERROR: plugin produced a non-finite sample");
                    return 1;
                }

        // Let the map's 30 fps timer run, as it would in a DAW
        juce::MessageManager::getInstance()->runDispatchLoopUntil (33);
    }

    const auto shot = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
    juce::File out (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    out.deleteFile();
    juce::FileOutputStream stream (out);
    juce::PNGImageFormat png;
    if (! stream.openedOk() || ! png.writeImageToStream (shot, stream))
    {
        std::puts ("ERROR: could not write the screenshot");
        return 1;
    }

    std::printf ("Wrote %s (%d x %d)\n", out.getFullPathName().toRawUTF8(), shot.getWidth(), shot.getHeight());
    editor.reset();
    return 0;
}
