// Unit tests for the Whammy-style harmony. No JUCE needed.

#include "HarmonyEngine.h"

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

static constexpr double pi = 3.141592653589793;

// Amplitude of one frequency (single-bin DFT, Goertzel)
static double toneLevel (const std::vector<float>& x, double hz, double sr, size_t from = 0)
{
    const double w = 2.0 * pi * hz / sr, c = 2.0 * std::cos (w);
    double s1 = 0.0, s2 = 0.0;
    for (size_t i = from; i < x.size(); ++i)
    {
        const double s0 = (double) x[i] + c * s1 - s2;
        s2 = s1; s1 = s0;
    }
    return 2.0 * std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - c * s1 * s2)) / (double) (x.size() - from);
}

static double dB (double a) { return 20.0 * std::log10 (a + 1.0e-12); }
static double shifted (double hz, double semis) { return hz * std::pow (2.0, semis / 12.0); }

// A sine through the harmony; returns the output after it has settled
static std::vector<float> run (HarmonyEngine::Params p, double hz, double sr = 48000.0, int block = 512, float seconds = 1.5f)
{
    HarmonyEngine e;
    e.setParams (p);
    e.prepare (sr, 1);
    const int n = (int) (sr * seconds);
    std::vector<float> x ((size_t) n);
    for (int i = 0; i < n; ++i)
        x[(size_t) i] = 0.5f * (float) std::sin (2.0 * pi * hz * i / sr);
    for (int start = 0; start < n; start += block)
    {
        float* ptr = x.data() + start;
        e.process (&ptr, 1, std::min (block, n - start));
    }
    return std::vector<float> (x.begin() + (long) (sr * 0.5), x.end());
}

// Which semitone shift (-13..+13, excluding the dry note) holds the most energy
static int strongestShift (const std::vector<float>& y, double hz, double sr)
{
    int best = 0; double bestLevel = -1.0;
    for (int s = -13; s <= 13; ++s)
    {
        if (s == 0) continue;
        const double l = toneLevel (y, shifted (hz, s), sr);
        if (l > bestLevel) { bestLevel = l; best = s; }
    }
    return best;
}

static void testIntervalTable()
{
    std::puts ("the nine settings match the pedal's HARMONY column");
    const auto& iv = HarmonyEngine::intervals();
    const int expected[9][2] = { { -12, 12 }, { -7, -5 }, { -5, -3 }, { 7, 11 }, { 7, 9 },
                                 { 5, 7 }, { 4, 5 }, { 3, 4 }, { 2, 4 } };
    for (int i = 0; i < 9; ++i)
        CHECK (iv[(size_t) i].heelSemitones == expected[i][0] && iv[(size_t) i].toeSemitones == expected[i][1],
               "setting " + std::to_string (i + 1) + " semitones");
}

static void testEveryIntervalHeelAndToe()
{
    std::puts ("every setting plays the right harmony note at heel and at toe");
    const double sr = 48000.0, hz = 330.0;
    for (int i = 0; i < HarmonyEngine::numIntervals; ++i)
        for (float pedal : { 0.0f, 1.0f })
        {
            HarmonyEngine::Params p; p.enabled = true; p.interval = i; p.pedal = pedal;
            const auto y = run (p, hz, sr);
            const auto& iv = HarmonyEngine::intervals()[(size_t) i];
            const int want = pedal < 0.5f ? iv.heelSemitones : iv.toeSemitones;
            const int got = strongestShift (y, hz, sr);
            const std::string where = std::string (pedal < 0.5f ? "heel" : "toe") + " of setting " + std::to_string (i + 1);
            CHECK (got == want, where + ": expected " + std::to_string (want) + " semitones, got " + std::to_string (got));

            // Harmony about as loud as the input (two guitars), and the input itself unchanged
            const double harm = dB (toneLevel (y, shifted (hz, want), sr)) - dB (0.5);
            const double dry  = dB (toneLevel (y, hz, sr)) - dB (0.5);
            CHECK (harm > -1.5 && harm < 1.0, where + ": harmony level " + std::to_string (harm) + " dB");
            CHECK (std::abs (dry) < 1.5, where + ": dry level moved " + std::to_string (dry) + " dB");
        }
}

static void testPedalBendsInBetween()
{
    std::puts ("halfway on the pedal bends halfway between the two intervals");
    const double sr = 48000.0, hz = 300.0;
    HarmonyEngine::Params p; p.enabled = true; p.interval = 0; p.pedal = 0.5f;   // oct down .. oct up -> 0 st
    HarmonyEngine::Params q; q.enabled = true; q.interval = 8; q.pedal = 0.5f;   // 2nd .. 3rd -> 3 st
    CHECK (strongestShift (run (q, hz, sr), hz, sr) == 3, "2nd/3rd at half pedal should be +3 semitones");

    HarmonyEngine e; e.setParams (p);
    e.prepare (sr, 1);
    CHECK (std::abs (e.currentSemitones()) < 1.0e-6f, "oct down/oct up at half pedal is 0 semitones");
}

static void testOffIsUntouched()
{
    std::puts ("harmony off leaves the signal exactly as it was");
    HarmonyEngine e;
    HarmonyEngine::Params p; p.enabled = false; p.interval = 3; p.pedal = 0.7f;
    e.setParams (p);
    e.prepare (44100.0, 2);
    std::mt19937 rng (1);
    std::uniform_real_distribution<float> d (-1.0f, 1.0f);
    std::vector<float> l (20000), r (20000);
    for (size_t i = 0; i < l.size(); ++i) { l[i] = d (rng); r[i] = d (rng); }
    const auto l0 = l, r0 = r;
    float* ptrs[2] = { l.data(), r.data() };
    e.process (ptrs, 2, (int) l.size());
    CHECK (l == l0 && r == r0, "output must equal input bit-for-bit");
}

