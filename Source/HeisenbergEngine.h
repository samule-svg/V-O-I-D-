#pragma once

// Heisenberg's uncertainty principle, in sound. No JUCE dependency, so it can be unit-tested
// (see tests/HeisenbergEngineTests.cpp).
//
// Sound has its own exact version of the principle, the Gabor limit: a sound can't be both
// sharply placed in time and sharply defined in pitch. A wave packet with a Gaussian envelope
// of width sigma_t has a spectrum of width sigma_f with  sigma_t sigma_f = 1 / (4 pi),  the
// smallest product possible (the same mathematics as Heisenberg's  dx dp >= hbar / 2).
//
// The panel turns your sound into a stream of such Gaussian wave packets (grains), and
// "measures" each one. Measuring disturbs it: every grain is re-emitted displaced at random
// in time (spread dt) and in playback speed, i.e. pitch (spread dv), with
//
//     dt x dv = Planck x hbarHalf          (hbarHalf = 2e-5 s in this sound world)
//
// Focus chooses what is measured precisely. Towards Time, dt is small: grains are short,
// crisp and land where they should, but their pitch scatters widely. Towards Pitch, dv is
// small: grains stay in tune, but they are long and land anywhere in a wide window of time,
// a blur. The product never changes, whatever the Focus: that is the principle. Each grain's
// envelope has sigma = dt, so short grains are also broadband by the Gabor limit itself.
//
// Grains are emitted at random (Poisson) times and panned at random across Spread. Density is
// how many grains overlap at any moment, so short grains come thick and fast and long ones
// slowly, and the level stays the same whatever the Focus.
//
//   Focus 0..1 (0 = time, 1 = pitch)   Planck 1..30   Density 1..16 grains   Spread 0..1   Mix 0..1

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

class HeisenbergEngine
{
public:
    static constexpr double hbarHalf    = 2.0e-5;   // seconds: the minimum product dt x dv
    static constexpr double focusRange  = 30.0;     // dt spans sqrt(P)/30 .. sqrt(P)*30 as Focus goes 0..1
    static constexpr float  minPlanck = 1.0f, maxPlanck = 30.0f;
    static constexpr float  minDensity = 1.0f, maxDensity = 16.0f;   // grains overlapping at once
    static constexpr int    maxGrains = 64;
    static constexpr int    maxChannels = 2;
    static constexpr double maxSpeedSpread = 0.35;  // dv never exceeds this (grains play 0.5x .. 2x)
    static constexpr double maxTimeSeconds = 0.25;  // and dt never exceeds this (the blur stays musical)

    struct Params
    {
        bool  enabled = false;
        float focus = 0.5f;
        float planck = 5.0f;
        float density = 4.0f;
        float spread = 0.7f;
        float mix = 0.5f;
    };

    // ---- The relation itself ---------------------------------------------------------------
    static double product (double planck) { return planck * hbarHalf; }

    // Time spread (seconds) for a Focus and Planck; the pitch (speed) spread is product / dt
    static double timeSpread (double focus, double planck)
    {
        const double p = product (planck);
        const double t = std::sqrt (p) * std::pow (focusRange, 2.0 * focus - 1.0);
        return std::clamp (t, p / maxSpeedSpread, maxTimeSeconds);   // dv = p / dt keeps the product exact
    }
    static double speedSpread (double focus, double planck) { return product (planck) / timeSpread (focus, planck); }

    static double maxTimeSpread() { return timeSpread (1.0, maxPlanck); }

    // The Gaussian envelope of a grain, sampled: centre at 0, width sigma (both in samples)
    static double envelope (double offset, double sigma) { return std::exp (-0.5 * offset * offset / (sigma * sigma)); }

    // How long the plugin may still sound after the input stops
    static double tailSeconds() { return 8.0 * maxTimeSpread(); }

