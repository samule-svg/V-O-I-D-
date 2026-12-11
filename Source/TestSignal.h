#pragma once

// A guitar-like test signal and a JUCE-free render of the whole plugin chain, used
// by the preset level-matching tool and the preset tests. Not compiled into the plugin.

#include "ParamInfo.h"

#include <cmath>
#include <vector>

namespace TestSignal
{
    struct Stereo { std::vector<float> l, r; };

    // Plucked chords (C, Am, F, G) with decaying harmonics at about -18 dBFS RMS
    inline Stereo guitarChords (double sr, double seconds)
    {
        const int chords[4][4] = { { 48, 55, 60, 64 }, { 45, 52, 57, 60 }, { 41, 48, 53, 57 }, { 43, 50, 55, 59 } };
        const size_t n = (size_t) (sr * seconds);
        Stereo s { std::vector<float> (n, 0.0f), std::vector<float> (n, 0.0f) };
        const double pi = 3.141592653589793, chordLen = 1.5;
        for (size_t i = 0; i < n; ++i)
        {
            const double t = (double) i / sr;
            const int c = (int) (t / chordLen) % 4;
            const double local = std::fmod (t, chordLen);
            double x = 0.0;
            for (int k = 0; k < 4; ++k)
            {
                const double f = 440.0 * std::pow (2.0, (chords[c][k] - 69) / 12.0);
                const double env = std::exp (-local * (2.0 + k * 0.5));
                for (int h = 1; h <= 6; ++h)
                    x += env * std::sin (2.0 * pi * f * h * t) / (h * h);
            }
            s.l[i] = s.r[i] = (float) (x * 0.09);
        }
        return s;
    }

    inline double rmsDb (const std::vector<float>& l, const std::vector<float>& r, size_t from)
    {
        double sum = 0.0;
        size_t count = 0;
        for (size_t i = from; i < l.size(); ++i, count += 2)
            sum += (double) l[i] * l[i] + (double) r[i] * r[i];
        return 10.0 * std::log10 (sum / (double) count + 1.0e-20);
    }

    // The plugin's chain: Harmony -> Unison -> Chorus -> Thermodynamics -> Phonons -> Quantum Jumps -> Heisenberg -> String Theory -> Propagation -> Shapiro -> global Mix / Master
    inline Stereo render (const ParamInfo::Values& v, const Stereo& input, double sr, int block = 512)
    {
        HarmonyEngine harmony; UnisonEngine unison; ChorusEngine chorus; OutputStage output;
        harmony.setParams (ParamInfo::harmonyParams (v)); harmony.prepare (sr, 2);
        unison.setParams (ParamInfo::unisonParams (v));   unison.prepare (sr, 2);
        chorus.setParams (ParamInfo::chorus (v));         chorus.prepare (sr, 2);
        output.setParams (ParamInfo::outputParams (v));   output.prepare (sr);
        PropagationEngine propagation; ShapiroEngine shapiro; ThermoEngine thermo;
        thermo.setParams (ParamInfo::thermoParams (v));           thermo.prepare (sr, 2);
        PhononEngine phonons; QuantumEngine quantum;
        phonons.setParams (ParamInfo::phononParams (v));          phonons.prepare (sr, 2);
        quantum.setParams (ParamInfo::quantumParams (v));         quantum.prepare (sr, 2);
        HeisenbergEngine heisenberg;
        heisenberg.setParams (ParamInfo::heisenbergParams (v));   heisenberg.prepare (sr, 2);
        StringEngine strings;
        strings.setParams (ParamInfo::stringParams (v));          strings.prepare (sr, 2);
        QEDEngine qed;
        qed.setParams (ParamInfo::qedParams (v));                 qed.prepare (sr, 2);
        SabineEngine room;
        room.setParams (ParamInfo::sabineParams (v));             room.prepare (sr, 2);
        BohrEngine atom;
        atom.setParams (ParamInfo::bohrParams (v));               atom.prepare (sr, 2);
        propagation.setParams (ParamInfo::propagationParams (v)); propagation.prepare (sr, 2);
        shapiro.setParams (ParamInfo::shapiroParams (v));         shapiro.prepare (sr, 2);

        Stereo out = input;
        for (size_t start = 0; start < out.l.size(); start += (size_t) block)
        {
            const int n = (int) std::min ((size_t) block, out.l.size() - start);
            float* p[2] = { out.l.data() + start, out.r.data() + start };
            const float* d[2] = { input.l.data() + start, input.r.data() + start };
            harmony.process (p, 2, n);
            unison.process (p, 2, n);
            chorus.process (p, 2, n);
            thermo.process (p, 2, n);
            phonons.process (p, 2, n);
            quantum.process (p, 2, n);
            heisenberg.process (p, 2, n);
            strings.process (p, 2, n);
            qed.process (p, 2, n);
            atom.process (p, 2, n);
            room.process (p, 2, n);
            propagation.process (p, 2, n);
            shapiro.process (p, 2, n);
            output.process (p, d, 2, n);
        }
        return out;
    }
}
