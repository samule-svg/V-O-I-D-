// Tests for the Shapiro panel (Source/ShapiroEngine.h): gravitational time delay and
// point-mass lensing. The lens maths is checked against textbook identities, and the
// engine against the delays and image brightnesses the maths predicts.

#include "ShapiroEngine.h"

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

static ShapiroEngine::Params params (float mass, float impact, float rate, float lens, float mix = 1.0f)
{
    ShapiroEngine::Params p;
    p.enabled = true; p.massSolar = mass; p.impact = impact; p.rateHz = rate; p.lens = lens; p.mix = mix;
    return p;
}

static void processAll (ShapiroEngine& e, std::vector<float>& l, std::vector<float>& r, int channels, int block)
{
    for (size_t start = 0; start < l.size(); start += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, l.size() - start);
        float* p[2] = { l.data() + start, r.data() + start };
        e.process (p, channels, n);
    }
}

int main()
{
    const double sr = 48000.0;
    using E = ShapiroEngine;

    std::puts ("The image positions solve the lens equation  theta^2 - u theta - 1 = 0");
    for (double u : { 0.01, 0.1, 0.5, 1.0, 2.0, 3.0, 10.0 })
        for (double theta : { E::imagePlus (u), E::imageMinus (u) })
            CHECK (std::abs (theta * theta - u * theta - 1.0) < 1.0e-12, "u = " + std::to_string (u));

    std::puts ("Magnifications: the two images differ by exactly 1, and total (u^2+2)/(u sqrt(u^2+4))");
    for (double u : { 0.3, 1.0, 2.0, 3.0 })
    {
        const auto img = E::lens (u);
        const double ue = std::sqrt (u * u + E::sourceSize * E::sourceSize);
        CHECK (std::abs (img.plusGain - img.minusGain - 1.0) < 1.0e-12, "mu+ - mu- = 1 at u = " + std::to_string (u));
        const double total = (ue * ue + 2.0) / (ue * std::sqrt (ue * ue + 4.0));
        CHECK (std::abs (img.plusGain + img.minusGain - total) < 1.0e-12, "total magnification at u = " + std::to_string (u));
    }
    CHECK (std::abs ((1.0 * 1.0 + 2.0) / (1.0 * std::sqrt (5.0)) - 1.3416) < 1.0e-4, "the textbook 1.34 at one Einstein radius");

    std::puts ("The faint image arrives later by  u sqrt(u^2+4)/2 + ln((sqrt(u^2+4)+u)/(sqrt(u^2+4)-u))");
    for (double u : { 0.2, 0.5, 1.0, 2.0, 2.9 })
    {
        const auto img = E::lens (u);
        const double ue = std::sqrt (u * u + E::sourceSize * E::sourceSize), s = std::sqrt (ue * ue + 4.0);
        const double expect = 0.5 * ue * s + std::log ((s + ue) / (s - ue));
        CHECK (std::abs ((img.minusDelay - img.plusDelay) - expect) < 1.0e-9, "u = " + std::to_string (u));
        CHECK (img.plusDelay > 0.0, "delays are positive at u = " + std::to_string (u));
    }

    std::puts ("One solar mass gives 4GM/c^3 = 19.7 microseconds");
    {
        const double G = 6.67430e-11, M = 1.98847e30, c = 299792458.0;
        const double T = 4.0 * G * M / (c * c * c);
        CHECK (std::abs (E::delayScaleSeconds (1.0) / T - 1.0) < 1.0e-3, "T = " + std::to_string (T * 1.0e6) + " us");
    }

    std::puts ("A closer pass means a longer delay (the Shapiro effect)");
    {
        double previous = 1.0e9;
        for (double u = 0.0; u <= 3.0; u += 0.05)
        {
            const double d = E::lens (u).plusDelay;
            CHECK (d < previous, "delay must fall as the miss distance grows (u = " + std::to_string (u) + ")");
            previous = d;
        }
    }

    std::puts ("Off leaves the audio bit-for-bit untouched, and so does On with Mix 0 %");
    for (int pass = 0; pass < 2; ++pass)
    {
        E e;
        auto p = params (3000.0f, 0.1f, 1.5f, 1.0f, 0.0f);
        p.enabled = pass == 1;
        e.setParams (p); e.prepare (sr, 2);
        std::vector<float> l (48000), r (48000);
        std::mt19937 rng (1);
        std::uniform_real_distribution<float> d (-1.0f, 1.0f);
        for (size_t i = 0; i < l.size(); ++i) { l[i] = d (rng); r[i] = d (rng); }
        const auto l0 = l, r0 = r;
        processAll (e, l, r, 2, 333);
        CHECK (l == l0 && r == r0, pass == 0 ? "off must not change the audio" : "Mix 0 % must not change the audio");
    }

    std::puts ("A click arrives after exactly the predicted Shapiro delay");
    for (float mass : { 50.0f, 500.0f, 4000.0f })
        for (float impact : { 0.25f, 1.0f, 2.0f })
        {
            E e;
            e.setParams (params (mass, impact, E::minRateHz, 0.0f)); e.prepare (sr, 1);
            // The mass drifts a little while the click is in flight, so solve for the arrival time n:
            // n - 50 = delay(u at time n)
            const double scale = E::delayScaleSeconds ((double) mass) * sr;
            double expect = E::lens ((double) impact).plusDelay * scale;
            for (int k = 0; k < 50; ++k)
            {
                const double drift = E::driftRange * std::sin (2.0 * 3.141592653589793 * E::minRateHz * (50.0 + expect) / sr);
                expect = E::lens (std::sqrt ((double) impact * impact + drift * drift)).plusDelay * scale;
            }
            std::vector<float> x ((size_t) (expect + 2000.0), 0.0f), unused (x.size(), 0.0f);
            x[50] = 1.0f;
            processAll (e, x, unused, 1, 256);
            size_t best = 0;
            for (size_t i = 1; i < x.size(); ++i) if (std::abs (x[i]) > std::abs (x[best])) best = i;
            CHECK (std::abs ((double) best - 50.0 - expect) <= 1.0, std::to_string ((int) mass) + " suns, impact "
                   + std::to_string (impact) + ": " + std::to_string ((double) best - 50.0) + " samples, expected " + std::to_string (expect));
        }

    std::puts ("Near alignment the click splits into two images, as bright as the lens maths says");
    {
        const float mass = 1000.0f, impact = 0.3f;
        E e;
        e.setParams (params (mass, impact, E::minRateHz, 1.0f)); e.prepare (sr, 1);
        const auto img = E::lens ((double) impact);
        const double scale = E::delayScaleSeconds ((double) mass) * sr;
        std::vector<float> x ((size_t) (img.minusDelay * scale + 2000.0), 0.0f), unused (x.size(), 0.0f);
        x[50] = 1.0f;
        processAll (e, x, unused, 1, 512);
        auto around = [&] (double at) { float m = 0.0f; for (int k = -2; k <= 2; ++k) m = std::max (m, std::abs (x[(size_t) (50.0 + at + k)])); return m; };
        const float plus = around (img.plusDelay * scale), minus = around (img.minusDelay * scale);
        const double expect = img.minusGain / img.plusGain;
        CHECK (std::abs ((double) minus / (double) plus - expect) < 0.03 * expect + 0.01,
               "faint/bright = " + std::to_string (minus / plus) + ", expected " + std::to_string (expect));
        CHECK (std::abs ((double) plus + (double) minus - 1.0) < 0.05, "the two images together keep the level");
    }

    std::puts ("Delay is proportional to the mass");
    {
        const double a = E::lens (0.5).plusDelay * E::delayScaleSeconds (100.0), b = E::lens (0.5).plusDelay * E::delayScaleSeconds (400.0);
        CHECK (std::abs (b / a - 4.0) < 1.0e-12, "4x the mass, 4x the delay");
    }

    std::puts ("Playback speed stays within 0.5x .. 2x, even at the extremes");
    {
        E e;
        e.setParams (params (E::maxMassSolar, 0.0f, E::maxRateHz, 1.0f)); e.prepare (sr, 2);
        std::vector<float> l (1, 0.0f), r (1, 0.0f);
        std::mt19937 rng (3);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        double lo = 1.0, hi = 1.0, prev[4] {};
        for (int n = 0; n < (int) (sr * 20.0); ++n)
        {
            if (n % 30000 == 0 && n > 0)
                e.setParams (params (u (rng) < 0.5f ? E::minMassSolar : E::maxMassSolar, u (rng) * E::maxImpact, u (rng) * E::maxRateHz, 1.0f));
            float* p[2] = { l.data(), r.data() };
            e.process (p, 2, 1);
            const double d[4] = { e.getPlusDelaySamples (0), e.getPlusDelaySamples (1), e.getMinusDelaySamples (0), e.getMinusDelaySamples (1) };
            for (int k = 0; k < 4; ++k)
            {
                if (n > 0) { lo = std::min (lo, 1.0 - (d[k] - prev[k])); hi = std::max (hi, 1.0 - (d[k] - prev[k])); }
                prev[k] = d[k];
            }
        }
        CHECK (lo >= 0.5 - 1.0e-9 && hi <= 2.0 + 1.0e-9, "playback speed ranged " + std::to_string (lo) + " .. " + std::to_string (hi));
    }

    std::puts ("The two channels look from slightly different places (parallax)");
    {
        E e;
        e.setParams (params (2000.0f, 0.2f, 0.5f, 0.5f)); e.prepare (sr, 2);
        std::vector<float> l (24000, 0.0f), r (24000, 0.0f);
        processAll (e, l, r, 2, 512);
        CHECK (std::abs (e.getPlusDelaySamples (0) - e.getPlusDelaySamples (1)) > 1.0, "left and right delays differ while the mass drifts");
    }

    std::puts ("Knob moves never click");
    {
        E e;
        e.setParams (params (500.0f, 0.5f, 0.2f, 0.5f)); e.prepare (sr, 2);
        std::mt19937 rng (9);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        const size_t total = (size_t) (sr * 20.0);
        std::vector<float> l (total), r (total);
        for (size_t i = 0; i < total; ++i) l[i] = r[i] = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 200.0 * (double) i / sr);
        for (size_t start = 0; start < total; start += 4800)
        {
            auto p = params (E::minMassSolar + (E::maxMassSolar - E::minMassSolar) * u (rng), E::maxImpact * u (rng),
                             E::minRateHz + E::maxRateHz * u (rng), u (rng), u (rng));
            p.enabled = u (rng) < 0.8f;
            e.setParams (p);
            float* ptr[2] = { l.data() + start, r.data() + start };
            e.process (ptr, 2, 4800);
        }
        float worst = 0.0f;
        for (size_t i = 1; i < total; ++i) worst = std::max ({ worst, std::abs (l[i] - l[i - 1]), std::abs (r[i] - r[i - 1]) });
        CHECK (worst < 0.06f, "largest step between samples " + std::to_string (worst));
    }

    std::puts ("Silence in gives silence out; NaN input is ignored");
    {
        E e;
        e.setParams (params (800.0f, 0.1f, 1.0f, 1.0f)); e.prepare (sr, 2);
        std::vector<float> l (96000, 0.0f), r (96000, 0.0f);
        processAll (e, l, r, 2, 512);
        bool silent = true;
        for (size_t i = 0; i < l.size(); ++i) silent = silent && l[i] == 0.0f && r[i] == 0.0f;
        CHECK (silent, "output must be exactly zero");

        l.assign (96000, 0.1f); r.assign (96000, 0.1f);
        l[100] = std::nanf (""); r[200] = -std::numeric_limits<float>::infinity();
        processAll (e, l, r, 2, 512);
        bool finite = true;
        for (size_t i = 48000; i < l.size(); ++i) finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
        CHECK (finite, "a bad input sample must not poison the delay lines");
    }

    std::puts ("Finite and bounded at every sample rate, block size and channel count");
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int channels : { 1, 2 })
            for (int block : { 1, 7, 64, 512, 4096 })
            {
                if (block == 1 && rate > 48000.0) continue;
                E e;
                e.setParams (params (E::maxMassSolar, 0.0f, E::maxRateHz, 1.0f)); e.prepare (rate, channels);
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

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
