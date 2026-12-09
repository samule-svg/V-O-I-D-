#pragma once

// String theory: your sound makes a closed string ring, in a world with curled-up extra
// dimensions. No JUCE dependency, so it can be unit-tested (see tests/StringEngineTests.cpp).
//
// The string's notes are its states. A closed (bosonic) string on d circles of radius R, in
// units where the string length sqrt(alpha') = 1, has
//
//     M^2 = |n|^2 / R^2  +  |w|^2 R^2  +  2 (N + N~ - 2),       with   N - N~ = n . w
//
//   n   momentum: how fast the string travels around each extra dimension (whole numbers)
//   w   winding: how many times it wraps around each one
//   N, N~  how excited its left- and right-moving wiggles are; the second condition
//          ("level matching") says the two must balance against n . w
//
// Each state with M^2 > 0 rings at Tension x M (the M^2 <= 0 states, the tachyon and the
// massless graviton-like states, make no sound). Lighter states, and notes many states share,
// ring louder.
//
// Two famous consequences are there for real, not imitated:
// - T-duality: swapping n and w with R and 1/R leaves the spectrum unchanged, so radius R
//   sounds exactly like radius 1/R.
// - The self-dual radius: at R = 1 extra states (n = w = +-1 with N - N~ = +-1) become massless
//   (the enhanced gauge symmetry), so they drop out of the sound as you pass through R = 1.
//
//   Tension 20..1000 Hz   Radius 0.25..4   Dimensions 1..6   Decay 0.05..5 s   Mix 0..1

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <tuple>
#include <vector>

class StringEngine
{
public:
    static constexpr float minTension = 20.0f, maxTension = 1000.0f;
    static constexpr float minRadius = 0.25f, maxRadius = 4.0f;
    static constexpr int   minDimensions = 1, maxDimensions = 6;
    static constexpr float minDecay = 0.05f, maxDecay = 5.0f;
    static constexpr int   maxLevel = 3;        // oscillator levels N, N~ = 0..3
    static constexpr int   maxCharge = 4;       // |n|^2 and |w|^2 up to 4
    static constexpr int   numModes = 48;       // the lightest 48 distinct notes ring
    static constexpr int   numSlots = 2 * numModes;   // resonators: spare ones let notes fade in and out
    static constexpr int   maxChannels = 2;

    struct Params
    {
        bool  enabled = false;
        float tensionHz = 110.0f;
        float radius = 0.7f;
        int   dimensions = 1;
        float decay = 1.2f;
        float mix = 0.4f;
    };

    // ---- The spectrum ------------------------------------------------------------------------

    // A family of states sharing |n|^2, |w|^2 and N + N~ (they all have the same mass at any R)
    struct Family { int n2, w2, levels, count; };

    static double massSquared (const Family& f, double radius)
    {
        return (double) f.n2 / (radius * radius) + (double) f.w2 * radius * radius + 2.0 * ((double) f.levels - 2.0);
    }

    // Every family of states on d circles that satisfies level matching, with how many states it
    // holds. Worked out once per dimension count (it doesn't depend on the radius).
    static const std::vector<Family>& families (int dimensions)
    {
        static const std::array<std::vector<Family>, maxDimensions + 1> table = []
        {
            std::array<std::vector<Family>, maxDimensions + 1> t {};
            for (int d = minDimensions; d <= maxDimensions; ++d)
                t[(size_t) d] = enumerate (d);
            return t;
        }();
        return table[(size_t) std::clamp (dimensions, minDimensions, maxDimensions)];
    }

    struct Note { double hz = 0.0, weight = 0.0, m2 = 0.0; int states = 0; };
    static constexpr int maxFamilies = 5 * 5 * (2 * maxLevel + 1);   // |n|^2, |w|^2 in 0..4, N + N~ in 0..6
    using NoteList = std::array<Note, maxFamilies>;

