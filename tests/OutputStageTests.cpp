// Unit tests for the global Mix and Master. No JUCE needed.

#include "OutputStage.h"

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

static std::vector<float> noise (size_t n, unsigned seed)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> d (-0.5f, 0.5f);
    std::vector<float> v (n);
    for (auto& x : v) x = d (rng);
    return v;
}

// Runs the stage with settled settings on one channel; returns the output
static std::vector<float> run (OutputStage::Params p, const std::vector<float>& wet, const std::vector<float>& dry)
{
    OutputStage s;
    s.setParams (p);
    s.prepare (48000.0);
    auto out = wet;
    float* w[1] = { out.data() };
    const float* d[1] = { dry.data() };
    s.process (w, d, 1, (int) out.size());
    return out;
}

static void testDefaultsUntouched()
{
    std::puts ("Mix 100 % and Master 0 dB leave the processed sound exactly as it was");
    const auto wet = noise (10000, 1), dry = noise (10000, 2);
    CHECK (run ({}, wet, dry) == wet, "must be bit-exact");
}

static void testMixEnds()
{
    std::puts ("Mix 0 % gives the untouched input; 50 % is an even blend");
    const auto wet = noise (10000, 3), dry = noise (10000, 4);
    OutputStage::Params p; p.mix = 0.0f;
    CHECK (run (p, wet, dry) == dry, "Mix 0 % must equal the input");
    p.mix = 0.5f;
    const auto half = run (p, wet, dry);
    float worst = 0.0f;
    for (size_t i = 0; i < half.size(); ++i) worst = std::max (worst, std::abs (half[i] - 0.5f * (wet[i] + dry[i])));
    CHECK (worst < 1.0e-6f, "Mix 50 % should be the average");
}

static void testMaster()
{
    std::puts ("Master sets the output level in dB");
    const auto wet = noise (10000, 5), dry = noise (10000, 6);
    for (float db : { -24.0f, -6.0f, 6.0f, 12.0f })
    {
        OutputStage::Params p; p.masterDb = db;
        const auto out = run (p, wet, dry);
        const float g = std::pow (10.0f, db / 20.0f);
        float worst = 0.0f;
        for (size_t i = 0; i < out.size(); ++i) worst = std::max (worst, std::abs (out[i] - g * wet[i]));
        CHECK (worst < 1.0e-5f, "Master " + std::to_string ((int) db) + " dB");
    }
    OutputStage::Params p; p.masterDb = 40.0f;   // beyond the range -> clamped to +12 dB
    const auto out = run (p, wet, dry);
    CHECK (std::abs (out[50] - std::pow (10.0f, 12.0f / 20.0f) * wet[50]) < 1.0e-5f, "Master is clamped to +12 dB");
}

static void testNoClicks()
{
    std::puts ("moving Mix and Master glides instead of jumping");
    std::vector<float> wet (48000), dry (48000, 0.0f);
    for (size_t i = 0; i < wet.size(); ++i) wet[i] = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 100.5 * (double) i / 48000.0);   // 100.5 Hz: the jump lands on a peak, not a zero crossing
    for (int which = 0; which < 2; ++which)
    {
        OutputStage s;
        s.setParams ({});
        s.prepare (48000.0);
        auto out = wet;
        float* w[1] = { out.data() };
        const float* d[1] = { dry.data() };
        s.process (w, d, 1, 24000);
        OutputStage::Params jump; if (which == 0) jump.mix = 0.0f; else jump.masterDb = 12.0f;
        s.setParams (jump);
        float* w2[1] = { out.data() + 24000 };
        const float* d2[1] = { dry.data() + 24000 };
        s.process (w2, d2, 1, 24000);
        float maxStep = 0.0f;
        for (size_t i = 1; i < out.size(); ++i) maxStep = std::max (maxStep, std::abs (out[i] - out[i - 1]));
        // A 100 Hz sine moves at most ~0.0066 per sample at this level; +12 dB makes that ~0.026
        CHECK (maxStep < (which == 0 ? 0.01f : 0.03f), std::string (which == 0 ? "Mix" : "Master") + " jump of " + std::to_string (maxStep));
    }
}

int main()
{
    testDefaultsUntouched();
    testMixEnds();
    testMaster();
    testNoClicks();
    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