    // ---- Audio -------------------------------------------------------------------------------

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = std::clamp (numChannels, 1, maxChannels);
        const double sigmaMax = maxTimeSpread() * sr;
        baseDelayMax = 7.0 * sigmaMax;                    // room for 3 sigma of scatter and 3 sigma of envelope, either way
        bufferSize = (int) std::ceil (2.0 * baseDelayMax + 0.5 * sr) + 16;
        buffer.assign ((size_t) bufferSize, 0.0f);
        mixStep = (float) (1.0 / (0.03 * sr));
        reset();
    }

    void reset()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
        for (auto& g : grains) g.active = false;
        rng = 0x853C49E6748FEA9BULL;
        spare = false;
        nextGrainIn = 0.0;
        emitted = 0;
        current = target;
        level = target.enabled ? 1.0f : 0.0f;
        lastTimeOffset = lastSpeed = 0.0;
    }

    void setParams (const Params& p)
    {
        target.enabled = p.enabled;
        target.focus = std::clamp (finiteOr (p.focus, 0.5f), 0.0f, 1.0f);
        target.planck = std::clamp (finiteOr (p.planck, 5.0f), minPlanck, maxPlanck);
        target.density = std::clamp (finiteOr (p.density, 4.0f), minDensity, maxDensity);
        target.spread = std::clamp (finiteOr (p.spread, 0.7f), 0.0f, 1.0f);
        target.mix = std::clamp (finiteOr (p.mix, 0.0f), 0.0f, 1.0f);
    }

    void snapToTarget()
    {
        current = target;
        level = target.enabled ? 1.0f : 0.0f;
    }

    void process (float* const* channelData, int numChannels, int numSamples)
    {
        if (bufferSize == 0)
            return;
        numChannels = std::min (numChannels, channels);

        for (int i = 0; i < numSamples; ++i)
        {
            float x = channelData[0][i];
            if (numChannels > 1)
                x = 0.5f * (x + channelData[1][i]);
            buffer[(size_t) writePos] = std::isfinite (x) ? x : 0.0f;

            step (level, target.enabled ? 1.0f : 0.0f);
            step (current.mix, target.mix);
            current.focus = target.focus;     // each grain takes the settings at its birth,
            current.planck = target.planck;   // so changes are heard grain by grain, never as a click
            current.density = target.density;
            current.spread = target.spread;

            if (level <= 0.0f && ! target.enabled)
            {
                if (any)
                {
                    for (auto& g : grains) g.active = false;
                    any = false;
                }
            }
            else
            {
                nextGrainIn -= 1.0;
                while (nextGrainIn <= 0.0)
                {
                    spawnGrain();
                    // Poisson: on average 'density' grains overlap, each spanning sqrt(2 pi) sigma
                    const double meanGap = envelopeArea * timeSpread ((double) current.focus, (double) current.planck) * sr
                                         / (double) current.density;
                    nextGrainIn += std::max (1.0, -std::log (uniformOpen()) * meanGap);
                }

                double outL = 0.0, outR = 0.0;
                any = false;
                for (auto& g : grains)
                {
                    if (! g.active)
                        continue;
                    const double age = (double) g.age - g.halfLength;
                    const double w = envelope (age, g.sigma) * g.gain;
                    const double v = (double) read (g.delay) * w;
                    outL += v * g.panL;
                    outR += v * g.panR;
                    g.delay += 1.0 - g.speed;
                    if (++g.age > 2 * (int) g.halfLength || g.delay < 2.0 || g.delay > (double) bufferSize - 4.0)
                        g.active = false;
                    else
                        any = true;
                }

                const float w = current.mix * level;
                if (numChannels == 1)
                {
                    channelData[0][i] = channelData[0][i] * (1.0f - w) + (float) (0.5 * (outL + outR)) * w;
                }
                else
                {
                    channelData[0][i] = channelData[0][i] * (1.0f - w) + (float) outL * w;
                    channelData[1][i] = channelData[1][i] * (1.0f - w) + (float) outR * w;
                }
            }

            if (++writePos >= bufferSize)
                writePos = 0;
        }
    }

    // For the panel's phase-space view and the tests: the latest grain's displacement in time
    // (seconds) and its playback speed (1 = in tune), and how many grains have been emitted
    double getLastTimeOffset() const { return lastTimeOffset; }
    double getLastSpeed() const { return lastSpeed; }
    int getEmitted() const { return emitted; }
    int getActiveGrains() const { int n = 0; for (auto& g : grains) n += g.active ? 1 : 0; return n; }
    Params getCurrent() const { return current; }

