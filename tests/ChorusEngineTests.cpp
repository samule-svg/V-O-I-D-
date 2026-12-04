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
        if (! (cond)) { std::printf ("  FAIL: %s  (%s:%d)\n", std::string (msg).c_str(), __FILE__, __LINE__); ++failures; } \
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


// Power of one frequency in a signal (single-bin DFT, Goertzel algorithm)
static double toneLevel (const std::vector<float>& x, double hz, double sr, size_t from = 0)
{
    const double w = 2.0 * 3.141592653589793 * hz / sr, c = 2.0 * std::cos (w);
    double s1 = 0.0, s2 = 0.0;
    for (size_t i = from; i < x.size(); ++i)
    {
        const double s0 = (double) x[i] + c * s1 - s2;
        s2 = s1; s1 = s0;
    }
    const double power = s1 * s1 + s2 * s2 - c * s1 * s2;
    const double n = (double) (x.size() - from);
    return 2.0 * std::sqrt (std::max (0.0, power)) / n;   // amplitude
}

static double dB (double amplitude) { return 20.0 * std::log10 (amplitude + 1.0e-12); }

// Wet-only output of a steady sine through the chorus with a static delay
static std::vector<float> wetSine (ChorusEngine::Params p, double hz, float amp, double sr = 48000.0, int seconds = 1)
{
    p.mix = 1.0f; p.depthMs = 0.0f; p.feedback = 0.0f;
    ChorusEngine e;
    e.setParams (p);
    e.prepare (sr, 1);
    const int n = (int) sr * (seconds + 1);
    auto buf = makeBuffer (1, n);
    for (int i = 0; i < n; ++i)
        buf[0][(size_t) i] = amp * (float) std::sin (2.0 * 3.141592653589793 * hz * i / sr);
    run (e, buf, 512);
    // drop the first second so filters have settled
    return std::vector<float> (buf[0].begin() + (long) sr, buf[0].end());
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
        p.drive = 0.6f; p.lowCutHz = 150.0f; p.highCutHz = 6000.0f; p.midCutDb = 9.0f; p.midFreqHz = 1500.0f;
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


static void testLowCut()
{
    std::puts ("Low Cut removes bass from the chorus voices");
    ChorusEngine::Params off, on; on.lowCutHz = 500.0f;
    const double bassOff = dB (toneLevel (wetSine (off, 50.0, 0.5f), 50.0, 48000.0));
    const double bassOn  = dB (toneLevel (wetSine (on, 50.0, 0.5f), 50.0, 48000.0));
    const double highOn  = dB (toneLevel (wetSine (on, 5000.0, 0.5f), 5000.0, 48000.0));
    CHECK (std::abs (bassOff - dB (0.5)) < 0.1, "Low Cut off must not touch 50 Hz");
    CHECK (bassOn < bassOff - 30.0, "50 Hz should drop over 30 dB with Low Cut at 500 Hz");
    CHECK (std::abs (highOn - dB (0.5)) < 0.5, "5 kHz should pass untouched");
}

static void testHighCut()
{
    std::puts ("High Cut removes treble from the chorus voices");
    ChorusEngine::Params off, on; on.highCutHz = 2000.0f;
    const double trebleOff = dB (toneLevel (wetSine (off, 10000.0, 0.5f), 10000.0, 48000.0));
    const double trebleOn  = dB (toneLevel (wetSine (on, 10000.0, 0.5f), 10000.0, 48000.0));
    const double lowOn     = dB (toneLevel (wetSine (on, 200.0, 0.5f), 200.0, 48000.0));
    CHECK (std::abs (trebleOff - dB (0.5)) < 0.1, "High Cut off must not touch 10 kHz");
    CHECK (trebleOn < trebleOff - 25.0, "10 kHz should drop over 25 dB with High Cut at 2 kHz");
    CHECK (std::abs (lowOn - dB (0.5)) < 0.5, "200 Hz should pass untouched");
}

static void testMidCut()
{
    std::puts ("Mid Cut scoops at the Mid Freq setting and leaves the rest alone");
    for (float centre : { 200.0f, 800.0f, 2500.0f, 5000.0f })
    {
        ChorusEngine::Params on; on.midCutDb = 18.0f; on.midFreqHz = centre;
        const std::string at = " (Mid Freq " + std::to_string ((int) centre) + " Hz)";
        const double mid = dB (toneLevel (wetSine (on, centre, 0.5f), centre, 48000.0)) - dB (0.5);
        CHECK (std::abs (mid + 18.0) < 0.5, "centre should be cut by 18 dB, got " + std::to_string (mid) + at);

        // Three octaves away on either side should be nearly untouched
        for (double far : { (double) centre / 8.0, (double) centre * 8.0 })
        {
            if (far < 20.0 || far > 20000.0) continue;
            const double level = dB (toneLevel (wetSine (on, far, 0.5f), far, 48000.0)) - dB (0.5);
            CHECK (level > -2.0, std::to_string ((int) far) + " Hz should be nearly untouched, got "
                                 + std::to_string (level) + " dB" + at);
        }
    }

    // Turning only the Mid Freq knob (Mid Cut left where it is) must move the scoop
    {
        ChorusEngine e;
        ChorusEngine::Params p; p.mix = 1.0f; p.depthMs = 0.0f; p.midCutDb = 18.0f; p.midFreqHz = 200.0f;
        e.setParams (p);
        e.prepare (48000.0, 1);
        auto buf = makeBuffer (1, 96000);
        for (size_t i = 0; i < buf[0].size(); ++i)
            buf[0][i] = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 2500.0 * (double) i / 48000.0);
        float* ptr = buf[0].data();
        e.process (&ptr, 1, 48000);
        p.midFreqHz = 2500.0f;   // only this knob moves
        e.setParams (p);
        ptr = buf[0].data() + 48000;
        e.process (&ptr, 1, 48000);
        const std::vector<float> before (buf[0].begin() + 24000, buf[0].begin() + 48000);
        const std::vector<float> after  (buf[0].begin() + 72000, buf[0].end());
        const double b = dB (toneLevel (before, 2500.0, 48000.0)) - dB (0.5);
        const double a = dB (toneLevel (after, 2500.0, 48000.0)) - dB (0.5);
        CHECK (b > -2.0 && std::abs (a + 18.0) < 0.5,
               "2.5 kHz should go from untouched to cut by 18 dB, got " + std::to_string (b) + " -> " + std::to_string (a));
    }

    // Moving Mid Freq while Mid Cut is off must change nothing
    ChorusEngine::Params a, b; b.midFreqHz = 3000.0f;
    CHECK (wetSine (a, 1000.0, 0.5f) == wetSine (b, 1000.0, 0.5f), "Mid Freq has no effect when Mid Cut is off");
}

