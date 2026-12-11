// Renders a screenshot of the plugin window, with a chord progression played
// through the real plugin so the chromesthesia map is lit up.
// Built only when THESIA_BUILD_PREVIEW=ON (GitHub runs it on macOS).
//
//   ThesiaPreview out.png

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"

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

    // 1. The shared parameter table must match the plugin's real parameters exactly
    for (const auto& spec : ParamInfo::specs())
    {
        auto* param = dynamic_cast<juce::RangedAudioParameter*> (processor.apvts.getParameter (spec.id));
        if (param == nullptr)
        {
            std::printf ("ERROR: parameter '%s' is missing from the plugin\n", spec.id);
            return 1;
        }
        const auto& range = param->getNormalisableRange();
        const float def = param->convertFrom0to1 (param->getDefaultValue());
        if (std::abs (range.start - spec.min) > 1.0e-4f || std::abs (range.end - spec.max) > 1.0e-4f || std::abs (def - spec.def) > 1.0e-3f)
        {
            std::printf ("ERROR: '%s' is %g..%g (default %g) in the plugin but %g..%g (default %g) in ParamInfo\n",
                         spec.id, (double) range.start, (double) range.end, (double) def, (double) spec.min, (double) spec.max, (double) spec.def);
            return 1;
        }
    }
    if ((int) processor.getParameters().size() != ParamInfo::count)
    {
        std::printf ("ERROR: the plugin has %d parameters but ParamInfo lists %d\n", (int) processor.getParameters().size(), ParamInfo::count);
        return 1;
    }
    std::printf ("Parameter table matches the plugin (%d parameters)\n", ParamInfo::count);

    // 2. Every preset loads and plays cleanly in the real plugin
    {
        processor.prepareToPlay (48000.0, 1024);
        juce::AudioBuffer<float> buf (2, 1024);
        juce::MidiBuffer none;
        for (int prog = 0; prog < processor.getNumPrograms(); ++prog)
        {
            processor.setCurrentProgram (prog);
            if (processor.getCurrentProgram() != prog)
            {
                std::printf ("ERROR: preset %d did not load\n", prog);
                return 1;
            }
            for (int b = 0; b < 12; ++b)
            {
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < 1024; ++i)
                        buf.setSample (ch, i, 0.3f * (float) std::sin (0.031 * (b * 1024 + i)));
                processor.processBlock (buf, none);
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < 1024; ++i)
                        if (! std::isfinite (buf.getSample (ch, i)) || std::abs (buf.getSample (ch, i)) > 8.0f)
                        {
                            std::printf ("ERROR: preset '%s' produced a bad sample\n", processor.getProgramName (prog).toRawUTF8());
                            return 1;
                        }
            }
        }
        std::printf ("All %d presets load and play cleanly\n", processor.getNumPrograms());
        processor.setCurrentProgram (0);   // back to Init for the screenshot settings below
        processor.releaseResources();
    }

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
    set ("propagation", 1.0f);       // Propagation and Shapiro on with their defaults, so the
    set ("shapiro", 1.0f);           // screenshot shows their live readouts
    set ("thermo", 1.0f);            // and Thermodynamics, warm enough for the particles to glow
    set ("thermotemp", 1500.0f);
    set ("phonon", 1.0f);            // and the Quantum page's two panels
    set ("quantum", 1.0f);
    set ("quantumrate", 6.0f);       // lively enough to show some jumps
    set ("heis", 1.0f);
    set ("string", 1.0f);
    set ("qed", 1.0f);
    set ("sabine", 1.0f);
    set ("bohr", 1.0f);

    processor.prepareToPlay (sampleRate, blockSize);
    std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
    editor->setSize (ThesiaBody::designWidth, ThesiaBody::designHeight);   // full size, whatever the screen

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

    // One screenshot per page: out.png (Sound), out-physics.png, out-quantum.png, out-theory.png, out-room.png and out-atom.png
    auto* window = dynamic_cast<ChorusAudioProcessorEditor*> (editor.get());
    if (window == nullptr)
    {
        std::puts ("ERROR: unexpected editor type");
        return 1;
    }
    const juce::File first (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
    for (int page : { (int) ThesiaBody::soundPage, (int) ThesiaBody::physicsPage, (int) ThesiaBody::quantumPage, (int) ThesiaBody::theoryPage, (int) ThesiaBody::roomPage, (int) ThesiaBody::atomPage })
    {
        window->getBody().setPage (page);
        for (int i = 0; i < 60; ++i)   // two more seconds of the chords, so the views have moving content
        {
            for (int n = 0; n < blockSize; ++n, ++sampleIndex)
            {
                const double t = (double) sampleIndex / sampleRate;
                const auto& chord = chords[(size_t) (t / secondsPerChord) % chords.size()];
                float s = 0.0f;
                for (int note : chord)
                    s += voice (midiToHz (note), t);
                buffer.setSample (0, n, s * 0.12f);
                buffer.setSample (1, n, s * 0.12f);
            }
            processor.processBlock (buffer, midi);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (33);
        }
        const auto shot = editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f);
        const auto out = page == ThesiaBody::soundPage ? first
                       : first.getSiblingFile (first.getFileNameWithoutExtension() + (page == ThesiaBody::physicsPage ? "-physics" : page == ThesiaBody::quantumPage ? "-quantum" : page == ThesiaBody::theoryPage ? "-theory" : page == ThesiaBody::roomPage ? "-room" : "-atom")
                                               + first.getFileExtension());
        out.deleteFile();
        juce::FileOutputStream stream (out);
        juce::PNGImageFormat png;
        if (! stream.openedOk() || ! png.writeImageToStream (shot, stream))
        {
            std::puts ("ERROR: could not write the screenshot");
            return 1;
        }
        std::printf ("Wrote %s (%d x %d)\n", out.getFullPathName().toRawUTF8(), shot.getWidth(), shot.getHeight());
    }
    editor.reset();
    return 0;
}