    // The notes for a set of settings, without allocating (safe on the audio thread): distinct
    // frequencies (states with the same mass merged), lightest first, at most numModes of them.
    // Returns how many were written.
    static int spectrumInto (NoteList& notes, double tensionHz, double radius, int dimensions)
    {
        int count = 0;
        for (const auto& f : families (dimensions))
        {
            const double m2 = massSquared (f, radius);
            if (m2 <= 1.0e-9 || count >= maxFamilies)
                continue;   // tachyon and massless states make no sound
            notes[(size_t) count++] = { 0.0, 0.0, m2, f.count };
        }
        std::sort (notes.begin(), notes.begin() + count, [] (const Note& a, const Note& b) { return a.m2 < b.m2; });
        int out = 0;
        for (int i = 0; i < count; ++i)
        {
            if (out > 0 && std::abs (notes[(size_t) i].m2 - notes[(size_t) out - 1].m2) < 1.0e-9)
            {
                notes[(size_t) out - 1].states += notes[(size_t) i].states;   // the same note: merge
                continue;
            }
            if (out >= numModes)
                break;
            notes[(size_t) out++] = notes[(size_t) i];
        }
        for (int i = 0; i < out; ++i)
        {
            auto& n = notes[(size_t) i];
            const double m = std::sqrt (n.m2);
            n.hz = tensionHz * m;
            n.weight = std::sqrt ((double) n.states) / m;   // shared notes louder, heavy ones softer
        }
        return out;
    }

    // The same, as a list (for the view and the tests)
    static std::vector<Note> spectrum (double tensionHz, double radius, int dimensions)
    {
        NoteList notes {};
        const int n = spectrumInto (notes, tensionHz, radius, dimensions);
        return std::vector<Note> (notes.begin(), notes.begin() + n);
    }

    // States that are exactly massless at this radius (more of them at R = 1)
    static int masslessStates (double radius, int dimensions)
    {
        int count = 0;
        for (const auto& f : families (dimensions))
            if (std::abs (massSquared (f, radius)) < 1.0e-9)
                count += f.count;
        return count;
    }

    // ---- Audio ---------------------------------------------------------------------------------

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = std::clamp (numChannels, 1, maxChannels);
        mixStep = (float) (1.0 / (0.03 * sr));
        gainCoeff = 1.0 - std::exp (-1.0 / (0.02 * sr));
        glideCoeff = 1.0 - std::exp (-(double) updateInterval / (0.08 * sr));
        envelopeCoeff = 1.0 - std::exp (-1.0 / (0.05 * sr));
        families (1);   // make sure the tables exist before the audio thread needs them
        reset();
    }

    void reset()
    {
        for (auto& m : modes) m = Mode {};
        current = target;
        level = target.enabled ? 1.0f : 0.0f;
        counter = 0;
        activeModes = 0;
        computed = false;
        updateModes();
    }

    void setParams (const Params& p)
    {
        target.enabled = p.enabled;
        target.tensionHz = std::clamp (finiteOr (p.tensionHz, 110.0f), minTension, maxTension);
        target.radius = std::clamp (finiteOr (p.radius, 0.7f), minRadius, maxRadius);
        target.dimensions = std::clamp (p.dimensions, minDimensions, maxDimensions);
        target.decay = std::clamp (finiteOr (p.decay, 1.2f), minDecay, maxDecay);
        target.mix = std::clamp (finiteOr (p.mix, 0.0f), 0.0f, 1.0f);
    }

    void snapToTarget()
    {
        current = target;
        level = target.enabled ? 1.0f : 0.0f;
        computed = false;
        updateModes();
    }

    void process (float* const* channelData, int numChannels, int numSamples)
    {
        numChannels = std::min (numChannels, channels);
        for (int i = 0; i < numSamples; ++i)
        {
            step (level, target.enabled ? 1.0f : 0.0f);
            step (current.mix, target.mix);
            if (level <= 0.0f && ! target.enabled)
            {
                if (ringing)
                    for (auto& m : modes) { m.ic1 = m.ic2 = m.envelope = 0.0; m.gainNow = 0.0; }
                ringing = false;
                continue;
            }
            ringing = true;

            if (++counter >= updateInterval)
            {
                counter = 0;
                glideTowardTarget();
                updateModes();
            }

            float x = channelData[0][i];
            if (numChannels > 1)
                x = 0.5f * (x + channelData[1][i]);
            const double in = std::isfinite (x) ? (double) x : 0.0;

            double outL = 0.0, outR = 0.0;
            for (auto& mode : modes)
            {
                mode.gainNow += gainCoeff * (mode.gain - mode.gainNow);   // notes fade in and out, never jump
                if (mode.gain <= 0.0 && mode.gainNow < 1.0e-6)
                {
                    if (mode.hz > 0.0) mode = Mode {};   // faded out: free the resonator
                    continue;
                }
                const double v3 = in - mode.ic2;
                const double v1 = mode.a1 * mode.ic1 + mode.a2 * v3;
                const double v2 = mode.ic2 + mode.a2 * mode.ic1 + mode.a3 * v3;
                mode.ic1 = 2.0 * v1 - mode.ic1;
                mode.ic2 = 2.0 * v2 - mode.ic2;
                const double y = mode.k * v1 * mode.gainNow;
                outL += y * mode.panL;
                outR += y * mode.panR;
                mode.envelope += envelopeCoeff * (std::abs (y) - mode.envelope);
            }
            outL = softLimit (outL);
            outR = softLimit (outR);

            const float w = current.mix * level;
            if (numChannels == 1)
            {
                channelData[0][i] = channelData[0][i] * (1.0f - w) + (float) (0.70710678 * (outL + outR)) * w;
            }
            else
            {
                channelData[0][i] = channelData[0][i] * (1.0f - w) + (float) outL * w;
                channelData[1][i] = channelData[1][i] * (1.0f - w) + (float) outR * w;
            }
        }
    }

    // For the panel's view and readout: every resonator slot, its note and how strongly it rings
    int getActiveModes() const { return activeModes; }
    double getSlotHz (int m) const { return modes[(size_t) std::clamp (m, 0, numSlots - 1)].hz; }
    float getSlotLevel (int m) const { return (float) modes[(size_t) std::clamp (m, 0, numSlots - 1)].envelope; }
    Params getCurrent() const { return current; }