static void testDrive()
{
    std::puts ("Drive adds harmonics but keeps the level steady");
    ChorusEngine::Params clean, driven; driven.drive = 1.0f;
    const auto a = wetSine (clean, 1000.0, 0.25f);
    const auto b = wetSine (driven, 1000.0, 0.25f);
    const double fundClean = dB (toneLevel (a, 1000.0, 48000.0));
    const double fundDrive = dB (toneLevel (b, 1000.0, 48000.0));
    const double thirdClean = dB (toneLevel (a, 3000.0, 48000.0)) - fundClean;
    const double thirdDrive = dB (toneLevel (b, 3000.0, 48000.0)) - fundDrive;
    CHECK (thirdClean < -100.0, "no harmonics without drive");
    CHECK (thirdDrive > -30.0, "drive should add clear harmonics, got " + std::to_string (thirdDrive) + " dB");
    CHECK (std::abs (fundDrive - fundClean) < 3.0, "level should stay within 3 dB, moved "
                                                  + std::to_string (fundDrive - fundClean) + " dB");
}

static void testDriveAliasing()
{
    std::puts ("Drive's anti-aliasing beats a plain tanh by a wide margin");
    const double sr = 48000.0, f = 5000.0;
    ChorusEngine::Params p; p.drive = 1.0f;
    const auto adaa = wetSine (p, f, 0.5f, sr);

    // What a naive saturator (point-sampled tanh, same gain and makeup) would produce
    const float gain = std::pow (10.0f, ChorusEngine::maxDriveDb / 20.0f);
    std::vector<float> naive (adaa.size());
    for (size_t i = 0; i < naive.size(); ++i)
        naive[i] = std::tanh (gain * 0.5f * (float) std::sin (2.0 * 3.141592653589793 * f * (double) i / sr))
                   * ChorusEngine::driveMakeup (gain);

    // Odd harmonics of 5 kHz above 24 kHz fold back onto these frequencies
    const double aliases[] = { 23000, 13000, 3000, 7000, 17000, 21000, 11000, 1000, 9000, 19000 };
    auto aliasPower = [&] (const std::vector<float>& x)
    {
        double sum = 0.0;
        for (double a : aliases) { const double l = toneLevel (x, a, sr); sum += l * l; }
        return dB (std::sqrt (sum)) - dB (toneLevel (x, f, sr));
    };
    const double ours = aliasPower (adaa), plain = aliasPower (naive);
    CHECK (ours < plain - 14.0, "aliasing should be at least 14 dB lower than plain tanh: ours "
                                + std::to_string (ours) + " dB vs " + std::to_string (plain) + " dB");
}

