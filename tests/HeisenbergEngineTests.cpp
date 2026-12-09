// Tests for the Heisenberg panel (Source/HeisenbergEngine.h): the uncertainty product is the
// same at every Focus, the grains sit exactly at the Gabor limit, their measured scatter in
// time and pitch matches the set uncertainties, Density is the overlap, and the usual audio checks.

#include "HeisenbergEngine.h"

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
using H = HeisenbergEngine;

static H::Params params (float focus, float planck, float density, float spread = 0.7f, float mix = 1.0f)
{
    H::Params p; p.enabled = true; p.focus = focus; p.planck = planck; p.density = density; p.spread = spread; p.mix = mix;
    return p;
}

int main()
{
    std::puts ("dt x dv is the same at every Focus: Planck x hbar/2");
    for (double planck : { 1.0, 5.0, 30.0 })
    {
        double worst = 0.0, lastT = 0.0, lastV = 1.0e9;
        bool monotonic = true;
        for (double focus = 0.0; focus <= 1.0001; focus += 0.05)
        {
            const double t = H::timeSpread (focus, planck), v = H::speedSpread (focus, planck);
            worst = std::max (worst, std::abs (t * v / (planck * H::hbarHalf) - 1.0));
            monotonic = monotonic && t >= lastT && v <= lastV;
            lastT = t; lastV = v;
        }
        CHECK (worst < 1.0e-12, "Planck " + std::to_string (planck) + ": product off by " + std::to_string (worst));
        CHECK (monotonic, "towards Pitch, dt only grows and dv only shrinks");
        CHECK (H::speedSpread (0.0, planck) <= H::maxSpeedSpread + 1.0e-12 && H::timeSpread (1.0, planck) <= H::maxTimeSeconds + 1.0e-12, "limits hold");
    }

    std::puts ("Each grain is a minimum-uncertainty wave packet: sigma_t x sigma_f = 1/(4 pi), the Gabor limit");
    for (double sigma : { 8.0, 40.0, 200.0 })
    {
        const int n = 4096;
        std::vector<double> e ((size_t) n);
        for (int i = 0; i < n; ++i) e[(size_t) i] = H::envelope (i - n / 2, sigma);
        // spread in time of |e|^2
        double m0 = 0.0, m2 = 0.0;
        for (int i = 0; i < n; ++i) { const double w = e[(size_t) i] * e[(size_t) i]; m0 += w; m2 += w * (i - n / 2) * (i - n / 2); }
        const double st = std::sqrt (m2 / m0);
        // spread in frequency of |DFT|^2 (cycles per sample), by a direct transform
        double f0 = 0.0, f2 = 0.0;
        for (int k = -n / 2; k < n / 2; ++k)
        {
            double re = 0.0, im = 0.0;
            for (int i = 0; i < n; ++i) { re += e[(size_t) i] * std::cos (2.0 * pi * k * i / n); im -= e[(size_t) i] * std::sin (2.0 * pi * k * i / n); }
            const double p = re * re + im * im, f = (double) k / n;
            f0 += p; f2 += p * f * f;
        }
        const double sf = std::sqrt (f2 / f0);
        CHECK (std::abs (st * sf * 4.0 * pi - 1.0) < 0.01, "sigma " + std::to_string (sigma) + ": product is "
               + std::to_string (st * sf * 4.0 * pi) + " x 1/(4 pi)");
    }

    std::puts ("The grains' measured scatter in time and pitch is dt and dv");
    for (float focus : { 0.3f, 0.5f, 0.8f })
    {
        const float planck = 5.0f;
        H e;
        e.setParams (params (focus, planck, 8.0f)); e.prepare (48000.0, 1);
        std::vector<float> x (1, 0.0f), unused (1, 0.0f);
        double sumT = 0.0, sumT2 = 0.0, sumV = 0.0, sumV2 = 0.0;
        int count = 0, last = 0;
        for (int n = 0; n < 48000 * 120 && count < 20000; ++n)
        {
            float* p[2] = { x.data(), unused.data() };
            e.process (p, 1, 1);
            if (e.getEmitted() != last)
            {
                last = e.getEmitted();
                const double t = e.getLastTimeOffset(), v = e.getLastSpeed() - 1.0;
                sumT += t; sumT2 += t * t; sumV += v; sumV2 += v * v; ++count;
            }
        }
        const double sdT = std::sqrt (sumT2 / count - std::pow (sumT / count, 2.0)), sdV = std::sqrt (sumV2 / count - std::pow (sumV / count, 2.0));
        const double dt = H::timeSpread (focus, planck), dv = H::speedSpread (focus, planck);
        CHECK (count >= 2000, "enough grains (" + std::to_string (count) + ")");
        CHECK (std::abs (sdT / dt - 1.0) < 0.05, "focus " + std::to_string (focus) + ": time scatter " + std::to_string (sdT / dt) + " x dt");
        CHECK (std::abs (sdV / dv - 1.0) < 0.05, "focus " + std::to_string (focus) + ": pitch scatter " + std::to_string (sdV / dv) + " x dv");
        CHECK (std::abs (sdT * sdV / (planck * H::hbarHalf) - 1.0) < 0.1, "and their product is Planck x hbar/2");
    }

    std::puts ("Density is how many grains overlap at once");
    for (float density : { 2.0f, 6.0f, 12.0f })
    {
        H e;
        e.setParams (params (0.6f, 5.0f, density)); e.prepare (48000.0, 1);
        std::vector<float> x (1, 0.0f), unused (1, 0.0f);
        double sum = 0.0;
        const int n = 48000 * 30;
        for (int i = 0; i < n; ++i)
        {
            float* p[2] = { x.data(), unused.data() };
            e.process (p, 1, 1);
            sum += e.getActiveGrains();
        }
        // a grain lasts 6 sigma but carries sqrt(2 pi) sigma of envelope: active = density x 6 / sqrt(2 pi)
        const double expected = density * 6.0 / 2.5066282746;
        CHECK (std::abs (sum / n / expected - 1.0) < 0.08, "density " + std::to_string (density) + ": " + std::to_string (sum / n)
               + " grains active on average, expected " + std::to_string (expected));
    }

    std::puts ("Off, and On with Mix 0 %, leave the audio bit-for-bit untouched");
    for (int pass = 0; pass < 2; ++pass)
    {
        H e;
        auto p = params (0.0f, 30.0f, 16.0f, 1.0f, 0.0f);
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

    std::puts ("Knob moves never click (every grain fades in and out)");
    {
        H e;
        e.setParams (params (0.5f, 5.0f, 4.0f)); e.prepare (48000.0, 2);
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        const size_t total = 48000 * 10;
        std::vector<float> l (total), r (total);
        for (size_t i = 0; i < total; ++i) l[i] = r[i] = 0.3f * (float) std::sin (2.0 * pi * 220.0 * (double) i / 48000.0);
        for (size_t start = 0; start < total; start += 4800)
        {
            auto p = params (u (rng), 1.0f + 29.0f * u (rng), 1.0f + 15.0f * u (rng), u (rng), u (rng));
            p.enabled = u (rng) < 0.8f;
            e.setParams (p);
            float* ptr[2] = { l.data() + start, r.data() + start };
            e.process (ptr, 2, 4800);
        }
        float worst = 0.0f;
        for (size_t i = 1; i < total; ++i) worst = std::max ({ worst, std::abs (l[i] - l[i - 1]), std::abs (r[i] - r[i - 1]) });
        // the shortest grains (sigma ~ 7 samples) themselves change fast; anything near 0.5 would be a click
        CHECK (worst < 0.3f, "largest step between samples " + std::to_string (worst));
    }

    std::puts ("Silence in gives silence out; NaN input is ignored");
    {
        H e;
        e.setParams (params (0.2f, 30.0f, 16.0f)); e.prepare (48000.0, 2);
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
        for (size_t i = 300; i < l.size(); ++i) finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
        CHECK (finite, "a bad input sample must not poison the grains");
    }

    std::puts ("Finite, bounded and at about the input's level at every sample rate, block size and channel count");
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int channels : { 1, 2 })
            for (int block : { 1, 7, 64, 512, 4096 })
            {
                if (block == 1 && rate > 48000.0) continue;
                for (float focus : { 0.0f, 1.0f })
                {
                    H e;
                    e.setParams (params (focus, 30.0f, 16.0f, 1.0f)); e.prepare (rate, channels);
                    const size_t n = (size_t) (rate * 3.0);
                    std::vector<float> l (n), r (n);
                    std::mt19937 rng (11);
                    std::normal_distribution<float> d (0.0f, 0.2f);
                    for (size_t i = 0; i < n; ++i) { l[i] = d (rng); r[i] = d (rng); }
                    for (size_t start = 0; start < n; start += (size_t) block)
                    {
                        const int len = (int) std::min ((size_t) block, n - start);
                        float* p[2] = { l.data() + start, r.data() + start };
                        e.process (p, channels, len);
                    }
                    bool finite = true; float pk = 0.0f; double sum = 0.0;
                    for (size_t i = 0; i < n; ++i)
                    {
                        finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
                        pk = std::max ({ pk, std::abs (l[i]), channels > 1 ? std::abs (r[i]) : 0.0f });
                        if (i > n / 2) sum += (double) l[i] * l[i];
                    }
                    const double levelDb = 10.0 * std::log10 (sum / (double) (n - n / 2 - 1) / 0.04);
                    const std::string tag = std::to_string ((int) rate) + " Hz, " + std::to_string (channels) + " ch, block "
                                          + std::to_string (block) + ", focus " + std::to_string (focus);
                    CHECK (finite && pk < 4.0f, tag + ": peak " + std::to_string (pk));
                    CHECK (std::abs (levelDb) < 6.0, tag + ": level " + std::to_string (levelDb) + " dB");
                }
            }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
