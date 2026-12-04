// Unit tests for the chorus DSP. No JUCE needed:
//   g++ -std=c++17 -O2 -I../Source ChorusEngineTests.cpp -o tests && ./tests

#include "ChorusEngine.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <random>
#include <string>
#include <vector>

static int failures = 0;

#define CHECK(cond, msg)                                                         \
    do {                                                                         \
        if (! (cond)) { std::printf ("  FAIL: %s  (%s:%d)\n", msg, __FILE__, __LINE__); ++failures; } \
    } while (0)

using Buffer = std::vector<std::vector<float>>;

static Buffer makeBuffer (int channels, int samples, float value = 0.0f)
{
    return Buffer ((size_t) channels, std::vector<float> ((size_t) samples, value));
}

static void run (ChorusEngine& e, Buffer& buf, int blockSize)
{
    const int n = (int) buf[0].size();
    for (int start = 0; start < n; start += blockSize)
    {
        const int len = std::min (blockSize, n - start);
        float* ptrs[2];
        for (size_t c = 0; c < buf.size(); ++c)
            ptrs[c] = buf[c].data() + start;
        e.process (ptrs, (int) buf.size(), len);
    }
}

static float peak (const std::vector<float>& v, size_t from = 0, size_t to = SIZE_MAX)
{
    float p = 0.0f;
    for (size_t i = from; i < std::min (to, v.size()); ++i)
        p = std::max (p, std::abs (v[i]));
    return p;
}

static bool allFinite (const Buffer& b)
{
    for (auto& ch : b)
        for (float x : ch)
            if (! std::isfinite (x))
                return false;
    return true;
}

static void testSilenceInSilenceOut()
{
    std::puts ("silence in -> silence out");
    ChorusEngine e;
    e.prepare (48000.0, 2);
    auto buf = makeBuffer (2, 48000);
    run (e, buf, 512);
    CHECK (peak (buf[0]) == 0.0f && peak (buf[1]) == 0.0f, "output should be exactly silent");
}

static void testDryWhenMixZero()
{
    std::puts ("mix 0% passes the dry signal untouched");
    ChorusEngine e;
    ChorusEngine::Params p; p.mix = 0.0f; p.feedback = 0.5f;
    e.setParams (p);
    e.prepare (44100.0, 2);

    std::mt19937 rng (1);
    std::uniform_real_distribution<float> d (-1.0f, 1.0f);
    auto buf = makeBuffer (2, 10000);
    for (auto& ch : buf) for (auto& x : ch) x = d (rng);
    const auto original = buf;

    run (e, buf, 256);
    CHECK (buf == original, "output must equal input when mix is 0");
}

static void testImpulseArrivesAtDelay()
{
    std::puts ("impulse comes out at the expected delay time");
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        ChorusEngine e;
        ChorusEngine::Params p; p.depthMs = 0.0f; p.delayMs = 10.0f; p.mix = 1.0f; p.feedback = 0.0f;
        e.setParams (p);
        e.prepare (sr, 1);

        auto buf = makeBuffer (1, (int) (sr * 0.05));
        buf[0][0] = 1.0f;
        run (e, buf, 64);

        size_t argmax = 0;
        for (size_t i = 0; i < buf[0].size(); ++i)
            if (std::abs (buf[0][i]) > std::abs (buf[0][argmax])) argmax = i;

        const double expected = 0.010 * sr;
        char msg[128];
        std::snprintf (msg, sizeof msg, "at %.0f Hz the peak should be at sample %.1f, got %zu", sr, expected, argmax);
        CHECK (std::abs ((double) argmax - expected) <= 1.0, msg);
        std::snprintf (msg, sizeof msg, "at %.0f Hz the impulse should keep ~unity gain", sr);
        CHECK (std::abs (buf[0][argmax]) > 0.9f, msg);
    }
}

