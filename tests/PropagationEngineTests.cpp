// Tests for the Propagation panel (Source/PropagationEngine.h): finite speed of sound,
// a moving source, the Doppler effect, two listening points and air absorption.
// The physics is checked against an independent retarded-time solver written here.

#include "PropagationEngine.h"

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

static PropagationEngine::Params params (float distance, float speed, float travel, float rate, float mix = 1.0f)
{
    PropagationEngine::Params p;
    p.enabled = true; p.distanceM = distance; p.speed = speed; p.travelM = travel; p.rateHz = rate; p.mix = mix;
    return p;
}

static void processAll (PropagationEngine& e, std::vector<float>& l, std::vector<float>& r, int channels, int block)
{
    for (size_t start = 0; start < l.size(); start += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, l.size() - start);
        float* p[2] = { l.data() + start, r.data() + start };
        e.process (p, channels, n);
    }
}

static size_t peakIndex (const std::vector<float>& x)
{
    size_t best = 0;
    for (size_t i = 1; i < x.size(); ++i)
        if (std::abs (x[i]) > std::abs (x[best])) best = i;
    return best;
}

static double rms (const std::vector<float>& x, size_t from)
{
    double s = 0.0;
    for (size_t i = from; i < x.size(); ++i) s += (double) x[i] * x[i];
    return std::sqrt (s / (double) (x.size() - from));
}

// Independent retarded-time solver (bisection, no derivatives): the delay tau at time t for
// a listening point at x = ex, with the source at x = A sin(w (t - tau)), y = D.
static double retardedDelay (double t, double ex, double D, double A, double w, double c)
{
    auto r = [&] (double tau) { const double dx = A * std::sin (w * (t - tau)) - ex; return std::sqrt (D * D + dx * dx); };
    double lo = 0.0, hi = 10.0;   // tau - r(tau)/c is increasing (subsonic source), negative at 0
    for (int k = 0; k < 200; ++k)
    {
        const double mid = 0.5 * (lo + hi);
        (mid - r (mid) / c < 0.0 ? lo : hi) = mid;
    }
    return 0.5 * (lo + hi);
}

