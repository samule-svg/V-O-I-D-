#pragma once

// Phonons: the quantised vibrations of a crystal. Your sound excites a one-dimensional crystal
// with two kinds of atom (masses m1 and m2 = ratio x m1, joined by identical springs), and the
// crystal rings at its own normal modes. No JUCE dependency, so it can be unit-tested (see
// tests/PhononEngineTests.cpp).
//
// The modes follow the diatomic chain's dispersion relation, for wavenumbers k = j pi / (N a)
// (a chain of N cells, j = 1..N):
//
//     w^2 = K (1/m1 + 1/m2)  -+  K sqrt( (1/m1 + 1/m2)^2 - 4 sin^2(k a / 2) / (m1 m2) )
//
// The minus sign gives the low "acoustic" branch, the plus sign the high "optical" branch.
// With two different masses there is a band gap between them: from sqrt(2K/m2) up to
// sqrt(2K/m1) the crystal cannot vibrate at all. Frequency sets the top of the optical branch
// (k = 0), Mass Ratio the masses (1 = a single kind of atom: no gap).
//
// How strongly each mode is excited follows Bose-Einstein statistics: a mode of frequency f
// holds n = 1 / (exp(h f / k T) - 1) phonons, so its thermal energy is h f n. The Temperature
// is measured against a Debye temperature of 300 K at the top of the band. Hot crystals share
// the energy equally between all modes (equipartition, the classical limit); as the crystal
// cools, the high modes "freeze out" and only the low ones keep ringing. Each mode is a
// resonator whose ringing dies away in Lifetime seconds.
//
//   Frequency 100..8000 Hz   Mass Ratio 1..8   Temperature 1..1000 K   Lifetime 0.05..5 s   Mix 0..1

#include <algorithm>
#include <array>
#include <cmath>

class PhononEngine
{
public:
    static constexpr int   cells = 16;
    static constexpr int   numModes = 2 * cells;       // acoustic modes, then optical modes
    static constexpr float minTopHz = 100.0f, maxTopHz = 8000.0f;
    static constexpr float minMassRatio = 1.0f, maxMassRatio = 8.0f;
    static constexpr float minTemperatureK = 1.0f, maxTemperatureK = 1000.0f;
    static constexpr float debyeTemperatureK = 300.0f;
    static constexpr float minLifetime = 0.05f, maxLifetime = 5.0f;
    static constexpr int   maxChannels = 2;

    struct Params
    {
        bool  enabled = false;
        float topHz = 1200.0f;
        float massRatio = 2.5f;
        float temperatureK = 300.0f;
        float lifetime = 0.6f;
        float mix = 0.35f;
    };

    // ---- The physics, as plain functions (the panel's view and the tests use them too) -------

    // Wavenumber of mode j (1..cells) in units of 1/a: k a = j pi / N
    static double wavenumber (int j) { return 3.141592653589793 * (double) j / (double) cells; }

    // Frequency (Hz) on a branch at wavenumber ka, for a chain whose optical top (k = 0) is topHz
    static double dispersion (double ka, double topHz, double massRatio, bool optical)
    {
        // Units: K = 1, m1 = 1, m2 = ratio. Then w_top^2 = 2 (1 + 1/ratio); scale to topHz.
        const double inv = 1.0 + 1.0 / massRatio;
        const double s = std::sin (0.5 * ka);
        const double root = std::sqrt (std::max (0.0, inv * inv - 4.0 * s * s / massRatio));
        const double w2 = optical ? inv + root : inv - root;
        return topHz * std::sqrt (std::max (0.0, w2) / (2.0 * inv));
    }

    // Mode m (0..numModes-1): the first 'cells' are acoustic, the rest optical, both by rising k
    static double modeFrequency (int m, double topHz, double massRatio)
    {
        const bool optical = m >= cells;
        return dispersion (wavenumber ((optical ? m - cells : m) + 1), topHz, massRatio, optical);
    }

    // The band gap (Hz): from the top of the acoustic branch to the bottom of the optical one
    static double gapLow (double topHz, double massRatio)  { return dispersion (3.141592653589793, topHz, massRatio, false); }
    static double gapHigh (double topHz, double massRatio) { return dispersion (3.141592653589793, topHz, massRatio, true); }

    // Bose-Einstein occupation: phonons in a mode at frequency f
    static double occupation (double f, double topHz, double kelvin)
    {
        const double x = (f / topHz) * (double) debyeTemperatureK / std::max (kelvin, 1.0e-6);
        return x > 700.0 ? 0.0 : 1.0 / std::expm1 (x);
    }

    // Thermal energy of that mode, h f n (in units where the top of the band has h f = 1)
    static double thermalEnergy (double f, double topHz, double kelvin) { return (f / topHz) * occupation (f, topHz, kelvin); }

