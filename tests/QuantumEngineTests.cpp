// Tests for the Quantum Jumps panel (Source/QuantumEngine.h): the energy ladders, the selection
// rule, Einstein rates and the statistics of the jumps (detailed balance, exponential dwell
// times), photon energies, the pitch of each level, and the usual audio safety checks.

#include "QuantumEngine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <limits>
#include <random>
#include <string>
#include <vector>

static int failures = 0;

#define CHECK(cond, msg)                                                         \
    do {                                                                         \
        if (! (cond)) { std::printf ("  FAIL: %s  (%s:%d)\n", std::string (msg).c_str(), __FILE__, __LINE__); ++failures; } \
    } while (0)

static const double pi = 3.141592653589793;
using Q = QuantumEngine;

static Q::Params params (int atom, float step, float rate, float pump, float photon = 0.0f, float mix = 1.0f)
{
    Q::Params p; p.enabled = true; p.atom = atom; p.stepSemitones = step; p.rateHz = rate; p.pump = pump; p.photon = photon; p.mix = mix;
    return p;
}

int main()
{
    std::puts ("The three energy ladders");
    {
        for (int n = 0; n < Q::numLevels; ++n)
        {
            CHECK (std::abs (Q::energy (Q::oscillator, n) - n / 4.0) < 1.0e-12, "oscillator: evenly spaced");
            const double q = n + 1.0;
            CHECK (std::abs (Q::energy (Q::hydrogen, n) - (1.0 - 1.0 / (q * q)) / (1.0 - 1.0 / 25.0)) < 1.0e-12, "hydrogen: 1 - 1/n^2");
            CHECK (std::abs (Q::energy (Q::box, n) - (q * q - 1.0) / 24.0) < 1.0e-12, "box: n^2");
        }
        // Hydrogen: the Lyman-alpha step (2 -> 1) is 3/4 of the way to the ionisation limit, here scaled to the top level
        CHECK (Q::energy (Q::hydrogen, 1) > 0.75 && Q::energy (Q::hydrogen, 4) - Q::energy (Q::hydrogen, 3) < 0.05,
               "hydrogen: a big first step, levels crowding at the top");
        CHECK (Q::energy (Q::box, 4) - Q::energy (Q::box, 3) > Q::energy (Q::box, 1) - Q::energy (Q::box, 0), "box: the steps widen");
    }

    std::puts ("The oscillator only jumps one level at a time; Einstein's A grows with the cube of the energy");
    {
        CHECK (Q::jumpRate (Q::oscillator, 3, 1, 1.0, 0.5) == 0.0 && Q::jumpRate (Q::oscillator, 3, 2, 1.0, 0.5) > 0.0, "selection rule");
        CHECK (Q::jumpRate (Q::hydrogen, 3, 0, 1.0, 0.5) > 0.0, "hydrogen may jump straight to the ground state");
        const double a10 = Q::jumpRate (Q::box, 1, 0, 2.0, 0.0), a20 = Q::jumpRate (Q::box, 2, 0, 2.0, 0.0);
        const double r = (Q::energy (Q::box, 2) / Q::energy (Q::box, 1));
        CHECK (std::abs (a10 - 2.0) < 1.0e-12 && std::abs (a20 / a10 - r * r * r) < 1.0e-9, "A ~ dE^3, first step at Rate");
        CHECK (Q::jumpRate (Q::hydrogen, 0, 2, 1.0, 0.0) == 0.0, "no pump, no upward jumps");
    }

    std::puts ("Detailed balance: the atom spends a fraction ~ Pump^n of its time in level n");
    for (int atom : { (int) Q::oscillator, (int) Q::hydrogen, (int) Q::box })
        for (float pump : { 0.3f, 0.7f })
        {
            Q e;
            e.setParams (params (atom, 7.0f, 20.0f, pump)); e.prepare (4000.0, 1);
            std::array<double, Q::numLevels> time {};
            std::vector<float> x (1, 0.0f), unused (1, 0.0f);
            for (int n = 0; n < 4000 * 2000; ++n)
            {
                float* p[2] = { x.data(), unused.data() };
                e.process (p, 1, 1);
                time[(size_t) e.getLevel()] += 1.0;
            }
            double norm = 0.0;
            for (int n = 0; n < Q::numLevels; ++n) norm += std::pow ((double) pump, n);
            double worst = 0.0;
            for (int n = 0; n < Q::numLevels; ++n)
            {
                const double expect = std::pow ((double) pump, n) / norm, got = time[(size_t) n] / (4000.0 * 2000.0);
                if (expect > 0.03) worst = std::max (worst, std::abs (got / expect - 1.0));
            }
            CHECK (worst < 0.12, "atom " + std::to_string (atom) + ", pump " + std::to_string (pump) + ": worst level off by "
                   + std::to_string (worst * 100.0) + " %");
        }

    std::puts ("Dwell times are exponential: the mean wait in a level is 1 / (total rate out)");
    {
        Q e;
        const float rate = 5.0f, pump = 0.5f;
        e.setParams (params (Q::hydrogen, 7.0f, rate, pump)); e.prepare (8000.0, 1);
        std::vector<float> x (1, 0.0f), unused (1, 0.0f);
        double inGround = 0.0, visits = 0.0;
        int prev = e.getLevel();
        for (int n = 0; n < 8000 * 1500; ++n)
        {
            float* p[2] = { x.data(), unused.data() };
            e.process (p, 1, 1);
            if (e.getLevel() == 0) inGround += 1.0;
            if (prev == 0 && e.getLevel() != 0) visits += 1.0;
            prev = e.getLevel();
        }
        double out = 0.0;
        for (int to = 1; to < Q::numLevels; ++to) out += Q::jumpRate (Q::hydrogen, 0, to, rate, pump);
        const double mean = inGround / 8000.0 / visits;
        CHECK (std::abs (mean * out - 1.0) < 0.08, "mean ground-state dwell " + std::to_string (mean) + " s, expected "
               + std::to_string (1.0 / out) + " s");
    }

    std::puts ("Off, and On with Mix 0 % and no photons, leave the audio bit-for-bit untouched");
    for (int pass = 0; pass < 2; ++pass)
    {
        Q e;
        auto p = params (Q::box, 12.0f, 20.0f, 1.0f, 0.0f, 0.0f);
        p.enabled = pass == 1;
        e.setParams (p); e.prepare (48000.0, 2);
        std::vector<float> l (48000), r (48000);
        std::mt19937 rng (1);
        std::uniform_real_distribution<float> d (-1.0f, 1.0f);
        for (size_t i = 0; i < l.size(); ++i) { l[i] = d (rng); r[i] = d (rng); }
        const auto l0 = l, r0 = r;
        float* ptr[2] = { l.data(), r.data() };
        e.process (ptr, 2, (int) l.size());
        CHECK (l == l0 && r == r0, pass == 0 ? "off must not change the audio" : "Mix 0 % must not change the audio");
    }

    std::puts ("Each level plays the sound exactly Step x E_n semitones higher");
    for (int level : { 0, 2, 4 })
    {
        const double sr = 48000.0, tone = 300.0, step = 7.0;
        Q e;
        e.setParams (params (Q::hydrogen, (float) step, Q::minRateHz, 0.0f)); e.prepare (sr, 1);
        e.forceLevel (level);
        const size_t n = 24000;   // 0.5 s: shorter than the average wait before a jump at this Rate
        std::vector<float> x (n), unused (n, 0.0f);
        for (size_t i = 0; i < n; ++i) x[i] = (float) std::sin (2.0 * pi * tone * (double) i / sr);
        float* ptr[2] = { x.data(), unused.data() };
        e.process (ptr, 1, (int) n);
        // The spectral peak (Hann-windowed, after the shifter's window has filled), found to 0.1 Hz
        const double expect = tone * Q::pitchRatio (Q::hydrogen, level, step);
        double measured = 0.0, best = -1.0;
        for (double f = expect * 0.9; f < expect * 1.1; f += 0.1)
        {
            double re = 0.0, im = 0.0;
            const size_t from = 3000, len = n - from;
            for (size_t i = 0; i < len; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos (2.0 * pi * (double) i / (double) (len - 1));
                re += w * x[from + i] * std::cos (2.0 * pi * f * (double) i / sr);
                im += w * x[from + i] * std::sin (2.0 * pi * f * (double) i / sr);
            }
            if (re * re + im * im > best) { best = re * re + im * im; measured = f; }
        }
        CHECK (e.getLevel() == level, "the atom stayed put for the measurement");
        CHECK (std::abs (measured / expect - 1.0) < 0.002, "level " + std::to_string (level) + ": " + std::to_string (measured)
               + " Hz, expected " + std::to_string (expect) + " Hz");
    }

    std::puts ("Falling emits a photon at f ~ the energy released; rising doesn't");
    {
        CHECK (std::abs (Q::photonHz (Q::box, 4, 0) - Q::photonTopHz) < 1.0e-9, "the whole ladder at once gives the top photon");
        CHECK (std::abs (Q::photonHz (Q::oscillator, 2, 1) - Q::photonTopHz / 4.0) < 1.0e-9, "one oscillator step = 1/4 of it");

        const double sr = 48000.0;
        Q e;
        e.setParams (params (Q::box, 0.0f, 2.0f, 0.6f, 1.0f, 0.0f)); e.prepare (sr, 1);   // Mix 0: only the photons are added
        std::vector<float> x (1, 0.0f), unused (1, 0.0f);
        const float dc = 0.5f;   // a steady input excites the atom (photons follow its level)
        int downs = 0, ups = 0, emitted = 0, lastCount = 0;
        float recent = 0.0f;
        for (int n = 0; n < (int) (sr * 120.0); ++n)
        {
            x[0] = dc;
            float* p[2] = { x.data(), unused.data() };
            e.process (p, 1, 1);
            x[0] -= dc;   // what was added on top of the input
            if (e.getJumpCount() != lastCount)
            {
                lastCount = e.getJumpCount();
                (e.getLastJumpTo() < e.getLastJumpFrom() ? downs : ups)++;
                recent = 0.0f;
            }
            recent = std::max (recent, std::abs (x[0]));
            if (n % 96 == 95)   // in each 2 ms slice right after a jump, did a photon sound?
            {
                if (recent > 0.05f && e.getLastJumpTo() < e.getLastJumpFrom()) ++emitted;
                recent = 0.0f;
            }
        }
        CHECK (downs > 20 && ups > 20, "plenty of jumps both ways (" + std::to_string (downs) + " down, " + std::to_string (ups) + " up)");
        CHECK (emitted > 0, "photons were heard after falling jumps");
    }

    std::puts ("Jumps change the pitch at once but never click");
    {
        Q e;
        e.setParams (params (Q::box, 12.0f, 20.0f, 1.0f)); e.prepare (48000.0, 2);
        const size_t total = 48000 * 10;
        std::vector<float> l (total), r (total);
        for (size_t i = 0; i < total; ++i) l[i] = r[i] = 0.5f * (float) std::sin (2.0 * pi * 200.0 * (double) i / 48000.0);
        float* ptr[2] = { l.data(), r.data() };
        e.process (ptr, 2, (int) total);
        float worst = 0.0f;
        for (size_t i = 1; i < total; ++i) worst = std::max ({ worst, std::abs (l[i] - l[i - 1]), std::abs (r[i] - r[i - 1]) });
        CHECK (e.getJumpCount() > 100, "it jumped " + std::to_string (e.getJumpCount()) + " times");
        CHECK (worst < 0.06f, "largest step between samples " + std::to_string (worst) + " (a 200 Hz tone an octave up moves up to 0.026)");
    }

    std::puts ("Silence in gives silence out, photons and all; NaN input is ignored");
    {
        Q e;
        e.setParams (params (Q::hydrogen, 12.0f, 20.0f, 1.0f, 1.0f)); e.prepare (48000.0, 2);
        std::vector<float> l (96000, 0.0f), r (96000, 0.0f);
        float* ptr[2] = { l.data(), r.data() };
        e.process (ptr, 2, (int) l.size());
        bool silent = true;
        for (size_t i = 0; i < l.size(); ++i) silent = silent && l[i] == 0.0f && r[i] == 0.0f;
        CHECK (silent, "output must be exactly zero");

        l.assign (48000, 0.1f); r.assign (48000, 0.1f);
        l[100] = std::nanf (""); r[200] = std::numeric_limits<float>::infinity();
        e.process (ptr, 2, (int) l.size());
        bool finite = true;
        for (size_t i = 3000; i < l.size(); ++i) finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
        CHECK (finite, "a bad input sample must not poison the delay line");
    }

    std::puts ("Finite and bounded at every sample rate, block size and channel count");
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int channels : { 1, 2 })
            for (int block : { 1, 7, 64, 512, 4096 })
            {
                if (block == 1 && rate > 48000.0) continue;
                Q e;
                e.setParams (params (Q::box, 12.0f, 20.0f, 1.0f, 1.0f)); e.prepare (rate, channels);
                const size_t n = (size_t) (rate * 2.0);
                std::vector<float> l (n), r (n);
                std::mt19937 rng (11);
                std::uniform_real_distribution<float> d (-1.0f, 1.0f);
                for (size_t i = 0; i < n; ++i) { l[i] = d (rng); r[i] = d (rng); }
                for (size_t start = 0; start < n; start += (size_t) block)
                {
                    const int len = (int) std::min ((size_t) block, n - start);
                    float* p[2] = { l.data() + start, r.data() + start };
                    e.process (p, channels, len);
                }
                bool finite = true; float pk = 0.0f;
                double sumSq = 0.0;
                for (size_t i = 0; i < n; ++i)
                {
                    finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
                    pk = std::max ({ pk, std::abs (l[i]), channels > 1 ? std::abs (r[i]) : 0.0f });
                    if (i > n / 4) sumSq += (double) l[i] * l[i];
                }
                // full-scale noise through a phase vocoder peaks around 2x (random phases add up);
                // what matters is that it is bounded and its average level matches the input's
                const double levelDb = 10.0 * std::log10 (sumSq / (double) (n - n / 4 - 1) / (1.0 / 3.0));
                CHECK (finite && pk < 3.0f, std::to_string ((int) rate) + " Hz, " + std::to_string (channels) + " ch, block "
                       + std::to_string (block) + ": peak " + std::to_string (pk));
                // shifting white noise up (here by up to an octave) pushes part of it past Nyquist,
                // so up to 3 dB of it is lost by physics; it must never gain level
                CHECK (levelDb > -6.0 && levelDb < 3.0, std::to_string ((int) rate) + " Hz: level " + std::to_string (levelDb) + " dB vs the input");
            }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
