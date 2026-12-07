// Unit tests for the unison voices. No JUCE needed.

#include "UnisonEngine.h"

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

static double toneLevel (const std::vector<float>& x, double hz, double sr)
{
    const double w = 2.0 * pi * hz / sr, c = 2.0 * std::cos (w);
    double s1 = 0.0, s2 = 0.0;
    for (float v : x) { const double s0 = (double) v + c * s1 - s2; s2 = s1; s1 = s0; }
    return 2.0 * std::sqrt (std::max (0.0, s1 * s1 + s2 * s2 - c * s1 * s2)) / (double) x.size();
}
static double rms (const std::vector<float>& x)
{
    double s = 0.0; for (float v : x) s += (double) v * v;
    return std::sqrt (s / (double) x.size());
}
static double dB (double a) { return 20.0 * std::log10 (a + 1.0e-12); }

struct Stereo { std::vector<float> l, r; };

// A stereo (identical L/R) sine through the unison; returns the settled output
static Stereo run (UnisonEngine::Params p, double hz, double seconds = 3.0, double sr = 48000.0, int block = 512)
{
    UnisonEngine e;
    e.setParams (p);
    e.prepare (sr, 2);
    const int n = (int) (sr * (seconds + 0.5));
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i)
        s.l[(size_t) i] = s.r[(size_t) i] = 0.5f * (float) std::sin (2.0 * pi * hz * i / sr);
    for (int start = 0; start < n; start += block)
    {
        float* ptrs[2] = { s.l.data() + start, s.r.data() + start };
        e.process (ptrs, 2, std::min (block, n - start));
    }
    const long skip = (long) (sr * 0.5);
    return { std::vector<float> (s.l.begin() + skip, s.l.end()), std::vector<float> (s.r.begin() + skip, s.r.end()) };
}

static void testVoiceLayout()
{
    std::puts ("voices are detuned and panned symmetrically");
    CHECK (UnisonEngine::voiceDetune (0, 2, 20.0f) == -20.0f && UnisonEngine::voiceDetune (1, 2, 20.0f) == 20.0f, "2 voices at -20/+20");
    CHECK (std::abs (UnisonEngine::voiceDetune (2, 5, 30.0f)) < 1.0e-6f, "middle of 5 voices is in tune");
    CHECK (UnisonEngine::voiceDetune (4, 5, 30.0f) == 30.0f, "outer of 5 voices at +30");
    CHECK (UnisonEngine::voicePan (0, 4, 1.0f) == -1.0f && UnisonEngine::voicePan (3, 4, 1.0f) == 1.0f, "outer voices hard left/right");
    CHECK (UnisonEngine::voicePan (1, 4, 0.0f) == 0.0f, "spread 0 puts every voice in the centre");
}

static void testDetunedPitches()
{
    std::puts ("each voice plays at its detuned pitch");
    const double sr = 48000.0, hz = 440.0;
    for (float detune : { 10.0f, 25.0f, 50.0f })
    {
        UnisonEngine::Params p; p.enabled = true; p.voices = 2; p.detuneCents = detune; p.spread = 1.0f; p.blend = 1.0f;
        const auto out = run (p, hz);
        const double low = hz * std::pow (2.0, -detune / 1200.0), high = hz * std::pow (2.0, detune / 1200.0);
        // Hard-panned: the flat voice is on the left, the sharp one on the right
        const double lLow = dB (toneLevel (out.l, low, sr)), lHigh = dB (toneLevel (out.l, high, sr));
        const double rLow = dB (toneLevel (out.r, low, sr)), rHigh = dB (toneLevel (out.r, high, sr));
        const std::string d = " (detune " + std::to_string ((int) detune) + " cents)";
        CHECK (lLow > dB (0.5) - 3.0, "left should carry the flat voice" + d + ", got " + std::to_string (lLow - dB (0.5)) + " dB");
        CHECK (rHigh > dB (0.5) - 3.0, "right should carry the sharp voice" + d + ", got " + std::to_string (rHigh - dB (0.5)) + " dB");
        CHECK (lHigh < lLow - 20.0 && rLow < rHigh - 20.0, "each side should hold mostly its own voice" + d);
        CHECK (toneLevel (out.l, hz, sr) < 0.5 * 0.3, "with Blend at 100% the original pitch should be mostly gone" + d);
    }
}

