// The whole processing chain in the plugin's order: Harmony -> Unison -> Chorus ->
// Thermodynamics -> Phonons -> Quantum Jumps -> Heisenberg -> String Theory -> Propagation -> Shapiro -> global Mix / Master. Mirrors PluginProcessor::processBlock without JUCE.

#include "ChorusEngine.h"
#include "HarmonyEngine.h"
#include "UnisonEngine.h"
#include "OutputStage.h"
#include "PropagationEngine.h"
#include "ShapiroEngine.h"
#include "ThermoEngine.h"
#include "PhononEngine.h"
#include "QuantumEngine.h"
#include "HeisenbergEngine.h"
#include "StringEngine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

static int failures = 0;

#define CHECK(cond, msg)                                                         \
    do {                                                                         \
        if (! (cond)) { std::printf ("  FAIL: %s  (%s:%d)\n", std::string (msg).c_str(), __FILE__, __LINE__); ++failures; } \
    } while (0)

struct Chain
{
    HarmonyEngine harmony;
    UnisonEngine unison;
    ChorusEngine chorus;
    PropagationEngine propagation;
    ShapiroEngine shapiro;
    ThermoEngine thermo;
    PhononEngine phonons;
    QuantumEngine quantum;
    HeisenbergEngine heisenberg;
    StringEngine strings;
    OutputStage output;

    void prepare (double sr, const OutputStage::Params& out)
    {
        HarmonyEngine::Params h; h.enabled = true; h.interval = 5; h.pedal = 0.4f;
        UnisonEngine::Params u; u.enabled = true; u.voices = 6; u.detuneCents = 25.0f; u.spread = 1.0f; u.blend = 0.6f;
        ChorusEngine::Params c; c.feedback = 0.6f; c.drive = 0.8f; c.lowCutHz = 100.0f; c.midCutDb = 9.0f; c.highCutHz = 6000.0f;
        PropagationEngine::Params pr; pr.enabled = true; pr.distanceM = 3.0f; pr.speed = 60.0f; pr.travelM = 40.0f; pr.rateHz = 0.7f; pr.mix = 0.8f;
        ShapiroEngine::Params sh; sh.enabled = true; sh.massSolar = 4000.0f; sh.impact = 0.05f; sh.rateHz = 1.5f; sh.lens = 1.0f; sh.mix = 0.8f;
        harmony.setParams (h); unison.setParams (u); chorus.setParams (c); output.setParams (out);
        ThermoEngine::Params th; th.enabled = true; th.temperatureK = 3000.0f; th.damping = 0.05f; th.springHz = 20.0f; th.particles = 8; th.mix = 0.8f;
        PhononEngine::Params ph; ph.enabled = true; ph.topHz = 8000.0f; ph.massRatio = 8.0f; ph.temperatureK = 1000.0f; ph.lifetime = 5.0f; ph.mix = 0.8f;
        QuantumEngine::Params qj; qj.enabled = true; qj.atom = QuantumEngine::box; qj.stepSemitones = 12.0f; qj.rateHz = 20.0f; qj.pump = 1.0f; qj.photon = 1.0f; qj.mix = 0.8f;
        HeisenbergEngine::Params he; he.enabled = true; he.focus = 0.0f; he.planck = 30.0f; he.density = 16.0f; he.spread = 1.0f; he.mix = 0.8f;
        propagation.setParams (pr); shapiro.setParams (sh); thermo.setParams (th); phonons.setParams (ph); quantum.setParams (qj);
        heisenberg.setParams (he);
        StringEngine::Params st; st.enabled = true; st.tensionHz = 1000.0f; st.radius = 1.0f; st.dimensions = 6; st.decay = 5.0f; st.mix = 0.8f;
        strings.setParams (st);
        harmony.prepare (sr, 2); unison.prepare (sr, 2); chorus.prepare (sr, 2); output.prepare (sr);
        propagation.prepare (sr, 2); shapiro.prepare (sr, 2); thermo.prepare (sr, 2); phonons.prepare (sr, 2); quantum.prepare (sr, 2);
        heisenberg.prepare (sr, 2); strings.prepare (sr, 2);
    }

    void process (std::vector<float>& l, std::vector<float>& r, int block)
    {
        std::vector<float> dl (l), dr (r);   // the untouched input
        for (int start = 0; start < (int) l.size(); start += block)
        {
            const int n = std::min (block, (int) l.size() - start);
            float* p[2] = { l.data() + start, r.data() + start };
            const float* d[2] = { dl.data() + start, dr.data() + start };
            harmony.process (p, 2, n);
            unison.process (p, 2, n);
            chorus.process (p, 2, n);
            thermo.process (p, 2, n);
            phonons.process (p, 2, n);
            quantum.process (p, 2, n);
            heisenberg.process (p, 2, n);
            strings.process (p, 2, n);
            propagation.process (p, 2, n);
            shapiro.process (p, 2, n);
            output.process (p, d, 2, n);
        }
    }
};

static void makeNoise (std::vector<float>& l, std::vector<float>& r, unsigned seed, float amp)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> d (-amp, amp);
    for (size_t i = 0; i < l.size(); ++i) { l[i] = d (rng); r[i] = d (rng); }
}

int main()
{
    std::puts ("global Mix 0 % returns exactly the input, with every module running");
    {
        Chain c; OutputStage::Params out; out.mix = 0.0f;
        c.prepare (48000.0, out);
        std::vector<float> l (96000), r (96000);
        makeNoise (l, r, 1, 0.5f);
        const auto l0 = l, r0 = r;
        c.process (l, r, 512);
        CHECK (l == l0 && r == r0, "output must equal the input bit-for-bit");
    }

    std::puts ("global Mix 0 % with Master -6 dB is the input 6 dB quieter");
    {
        Chain c; OutputStage::Params out; out.mix = 0.0f; out.masterDb = -6.0f;
        c.prepare (48000.0, out);
        std::vector<float> l (48000), r (48000);
        makeNoise (l, r, 2, 0.5f);
        const auto l0 = l;
        c.process (l, r, 256);
        const float g = std::pow (10.0f, -6.0f / 20.0f);
        float worst = 0.0f;
        for (size_t i = 0; i < l.size(); ++i) worst = std::max (worst, std::abs (l[i] - g * l0[i]));
        CHECK (worst < 1.0e-6f, "should be input x 0.501");
    }

    std::puts ("everything on and pushed hard stays finite and bounded");
    for (double sr : { 44100.0, 96000.0 })
    {
        Chain c; OutputStage::Params out; out.masterDb = 12.0f;
        c.prepare (sr, out);
        std::vector<float> l ((size_t) sr * 5), r ((size_t) sr * 5);
        makeNoise (l, r, 3, 1.0f);
        c.process (l, r, 333);
        bool finite = true; float pk = 0.0f;
        for (size_t i = 0; i < l.size(); ++i)
        {
            finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
            pk = std::max ({ pk, std::abs (l[i]), std::abs (r[i]) });
        }
        CHECK (finite && pk < 200.0f, "at " + std::to_string ((int) sr) + " Hz: peak " + std::to_string (pk));
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