static void testFractionalDelayAccuracy()
{
    std::puts ("in-between-sample delays are accurate (interpolation)");
    const double sr = 48000.0;
    ChorusEngine e;
    ChorusEngine::Params p; p.depthMs = 0.0f; p.delayMs = 10.37f; p.mix = 1.0f;
    e.setParams (p);
    e.prepare (sr, 1);

    const double f = 2000.0, w = 2.0 * 3.141592653589793 * f / sr;
    auto buf = makeBuffer (1, 9600);
    for (size_t i = 0; i < buf[0].size(); ++i) buf[0][i] = (float) std::sin (w * (double) i);
    run (e, buf, 256);

    const double d = 0.01037 * sr;   // 497.76 samples: not a whole number
    double maxErr = 0.0;
    for (size_t i = 1000; i < buf[0].size(); ++i)
        maxErr = std::max (maxErr, std::abs ((double) buf[0][i] - std::sin (w * ((double) i - d))));
    CHECK (maxErr < 0.002, "delayed tone should match the exact result closely");
}

static void testStableAtMaxFeedback()
{
    std::puts ("stays stable at +/- max feedback with loud noise");
    for (float fb : { 0.9f, -0.9f })
    {
        ChorusEngine e;
        ChorusEngine::Params p; p.feedback = fb; p.mix = 1.0f; p.depthMs = 10.0f; p.delayMs = 5.0f; p.rateHz = 5.0f;
        e.setParams (p);
        e.prepare (48000.0, 2);

        std::mt19937 rng (2);
        std::uniform_real_distribution<float> d (-1.0f, 1.0f);
        auto buf = makeBuffer (2, 48000 * 10);
        for (auto& ch : buf) for (auto& x : ch) x = d (rng);
        run (e, buf, 480);

        CHECK (allFinite (buf), "no NaN or inf");
        CHECK (peak (buf[0]) < 20.0f && peak (buf[1]) < 20.0f, "output must stay bounded");
    }
}

static void testTailDecays()
{
    std::puts ("tail dies away within the reported tail length");
    ChorusEngine e;
    ChorusEngine::Params p; p.feedback = 0.9f; p.mix = 1.0f; p.depthMs = 10.0f; p.delayMs = 30.0f;
    e.setParams (p);
    e.prepare (48000.0, 1);

    const int tail = (int) std::ceil (ChorusEngine::tailSeconds() * 48000.0);
    auto buf = makeBuffer (1, 4800 + tail + 4800);
    for (int i = 0; i < 4800; ++i) buf[0][(size_t) i] = 0.5f * std::sin (0.05f * (float) i);
    run (e, buf, 512);

    const float after = peak (buf[0], (size_t) (4800 + tail));
    CHECK (after < 1.0e-3f, "signal should have decayed after the tail length");
}

static void testBlockSizeIndependence()
{
    std::puts ("same output whatever the host's block size");
    std::mt19937 rng (3);
    std::uniform_real_distribution<float> d (-1.0f, 1.0f);
    auto input = makeBuffer (2, 20000);
    for (auto& ch : input) for (auto& x : ch) x = d (rng);

    Buffer reference;
    for (int bs : { 1, 7, 64, 512, 4096 })
    {
        ChorusEngine e;
        ChorusEngine::Params p; p.feedback = 0.4f;
        e.setParams (p);
        e.prepare (48000.0, 2);
        auto buf = input;
        run (e, buf, bs);
        if (reference.empty()) reference = buf;
        else CHECK (buf == reference, ("block size " + std::to_string (bs) + " should match").c_str());
    }
}

static void testStereoWidth()
{
    std::puts ("width 0 = identical channels, width 180 = different channels");
    for (float width : { 0.0f, 180.0f })
    {
        ChorusEngine e;
        ChorusEngine::Params p; p.widthDeg = width; p.mix = 1.0f; p.depthMs = 8.0f; p.rateHz = 2.0f;
        e.setParams (p);
        e.prepare (48000.0, 2);
        auto buf = makeBuffer (2, 48000);
        for (size_t i = 0; i < buf[0].size(); ++i)
            buf[0][i] = buf[1][i] = std::sin (0.1f * (float) i);
        run (e, buf, 256);

        float maxDiff = 0.0f;
        for (size_t i = 0; i < buf[0].size(); ++i)
            maxDiff = std::max (maxDiff, std::abs (buf[0][i] - buf[1][i]));

        if (width == 0.0f) CHECK (maxDiff == 0.0f, "channels should match with width 0");
        else               CHECK (maxDiff > 0.1f, "channels should differ with width 180");
    }
}