int main()
{
    const double sr = 48000.0;

    std::puts ("Off leaves the audio bit-for-bit untouched, and so does On with Mix 0 %");
    {
        for (int pass = 0; pass < 2; ++pass)
        {
            PropagationEngine e;
            auto p = params (3.0f, 100.0f, 50.0f, 0.5f, 0.0f);
            p.enabled = pass == 1;
            e.setParams (p); e.prepare (sr, 2);
            std::vector<float> l (48000), r (48000);
            std::mt19937 rng (1);
            std::uniform_real_distribution<float> d (-1.0f, 1.0f);
            for (size_t i = 0; i < l.size(); ++i) { l[i] = d (rng); r[i] = d (rng); }
            const auto l0 = l, r0 = r;
            processAll (e, l, r, 2, 512);
            CHECK (l == l0 && r == r0, pass == 0 ? "off must not change the audio" : "Mix 0 % must not change the audio");
        }
    }

    std::puts ("A still source is heard exactly Distance / Speed later");
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (auto dc : { std::pair<float, float> { 34.3f, 343.0f }, { 10.0f, 343.0f }, { 50.0f, 1500.0f }, { 5.0f, 40.0f }, { 1.0f, 1500.0f } })
        {
            PropagationEngine e;
            e.setParams (params (dc.first, dc.second, 0.0f, 0.1f)); e.prepare (rate, 1);
            const double expected = (double) dc.first / (double) dc.second * rate;
            std::vector<float> x ((size_t) (expected + rate * 0.1), 0.0f), unused (x.size(), 0.0f);
            x[100] = 1.0f;
            processAll (e, x, unused, 1, 256);
            const double got = (double) peakIndex (x) - 100.0;
            CHECK (std::abs (got - expected) <= 1.0, std::to_string (dc.first) + " m at " + std::to_string (dc.second) + " m/s, "
                   + std::to_string ((int) rate) + " Hz: arrived after " + std::to_string (got) + " samples, expected " + std::to_string (expected));
        }

    std::puts ("Twice the speed of sound gives half the delay");
    {
        double delays[2] {};
        for (int k = 0; k < 2; ++k)
        {
            PropagationEngine e;
            e.setParams (params (40.0f, k == 0 ? 200.0f : 400.0f, 0.0f, 0.1f)); e.prepare (sr, 1);
            std::vector<float> x (20000, 0.0f), unused (x.size(), 0.0f);
            x[0] = 1.0f;
            processAll (e, x, unused, 1, 512);
            delays[k] = (double) peakIndex (x);
        }
        CHECK (std::abs (delays[0] - 2.0 * delays[1]) <= 2.0, "200 m/s: " + std::to_string (delays[0]) + ", 400 m/s: " + std::to_string (delays[1]));
    }

    std::puts ("Level falls as 1/r: two ears 1 m either side of a source 1 m away hear it 3 dB down");
    {
        PropagationEngine e;
        e.setParams (params (1.0f, 343.0f, 0.0f, 0.1f)); e.prepare (sr, 2);
        std::vector<float> l (48000), r (48000);
        for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = (float) std::sin (2.0 * pi * 100.0 * (double) i / sr);
        processAll (e, l, r, 2, 512);
        const double expect = 1.0 / std::sqrt (2.0);   // closest approach 1 m, each ear sqrt(2) m away
        const double got = rms (l, 4800) * std::sqrt (2.0);
        CHECK (std::abs (got - expect) < 0.01, "level " + std::to_string (got) + ", expected " + std::to_string (expect));
        CHECK (std::abs (rms (l, 4800) - rms (r, 4800)) < 1.0e-4, "a centred source is equally loud in both ears");
    }

    std::puts ("The delays match an independent retarded-time solver, for both ears, while the source moves");
    for (auto setup : { std::array<float, 4> { 5.0f, 60.0f, 0.5f, 343.0f }, { 20.0f, 100.0f, 0.2f, 343.0f },
                        { 2.0f, 30.0f, 1.0f, 100.0f }, { 50.0f, 10.0f, 0.05f, 1500.0f } })
    {
        const float D = setup[0], A = setup[1], f = setup[2], c = setup[3];
        PropagationEngine e;
        e.setParams (params (D, c, A, f)); e.prepare (sr, 2);
        // the engine may lower the rate so the source stays below half the speed of sound
        const double w = 2.0 * pi * std::min ((double) f, 0.5 * c / (2.0 * pi * A));
        std::vector<float> l (1, 0.0f), r (1, 0.0f);
        double worst = 0.0;
        for (int n = 0; n < (int) (sr * 6.0); ++n)
        {
            float* p[2] = { l.data(), r.data() };
            e.process (p, 2, 1);
            if (n % 997 == 0 && n > 0)
                for (int ear = 0; ear < 2; ++ear)
                {
                    const double expect = retardedDelay ((double) n / sr, (ear == 0 ? -1.0 : 1.0), D, A, w, c) * sr;
                    worst = std::max (worst, std::abs (e.getReadDelaySamples (ear) - expect));
                }
        }
        CHECK (worst < 0.05, "D " + std::to_string (D) + " m, travel " + std::to_string (A) + " m: worst error "
               + std::to_string (worst) + " samples");
    }

    std::puts ("The map shows where the source is now and where the sound each ear hears left it");
    {
        const double D = 5.0, A = 60.0, f = 0.3, c = 120.0;
        PropagationEngine e;
        e.setParams (params ((float) D, (float) c, (float) A, (float) f)); e.prepare (sr, 2);
        const double w = 2.0 * pi * std::min (f, 0.5 * c / (2.0 * pi * A));
        std::vector<float> l (1, 0.0f), r (1, 0.0f);
        double worstNow = 0.0, worstHeard = 0.0;
        for (int n = 0; n < (int) (sr * 4.0); ++n)
        {
            float* p[2] = { l.data(), r.data() };
            e.process (p, 2, 1);
            if (n % 1999 == 0 && n > 0)
            {
                const double t = (double) n / sr;
                // the engine advances its clock after each sample
                worstNow = std::max (worstNow, std::abs (e.getSourceX() - A * std::sin (w * (t + 1.0 / sr))));
                for (int ear = 0; ear < 2; ++ear)
                {
                    const double tau = retardedDelay (t, ear == 0 ? -1.0 : 1.0, D, A, w, c);
                    worstHeard = std::max (worstHeard, std::abs (e.getHeardFromX (ear) - A * std::sin (w * (t + 1.0 / sr - tau))));
                }
            }
        }
        CHECK (worstNow < 1.0e-6, "source position off by " + std::to_string (worstNow) + " m");
        CHECK (worstHeard < 0.01, "heard-from position off by " + std::to_string (worstHeard) + " m");
    }

    std::puts ("Doppler: an approaching source sounds higher and a receding one lower, by exactly f / (1 + v_r / c)");
    {
        const double D = 3.0, A = 80.0, f = 0.2, c = 343.0, tone = 1000.0;
        PropagationEngine e;
        e.setParams (params ((float) D, (float) c, (float) A, (float) f)); e.prepare (sr, 1);
        const double w = 2.0 * pi * std::min (f, 0.5 * c / (2.0 * pi * A));
        const size_t total = (size_t) (sr * 6.0);
        std::vector<float> x (total), unused (total, 0.0f);
        for (size_t i = 0; i < total; ++i) x[i] = (float) std::sin (2.0 * pi * tone * (double) i / sr);
        processAll (e, x, unused, 1, 64);

        // Measure the pitch in short windows by timing zero crossings; compare with the theory
        int approaching = 0, receding = 0;
        double worst = 0.0;
        for (size_t centre = (size_t) sr; centre + 2048 < total; centre += 4800)
        {
            std::vector<double> crossings;
            for (size_t i = centre - 1024; i < centre + 1024; ++i)
                if (x[i - 1] < 0.0f && x[i] >= 0.0f)
                    crossings.push_back ((double) (i - 1) + (double) x[i - 1] / (double) (x[i - 1] - x[i]));
            if (crossings.size() < 4) continue;
            const double measured = (double) (crossings.size() - 1) / (crossings.back() - crossings.front()) * sr;
            const double t = 0.5 * (crossings.front() + crossings.back()) / sr, h = 1.0e-3;
            const double ratio = 1.0 - (retardedDelay (t + h, 0.0, D, A, w, c) - retardedDelay (t - h, 0.0, D, A, w, c)) / (2.0 * h);
            worst = std::max (worst, std::abs (measured / (tone * ratio) - 1.0));
            approaching += ratio > 1.05 && measured > tone * 1.04;
            receding += ratio < 0.95 && measured < tone * 0.96;
        }
        CHECK (worst < 0.005, "pitch differs from f / (1 + v_r / c) by up to " + std::to_string (worst * 100.0) + " %");
        CHECK (approaching > 0 && receding > 0, "heard both the rising and the falling pitch");
    }

    std::puts ("The source never goes faster than half the speed of sound, and playback stays within 0.5x .. 2x");
    {
        CHECK (std::abs (PropagationEngine::effectiveRateHz (1.0, 100.0, 343.0) - 0.5 * 343.0 / (2.0 * pi * 100.0)) < 1.0e-12, "rate limit");
        CHECK (PropagationEngine::effectiveRateHz (0.1, 10.0, 343.0) == 0.1, "slow sources keep their rate");

        PropagationEngine e;
        e.setParams (params (1.0f, 40.0f, 100.0f, 1.0f)); e.prepare (sr, 2);
        std::vector<float> l (1, 0.0f), r (1, 0.0f);
        std::mt19937 rng (5);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        double prev[2] = { e.getReadDelaySamples (0), e.getReadDelaySamples (1) };
        double lo = 1.0, hi = 1.0;
        for (int n = 0; n < (int) (sr * 20.0); ++n)
        {
            if (n % 24000 == 0)   // jump the knobs around to the extremes
                e.setParams (params (u (rng) < 0.5f ? 1.0f : 100.0f, u (rng) < 0.5f ? 40.0f : 1500.0f, u (rng) * 100.0f, u (rng)));
            float* p[2] = { l.data(), r.data() };
            e.process (p, 2, 1);
            for (int ear = 0; ear < 2; ++ear)
            {
                const double d = e.getReadDelaySamples (ear);
                if (n > 0)
                {
                    lo = std::min (lo, 1.0 - (d - prev[ear]));
                    hi = std::max (hi, 1.0 - (d - prev[ear]));
                }
                prev[ear] = d;
            }
        }
        CHECK (lo >= 0.5 - 1.0e-9 && hi <= 2.0 + 1.0e-9, "playback speed ranged " + std::to_string (lo) + " .. " + std::to_string (hi));
    }

    std::puts ("Air absorption: a far source loses its highs");
    {
        double level[2] {};
        for (int k = 0; k < 2; ++k)
        {
            PropagationEngine e;
            e.setParams (params (k == 0 ? 2.0f : 100.0f, 1500.0f, 0.0f, 0.1f)); e.prepare (sr, 1);
            std::vector<float> x (48000), unused (x.size(), 0.0f);
            for (size_t i = 0; i < x.size(); ++i) x[i] = (float) std::sin (2.0 * pi * 8000.0 * (double) i / sr);
            processAll (e, x, unused, 1, 512);
            level[k] = rms (x, 12000);
        }
        CHECK (level[1] < 0.5 * level[0], "8 kHz at 100 m is " + std::to_string (level[1] / level[0]) + " of its level at 2 m");
        CHECK (level[0] > 0.9 * std::sqrt (0.5), "a near source keeps its highs (" + std::to_string (level[0] / std::sqrt (0.5)) + ")");
    }

    std::puts ("Knob moves bend the pitch but never click");
    {
        PropagationEngine e;
        e.setParams (params (10.0f, 343.0f, 20.0f, 0.1f, 1.0f)); e.prepare (sr, 2);
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        const size_t total = (size_t) (sr * 20.0);
        std::vector<float> l (total), r (total);
        for (size_t i = 0; i < total; ++i) l[i] = r[i] = 0.5f * (float) std::sin (2.0 * pi * 200.0 * (double) i / sr);
        float worst = 0.0f;
        for (size_t start = 0; start < total; start += 4800)
        {
            auto p = params (1.0f + 99.0f * u (rng), 40.0f + 1460.0f * u (rng), 100.0f * u (rng), u (rng), u (rng));
            p.enabled = u (rng) < 0.8f;
            e.setParams (p);
            float* ptr[2] = { l.data() + start, r.data() + start };
            e.process (ptr, 2, 4800);
        }
        for (size_t i = 1; i < total; ++i)
            worst = std::max ({ worst, std::abs (l[i] - l[i - 1]), std::abs (r[i] - r[i - 1]) });
        // a 200 Hz tone at 0.5 moves at most 0.013 per sample; at 2x pitch 0.026
        CHECK (worst < 0.06f, "largest step between samples " + std::to_string (worst));
    }

    std::puts ("Silence in gives silence out; NaN input is ignored");
    {
        PropagationEngine e;
        e.setParams (params (5.0f, 100.0f, 50.0f, 0.5f)); e.prepare (sr, 2);
        std::vector<float> l (96000, 0.0f), r (96000, 0.0f);
        processAll (e, l, r, 2, 512);
        bool silent = true;
        for (size_t i = 0; i < l.size(); ++i) silent = silent && l[i] == 0.0f && r[i] == 0.0f;
        CHECK (silent, "output must be exactly zero");

        l.assign (48000, 0.1f); r.assign (48000, 0.1f);
        l[1000] = std::nanf (""); r[2000] = std::numeric_limits<float>::infinity();
        processAll (e, l, r, 2, 512);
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
                PropagationEngine e;
                e.setParams (params (1.0f, 40.0f, 100.0f, 1.0f, 1.0f)); e.prepare (rate, channels);
                const size_t n = (size_t) (rate * 2.0);
                std::vector<float> l (n), r (n);
                std::mt19937 rng (11);
                std::uniform_real_distribution<float> d (-1.0f, 1.0f);
                for (size_t i = 0; i < n; ++i) { l[i] = d (rng); r[i] = d (rng); }
                processAll (e, l, r, channels, block);
                bool finite = true; float pk = 0.0f;
                for (size_t i = 0; i < n; ++i)
                {
                    finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
                    pk = std::max ({ pk, std::abs (l[i]), channels > 1 ? std::abs (r[i]) : 0.0f });
                }
                CHECK (finite && pk < 1.5f, std::to_string ((int) rate) + " Hz, " + std::to_string (channels) + " ch, block "
                       + std::to_string (block) + ": peak " + std::to_string (pk));
            }

    std::puts ("Loading a preset jumps straight to the new distance");
    {
        PropagationEngine e;
        e.setParams (params (1.0f, 343.0f, 0.0f, 0.1f)); e.prepare (sr, 1);
        std::vector<float> x (4800, 0.0f), unused (x.size(), 0.0f);
        processAll (e, x, unused, 1, 480);
        e.setParams (params (68.6f, 343.0f, 0.0f, 0.1f));
        e.snapToTarget();
        processAll (e, x, unused, 1, 480);
        CHECK (std::abs (e.getReadDelaySamples (0) - 0.2 * sr) < 1.0, "delay after snap " + std::to_string (e.getReadDelaySamples (0)));
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
