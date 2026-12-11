// Whole-plugin tests for Thesia (JUCE): the real processor and editor, then the built
// VST3 loaded the way a DAW such as FL Studio loads it.
//
//   ThesiaHostTests ["path/to/Thesia.vst3"] [editor-snapshot.png]
//
// Exit code 0 = every check passed. THESIA_QUICK=1 skips the long audio tests.

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <chrono>
#include <cstring>
#include <functional>
#include <iostream>
#include <set>

namespace
{
    int failures = 0, checks = 0;

    void check (bool ok, const juce::String& what)
    {
        ++checks;
        if (! ok)
        {
            ++failures;
            std::cout << "  FAIL: " << what << std::endl;
        }
    }

    void section (const juce::String& name) { std::cout << "\n== " << name << std::endl; }

    // Two values of one parameter are the same setting if they read the same, or are
    // within a hair (a host may hand back a raw value that the parameter then snaps)
    bool sameSetting (juce::AudioProcessorParameter& a, juce::AudioProcessorParameter& b)
    {
        const float va = a.getValue(), vb = b.getValue();
        return std::abs (va - vb) < 1.0e-3f || a.getText (va, 64) == b.getText (vb, 64);
    }

    struct Stats
    {
        float peak = 0.0f;
        double sumSq = 0.0;
        long long count = 0;
        bool finite = true;
        double rms() const { return count > 0 ? std::sqrt (sumSq / (double) count) : 0.0; }
        void add (const juce::AudioBuffer<float>& b, int n)
        {
            for (int c = 0; c < b.getNumChannels(); ++c)
                for (int i = 0; i < n; ++i)
                {
                    const float v = b.getSample (c, i);
                    if (! std::isfinite (v)) finite = false;
                    peak = juce::jmax (peak, std::abs (v));
                    sumSq += (double) v * v;
                    ++count;
                }
        }
    };

    // 'seconds' of audio in blocks of 'block': noise at 'level' until noiseSeconds, then silence
    Stats run (juce::AudioProcessor& p, int channels, double sr, int block, double seconds, double noiseSeconds,
               juce::Random& rng, float level = 0.5f, std::function<void (int)> perBlock = {})
    {
        Stats s;
        juce::AudioBuffer<float> buf (channels, block);
        juce::MidiBuffer midi;
        const long long total = (long long) (seconds * sr), noiseEnd = (long long) (noiseSeconds * sr);
        int blockIndex = 0;
        for (long long pos = 0; pos < total; pos += block, ++blockIndex)
        {
            const int n = (int) juce::jmin ((long long) block, total - pos);
            buf.setSize (channels, n, false, false, true);
            for (int c = 0; c < channels; ++c)
                for (int i = 0; i < n; ++i)
                    buf.setSample (c, i, pos + i < noiseEnd ? (rng.nextFloat() * 2.0f - 1.0f) * level : 0.0f);
            if (perBlock) perBlock (blockIndex);
            p.processBlock (buf, midi);
            s.add (buf, n);
        }
        return s;
    }

    void setParam (juce::AudioProcessorValueTreeState& s, const juce::String& id, float value)
    {
        if (auto* p = s.getParameter (id))
            p->setValueNotifyingHost (p->convertTo0to1 (value));
        else
            check (false, "missing parameter " + id);
    }