static void testNoClicks()
{
    std::puts ("switching on/off, changing setting and sweeping the pedal never click");
    const double sr = 48000.0;
    auto render = [sr] (HarmonyEngine::Params a, HarmonyEngine::Params b)
    {
        HarmonyEngine e;
        e.setParams (a);
        e.prepare (sr, 1);
        std::vector<float> x (48000);
        for (size_t i = 0; i < x.size(); ++i) x[i] = 0.3f * (float) std::sin (2.0 * pi * 196.0 * (double) i / sr);
        float* ptr = x.data();
        e.process (&ptr, 1, 24000);
        e.setParams (b);
        ptr = x.data() + 24000;
        e.process (&ptr, 1, 24000);
        return x;
    };
    auto maxStep = [] (const std::vector<float>& x)
    {
        float m = 0.0f;
        for (size_t i = 12001; i < x.size(); ++i) m = std::max (m, std::abs (x[i] - x[i - 1]));
        return m;
    };
    HarmonyEngine::Params off, on; on.enabled = true; on.interval = 5;
    HarmonyEngine::Params heel = on, toe = on; toe.pedal = 1.0f;
    HarmonyEngine::Params other = on; other.interval = 0;
    struct Case { const char* name; HarmonyEngine::Params a, b; };
    for (const auto& c : { Case { "turn on", off, on }, Case { "turn off", on, off },
                           Case { "pedal sweep", heel, toe }, Case { "change setting", on, other } })
    {
        const float steady = std::max (maxStep (render (c.a, c.a)), maxStep (render (c.b, c.b)));
        const float during = maxStep (render (c.a, c.b));
        CHECK (during <= 1.15f * steady + 1.0e-4f, std::string (c.name) + ": step " + std::to_string (during)
                                                   + " vs steady " + std::to_string (steady));
    }
}

static void testChord()
{
    std::puts ("chords are shifted too (every note gets its harmony)");
    const double sr = 48000.0;
    HarmonyEngine e;
    HarmonyEngine::Params p; p.enabled = true; p.interval = 5; p.pedal = 1.0f;   // 5th up
    e.setParams (p);
    e.prepare (sr, 1);
    const double notes[] = { 220.0, 277.18, 329.63 };   // A major
    std::vector<float> x ((size_t) sr * 2);
    for (size_t i = 0; i < x.size(); ++i)
        for (double f : notes) x[i] += 0.2f * (float) std::sin (2.0 * pi * f * (double) i / sr);
    float* ptr = x.data();
    e.process (&ptr, 1, (int) x.size());
    const std::vector<float> y (x.begin() + (long) sr / 2, x.end());
    for (double f : notes)
    {
        const double h = dB (toneLevel (y, shifted (f, 7), sr)) - dB (0.2);
        CHECK (h > -6.0, "a fifth above " + std::to_string ((int) f) + " Hz should be present, got " + std::to_string (h) + " dB");
    }
}

static void testSafety()
{
    std::puts ("sample rates, block sizes, bad input and reset are all handled");
    for (double sr : { 22050.0, 44100.0, 96000.0, 192000.0 })
    {
        HarmonyEngine::Params p; p.enabled = true; p.interval = 0; p.pedal = 1.0f;
        const auto y = run (p, 440.0, sr, 333, 1.0f);
        CHECK (strongestShift (y, 440.0, sr) == 12, "octave up at " + std::to_string ((int) sr) + " Hz");
    }

    // Same output whatever the block size
    std::vector<float> ref;
    for (int block : { 1, 64, 480, 4096 })
    {
        HarmonyEngine::Params p; p.enabled = true; p.interval = 3; p.pedal = 0.3f;
        const auto y = run (p, 250.0, 48000.0, block, 1.0f);
        if (ref.empty()) ref = y;
        else CHECK (y == ref, "block size " + std::to_string (block) + " should match");
    }

    HarmonyEngine e;
    HarmonyEngine::Params p; p.enabled = true; p.interval = 99; p.pedal = 7.0f;   // out of range -> clamped
    e.setParams (p);
    e.prepare (48000.0, 1);
    std::vector<float> x (48000, 0.2f);
    x[100] = NAN;
    float* ptr = x.data();
    e.process (&ptr, 1, (int) x.size());
    int badAfter = 0;
    for (size_t i = 0; i < x.size(); ++i)
        if (i != 100 && ! std::isfinite (x[i]))
            ++badAfter;
    CHECK (badAfter == 0, "a NaN from the host must not spread into the harmony (" + std::to_string (badAfter) + " bad samples)");
    std::vector<float> later (48000, 0.2f);
    ptr = later.data();
    e.process (&ptr, 1, (int) later.size());
    bool finite = true;
    for (float v : later) finite = finite && std::isfinite (v);
    CHECK (finite, "recovers after a NaN from the host");

    e.reset();
    std::vector<float> silent (4800, 0.0f);
    ptr = silent.data();
    e.process (&ptr, 1, (int) silent.size());
    CHECK (*std::max_element (silent.begin(), silent.end()) == 0.0f, "reset clears old audio");
}

int main()
{
    testIntervalTable();
    testEveryIntervalHeelAndToe();
    testPedalBendsInBetween();
    testOffIsUntouched();
    testNoClicks();
    testChord();
    testSafety();

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