static void testToneControlsDontClick()
{
    std::puts ("turning Drive and the filters on/off or jumping them never clicks");
    struct Case { const char* name; ChorusEngine::Params a, b; };
    ChorusEngine::Params base; base.mix = 1.0f; base.depthMs = 0.0f;
    std::vector<Case> cases;
    { auto b = base; b.highCutHz = 1000.0f; cases.push_back ({ "High Cut on", base, b }); }
    { auto b = base; b.lowCutHz = 1000.0f;  cases.push_back ({ "Low Cut on", base, b }); }
    { auto b = base; b.midCutDb = 18.0f;    cases.push_back ({ "Mid Cut on", base, b }); }
    { auto a = base; a.midCutDb = 18.0f; a.midFreqHz = 200.0f;
      auto b = a;    b.midFreqHz = 5000.0f; cases.push_back ({ "Mid Freq sweep", a, b }); }
    { auto b = base; b.drive = 1.0f;        cases.push_back ({ "Drive on", base, b }); }
    { auto a = base; a.highCutHz = 1000.0f; cases.push_back ({ "High Cut off", a, base }); }

    auto render = [] (const ChorusEngine::Params& first, const ChorusEngine::Params& second)
    {
        ChorusEngine e;
        e.setParams (first);
        e.prepare (48000.0, 1);
        auto buf = makeBuffer (1, 48000);
        for (size_t i = 0; i < buf[0].size(); ++i)
            buf[0][i] = 0.25f * std::sin (6.2831853f * 150.0f * (float) i / 48000.0f);
        float* ptr = buf[0].data();
        e.process (&ptr, 1, 24000);
        e.setParams (second);
        ptr = buf[0].data() + 24000;
        e.process (&ptr, 1, 24000);
        return buf[0];
    };
    auto maxStep = [] (const std::vector<float>& x, size_t from, size_t to)
    {
        float m = 0.0f;
        for (size_t i = from + 1; i < to; ++i) m = std::max (m, std::abs (x[i] - x[i - 1]));
        return m;
    };

    for (auto& c : cases)
    {
        // How steep the sound naturally is with each setting held still...
        const float steadyA = maxStep (render (c.a, c.a), 12000, 48000);
        const float steadyB = maxStep (render (c.b, c.b), 12000, 48000);
        // ...the switch itself must not be steeper than that (a click would be)
        const float during = maxStep (render (c.a, c.b), 12000, 48000);
        CHECK (during <= 1.1f * std::max (steadyA, steadyB) + 1.0e-4f,
               std::string (c.name) + ": step " + std::to_string (during) + " vs steady "
               + std::to_string (std::max (steadyA, steadyB)));
    }
}

static void testDriveStaysInTime()
{
    std::puts ("the driven signal stays exactly in time with the clean one");
    for (double hz : { 1000.0, 10000.0 })
    {
        ChorusEngine::Params clean, driven; driven.drive = 1.0f;
        // Tiny level: the saturator is in its straight-line region, so the driven
        // output should be the clean output times a fixed gain, with no time shift.
        const auto a = wetSine (clean, hz, 0.001f);
        const auto b = wetSine (driven, hz, 0.001f);
        const float gain = std::pow (10.0f, ChorusEngine::maxDriveDb / 20.0f);
        const float g = gain * ChorusEngine::driveMakeup (gain);
        float worst = 0.0f;
        for (size_t i = 0; i < a.size(); ++i)
            worst = std::max (worst, std::abs (b[i] - g * a[i]));
        const float relErr = worst / (g * 0.001f);
        CHECK (relErr < (hz < 5000.0 ? 0.02f : 0.1f),
               "misalignment error at " + std::to_string ((int) hz) + " Hz: " + std::to_string (relErr));
    }
}

static void testEverythingMaxedIsStable()
{
    std::puts ("every knob at its extreme stays stable");
    for (float fb : { 0.9f, -0.9f })
    {
        ChorusEngine e;
        ChorusEngine::Params p;
        p.feedback = fb; p.mix = 1.0f; p.depthMs = 10.0f; p.delayMs = 5.0f; p.rateHz = 5.0f;
        p.drive = 1.0f; p.lowCutHz = 1000.0f; p.highCutHz = 1000.0f; p.midCutDb = 18.0f;
        p.midFreqHz = 5000.0f;
        e.setParams (p);
        e.prepare (44100.0, 2);
        std::mt19937 rng (9);
        std::uniform_real_distribution<float> d (-1.0f, 1.0f);
        auto buf = makeBuffer (2, 44100 * 5);
        for (auto& ch : buf) for (auto& x : ch) x = d (rng);
        run (e, buf, 300);
        CHECK (allFinite (buf) && peak (buf[0]) < 20.0f && peak (buf[1]) < 20.0f, "finite and bounded");
    }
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
    testLowCut();
    testHighCut();
    testMidCut();
    testDrive();
    testDriveAliasing();
    testToneControlsDontClick();
    testDriveStaysInTime();
    testEverythingMaxedIsStable();

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