    juce::AudioProcessor::BusesLayout layoutFor (int in, int out)
    {
        juce::AudioProcessor::BusesLayout layout;
        layout.inputBuses.add (in == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
        layout.outputBuses.add (out == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo());
        return layout;
    }

    std::unique_ptr<ChorusAudioProcessor> makeProcessor (int in, int out, double sr, int block)
    {
        auto p = std::make_unique<ChorusAudioProcessor>();
        check (p->setBusesLayout (layoutFor (in, out)), "bus layout " + juce::String (in) + " in / " + juce::String (out) + " out accepted");
        p->setRateAndBufferSizeDetails (sr, block);
        p->prepareToPlay (sr, block);
        return p;
    }

    // Every section on and pushed hard
    void everythingOn (juce::AudioProcessorValueTreeState& s)
    {
        setParam (s, "harmony", 1.0f);  setParam (s, "harmonyinterval", 0.0f); setParam (s, "harmonypedal", 100.0f);
        setParam (s, "unison", 1.0f);   setParam (s, "unisonvoices", 8.0f);    setParam (s, "unisondetune", 50.0f);
        setParam (s, "feedback", 0.9f); setParam (s, "depth", 10.0f);          setParam (s, "drive", 100.0f);
        setParam (s, "propagation", 1.0f); setParam (s, "propdistance", 1.0f); setParam (s, "propspeed", 40.0f);
        setParam (s, "proptravel", 100.0f); setParam (s, "proprate", 1.0f);   setParam (s, "propmix", 100.0f);
        setParam (s, "shapiro", 1.0f);  setParam (s, "shapiromass", 5000.0f);  setParam (s, "shapiroimpact", 0.0f);
        setParam (s, "shapirorate", 2.0f); setParam (s, "shapirolens", 100.0f); setParam (s, "shapiromix", 100.0f);
        setParam (s, "thermo", 1.0f);   setParam (s, "thermotemp", 3000.0f);    setParam (s, "thermodamping", 0.05f);
        setParam (s, "thermospring", 20.0f); setParam (s, "thermoparticles", 8.0f); setParam (s, "thermomix", 100.0f);
        setParam (s, "phonon", 1.0f);   setParam (s, "phonontop", 8000.0f);     setParam (s, "phononratio", 8.0f);
        setParam (s, "phonontemp", 1000.0f); setParam (s, "phononlife", 5.0f);  setParam (s, "phononmix", 100.0f);
        setParam (s, "quantum", 1.0f);  setParam (s, "quantumatom", 2.0f);      setParam (s, "quantumstep", 12.0f);
        setParam (s, "quantumrate", 20.0f); setParam (s, "quantumpump", 100.0f); setParam (s, "quantumphoton", 100.0f);
        setParam (s, "quantummix", 100.0f);
        setParam (s, "heis", 1.0f);     setParam (s, "heisfocus", 0.0f);        setParam (s, "heisplanck", 30.0f);
        setParam (s, "heisdensity", 16.0f); setParam (s, "heisspread", 100.0f); setParam (s, "heismix", 100.0f);
        setParam (s, "string", 1.0f);   setParam (s, "stringtension", 1000.0f); setParam (s, "stringradius", 1.0f);
        setParam (s, "stringdims", 6.0f); setParam (s, "stringdecay", 5.0f);    setParam (s, "stringmix", 100.0f);
        setParam (s, "qed", 1.0f);      setParam (s, "qedmass", 100.0f);        setParam (s, "qedangle", 180.0f);
        setParam (s, "qedaperture", 60.0f); setParam (s, "qedcoupling", 4.0f);  setParam (s, "qedmix", 100.0f);
        setParam (s, "sabine", 1.0f);   setParam (s, "sabinelength", 50.0f);    setParam (s, "sabinewidth", 40.0f);
        setParam (s, "sabineheight", 20.0f); setParam (s, "sabinewalls", 7.0f); setParam (s, "sabinefloor", 7.0f);
        setParam (s, "sabineceiling", 7.0f); setParam (s, "sabinehumidity", 100.0f); setParam (s, "sabinetemp", 0.0f);
        setParam (s, "sabinedistance", 30.0f); setParam (s, "sabinemix", 100.0f);
        setParam (s, "bohr", 1.0f);     setParam (s, "bohrcharge", 1.0f);       setParam (s, "bohrseries", 4.0f);
        setParam (s, "bohrrydberg", 20000.0f); setParam (s, "bohrtemp", 100000.0f); setParam (s, "bohrdecay", 5.0f);
        setParam (s, "bohrmix", 100.0f);
    }

    // ------------------------------------------------------------------
    void testParameters()
    {
        section ("Parameters");
        ChorusAudioProcessor p;
        const auto& params = p.getParameters();
        std::set<juce::String> ids;
        for (auto* prm : params)
            if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (prm))
                ids.insert (r->getParameterID());
        std::cout << "  " << params.size() << " parameters" << std::endl;
        check (params.size() == ParamInfo::count, "parameter count matches ParamInfo");
        check ((int) ids.size() == params.size(), "parameter IDs are unique");

        for (const auto& spec : ParamInfo::specs())
        {
            auto* r = dynamic_cast<juce::RangedAudioParameter*> (p.apvts.getParameter (spec.id));
            check (r != nullptr, juce::String ("parameter exists: ") + spec.id);
            if (r == nullptr) continue;
            const auto& range = r->getNormalisableRange();
            check (std::abs (range.start - spec.min) < 1.0e-4f && std::abs (range.end - spec.max) < 1.0e-4f,
                   juce::String ("range matches ParamInfo: ") + spec.id);
            check (std::abs (r->convertFrom0to1 (r->getDefaultValue()) - spec.def) < 1.0e-3f, juce::String ("default matches ParamInfo: ") + spec.id);
            // Typing back what the knob shows gives the same setting (what you do when you click a value)
            for (float v : { 0.0f, 0.2f, 0.5f, 0.8f, 1.0f })
            {
                const auto text = r->getText (v, 64);
                check (text.isNotEmpty(), juce::String ("has display text: ") + spec.id);
                const float back = r->getValueForText (text);
                check (r->getText (back, 64) == text || std::abs (back - v) < 2.0e-3f,
                       juce::String ("text round trip: ") + spec.id + " '" + text + "' -> '" + r->getText (back, 64) + "'");
            }
        }

        // The new panels are off by default, so existing projects sound exactly as before
        check (p.apvts.getRawParameterValue ("propagation")->load() < 0.5f, "Propagation is off by default");
        check (p.apvts.getRawParameterValue ("shapiro")->load() < 0.5f, "Shapiro is off by default");
        check (p.apvts.getRawParameterValue ("thermo")->load() < 0.5f, "Thermodynamics is off by default");
        check (p.apvts.getRawParameterValue ("phonon")->load() < 0.5f && p.apvts.getRawParameterValue ("quantum")->load() < 0.5f,
               "Phonons and Quantum Jumps are off by default");
        check (p.apvts.getRawParameterValue ("heis")->load() < 0.5f, "Heisenberg is off by default");
        check (p.apvts.getRawParameterValue ("string")->load() < 0.5f, "String Theory is off by default");
        check (p.apvts.getRawParameterValue ("qed")->load() < 0.5f, "QED is off by default");
        check (p.apvts.getRawParameterValue ("sabine")->load() < 0.5f, "Sabine is off by default");
        check (p.apvts.getRawParameterValue ("bohr")->load() < 0.5f, "Bohr is off by default");
        auto* series = p.apvts.getParameter ("bohrseries");
        check (series->getText (series->getValue(), 64) == "Balmer", "the series defaults to Balmer");
        auto* walls = p.apvts.getParameter ("sabinewalls");
        check (walls->getText (walls->getValue(), 64) == "Plaster", "the walls default to plaster");
        auto* focus = p.apvts.getParameter ("heisfocus");
        check (focus->getText (focus->getValueForText ("Pitch"), 64) == "Pitch" && focus->getText (focus->getValueForText ("Time 70 %"), 64) == "Time 70 %",
               "Focus reads and types as Time / Pitch");
        auto* life = p.apvts.getParameter ("phononlife");
        check (life->getText (life->getValueForText ("250 ms"), 64) == "250 ms", "typing '250 ms' sets a 250 ms lifetime");
        auto* temp = p.apvts.getParameter ("thermotemp");
        check (temp->getText (temp->getValueForText ("27 C"), 64) == "300 K", "typing '27 C' sets 300 K");

        auto* speed = p.apvts.getParameter ("propspeed");
        check (speed->getText (speed->getValueForText ("water"), 64) == "1481 m/s", "typing 'water' sets 1481 m/s");
        auto* mass = p.apvts.getParameter ("shapiromass");
        check (mass->getText (mass->getValueForText ("1.5k"), 64) == "1.5k suns", "typing '1.5k' sets 1500 suns");
        check (p.getNumPrograms() == 251, "Init + 250 presets");
    }