static void testParameterJumpsDontClick()
{
    std::puts ("sudden knob jumps are smoothed (no clicks)");
    ChorusEngine e;
    ChorusEngine::Params p; p.mix = 0.0f;
    e.setParams (p);
    e.prepare (48000.0, 1);

    // A low tone, where dry and delayed (wet) signals differ, so an unsmoothed mix
    // change would make the output jump. Jump mix 0 -> 100 % and delay 5 -> 30 ms at once.
    auto buf = makeBuffer (1, 48000);
    for (size_t i = 0; i < buf[0].size(); ++i)
        buf[0][i] = 0.5f * std::sin (6.2831853f * 100.0f * (float) i / 48000.0f);
    float* ptr = buf[0].data();
    e.process (&ptr, 1, 24000);
    p.mix = 1.0f; p.delayMs = 30.0f;
    e.setParams (p);
    ptr = buf[0].data() + 24000;
    e.process (&ptr, 1, 24000);

    float maxStep = 0.0f;
    for (size_t i = 1; i < buf[0].size(); ++i)
        maxStep = std::max (maxStep, std::abs (buf[0][i] - buf[0][i - 1]));
    CHECK (maxStep < 0.015f, "output should never jump suddenly");
}

static void testBadInputDoesNotPoison()
{
    std::puts ("a NaN from the host does not break the plugin forever");
    ChorusEngine e;
    ChorusEngine::Params p; p.feedback = 0.5f;
    e.setParams (p);
    e.prepare (48000.0, 1);

    auto buf = makeBuffer (1, 4800, 0.1f);
    buf[0][100] = NAN;
    run (e, buf, 480);
    auto later = makeBuffer (1, 48000, 0.1f);
    run (e, later, 480);
    CHECK (allFinite (later), "output after the bad sample must recover");
}

static void testOutOfRangeParamsClamped()
{
    std::puts ("out-of-range parameter values are clamped safely");
    ChorusEngine e;
    ChorusEngine::Params p; p.feedback = 5.0f; p.delayMs = 1000.0f; p.depthMs = -3.0f; p.rateHz = 1000.0f; p.mix = 2.0f;
    e.setParams (p);
    e.prepare (22050.0, 2);
    auto buf = makeBuffer (2, 22050 * 5, 0.0f);
    buf[0][0] = buf[1][0] = 1.0f;
    run (e, buf, 333);
    CHECK (allFinite (buf) && peak (buf[0]) < 20.0f, "must stay finite and bounded");
}

static void testReset()
{
    std::puts ("reset() clears the echo");
    ChorusEngine e;
    ChorusEngine::Params p; p.mix = 1.0f; p.feedback = 0.8f;
    e.setParams (p);
    e.prepare (48000.0, 1);
    auto buf = makeBuffer (1, 4800, 0.7f);
    run (e, buf, 480);
    e.reset();
    auto silent = makeBuffer (1, 4800);
    run (e, silent, 480);
    CHECK (peak (silent[0]) == 0.0f, "no leftover sound after reset");
}

int main()
{
    testSilenceInSilenceOut();
    testDryWhenMixZero();
    testImpulseArrivesAtDelay();
    testFractionalDelayAccuracy();
    testStableAtMaxFeedback();
    testTailDecays();
    testBlockSizeIndependence();
    testStereoWidth();
    testParameterJumpsDontClick();
    testBadInputDoesNotPoison();
    testOutOfRangeParamsClamped();
    testReset();

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