    // ---- Audio ---------------------------------------------------------------------------------

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = std::clamp (numChannels, 1, maxChannels);
        mixStep = (float) (1.0 / (0.03 * sr));
        glideCoeff = 1.0 - std::exp (-(double) updateInterval / (0.08 * sr));
        envelopeCoeff = 1.0 - std::exp (-1.0 / (0.05 * sr));
        reset();
    }

    void reset()
    {
        for (auto& m : modes) m = Mode {};
        current = target;
        level = target.enabled ? 1.0f : 0.0f;
        counter = 0;
        updateModes();
    }

    void setParams (const Params& p)
    {
        target.enabled = p.enabled;
        target.topHz = std::clamp (finiteOr (p.topHz, 1200.0f), minTopHz, maxTopHz);
        target.massRatio = std::clamp (finiteOr (p.massRatio, 2.5f), minMassRatio, maxMassRatio);
        target.temperatureK = std::clamp (finiteOr (p.temperatureK, 300.0f), minTemperatureK, maxTemperatureK);
        target.lifetime = std::clamp (finiteOr (p.lifetime, 0.6f), minLifetime, maxLifetime);
        target.mix = std::clamp (finiteOr (p.mix, 0.0f), 0.0f, 1.0f);
    }

    void snapToTarget()
    {
        current = target;
        level = target.enabled ? 1.0f : 0.0f;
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
                    for (auto& m : modes) m = Mode {};   // fully faded out: start silent next time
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
            for (auto& m : modes)
            {
                if (m.gain <= 0.0)
                    continue;
                // Simper state-variable filter; k * band-pass has unit gain at the mode frequency
                const double v3 = in - m.ic2;
                const double v1 = m.a1 * m.ic1 + m.a2 * v3;
                const double v2 = m.ic2 + m.a2 * m.ic1 + m.a3 * v3;
                m.ic1 = 2.0 * v1 - m.ic1;
                m.ic2 = 2.0 * v2 - m.ic2;
                const double y = m.k * v1 * m.gain;
                outL += y * m.panL;
                outR += y * m.panR;
                m.envelope += envelopeCoeff * (std::abs (y) - m.envelope);
            }

            // The crystal saturates gently instead of clipping if a loud note lands right on a mode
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

    // For the view: how strongly each mode is ringing right now, and the current geometry
    float getModeLevel (int m) const { return (float) modes[(size_t) std::clamp (m, 0, numModes - 1)].envelope; }
    double getModeHz (int m) const { return modes[(size_t) std::clamp (m, 0, numModes - 1)].hz; }
    Params getCurrent() const { return current; }

private:
    struct Mode
    {
        double ic1 = 0.0, ic2 = 0.0, a1 = 0.0, a2 = 0.0, a3 = 0.0, k = 1.0;
        double gain = 0.0, panL = 0.70710678, panR = 0.70710678, envelope = 0.0, hz = 0.0;
    };

    static float finiteOr (float v, float fallback) { return std::isfinite (v) ? v : fallback; }
    static double softLimit (double x) { return limitLevel * std::tanh (x / limitLevel); }   // linear below ~0.5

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
        logGlide (current.topHz, target.topHz);
        logGlide (current.massRatio, target.massRatio);
        logGlide (current.temperatureK, target.temperatureK);
        logGlide (current.lifetime, target.lifetime);
    }

    void updateModes()
    {
        // Each mode's amplitude follows its thermal energy, normalised so the total level holds
        // whatever the temperature (a cold crystal is as loud, just in fewer, lower modes)
        std::array<double, numModes> weight {};
        double sum = 0.0;
        for (int m = 0; m < numModes; ++m)
        {
            const double f = modeFrequency (m, (double) current.topHz, (double) current.massRatio);
            modes[(size_t) m].hz = f;
            if (f > 0.45 * sr || f < 10.0)
                continue;   // too close to Nyquist (or too low) to ring
            weight[(size_t) m] = std::sqrt (thermalEnergy (f, (double) current.topHz, (double) current.temperatureK));
            sum += weight[(size_t) m] * weight[(size_t) m];
        }
        if (sum < 1.0e-280)   // colder than any mode can hold: only the lowest one keeps its last trace
        {
            weight[0] = 1.0;
            sum = 1.0;
        }
        const double norm = 1.0 / std::sqrt (sum);

        for (int m = 0; m < numModes; ++m)
        {
            auto& mode = modes[(size_t) m];
            if (weight[(size_t) m] <= 0.0)
            {
                mode.gain = 0.0;
                continue;
            }
            const double q = std::max (0.5, 3.141592653589793 * mode.hz * (double) current.lifetime);   // ringing time = lifetime
            // A narrow resonance passes little of a broadband sound, so each mode is boosted to make
            // up for its narrowness (as much as it lets through of white noise), up to maxModeBoost
            const double boost = std::min (maxModeBoost, std::sqrt (q * sr / (3.141592653589793 * mode.hz)));
            mode.gain = weight[(size_t) m] * norm * boost;
            const double g = std::tan (3.141592653589793 * mode.hz / sr);
            mode.k = 1.0 / q;
            mode.a1 = 1.0 / (1.0 + g * (g + mode.k));
            mode.a2 = g * mode.a1;
            mode.a3 = g * mode.a2;
            // Spread across the stereo field: acoustic modes left to right as k rises, optical right to left
            const int j = m % cells;
            const double pan = (m < cells ? 1.0 : -1.0) * (2.0 * j / (double) (cells - 1) - 1.0) * 0.8;
            const double angle = (pan + 1.0) * 0.25 * 3.141592653589793;
            mode.panL = std::cos (angle);
            mode.panR = std::sin (angle);
        }
    }

    static constexpr int updateInterval = 32;
    static constexpr double maxModeBoost = 16.0;
    static constexpr double limitLevel = 1.5;

    Params target, current;
    std::array<Mode, numModes> modes {};
    double sr = 44100.0, glideCoeff = 0.0, envelopeCoeff = 0.0;
    float mixStep = 0.0f, level = 0.0f;
    int channels = 2, counter = 0;
    bool ringing = false;
};