    // ------------------------------------------------------------------
    void testRatesBlocksAndLayouts()
    {
        section ("Sample rates, block sizes, mono / stereo / mono-to-stereo, everything on");
        juce::Random rng (1);
        for (auto io : { std::pair<int, int> { 2, 2 }, { 1, 1 }, { 1, 2 } })
            for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
                for (int block : { 1, 17, 64, 512, 3000, 8192 })
                {
                    if (block == 1 && sr > 48000.0) continue;   // slow; covered at the lower rates
                    auto p = makeProcessor (io.first, io.second, sr, 512);   // a host announces 512, then may send other sizes
                    everythingOn (p->apvts);
                    p->prepareToPlay (sr, 512);
                    const auto s = run (*p, io.second, sr, block, 1.5, 1.5, rng, 0.25f);
                    const juce::String tag = juce::String (io.first) + ">" + juce::String (io.second) + " ch " + juce::String (sr)
                                           + " Hz block " + juce::String (block);
                    check (s.finite, "finite output, " + tag);
                    check (s.peak < 4.0f, "bounded output (peak " + juce::String (s.peak) + "), " + tag);
                    p->releaseResources();
                }
    }

    // ------------------------------------------------------------------
    void testPhysicsThroughPlugin()
    {
        section ("Physics through the whole plugin");
        const double sr = 48000.0;
        {
            // Only Propagation, fully wet, a still source 34.3 m away in air: 100 ms late
            auto p = makeProcessor (1, 1, sr, 512);
            setParam (p->apvts, "mix", 0.0f);
            setParam (p->apvts, "propagation", 1.0f); setParam (p->apvts, "propdistance", 34.3f);
            setParam (p->apvts, "propspeed", 343.0f); setParam (p->apvts, "proptravel", 0.0f);
            setParam (p->apvts, "propmix", 100.0f);
            p->prepareToPlay (sr, 512);   // as a DAW does before playing: starts at the current settings
            juce::AudioBuffer<float> buf (1, 512);
            juce::MidiBuffer midi;
            int peakAt = -1; float peak = 0.0f;
            for (int b = 0; b < 20; ++b)
            {
                buf.clear();
                if (b == 0) buf.setSample (0, 10, 1.0f);
                p->processBlock (buf, midi);
                for (int i = 0; i < 512; ++i)
                    if (std::abs (buf.getSample (0, i)) > peak) { peak = std::abs (buf.getSample (0, i)); peakAt = b * 512 + i; }
            }
            check (std::abs (peakAt - 10 - 4800) <= 1, "a click 34.3 m away in air is heard 100 ms later (got " + juce::String (peakAt - 10) + " samples)");
            check (std::abs (p->getPhysicsReadout().propagationDelayMs - 100.0f) < 0.1f,
                   "the panel reads 100 ms (" + juce::String (p->getPhysicsReadout().propagationDelayMs) + ")");
        }
        {
            // Only Shapiro, fully wet, 1000 suns at 1 Einstein radius: the readout matches the lens maths
            // (mono, so there is no parallax between two channels)
            auto p = makeProcessor (1, 1, sr, 512);
            setParam (p->apvts, "mix", 0.0f);
            setParam (p->apvts, "shapiro", 1.0f); setParam (p->apvts, "shapiromass", 1000.0f);
            setParam (p->apvts, "shapiroimpact", 1.0f); setParam (p->apvts, "shapirorate", ShapiroEngine::minRateHz);
            p->prepareToPlay (sr, 512);
            juce::Random rng (3);
            run (*p, 1, sr, 512, 0.05, 0.05, rng);
            const double expect = ShapiroEngine::lens (1.0).plusDelay * ShapiroEngine::delayScaleSeconds (1000.0) * 1000.0;
            check (std::abs (p->getPhysicsReadout().shapiroDelayMs - expect) < 0.05,
                   "Shapiro readout " + juce::String (p->getPhysicsReadout().shapiroDelayMs) + " ms, expected " + juce::String (expect));
        }
        {
            // Thermodynamics: the particles settle at the bath temperature, and freeze at 0 K
            auto p = makeProcessor (2, 2, sr, 512);
            setParam (p->apvts, "thermo", 1.0f); setParam (p->apvts, "thermotemp", 600.0f);
            setParam (p->apvts, "thermospring", 5.0f); setParam (p->apvts, "thermodamping", 1.0f); setParam (p->apvts, "thermoparticles", 8.0f);
            p->prepareToPlay (sr, 512);
            juce::Random rng (5);
            double sum = 0.0; int count = 0;
            run (*p, 2, sr, 512, 30.0, 30.0, rng, 0.2f, [&] (int blk) { if (blk > 400 && blk % 20 == 0) { sum += p->getPhysicsReadout().thermoParticleK; ++count; } });
            const double mean = sum / juce::jmax (1, count);
            check (std::abs (mean - 600.0) < 90.0, "particles settle near the 600 K bath (" + juce::String (mean) + " K)");
            setParam (p->apvts, "thermotemp", 0.0f);
            run (*p, 2, sr, 512, 10.0, 10.0, rng, 0.2f);
            check (p->getPhysicsReadout().thermoParticleK < 5.0f, "and cool to rest at 0 K (" + juce::String (p->getPhysicsReadout().thermoParticleK) + " K)");
        }
        {
            // T-duality through the whole plugin: radius 0.5 and radius 2 sound the same
            juce::AudioBuffer<float> outs[2];
            for (int pass = 0; pass < 2; ++pass)
            {
                auto p = makeProcessor (2, 2, sr, 256);
                setParam (p->apvts, "mix", 0.0f);
                setParam (p->apvts, "string", 1.0f); setParam (p->apvts, "stringmix", 100.0f);
                setParam (p->apvts, "stringradius", pass == 0 ? 0.5f : 2.0f); setParam (p->apvts, "stringdims", 3.0f);
                p->prepareToPlay (sr, 256);
                juce::Random rng (12);
                outs[pass].setSize (2, 256 * 100);
                juce::AudioBuffer<float> buf (2, 256);
                juce::MidiBuffer midi;
                for (int pos = 0; pos < 256 * 100; pos += 256)
                {
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < 256; ++i)
                            buf.setSample (c, i, rng.nextFloat() - 0.5f);
                    p->processBlock (buf, midi);
                    for (int c = 0; c < 2; ++c)
                        outs[pass].copyFrom (c, pos, buf, c, 0, 256);
                }
            }
            float worst = 0.0f;
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < 256 * 100; ++i)
                    worst = juce::jmax (worst, std::abs (outs[0].getSample (c, i) - outs[1].getSample (c, i)));
            check (worst < 1.0e-5f, "T-duality: radius 0.5 and radius 2 sound the same in the plugin (difference " + juce::String (worst) + ")");
        }
        {
            // Compton through the whole plugin: 1 kHz off electrons of Compton frequency 2 kHz,
            // seen at 90 degrees, comes out at 1 / (1/1000 + 1/2000) = 666.7 Hz
            auto p = makeProcessor (1, 1, sr, 256);
            setParam (p->apvts, "mix", 0.0f);
            setParam (p->apvts, "qed", 1.0f); setParam (p->apvts, "qedmix", 100.0f); setParam (p->apvts, "qedmass", 2000.0f);
            setParam (p->apvts, "qedangle", 90.0f); setParam (p->apvts, "qedaperture", 0.0f); setParam (p->apvts, "qedcoupling", 0.05f);
            p->prepareToPlay (sr, 256);
            const int total = 256 * 200;
            std::vector<float> out ((size_t) total);
            juce::AudioBuffer<float> buf (1, 256);
            juce::MidiBuffer midi;
            for (int pos = 0; pos < total; pos += 256)
            {
                for (int i = 0; i < 256; ++i)
                    buf.setSample (0, i, 0.5f * (float) std::sin (2.0 * juce::MathConstants<double>::pi * 1000.0 * (pos + i) / sr));
                p->processBlock (buf, midi);
                std::copy (buf.getReadPointer (0), buf.getReadPointer (0) + 256, out.begin() + pos);
            }
            auto power = [&] (double f)
            {
                double re = 0.0, im = 0.0;
                for (int i = total / 2; i < total; ++i)
                {
                    const double ph = 2.0 * juce::MathConstants<double>::pi * f * i / sr;
                    re += out[(size_t) i] * std::cos (ph); im += out[(size_t) i] * std::sin (ph);
                }
                return re * re + im * im;
            };
            double best = 0.0, bestP = -1.0;
            for (double f = 400.0; f <= 1100.0; f += 0.5)
                if (power (f) > bestP) { bestP = power (f); best = f; }
            check (std::abs (best - 2000.0 / 3.0) < 2.0, "Compton: 1 kHz scattered at 90 degrees off Mass 2 kHz comes out at 666.7 Hz (got "
                   + juce::String (best, 1) + " Hz)");
            const auto sc = p->getQEDScene();
            check (sc.count > 0 && std::abs (sc.hz[0] - 1000.0f) < 3.0f, "the QED view sees the 1 kHz partial coming in");
        }
        {
            // Sabine through the whole plugin: a click in the default room (12 x 8 x 4 m) dies away
            // 60 dB in the T60 the equation gives (checked broadband against the 500 Hz - 2 kHz range)
            auto p = makeProcessor (1, 1, sr, 256);
            setParam (p->apvts, "mix", 0.0f);
            setParam (p->apvts, "sabine", 1.0f); setParam (p->apvts, "sabinemix", 100.0f);
            p->prepareToPlay (sr, 256);
            const int total = 256 * 1200;
            std::vector<float> out ((size_t) total);
            juce::AudioBuffer<float> buf (1, 256);
            juce::MidiBuffer midi;
            for (int pos = 0; pos < total; pos += 256)
            {
                buf.clear();
                if (pos == 0) buf.setSample (0, 0, 1.0f);
                p->processBlock (buf, midi);
                std::copy (buf.getReadPointer (0), buf.getReadPointer (0) + 256, out.begin() + pos);
            }
            std::vector<double> edc ((size_t) total);
            double acc = 0.0;
            for (int i = total; i-- > 0;) { acc += (double) out[(size_t) i] * out[(size_t) i]; edc[(size_t) i] = acc; }
            int at5 = 0, at25 = 0;
            for (int i = 0; i < total; ++i)
            {
                const double db = 10.0 * std::log10 (edc[(size_t) i] / edc[0]);
                if (at5 == 0 && db < -5.0) at5 = i;
                if (at25 == 0 && db < -25.0) { at25 = i; break; }
            }
            const double measured = 3.0 * (at25 - at5) / sr;
            const auto a = SabineEngine::analyse (12.0, 8.0, 4.0, SabineEngine::alphasOf (SabineEngine::plaster), SabineEngine::alphasOf (SabineEngine::woodFloor),
                                                  SabineEngine::alphasOf (SabineEngine::plaster), 20.0, 50.0);
            check (measured > 0.85 * a.sabine[4] && measured < 1.1 * a.sabine[2], "Sabine: the default room rings for " + juce::String (measured, 2)
                   + " s (the equation: " + juce::String (a.sabine[4], 2) + " s at 2 kHz to " + juce::String (a.sabine[2], 2) + " s at 500 Hz)");
            check (p->getRoomLevelDb() < -40.0f, "and the view's level meter has followed it down");
        }
        {
            // Bohr through the whole plugin: the default atom (hydrogen, Balmer, R c = 4 kHz) puts
            // H-alpha at 4000 (1/4 - 1/9) = 555.6 Hz, and the view sees it
            auto p = makeProcessor (1, 1, sr, 256);
            setParam (p->apvts, "mix", 0.0f);
            setParam (p->apvts, "bohr", 1.0f); setParam (p->apvts, "bohrmix", 100.0f);
            p->prepareToPlay (sr, 256);
            juce::AudioBuffer<float> buf (1, 256);
            juce::MidiBuffer midi;
            juce::Random rng (3);
            for (int pos = 0; pos < 256 * 100; pos += 256)
            {
                for (int i = 0; i < 256; ++i) buf.setSample (0, i, rng.nextFloat() - 0.5f);
                p->processBlock (buf, midi);
            }
            const auto sc = p->getBohrScene();
            check (std::abs (sc.hz[0] - 4000.0f * (0.25f - 1.0f / 9.0f)) < 0.01f && sc.level[0] > 0.0f,
                   "Bohr: H-alpha rings at " + juce::String (sc.hz[0], 1) + " Hz in the plugin");
        }
        {
            // Both new panels on but at Mix 0 %: the plugin sounds exactly as without them
            constexpr int total = 256 * 200;   // a whole number of blocks
            juce::AudioBuffer<float> outs[2];
            for (int pass = 0; pass < 2; ++pass)
            {
                auto p = makeProcessor (2, 2, sr, 256);
                setParam (p->apvts, "propagation", pass == 1 ? 1.0f : 0.0f); setParam (p->apvts, "propmix", 0.0f);
                setParam (p->apvts, "shapiro", pass == 1 ? 1.0f : 0.0f);     setParam (p->apvts, "shapiromix", 0.0f);
                setParam (p->apvts, "thermo", pass == 1 ? 1.0f : 0.0f);      setParam (p->apvts, "thermomix", 0.0f);
                setParam (p->apvts, "phonon", pass == 1 ? 1.0f : 0.0f);      setParam (p->apvts, "phononmix", 0.0f);
                setParam (p->apvts, "quantum", pass == 1 ? 1.0f : 0.0f);     setParam (p->apvts, "quantummix", 0.0f);
                setParam (p->apvts, "quantumphoton", 0.0f);
                setParam (p->apvts, "heis", pass == 1 ? 1.0f : 0.0f);        setParam (p->apvts, "heismix", 0.0f);
                setParam (p->apvts, "string", pass == 1 ? 1.0f : 0.0f);      setParam (p->apvts, "stringmix", 0.0f);
                setParam (p->apvts, "qed", pass == 1 ? 1.0f : 0.0f);         setParam (p->apvts, "qedmix", 0.0f);
                setParam (p->apvts, "sabine", pass == 1 ? 1.0f : 0.0f);      setParam (p->apvts, "sabinemix", 0.0f);
                setParam (p->apvts, "bohr", pass == 1 ? 1.0f : 0.0f);        setParam (p->apvts, "bohrmix", 0.0f);
                p->prepareToPlay (sr, 256);
                juce::Random rng (4);
                outs[pass].setSize (2, total);
                juce::AudioBuffer<float> buf (2, 256);
                juce::MidiBuffer midi;
                for (int pos = 0; pos < total; pos += 256)
                {
                    for (int c = 0; c < 2; ++c)
                        for (int i = 0; i < 256; ++i)
                            buf.setSample (c, i, rng.nextFloat() - 0.5f);
                    p->processBlock (buf, midi);
                    for (int c = 0; c < 2; ++c)
                        outs[pass].copyFrom (c, pos, buf, c, 0, 256);
                }
            }
            bool same = true;   // compared byte for byte: bit-exact, not just close
            for (int c = 0; c < 2; ++c)
                same = same && std::memcmp (outs[0].getReadPointer (c), outs[1].getReadPointer (c), sizeof (float) * (size_t) total) == 0;
            check (same, "new panels at Mix 0 % leave the sound bit-for-bit as before");
        }
    }

    // ------------------------------------------------------------------
    void testPresets()
    {
        section ("Init and all 250 presets");
        juce::Random rng (2);
        auto p = makeProcessor (2, 2, 48000.0, 512);
        std::set<juce::String> names;
        for (int i = 0; i < p->getNumPrograms(); ++i)
        {
            p->setCurrentProgram (i);
            const auto name = p->getProgramName (i);
            check (p->getCurrentProgram() == i, "preset selected: " + name);
            check (name.isNotEmpty() && names.insert (name).second, "unique preset name: " + name);
            const auto s = run (*p, 2, 48000.0, 512, 2.0, 2.0, rng, 0.25f);
            check (s.finite, "finite output, preset " + name);
            check (s.peak < 2.0f, "bounded output (peak " + juce::String (s.peak) + "), preset " + name);
            check (s.rms() > 1.0e-3, "makes sound, preset " + name);
        }
    }

    // ------------------------------------------------------------------
    void testAutomationFuzz()
    {
        section ("Automation fuzz: every parameter randomised while audio runs");
        juce::Random rng (5);
        for (auto io : { std::pair<int, int> { 2, 2 }, { 1, 1 }, { 1, 2 } })
        {
            auto p = makeProcessor (io.first, io.second, 44100.0, 1024);
            const auto& params = p->getParameters();
            juce::AudioBuffer<float> buf (io.second, 4096);
            juce::MidiBuffer midi;
            Stats st;
            for (int blk = 0; blk < 2500; ++blk)
            {
                const int changes = rng.nextInt (6);
                for (int k = 0; k < changes; ++k)
                    params[rng.nextInt (params.size())]->setValueNotifyingHost (rng.nextFloat());
                if (blk % 300 == 0)   // now and then a whole preset jump
                    p->setCurrentProgram (rng.nextInt (p->getNumPrograms()));
                const int n = 1 + rng.nextInt (4096);
                buf.setSize (io.second, n, false, false, true);
                for (int c = 0; c < io.second; ++c)
                    for (int i = 0; i < n; ++i)
                        buf.setSample (c, i, (rng.nextFloat() * 2.0f - 1.0f) * 0.5f);
                p->processBlock (buf, midi);
                st.add (buf, n);
            }
            const juce::String tag = juce::String (io.first) + ">" + juce::String (io.second) + " ch";
            check (st.finite, "finite under random automation, " + tag);
            check (st.peak < 8.0f, "bounded under random automation (peak " + juce::String (st.peak) + "), " + tag);
        }
    }

    // ------------------------------------------------------------------
    void testSilenceTailAndCpu()
    {
        section ("Silence in, silence out; the tail dies within the reported tail length; CPU");
        juce::Random rng (6);
        auto p = makeProcessor (2, 2, 48000.0, 512);
        everythingOn (p->apvts);
        setParam (p->apvts, "feedback", 0.5f);
        p->prepareToPlay (48000.0, 512);
        auto st = run (*p, 2, 48000.0, 512, 5.0, 0.0, rng);
        check (st.peak <= 0.0f, "pure silence in gives pure silence out (peak " + juce::String (st.peak) + ")");

        const double tail = p->getTailLengthSeconds();
        std::cout << "  reported tail: " << tail << " s (everything on, at its longest)" << std::endl;
        check (std::abs (tail - ChorusAudioProcessor::maxTailSeconds()) < 1.0e-6, "with everything on at max, the tail is the longest one");
        {
            ChorusAudioProcessor plain;
            check (std::abs (plain.getTailLengthSeconds() - (ChorusEngine::tailSeconds() + 0.1)) < 1.0e-6,
                   "with the physics panels off, the tail is just the chorus's (" + juce::String (plain.getTailLengthSeconds()) + " s)");
        }
        run (*p, 2, 48000.0, 512, 2.0, 2.0, rng);
        run (*p, 2, 48000.0, 512, tail, 0.0, rng);
        st = run (*p, 2, 48000.0, 512, 1.0, 0.0, rng);
        check (st.peak < 1.0e-3f, "everything has died away after the reported tail (peak " + juce::String (st.peak) + ")");

        const auto t0 = std::chrono::steady_clock::now();
        run (*p, 2, 48000.0, 512, 10.0, 10.0, rng);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::cout << "  10 s of audio, every section on: " << secs << " s to compute (" << 10.0 / secs << "x real time)" << std::endl;
        check (secs < 10.0, "runs faster than real time with every section on");
    }

    // ------------------------------------------------------------------
    void testState()
    {
        section ("Save and recall (what a DAW does with projects)");
        juce::Random rng (7);
        ChorusAudioProcessor a;
        a.setCurrentProgram (117);
        for (auto* prm : a.getParameters())
            if (rng.nextBool())
                prm->setValueNotifyingHost (rng.nextFloat());

        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        check (mb.getSize() > 0, "state is saved");

        ChorusAudioProcessor b;
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        int diffs = 0;
        for (int i = 0; i < a.getParameters().size(); ++i)
            if (! sameSetting (*a.getParameters()[i], *b.getParameters()[i]))
            {
                ++diffs;
                auto* pa = a.getParameters()[i];
                std::cout << "  differs: " << pa->getName (64) << "  saved " << pa->getText (pa->getValue(), 64)
                          << "  restored " << b.getParameters()[i]->getText (b.getParameters()[i]->getValue(), 64) << std::endl;
            }
        check (diffs == 0, "every parameter restored (" + juce::String (diffs) + " differ)");
        check (b.getCurrentProgram() == 117, "preset choice restored");

        // A project saved by Thesia 1.2 (before Propagation and Shapiro) opens with them off
        {
            auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize());
            check (xml != nullptr, "saved state is readable XML");
            if (xml != nullptr)
            {
                for (auto* id : { "propagation", "propdistance", "propspeed", "proptravel", "proprate", "propmix",
                                  "shapiro", "shapiromass", "shapiroimpact", "shapirorate", "shapirolens", "shapiromix",
                                  "thermo", "thermotemp", "thermodamping", "thermospring", "thermoparticles", "thermomix",
                                  "phonon", "phonontop", "phononratio", "phonontemp", "phononlife", "phononmix",
                                  "quantum", "quantumatom", "quantumstep", "quantumrate", "quantumpump", "quantumphoton", "quantummix",
                                  "heis", "heisfocus", "heisplanck", "heisdensity", "heisspread", "heismix",
                                  "string", "stringtension", "stringradius", "stringdims", "stringdecay", "stringmix",
                                  "qed", "qedmass", "qedangle", "qedaperture", "qedcoupling", "qedmix",
                                  "sabine", "sabinelength", "sabinewidth", "sabineheight", "sabinewalls", "sabinefloor", "sabineceiling",
                                  "sabinehumidity", "sabinetemp", "sabinedistance", "sabinemix",
                                  "bohr", "bohrcharge", "bohrseries", "bohrrydberg", "bohrtemp", "bohrdecay", "bohrmix" })
                    if (auto* child = xml->getChildByAttribute ("id", id))
                        xml->removeChildElement (child, true);
                juce::MemoryBlock old;
                juce::AudioProcessor::copyXmlToBinary (*xml, old);
                ChorusAudioProcessor c;
                c.setStateInformation (old.getData(), (int) old.getSize());
                check (c.apvts.getRawParameterValue ("propagation")->load() < 0.5f
                       && c.apvts.getRawParameterValue ("shapiro")->load() < 0.5f
                       && c.apvts.getRawParameterValue ("thermo")->load() < 0.5f
                       && c.apvts.getRawParameterValue ("phonon")->load() < 0.5f
                       && c.apvts.getRawParameterValue ("quantum")->load() < 0.5f
                       && c.apvts.getRawParameterValue ("heis")->load() < 0.5f
                       && c.apvts.getRawParameterValue ("string")->load() < 0.5f
                       && c.apvts.getRawParameterValue ("qed")->load() < 0.5f
                       && c.apvts.getRawParameterValue ("sabine")->load() < 0.5f
                       && c.apvts.getRawParameterValue ("bohr")->load() < 0.5f, "an older project opens with the new panels off");
                check (sameSetting (*a.apvts.getParameter ("rate"), *c.apvts.getParameter ("rate"))
                       && sameSetting (*a.apvts.getParameter ("unisonvoices"), *c.apvts.getParameter ("unisonvoices")),
                       "an older project keeps its own settings");
            }
        }

        const char junk[] = "not a valid state";
        b.setStateInformation (junk, (int) sizeof (junk));
        b.setStateInformation (nullptr, 0);
        check (true, "invalid state ignored");
    }

    // ------------------------------------------------------------------
    void testEditor (const juce::File& snapshot)
    {
        section ("Editor");
        auto p = makeProcessor (2, 2, 48000.0, 512);
        setParam (p->apvts, "propagation", 1.0f);
        setParam (p->apvts, "shapiro", 1.0f);
        setParam (p->apvts, "thermo", 1.0f);
        constexpr int W = ThesiaBody::designWidth, H = ThesiaBody::designHeight;
        {
            // Opens at a size that fits the screen, keeps its shape when resized, and remembers the size
            auto* ed = dynamic_cast<ChorusAudioProcessorEditor*> (p->createEditor());
            check (ed != nullptr, "editor created");
            if (ed != nullptr)
            {
                std::cout << "  opens at " << ed->getWidth() << " x " << ed->getHeight() << " on this screen" << std::endl;
                check (ed->isResizable(), "the window can be resized");
                check (ed->getWidth() <= W && ed->getWidth() >= W / 2, "opens no bigger than full size, no smaller than half");
                check (std::abs ((double) ed->getWidth() / ed->getHeight() - (double) W / H) < 0.01, "opens with the design's shape");
                ed->setSize (W * 3 / 4, H * 3 / 4);
                check (std::abs (ed->getBody().getTransform().mat00 - 0.75f) < 0.01f, "the contents scale with the window");
                check (std::abs (p->getUiScale() - 0.75f) < 0.01f, "the chosen size is stored with the project");
                delete ed;
                std::unique_ptr<juce::AudioProcessorEditor> again (p->createEditor());
                check (again->getWidth() == W * 3 / 4 || std::abs (again->getWidth() - W * 3 / 4) <= 1, "reopens at the chosen size ("
                       + juce::String (again->getWidth()) + ")");
            }
        }
        {
            // Two pages: each shows only its own controls, and the page is remembered
            auto* ed = dynamic_cast<ChorusAudioProcessorEditor*> (p->createEditor());
            auto& body = ed->getBody();
            auto visibleSlider = [&body] (const char* label)
            {
                for (auto* child : body.getChildren())
                    if (auto* l = dynamic_cast<juce::Label*> (child); l != nullptr && l->getText() == label && l->isVisible())
                        return true;
                return false;
            };
            body.setPage (ThesiaBody::soundPage);
            check (visibleSlider ("DEPTH") && ! visibleSlider ("TEMPERATURE"), "Sound page shows Modulation, hides the physics");
            body.setPage (ThesiaBody::physicsPage);
            check (visibleSlider ("TEMPERATURE") && visibleSlider ("DISTANCE") && visibleSlider ("MASS") && ! visibleSlider ("DEPTH")
                   && ! visibleSlider ("PHOTON") && ! visibleSlider ("APERTURE") && ! visibleSlider ("HUMIDITY"), "Physics page shows Thermodynamics, Propagation and Shapiro, hides the rest");
            body.setPage (ThesiaBody::quantumPage);
            check (visibleSlider ("MASS RATIO") && visibleSlider ("PHOTON") && visibleSlider ("PLANCK") && ! visibleSlider ("DISTANCE")
                   && ! visibleSlider ("DEPTH") && ! visibleSlider ("TENSION"), "Quantum page shows Phonons, Quantum Jumps and Heisenberg, hides the rest");
            body.setPage (ThesiaBody::theoryPage);
            check (visibleSlider ("TENSION") && visibleSlider ("DIMENSIONS") && visibleSlider ("APERTURE") && visibleSlider ("COUPLING")
                   && ! visibleSlider ("PLANCK") && ! visibleSlider ("DEPTH"),
                   "Theory page shows String Theory and QED, hides the rest");
            body.setPage (ThesiaBody::roomPage);
            check (visibleSlider ("LENGTH") && visibleSlider ("HUMIDITY") && visibleSlider ("CEILING") && ! visibleSlider ("TENSION")
                   && ! visibleSlider ("DEPTH") && ! visibleSlider ("MASS") && ! visibleSlider ("RYDBERG"),
                   "Room page shows Sabine and its materials, hides the rest");
            body.setPage (ThesiaBody::atomPage);
            check (visibleSlider ("RYDBERG") && visibleSlider ("CHARGE") && ! visibleSlider ("LENGTH") && ! visibleSlider ("TENSION"),
                   "Atom page shows Bohr, hides the rest");
            body.setPage (ThesiaBody::physicsPage);
            check (p->getUiPage() == ThesiaBody::physicsPage, "the page is stored with the project");
            delete ed;
            auto* again = dynamic_cast<ChorusAudioProcessorEditor*> (p->createEditor());
            check (again->getBody().getPage() == ThesiaBody::physicsPage, "reopens on the page you left it on");
            again->getBody().setPage (ThesiaBody::soundPage);
            delete again;
        }
        for (int round = 0; round < 2 * ThesiaBody::numPages; ++round)
        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor());
            ed->setSize (W, H);
            const int pageShown = round % ThesiaBody::numPages;   // rounds go through every page, twice
            dynamic_cast<ChorusAudioProcessorEditor&> (*ed).getBody().setPage (pageShown);
            check (ed->getWidth() == W && ed->getHeight() == H, "full size " + juce::String (W) + " x " + juce::String (H) + " (got "
                   + juce::String (ed->getWidth()) + " x " + juce::String (ed->getHeight()) + ")");

            // Every knob and switch inside the window, none overlapping another
            std::vector<juce::Rectangle<int>> controls;
            std::function<void (juce::Component&)> collect = [&] (juce::Component& c)
            {
                for (auto* child : c.getChildren())
                {
                    if (! child->isVisible())
                        continue;   // on the other page
                    if (dynamic_cast<juce::Slider*> (child) != nullptr || dynamic_cast<LedToggle*> (child) != nullptr
                        || dynamic_cast<juce::ComboBox*> (child) != nullptr)
                    {
                        const auto r = ed->getLocalArea (child, child->getLocalBounds());
                        check (ed->getLocalBounds().contains (r), "control inside the window: " + child->getName());
                        controls.push_back (r);
                    }
                    collect (*child);
                }
            };
            collect (*ed);
            int overlaps = 0;
            for (size_t a = 0; a < controls.size(); ++a)
                for (size_t b = a + 1; b < controls.size(); ++b)
                    overlaps += controls[a].intersects (controls[b]);
            if (round < 4)
                std::cout << "  " << (pageShown == 0 ? "Sound" : pageShown == 1 ? "Physics" : pageShown == 2 ? "Quantum" : pageShown == 3 ? "Theory" : pageShown == 4 ? "Room" : "Atom") << " page: "
                          << controls.size() << " knobs and switches" << std::endl;
            check (overlaps == 0, "no controls overlap (" + juce::String (overlaps) + ")");

            // Presets while the window is open (the knobs must follow)
            p->setCurrentProgram (101 + round * 14);   // 101 .. 199: the physics, quantum and string presets
            juce::Random rng (8);
            run (*p, 2, 48000.0, 512, 1.0, 1.0, rng, 0.3f);
            for (int i = 0; i < 5; ++i)
                juce::MessageManager::getInstance()->runDispatchLoopUntil (40);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            check (img.isValid(), "editor paints");
            if (round >= 4 && snapshot != juce::File())
            {
                const auto file = pageShown == 0 ? snapshot
                                : snapshot.getSiblingFile (snapshot.getFileNameWithoutExtension() + (pageShown == 1 ? "-physics" : pageShown == 2 ? "-quantum" : "-theory")
                                                           + snapshot.getFileExtension());
                file.deleteFile();
                juce::FileOutputStream out (file);
                juce::PNGImageFormat().writeImageToStream (ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f), out);
                std::cout << "  snapshot: " << file.getFullPathName() << std::endl;
            }
        }
    }

    // ------------------------------------------------------------------
    void testHostedVst3 (const juce::File& file)
    {
        section ("Hosted VST3: " + file.getFullPathName());
        juce::VST3PluginFormat format;
        juce::OwnedArray<juce::PluginDescription> types;
        format.findAllTypesForFile (types, file.getFullPathName());
        check (types.size() == 1, "VST3 scan finds exactly one plugin");
        if (types.isEmpty()) return;

        const auto& d = *types[0];
        std::cout << "  name: " << d.name << "  maker: " << d.manufacturerName << "  category: " << d.category
                  << "  version: " << d.version << "  ins/outs: " << d.numInputChannels << "/" << d.numOutputChannels << std::endl;
        check (! d.isInstrument, "registered as an effect");
        check (d.name == "Thesia", "plugin name is Thesia");
        check (d.version == JucePlugin_VersionString, "version is " JucePlugin_VersionString);

        juce::String error;
        auto inst = format.createInstanceFromDescription (d, 48000.0, 512, error);
        check (inst != nullptr, "instance created " + error);
        if (inst == nullptr) return;

        std::cout << "  " << inst->getParameters().size() << " parameters visible to the host" << std::endl;
        check (inst->getParameters().size() >= ParamInfo::count, "host sees every parameter");
        check (inst->getTailLengthSeconds() > 0.0, "reports a tail");
        check (inst->getNumPrograms() == 251, "host sees Init + 250 presets");

        // Turn the new panels on through the host, like automation would
        int found = 0;
        for (auto* prm : inst->getParameters())
        {
            const auto name = prm->getName (64);
            if (name == "Propagation" || name == "Shapiro" || name == "Thermodynamics" || name == "Phonons" || name == "Quantum Jumps"
                || name == "Heisenberg" || name == "String Theory")
            {
                prm->setValueNotifyingHost (1.0f);
                ++found;
            }
        }
        check (found == 7, "host finds the seven physics switches by name");

        juce::Random rng (9);
        for (double sr : { 44100.0, 48000.0, 96000.0 })
        {
            inst->setRateAndBufferSizeDetails (sr, 512);
            inst->prepareToPlay (sr, 512);
            auto st = run (*inst, 2, sr, 512, 2.0, 2.0, rng, 0.3f, [&] (int blk)
            {
                if (blk % 7 == 0)
                    inst->getParameters()[rng.nextInt (inst->getParameters().size())]->setValueNotifyingHost (rng.nextFloat());
            });
            check (st.finite && st.peak < 8.0f, "hosted processing at " + juce::String (sr) + " Hz (peak " + juce::String (st.peak) + ")");
            st = run (*inst, 2, sr, 100, 0.5, 0.5, rng, 0.3f);   // smaller blocks than announced (loop points)
            check (st.finite, "hosted processing with odd block sizes");
            inst->releaseResources();
        }

        juce::MemoryBlock mb;
        inst->getStateInformation (mb);
        check (mb.getSize() > 0, "hosted state saved");
        auto inst2 = format.createInstanceFromDescription (d, 48000.0, 512, error);
        if (inst2 != nullptr)
        {
            inst2->setStateInformation (mb.getData(), (int) mb.getSize());
            int diffs = 0;
            for (int i = 0; i < juce::jmin (inst->getParameters().size(), inst2->getParameters().size()); ++i)
                if (! sameSetting (*inst->getParameters()[i], *inst2->getParameters()[i]) && ++diffs <= 8)
                    std::cout << "  differs: " << inst->getParameters()[i]->getName (64) << std::endl;
            check (diffs == 0, "hosted state restored (" + juce::String (diffs) + " differ)");
        }

        for (auto io : { std::pair<int, int> { 1, 1 }, { 1, 2 } })
        {
            const juce::String tag = juce::String (io.first) + ">" + juce::String (io.second);
            if (inst->setBusesLayout (layoutFor (io.first, io.second)))
            {
                inst->prepareToPlay (48000.0, 512);
                auto st = run (*inst, io.second, 48000.0, 512, 1.0, 1.0, rng, 0.3f);
                check (st.finite, "hosted " + tag + " processing");
                inst->releaseResources();
            }
            else
            {
                check (false, "host could set a " + tag + " layout");
            }
        }

        {
            std::unique_ptr<juce::AudioProcessorEditor> ed (inst->createEditorIfNeeded());
            check (ed != nullptr, "hosted editor opens");
            if (ed != nullptr)
            {
                std::cout << "  hosted editor size " << ed->getWidth() << " x " << ed->getHeight() << std::endl;
                juce::MessageManager::getInstance()->runDispatchLoopUntil (200);
            }
        }
        inst.reset();
        inst2.reset();
    }
}

int main (int argc, char* argv[])
{
    juce::ScopedJuceInitialiser_GUI gui;
    const bool quick = juce::SystemStats::getEnvironmentVariable ("THESIA_QUICK", {}).isNotEmpty();

    testParameters();
    testPhysicsThroughPlugin();
    if (! quick)
    {
        testRatesBlocksAndLayouts();
        testPresets();
        testAutomationFuzz();
        testSilenceTailAndCpu();
    }
    testState();
    testEditor (argc > 2 ? juce::File (argv[2]) : juce::File());
    if (argc > 1)
        testHostedVst3 (juce::File (argv[1]));

    std::cout << "\n" << checks << " checks, " << failures << " failed" << std::endl;
    return failures == 0 ? 0 : 1;
}