private:
    static constexpr double envelopeArea = 2.5066282746;   // integral of the Gaussian envelope, in sigmas: sqrt(2 pi)

    struct Grain
    {
        bool active = false;
        double delay = 0.0, speed = 1.0, sigma = 1.0, halfLength = 0.0, gain = 0.0, panL = 0.7, panR = 0.7;
        int age = 0;
    };

    static float finiteOr (float v, float fallback) { return std::isfinite (v) ? v : fallback; }

    void step (float& v, float t) const
    {
        const float d = t - v;
        v = std::abs (d) <= mixStep ? t : v + std::copysign (mixStep, d);
    }

    void spawnGrain()
    {
        Grain* slot = nullptr;
        for (auto& g : grains)
            if (! g.active) { slot = &g; break; }
        if (slot == nullptr)
            return;   // all grains busy: this one is simply not emitted

        const double dt = timeSpread ((double) current.focus, (double) current.planck);
        const double dv = speedSpread ((double) current.focus, (double) current.planck);
        auto& g = *slot;
        g.sigma = std::max (1.0, dt * sr);
        g.halfLength = std::ceil (3.0 * g.sigma);
        // The measurement disturbs the grain: a random displacement in time and in speed
        lastTimeOffset = dt * gaussian();
        lastSpeed = std::clamp (1.0 + dv * gaussian(), 0.5, 2.0);
        g.speed = lastSpeed;
        // Read so that the grain's centre comes from (base delay + displacement) ago; the base
        // delay leaves room for the largest displacement and the envelope's lead-in either way
        const double base = 7.0 * g.sigma;
        g.delay = base + lastTimeOffset * sr - (1.0 - g.speed) * g.halfLength;
        g.age = 0;
        // Level: 'density' grains overlap and add up; keep the sum at about the input's level.
        // Grains far shorter than a musical period (~400 Hz) are nearly copies of each other and
        // add in step (gain 1/N); longer ones add like random waves (gain 1/sqrt N).
        const double phaseSpread = 2.0 * 3.141592653589793 * 400.0 * dt;
        const double coherence = std::exp (-phaseSpread * phaseSpread);
        g.gain = std::pow ((double) current.density, -(0.5 + 0.5 * coherence));
        const double pan = (double) current.spread * (2.0 * uniformOpen() - 1.0);
        const double angle = (pan + 1.0) * 0.25 * 3.141592653589793;
        g.panL = std::cos (angle) * 1.41421356;
        g.panR = std::sin (angle) * 1.41421356;
        g.active = true;
        any = true;
        ++emitted;
    }

    double uniformOpen()
    {
        rng ^= rng >> 12; rng ^= rng << 25; rng ^= rng >> 27;
        const double u = (double) ((rng * 0x2545F4914F6CDD1DULL) >> 11) * (1.0 / 9007199254740992.0);
        return u > 1.0e-300 ? u : 1.0e-300;
    }

    double gaussian()
    {
        if (spare) { spare = false; return spareValue; }
        const double r = std::sqrt (-2.0 * std::log (uniformOpen())), a = 6.283185307179586 * uniformOpen();
        spareValue = r * std::sin (a);
        spare = true;
        return r * std::cos (a);
    }

    float read (double delaySamples) const
    {
        double readPos = (double) writePos - std::clamp (delaySamples, 2.0, (double) bufferSize - 4.0);
        if (readPos < 0.0)
            readPos += (double) bufferSize;
        int i1 = (int) readPos;
        const float t = (float) (readPos - (double) i1);
        if (i1 >= bufferSize)
            i1 -= bufferSize;
        const int i0 = (i1 - 1 + bufferSize) % bufferSize;
        const int i2 = (i1 + 1) % bufferSize;
        const int i3 = (i1 + 2) % bufferSize;
        const float y0 = buffer[(size_t) i0], y1 = buffer[(size_t) i1];
        const float y2 = buffer[(size_t) i2], y3 = buffer[(size_t) i3];
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    Params target, current;
    std::vector<float> buffer;
    std::array<Grain, maxGrains> grains {};
    double sr = 44100.0, baseDelayMax = 0.0, nextGrainIn = 0.0, spareValue = 0.0;
    double lastTimeOffset = 0.0, lastSpeed = 1.0;
    std::uint64_t rng = 0x853C49E6748FEA9BULL;
    float mixStep = 0.0f, level = 0.0f;
    int channels = 2, bufferSize = 0, writePos = 0, emitted = 0;
    bool spare = false, any = false;
};