static void testLevelSteady()
{
    std::puts ("level stays about the same for any voice count and spread");
    for (int voices = UnisonEngine::minVoices; voices <= UnisonEngine::maxVoices; ++voices)
        for (float spread : { 0.0f, 1.0f })
        {
            UnisonEngine::Params p; p.enabled = true; p.voices = voices; p.detuneCents = 20.0f; p.spread = spread; p.blend = 1.0f;
            const auto out = run (p, 330.0, 3.0);
            const double l = dB (rms (out.l)) - dB (0.5 / std::sqrt (2.0));
            const double r = dB (rms (out.r)) - dB (0.5 / std::sqrt (2.0));
            const std::string where = std::to_string (voices) + " voices, spread " + std::to_string ((int) (spread * 100));
            CHECK (std::abs (l) < 3.0 && std::abs (r) < 3.0, where + ": level L " + std::to_string (l) + " dB, R " + std::to_string (r) + " dB");
        }
}

static void testSpreadZeroIsMonoCentred()
{
    std::puts ("spread 0 keeps left and right identical");
    UnisonEngine::Params p; p.enabled = true; p.voices = 6; p.spread = 0.0f; p.blend = 0.7f;
    const auto out = run (p, 250.0, 1.0);
    float worst = 0.0f;
    for (size_t i = 0; i < out.l.size(); ++i) worst = std::max (worst, std::abs (out.l[i] - out.r[i]));
    CHECK (worst < 1.0e-6f, "L and R should match, max difference " + std::to_string (worst));
}

static void testOffAndBlendZero()
{
    std::puts ("off (or Blend 0) leaves the signal exactly as it was");
    for (int which = 0; which < 2; ++which)
    {
        UnisonEngine e;
        UnisonEngine::Params p; p.enabled = which == 1; p.blend = 0.0f;
        e.setParams (p);
        e.prepare (44100.0, 2);
        std::mt19937 rng (3);
        std::uniform_real_distribution<float> d (-1.0f, 1.0f);
        std::vector<float> l (20000), r (20000);
        for (size_t i = 0; i < l.size(); ++i) { l[i] = d (rng); r[i] = d (rng); }
        const auto l0 = l, r0 = r;
        float* ptrs[2] = { l.data(), r.data() };
        e.process (ptrs, 2, (int) l.size());
        CHECK (l == l0 && r == r0, which == 0 ? "off must be bit-exact" : "Blend 0 must be bit-exact");
    }
}

static void testNoClicks()
{
    std::puts ("switching on/off and changing voices, detune, spread and blend never click");
    const double sr = 48000.0;
    auto render = [sr] (UnisonEngine::Params a, UnisonEngine::Params b)
    {
        UnisonEngine e;
        e.setParams (a);
        e.prepare (sr, 2);
        std::vector<float> l (96000), r (96000);
        for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = 0.3f * (float) std::sin (2.0 * pi * 196.0 * (double) i / sr);
        float* ptrs[2] = { l.data(), r.data() };
        e.process (ptrs, 2, 48000);
        e.setParams (b);
        float* rest[2] = { l.data() + 48000, r.data() + 48000 };
        e.process (rest, 2, 48000);
        return Stereo { l, r };
    };
    auto maxStep = [] (const Stereo& s)
    {
        float m = 0.0f;
        for (size_t i = 24001; i < s.l.size(); ++i)
            m = std::max ({ m, std::abs (s.l[i] - s.l[i - 1]), std::abs (s.r[i] - s.r[i - 1]) });
        return m;
    };
    UnisonEngine::Params on; on.enabled = true; on.blend = 0.8f;
    UnisonEngine::Params off = on; off.enabled = false;
    UnisonEngine::Params two = on; two.voices = 2;
    UnisonEngine::Params eight = on; eight.voices = 8;
    UnisonEngine::Params wide = on; wide.spread = 1.0f; wide.detuneCents = 50.0f;
    UnisonEngine::Params narrow = on; narrow.spread = 0.0f; narrow.detuneCents = 0.0f;
    struct Case { const char* name; UnisonEngine::Params a, b; };
    for (const auto& c : { Case { "turn on", off, on }, Case { "turn off", on, off }, Case { "2 -> 8 voices", two, eight },
                           Case { "8 -> 2 voices", eight, two }, Case { "narrow -> wide", narrow, wide } })
    {
        const float steady = std::max (maxStep (render (c.a, c.a)), maxStep (render (c.b, c.b)));
        const float during = maxStep (render (c.a, c.b));
        CHECK (during <= 1.15f * steady + 1.0e-4f, std::string (c.name) + ": step " + std::to_string (during)
                                                   + " vs steady " + std::to_string (steady));
    }
}