private:
    struct Mode
    {
        double ic1 = 0.0, ic2 = 0.0, a1 = 0.0, a2 = 0.0, a3 = 0.0, k = 1.0;
        double gain = 0.0, gainNow = 0.0, panL = 0.70710678, panR = 0.70710678, envelope = 0.0, hz = 0.0;
    };

    static std::vector<Family> enumerate (int d)
    {
        // All integer vectors in d dimensions with |v|^2 <= maxCharge
        std::vector<std::vector<int>> vecs;
        std::vector<int> v ((size_t) d, -2);
        while (true)
        {
            int sq = 0;
            for (int c : v) sq += c * c;
            if (sq <= maxCharge) vecs.push_back (v);
            size_t i = 0;
            while (i < v.size() && ++v[i] > 2) { v[i] = -2; ++i; }
            if (i == v.size()) break;
        }
        std::map<std::tuple<int, int, int>, int> count;
        for (const auto& n : vecs)
            for (const auto& w : vecs)
            {
                int dot = 0, n2 = 0, w2 = 0;
                for (size_t i = 0; i < (size_t) d; ++i) { dot += n[i] * w[i]; n2 += n[i] * n[i]; w2 += w[i] * w[i]; }
                for (int N = 0; N <= maxLevel; ++N)
                {
                    const int Nt = N - dot;   // level matching: N - N~ = n . w
                    if (Nt < 0 || Nt > maxLevel)
                        continue;
                    ++count[std::make_tuple (n2, w2, N + Nt)];
                }
            }
        std::vector<Family> out;
        for (auto& kv : count)
            out.push_back ({ std::get<0> (kv.first), std::get<1> (kv.first), std::get<2> (kv.first), kv.second });
        return out;
    }

    static float finiteOr (float v, float fallback) { return std::isfinite (v) ? v : fallback; }
    static double softLimit (double x) { return 1.5 * std::tanh (x / 1.5); }

    void step (float& v, float t) const
    {
        const float d = t - v;
        v = std::abs (d) <= mixStep ? t : v + std::copysign (mixStep, d);
    }

    void glideTowardTarget()
    {
        auto logGlide = [this] (float& v, float t)
        {
            v = (float) std::exp (std::log ((double) v) + glideCoeff * (std::log ((double) t) - std::log ((double) v)));
        };
        logGlide (current.tensionHz, target.tensionHz);
        logGlide (current.radius, target.radius);
        logGlide (current.decay, target.decay);
        current.dimensions = target.dimensions;
    }

    void updateModes()
    {
        // Nothing moved since last time: keep the resonators as they are
        if (computed && ! differs (current.tensionHz, builtTension) && ! differs (current.radius, builtRadius)
            && ! differs (current.decay, builtDecay) && current.dimensions == builtDimensions)
            return;
        computed = true;
        builtTension = current.tensionHz; builtRadius = current.radius; builtDecay = current.decay; builtDimensions = current.dimensions;

        const int count = spectrumInto (scratch, (double) current.tensionHz, (double) current.radius, current.dimensions);
        double sum = 0.0;
        for (int i = 0; i < count; ++i)
            if (scratch[(size_t) i].hz < 0.45 * sr) sum += scratch[(size_t) i].weight * scratch[(size_t) i].weight;
        const double norm = sum > 0.0 ? 1.0 / std::sqrt (sum) : 0.0;

        // Give each note the resonator already ringing nearest to it (within 5 %), so notes glide
        // when the radius moves; a new note gets a free resonator, and a note that disappears
        // fades out where it is
        std::array<bool, numSlots> taken {};
        activeModes = 0;
        for (int i = 0; i < count; ++i)
        {
            const auto& note = scratch[(size_t) i];
            if (note.hz >= 0.45 * sr)
                continue;
            int best = -1;
            double bestDistance = std::log (1.05);
            for (int m = 0; m < numSlots; ++m)
            {
                const auto& mode = modes[(size_t) m];
                if (taken[(size_t) m] || mode.hz <= 0.0 || mode.gain <= 0.0)
                    continue;
                const double distance = std::abs (std::log (mode.hz / note.hz));
                if (distance < bestDistance) { bestDistance = distance; best = m; }
            }
            if (best < 0)   // a new note: a free resonator (or, if none, the quietest fading one)
            {
                double quietest = 1.0e300;
                for (int m = 0; m < numSlots; ++m)
                {
                    const auto& mode = modes[(size_t) m];
                    if (taken[(size_t) m] || mode.gain > 0.0)
                        continue;
                    if (mode.gainNow < quietest) { quietest = mode.gainNow; best = m; }
                }
                if (best < 0)
                    continue;
                modes[(size_t) best] = Mode {};
            }
            taken[(size_t) best] = true;

            auto& mode = modes[(size_t) best];
            mode.hz = note.hz;
            const double q = std::max (0.5, 3.141592653589793 * note.hz * (double) current.decay);
            const double g = std::tan (3.141592653589793 * note.hz / sr);
            mode.k = 1.0 / q;
            mode.a1 = 1.0 / (1.0 + g * (g + mode.k));
            mode.a2 = g * mode.a1;
            mode.a3 = g * mode.a2;
            const double boost = std::min (16.0, std::sqrt (q * sr / (3.141592653589793 * note.hz)));
            mode.gain = note.weight * norm * boost;
            // Spread the notes across the stereo field, alternating sides as they rise
            const double pan = (i % 2 == 0 ? -1.0 : 1.0) * std::min (0.8, 0.15 + 0.04 * i);
            const double angle = (pan + 1.0) * 0.25 * 3.141592653589793;
            mode.panL = std::cos (angle);
            mode.panR = std::sin (angle);
            ++activeModes;
        }
        for (int m = 0; m < numSlots; ++m)
            if (! taken[(size_t) m])
                modes[(size_t) m].gain = 0.0;   // no longer a note: fade out
    }

    static bool differs (float a, float b) { return std::abs (a - b) > 1.0e-6f * std::max (1.0f, std::abs (b)); }

    static constexpr int updateInterval = 32;

    Params target, current;
    std::array<Mode, numSlots> modes {};
    NoteList scratch {};
    float builtTension = 0.0f, builtRadius = 0.0f, builtDecay = 0.0f;
    int builtDimensions = 0;
    bool computed = false;
    double sr = 44100.0, glideCoeff = 0.0, envelopeCoeff = 0.0, gainCoeff = 0.0;
    float mixStep = 0.0f, level = 0.0f;
    int channels = 2, counter = 0, activeModes = 0;
    bool ringing = false;
};
