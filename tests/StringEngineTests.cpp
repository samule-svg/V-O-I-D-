// Tests for the String Theory panel (Source/StringEngine.h): the closed-string spectrum on a
// circle, level matching, T-duality (radius R sounds exactly like 1/R), the extra massless states
// at the self-dual radius, the notes actually ringing, and the usual audio safety checks.

#include "StringEngine.h"

#include <algorithm>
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
using S = StringEngine;

static S::Params params (float tension, float radius, int dims, float decay, float mix = 1.0f)
{
    S::Params p; p.enabled = true; p.tensionHz = tension; p.radius = radius; p.dimensions = dims; p.decay = decay; p.mix = mix;
    return p;
}

static std::vector<float> render (float radius, int dims)
{
    S e;
    e.setParams (params (110.0f, radius, dims, 0.8f)); e.prepare (48000.0, 2);
    std::vector<float> l (48000 * 2), r (l.size());
    std::mt19937 rng (5);
    std::uniform_real_distribution<float> d (-0.5f, 0.5f);
    for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = d (rng);
    float* p[2] = { l.data(), r.data() };
    e.process (p, 2, (int) l.size());
    l.insert (l.end(), r.begin(), r.end());
    return l;
}

int main()
{
    std::puts ("Every state obeys level matching (N - N~ = n.w); counted independently for one dimension");
    {
        // Brute force for d = 1: n, w in -2..2, N, N~ in 0..3
        long long brute = 0;
        for (int n = -2; n <= 2; ++n)
            for (int w = -2; w <= 2; ++w)
                for (int N = 0; N <= S::maxLevel; ++N)
                    for (int Nt = 0; Nt <= S::maxLevel; ++Nt)
                        if (N - Nt == n * w && n * n <= S::maxCharge && w * w <= S::maxCharge)
                            ++brute;
        long long table = 0;
        for (const auto& f : S::families (1)) table += f.count;
        CHECK (brute == table, "families hold " + std::to_string (table) + " states, brute force finds " + std::to_string (brute));
    }

    std::puts ("The mass formula: M^2 = n^2/R^2 + w^2 R^2 + 2(N + N~ - 2)");
    {
        const S::Family f { 1, 4, 3, 1 };
        CHECK (std::abs (S::massSquared (f, 0.5) - (1.0 / 0.25 + 4.0 * 0.25 + 2.0)) < 1.0e-12, "a worked example");
        // the ground state is the tachyon (M^2 = -4) and makes no sound
        const S::Family tachyon { 0, 0, 0, 1 };
        CHECK (S::massSquared (tachyon, 1.3) < 0.0, "the tachyon has negative mass squared");
    }

    std::puts ("T-duality: radius R and radius 1/R have exactly the same spectrum, in every dimension count");
    for (int d = 1; d <= S::maxDimensions; ++d)
        for (double R : { 0.3, 0.5, 0.8, 1.7 })
        {
            const auto a = S::spectrum (100.0, R, d), b = S::spectrum (100.0, 1.0 / R, d);
            bool same = a.size() == b.size();
            for (size_t i = 0; same && i < a.size(); ++i)
                same = std::abs (a[i].hz - b[i].hz) < 1.0e-6 && a[i].states == b[i].states;
            CHECK (same, "d = " + std::to_string (d) + ", R = " + std::to_string (R) + " vs 1/R");
        }

    std::puts ("... and they sound identical, sample for sample");
    for (float R : { 0.4f, 0.625f })
    {
        const auto a = render (R, 2), b = render (1.0f / R, 2);
        float worst = 0.0f;
        for (size_t i = 0; i < a.size(); ++i) worst = std::max (worst, std::abs (a[i] - b[i]));
        CHECK (worst < 1.0e-5f, "R = " + std::to_string (R) + " vs " + std::to_string (1.0f / R) + ": largest difference " + std::to_string (worst));
    }

    std::puts ("At the self-dual radius R = 1, extra states become massless");
    for (int d = 1; d <= 3; ++d)
    {
        const int atOne = S::masslessStates (1.0, d), away = S::masslessStates (1.3, d);
        CHECK (atOne > away, "d = " + std::to_string (d) + ": " + std::to_string (atOne) + " massless at R = 1, " + std::to_string (away) + " at R = 1.3");
    }
    // On one circle: n = w = +-1 with N or N~ = 1 (four states), and n = +-2 or w = +-2 with no
    // oscillation (four more): together the SU(2) x SU(2) enhanced symmetry
    CHECK (S::masslessStates (1.0, 1) - S::masslessStates (1.3, 1) == 8, "on one circle: 8 extra massless states ("
           + std::to_string (S::masslessStates (1.0, 1) - S::masslessStates (1.3, 1)) + ")");

    std::puts ("More extra dimensions, a denser spectrum");
    {
        auto notesBelow = [] (int d) { int c = 0; for (auto& n : S::spectrum (100.0, 0.7, d)) c += n.hz < 400.0; return c; };
        CHECK (notesBelow (6) > notesBelow (1), std::to_string (notesBelow (1)) + " notes below 4 x Tension with 1 dimension, "
               + std::to_string (notesBelow (6)) + " with 6");
    }

    std::puts ("Off, and On with Mix 0 %, leave the audio bit-for-bit untouched");
    for (int pass = 0; pass < 2; ++pass)
    {
        S e;
        auto p = params (500.0f, 0.3f, 6, 5.0f, 0.0f);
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

    std::puts ("Struck with a click, the string rings at its predicted notes");
    {
        const double sr = 48000.0;
        S e;
        e.setParams (params (150.0f, 0.7f, 1, 1.0f)); e.prepare (sr, 1);
        const size_t n = 1 << 17;
        std::vector<float> x (n, 0.0f), unused (n, 0.0f);
        x[0] = 1.0f;
        float* p[2] = { x.data(), unused.data() };
        e.process (p, 1, (int) n);
        auto power = [&] (double f)
        {
            const double w = 2.0 * pi * f / sr, c = 2.0 * std::cos (w);
            double s1 = 0.0, s2 = 0.0;
            for (size_t i = 0; i < n; ++i) { const double s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
            return s1 * s1 + s2 * s2 - c * s1 * s2;
        };
        const auto notes = S::spectrum (150.0, 0.7, 1);
        double weakest = 1.0e300, between = 0.0;
        for (size_t i = 0; i < 8 && i < notes.size(); ++i) weakest = std::min (weakest, power (notes[i].hz));
        for (size_t i = 0; i + 1 < 8 && i + 1 < notes.size(); ++i)
            if (notes[i + 1].hz / notes[i].hz > 1.1)
                between = std::max (between, power (std::sqrt (notes[i].hz * notes[i + 1].hz)));
        CHECK (weakest > 30.0 * between, "the 8 lightest notes ring at least 15 dB above the gaps between them ("
               + std::to_string (10.0 * std::log10 (weakest / between)) + " dB)");
    }

    std::puts ("Sweeping Radius and the other knobs never clicks; silence in, silence out; NaN ignored");
    {
        S e;
        e.setParams (params (110.0f, 0.7f, 1, 1.0f)); e.prepare (48000.0, 2);
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        const size_t total = 48000 * 10;
        std::vector<float> l (total), r (total);
        for (size_t i = 0; i < total; ++i) l[i] = r[i] = 0.3f * (float) std::sin (2.0 * pi * 220.0 * (double) i / 48000.0);
        for (size_t start = 0; start < total; start += 4800)
        {
            auto p = params (20.0f + 980.0f * u (rng), 0.25f + 3.75f * u (rng), 1 + (int) (6.0f * u (rng)), 0.05f + 4.95f * u (rng), u (rng));
            p.enabled = u (rng) < 0.8f;
            e.setParams (p);
            float* ptr[2] = { l.data() + start, r.data() + start };
            e.process (ptr, 2, 4800);
        }
        float worst = 0.0f;
        bool finite = true;
        for (size_t i = 1; i < total; ++i)
        {
            worst = std::max ({ worst, std::abs (l[i] - l[i - 1]), std::abs (r[i] - r[i - 1]) });
            finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
        }
        CHECK (finite, "finite under random knob moves");
        CHECK (worst < 0.35f, "largest step between samples " + std::to_string (worst));

        S s;
        s.setParams (params (110.0f, 1.0f, 6, 5.0f)); s.prepare (48000.0, 2);
        std::vector<float> z (48000, 0.0f), z2 (48000, 0.0f);
        float* zp[2] = { z.data(), z2.data() };
        s.process (zp, 2, (int) z.size());
        bool silent = true;
        for (size_t i = 0; i < z.size(); ++i) silent = silent && z[i] == 0.0f && z2[i] == 0.0f;
        CHECK (silent, "silence in, silence out");

        z.assign (48000, 0.1f); z2.assign (48000, 0.1f);
        z[100] = std::nanf (""); z2[200] = std::numeric_limits<float>::infinity();
        s.process (zp, 2, (int) z.size());
        bool ok = true;
        for (size_t i = 300; i < z.size(); ++i) ok = ok && std::isfinite (z[i]) && std::isfinite (z2[i]);
        CHECK (ok, "a bad input sample must not poison the string");
    }

    std::puts ("Finite and bounded at every sample rate, block size and channel count, even on a note");
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int channels : { 1, 2 })
            for (int block : { 1, 7, 64, 512, 4096 })
            {
                if (block == 1 && rate > 48000.0) continue;
                S e;
                e.setParams (params (1000.0f, 1.0f, 6, 5.0f)); e.prepare (rate, channels);
                const size_t n = (size_t) (rate * 2.0);
                std::vector<float> l (n), r (n);
                const double f = S::spectrum (1000.0, 1.0, 6).front().hz;   // a full-scale sine right on the lowest note
                for (size_t i = 0; i < n; ++i) l[i] = r[i] = (float) std::sin (2.0 * pi * f * (double) i / rate);
                for (size_t start = 0; start < n; start += (size_t) block)
                {
                    const int len = (int) std::min ((size_t) block, n - start);
                    float* p[2] = { l.data() + start, r.data() + start };
                    e.process (p, channels, len);
                }
                bool finite = true; float pk = 0.0f;
                for (size_t i = 0; i < n; ++i)
                {
                    finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
                    pk = std::max ({ pk, std::abs (l[i]), channels > 1 ? std::abs (r[i]) : 0.0f });
                }
                CHECK (finite && pk < 2.2f, std::to_string ((int) rate) + " Hz, " + std::to_string (channels) + " ch, block "
                       + std::to_string (block) + ": peak " + std::to_string (pk));
            }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