static void testSafety()
{
    std::puts ("mono, sample rates, block sizes, bad input and reset are handled");
    // Mono: voices summed without panning, level kept
    {
        UnisonEngine e;
        UnisonEngine::Params p; p.enabled = true; p.voices = 4; p.blend = 1.0f;
        e.setParams (p);
        e.prepare (48000.0, 1);
        std::vector<float> x (48000 * 3);
        for (size_t i = 0; i < x.size(); ++i) x[i] = 0.5f * (float) std::sin (2.0 * pi * 330.0 * (double) i / 48000.0);
        float* ptr = x.data();
        e.process (&ptr, 1, (int) x.size());
        const std::vector<float> y (x.begin() + 24000, x.end());
        CHECK (std::abs (dB (rms (y)) - dB (0.5 / std::sqrt (2.0))) < 3.0, "mono level within 3 dB");
    }
    for (double sr : { 22050.0, 96000.0, 192000.0 })
    {
        UnisonEngine::Params p; p.enabled = true; p.voices = 2; p.detuneCents = 30.0f; p.spread = 1.0f; p.blend = 1.0f;
        const auto out = run (p, 440.0, 2.0, sr);
        const double sharp = 440.0 * std::pow (2.0, 30.0 / 1200.0);
        CHECK (dB (toneLevel (out.r, sharp, sr)) > dB (0.5) - 3.0, "sharp voice present at " + std::to_string ((int) sr) + " Hz");
    }
    Stereo ref;
    for (int block : { 1, 100, 512, 4096 })
    {
        UnisonEngine::Params p; p.enabled = true; p.voices = 5; p.detuneCents = 17.0f;
        const auto out = run (p, 200.0, 1.0, 48000.0, block);
        if (ref.l.empty()) ref = out;
        else CHECK (out.l == ref.l && out.r == ref.r, "block size " + std::to_string (block) + " should match");
    }
    UnisonEngine e;
    UnisonEngine::Params p; p.enabled = true; p.voices = 99; p.detuneCents = 1.0e6f; p.spread = -4.0f; p.blend = 3.0f;
    e.setParams (p);
    e.prepare (48000.0, 2);
    std::vector<float> l (48000, 0.2f), r (48000, 0.2f);
    l[100] = NAN; r[200] = INFINITY;
    float* ptrs[2] = { l.data(), r.data() };
    e.process (ptrs, 2, (int) l.size());
    // Only the bad samples themselves may be non-finite; the voices must not spread them
    int badAfter = 0;
    for (size_t i = 0; i < l.size(); ++i)
        if (i != 100 && i != 200 && (! std::isfinite (l[i]) || ! std::isfinite (r[i])))
            ++badAfter;
    CHECK (badAfter == 0, "a NaN/inf from the host must not spread into the voices (" + std::to_string (badAfter) + " bad samples)");
    std::vector<float> l2 (48000, 0.2f), r2 (48000, 0.2f);
    float* ptrs2[2] = { l2.data(), r2.data() };
    e.process (ptrs2, 2, (int) l2.size());
    bool finite = true;
    for (size_t i = 0; i < l2.size(); ++i) finite = finite && std::isfinite (l2[i]) && std::isfinite (r2[i]);
    CHECK (finite, "recovers after NaN/inf from the host (out-of-range settings clamped)");
    e.reset();
    std::vector<float> zl (4800, 0.0f), zr (4800, 0.0f);
    float* zp[2] = { zl.data(), zr.data() };
    e.process (zp, 2, 4800);
    CHECK (*std::max_element (zl.begin(), zl.end()) == 0.0f, "reset clears old audio");
}

int main()
{
    testVoiceLayout();
    testDetunedPitches();
    testLevelSteady();
    testSpreadZeroIsMonoCentred();
    testOffAndBlendZero();
    testNoClicks();
    testSafety();

    std::puts ("lowering the voice count fades hard-panned voices out without a click");
    {
        UnisonEngine e; UnisonEngine::Params p; p.enabled = true; p.voices = 8; p.spread = 1.0f; p.blend = 1.0f; p.detuneCents = 0.0f;
        e.setParams (p); e.prepare (48000.0, 2);
        std::vector<float> l (96000), r (96000);
        for (size_t i = 0; i < l.size(); ++i) l[i] = r[i] = 0.5f * (float) std::sin (0.02 * (double) i);
        float* first[2] = { l.data(), r.data() };
        e.process (first, 2, 48000);
        p.voices = 2; e.setParams (p);
        float* second[2] = { l.data() + 48000, r.data() + 48000 };
        e.process (second, 2, 48000);
        float worst = 0.0f;
        for (size_t i = 48001; i < l.size(); ++i) worst = std::max ({ worst, std::abs (l[i] - l[i - 1]), std::abs (r[i] - r[i - 1]) });
        CHECK (worst < 0.015f, "largest step " + std::to_string (worst) + " (the tone itself moves up to 0.01 per sample)");
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
