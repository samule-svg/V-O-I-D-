#pragma once

// The Bohr model: your sound makes an atom glow, and you hear its spectral lines. No JUCE
// dependency, so it can be unit-tested (see tests/BohrEngineTests.cpp).
//
// BOHR'S ATOM (1913)
//
// An electron circles a nucleus of charge Z e. Bohr's one new rule: its angular momentum comes
// in whole units, m v r = n hbar (n = 1, 2, 3 ...). With the Coulomb force as the centripetal
// force that gives the allowed orbits:
//
//     radius     r_n = n^2 a0 / Z                  a0 = 0.0529 nm (the Bohr radius)
//     speed      v_n = Z alpha c / n               alpha = 1/137: 2188 km/s in hydrogen's ground state
//     energy     E_n = -13.6 eV Z^2 / n^2
//     orbit      f_n = 2 R c Z^2 / n^3             R c = 3.29e15 Hz: how often the electron goes round
//
// The electron doesn't radiate while it stays on an orbit. It jumps between them, and the energy
// difference leaves as one photon: h nu = E_upper - E_lower, which is the Rydberg formula
//
//     1/lambda = R Z^2 (1/n1^2 - 1/n2^2)
//
// Each lower level n1 gives a series of lines: Lyman (n1 = 1, ultraviolet), Balmer (2, visible:
// H-alpha red 656 nm, H-beta cyan 486 nm ...), Paschen (3), Brackett (4), Pfund (5) (infrared),
// crowding towards the series limit. R includes the nucleus's recoil (the reduced mass), so the
// wavelengths match the measured ones to a part in a million.
//
// Bohr's correspondence principle: for large n, the frequency of the jump n -> n-1 approaches
// the orbital frequency f_n, the frequency classical physics says an orbiting charge radiates.
//
// THE SOUND
//
// The panel maps the spectrum to sound: Rydberg sets the series limit's pitch scale, so every
// line keeps its exact place relative to the others. Twelve lines of the chosen series (upper
// levels n1 + 1 .. n1 + 12) are resonators your sound excites. How bright each line is comes from
// the physics, not taste:
//
//   - how many atoms sit in the upper level: Boltzmann, g_n e^(-E_n / kT) with g_n = 2 n^2
//     (Temperature)
//   - how likely the jump is: the oscillator strength, from Kramers' semiclassical formula (1923)
//     f = 32 / (3 pi sqrt 3) . 1 / (n1^5 n2^3) . (1/n1^2 - 1/n2^2)^-3
//   - the Einstein A coefficient (photons per second): A = 6.67e15 (g1/g2) f / lambda^2[A]
//   - each photon's energy h nu
//
// Each line rings for a time set by its upper level's radiative lifetime 1/A (relative to the
// first line, square-rooted to stay musical), scaled by Decay.
//
//   Charge Z 1..10   Series Lyman..Pfund   Rydberg 50..20000 Hz   Temperature 2000..100000 K
//   Decay 0.05..5 s   Mix 0..1

#include <algorithm>
#include <array>
#include <cmath>

class BohrEngine
{
public:
    static constexpr int numLines = 12;
    static constexpr int numSeries = 5;
    static constexpr int maxChannels = 2;
    static constexpr int minZ = 1, maxZ = 10;
    static constexpr float minRydberg = 50.0f, maxRydberg = 20000.0f;
    static constexpr float minTemperature = 2000.0f, maxTemperature = 100000.0f;
    static constexpr float minDecay = 0.05f, maxDecay = 5.0f;
    static constexpr double pi = 3.141592653589793;

    // Physical constants (CODATA)
    static constexpr double rydbergInfinity = 10973731.568;     // 1/m
    static constexpr double rydbergEv = 13.605693;              // eV
    static constexpr double bohrRadiusNm = 0.0529177211;        // nm
    static constexpr double fineStructure = 1.0 / 137.035999;
    static constexpr double lightSpeed = 299792458.0;           // m/s
    static constexpr double boltzmannEv = 8.617333e-5;          // eV/K
    static constexpr double electronsPerAmu = 1822.888486;      // m_u / m_e

    static const char* seriesName (int n1)
    {
        static const char* names[numSeries] = { "Lyman", "Balmer", "Paschen", "Brackett", "Pfund" };
        return names[std::clamp (n1, 1, numSeries) - 1];
    }

    // The element with nuclear charge Z, one electron left (hydrogen-like), and its mass number
    static const char* elementName (int Z)
    {
        static const char* names[maxZ] = { "H", "He+", "Li2+", "Be3+", "B4+", "C5+", "N6+", "O7+", "F8+", "Ne9+" };
        return names[std::clamp (Z, minZ, maxZ) - 1];
    }
    static int massNumber (int Z)
    {
        static const int a[maxZ] = { 1, 4, 7, 9, 11, 12, 14, 16, 19, 20 };
        return a[std::clamp (Z, minZ, maxZ) - 1];
    }

    // ---- Bohr's formulas -----------------------------------------------------------------------

    static double radiusNm (int n, int Z) { return (double) n * n * bohrRadiusNm / Z; }
    static double speedKmPerS (int n, int Z) { return Z * fineStructure * lightSpeed / n / 1000.0; }
    static double energyEv (int n, int Z) { return -rydbergEv * Z * Z / ((double) n * n); }
    static double orbitalHz (int n, int Z) { return 2.0 * rydbergInfinity * lightSpeed * Z * Z / ((double) n * n * n); }

    // The Rydberg constant for this nucleus: the electron and nucleus both circle their common
    // centre, which lowers R by the factor m_nucleus / (m_nucleus + m_electron)
    static double rydbergFor (int Z)
    {
        const double nucleus = Z == 1 ? 1836.152673 : massNumber (Z) * electronsPerAmu - Z;   // proton, or the nucleus (approx.)
        return rydbergInfinity * nucleus / (nucleus + 1.0);
    }

    // Wavelength (nm, in vacuum) of the jump n2 -> n1
    static double wavelengthNm (int n1, int n2, int Z)
    {
        return 1.0e9 / (rydbergFor (Z) * Z * Z * (1.0 / ((double) n1 * n1) - 1.0 / ((double) n2 * n2)));
    }

    // The same line in the panel's sound: Rydberg (Hz) plays the role of R c
    static double audioHz (double rydbergHz, int n1, int n2, int Z)
    {
        return rydbergHz * Z * Z * (1.0 / ((double) n1 * n1) - 1.0 / ((double) n2 * n2));
    }

    // Kramers' oscillator strength for absorption n1 -> n2 (no Gaunt factor)
    static double oscillatorStrength (int n1, int n2)
    {
        const double d = 1.0 / ((double) n1 * n1) - 1.0 / ((double) n2 * n2);
        return 32.0 / (3.0 * pi * std::sqrt (3.0)) / (std::pow ((double) n1, 5.0) * std::pow ((double) n2, 3.0) * d * d * d);
    }

    // Einstein A coefficient (1/s) for emission n2 -> n1, from an oscillator strength
    static double einsteinA (int n1, int n2, int Z, double f)
    {
        const double lambdaA = wavelengthNm (n1, n2, Z) * 10.0;
        return 6.6702e15 * ((double) n1 * n1) / ((double) n2 * n2) * f / (lambdaA * lambdaA);
    }
    static double einsteinA (int n1, int n2, int Z) { return einsteinA (n1, n2, Z, oscillatorStrength (n1, n2)); }

    // Relative number of atoms in level n at this temperature (Boltzmann, with g = 2 n^2)
    static double population (int n, int Z, double kelvin)
    {
        return 2.0 * n * n * std::exp (-(energyEv (n, Z) - energyEv (1, Z)) / (boltzmannEv * kelvin));
    }

    // Atoms in level n against level m (Boltzmann), worked out as one ratio so it never underflows
    static double populationRatio (int n, int m, int Z, double kelvin)
    {
        return ((double) n * n) / ((double) m * m) * std::exp (-(energyEv (n, Z) - energyEv (m, Z)) / (boltzmannEv * kelvin));
    }

    // Every line's relative brightness (power) and ring time, for the settings
    struct Line { int upper = 0; double hz = 0.0, nm = 0.0, strength = 0.0, a = 0.0, power = 0.0, decay = 0.0; };
    using Lines = std::array<Line, numLines>;

    static Lines lines (int Z, int n1, double rydbergHz, double kelvin, double decay)
    {
        Lines out {};
        for (int k = 0; k < numLines; ++k)
        {
            auto& l = out[(size_t) k];
            l.upper = n1 + 1 + k;
            l.hz = audioHz (rydbergHz, n1, l.upper, Z);
            l.nm = wavelengthNm (n1, l.upper, Z);
            l.strength = oscillatorStrength (n1, l.upper);
            l.a = einsteinA (n1, l.upper, Z, l.strength);
            // relative to the first upper level, so the exponent stays sane
            const double pop = populationRatio (l.upper, n1 + 1, Z, kelvin);
            l.power = pop * l.a * (1.0 / l.nm);   // atoms x photons per second x energy per photon
        }
        for (auto& l : out)
            l.decay = std::min (10.0, decay * std::sqrt (out[0].a / l.a));   // longer-lived levels ring longer
        return out;
    }

    // ---- Audio ---------------------------------------------------------------------------------

    struct Params
    {
        bool  enabled = false;
        int   charge = 1;
        int   series = 2;             // n1: 1 Lyman, 2 Balmer ...
        float rydbergHz = 4000.0f;
        float temperature = 10000.0f;
        float decay = 1.0f;
        float mix = 0.4f;
    };

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = std::clamp (numChannels, 1, maxChannels);
        mixStep = (float) (1.0 / (0.03 * sr));
        gainCoeff = 1.0 - std::exp (-1.0 / (0.02 * sr));
        glide = 1.0 - std::exp (-(double) updateInterval / (0.08 * sr));
        envelopeCoeff = 1.0 - std::exp (-1.0 / (0.05 * sr));
        reset();
    }

    void reset()
    {
        for (auto& m : modes) m = Mode {};
        current = target;
        level = target.enabled ? 1.0f : 0.0f;
        counter = 0;
        computed = false;
        updateModes (true);
    }

    void setParams (const Params& p)
    {
        target.enabled = p.enabled;
        target.charge = std::clamp (p.charge, minZ, maxZ);
        target.series = std::clamp (p.series, 1, numSeries);
        target.rydbergHz = std::clamp (finiteOr (p.rydbergHz, 4000.0f), minRydberg, maxRydberg);
        target.temperature = std::clamp (finiteOr (p.temperature, 10000.0f), minTemperature, maxTemperature);
        target.decay = std::clamp (finiteOr (p.decay, 1.0f), minDecay, maxDecay);
        target.mix = std::clamp (finiteOr (p.mix, 0.0f), 0.0f, 1.0f);
    }

    void snapToTarget()
    {
        const float mixNow = current.mix;
        current = target;
        current.mix = mixNow;
        level = target.enabled ? 1.0f : 0.0f;
        computed = false;
        updateModes (true);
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
                    for (auto& m : modes) { m.ic1 = m.ic2 = m.envelope = 0.0; }
                ringing = false;
                continue;
            }
            ringing = true;
            if (++counter >= updateInterval)
            {
                counter = 0;
                glideTowardTarget();
                updateModes (false);
            }

            float x = channelData[0][i];
            if (numChannels > 1)
                x = 0.5f * (x + channelData[1][i]);
            const double in = std::isfinite (x) ? (double) x : 0.0;

            double outL = 0.0, outR = 0.0;
            for (auto& mode : modes)
            {
                mode.gainNow += gainCoeff * (mode.gain - mode.gainNow);
                if (mode.gainNow < 1.0e-7 && mode.gain <= 0.0)
                {
                    mode.envelope = 0.0;
                    continue;
                }
                const double v3 = in - mode.ic2;
                const double v1 = mode.a1 * mode.ic1 + mode.a2 * v3;
                const double v2 = mode.ic2 + mode.a2 * mode.ic1 + mode.a3 * v3;
                mode.ic1 = 2.0 * v1 - mode.ic1;
                mode.ic2 = 2.0 * v2 - mode.ic2;
                const double y = v1 * mode.gainNow;   // the output scale k is inside the smoothed gain
                outL += y * mode.panL;
                outR += y * mode.panR;
                mode.envelope += envelopeCoeff * (std::abs (y) - mode.envelope);
            }
            outL = softLimit (outL);
            outR = softLimit (outR);

            const float w = current.mix * level;
            if (w <= 0.0f)
                continue;
            if (numChannels == 1)
                channelData[0][i] = channelData[0][i] * (1.0f - w) + (float) (0.70710678 * (outL + outR)) * w;
            else
            {
                channelData[0][i] = channelData[0][i] * (1.0f - w) + (float) outL * w;
                channelData[1][i] = channelData[1][i] * (1.0f - w) + (float) outR * w;
            }
        }
    }

    // For the panel's view
    Params getCurrent() const { return current; }
    double getLineHz (int k) const { return modes[(size_t) std::clamp (k, 0, numLines - 1)].hz; }
    float getLineLevel (int k) const { return (float) modes[(size_t) std::clamp (k, 0, numLines - 1)].envelope; }

private:
    struct Mode
    {
        double ic1 = 0.0, ic2 = 0.0, a1 = 0.0, a2 = 0.0, a3 = 0.0, k = 1.0;
        double gain = 0.0, gainNow = 0.0, panL = 0.70710678, panR = 0.70710678, envelope = 0.0, hz = 0.0;
    };

    static constexpr int updateInterval = 32;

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
            v = (float) std::exp (std::log ((double) v) + glide * (std::log ((double) t) - std::log ((double) v)));
        };
        logGlide (current.rydbergHz, target.rydbergHz);
        logGlide (current.temperature, target.temperature);
        logGlide (current.decay, target.decay);
        current.charge = target.charge;
        current.series = target.series;
        current.enabled = target.enabled;
    }

    void updateModes (bool snap)
    {
        if (computed && ! differs (current.rydbergHz, builtRydberg) && ! differs (current.temperature, builtTemperature)
            && ! differs (current.decay, builtDecay) && current.charge == builtCharge && current.series == builtSeries)
            return;
        computed = true;
        builtRydberg = current.rydbergHz; builtTemperature = current.temperature; builtDecay = current.decay;
        builtCharge = current.charge; builtSeries = current.series;

        const auto ls = lines (current.charge, current.series, current.rydbergHz, current.temperature, current.decay);
        double sum = 0.0;
        for (const auto& l : ls)
            if (l.hz < 0.45 * sr && l.hz >= 20.0) sum += l.power;
        const double norm = sum > 0.0 ? 1.0 / std::sqrt (sum) : 0.0;
        for (int k = 0; k < numLines; ++k)
        {
            const auto& l = ls[(size_t) k];
            auto& mode = modes[(size_t) k];
            // A line whose pitch jumps (a new series or charge) glides there quickly instead of clicking
            mode.hz = snap || mode.hz <= 0.0 ? l.hz : mode.hz * std::pow (l.hz / mode.hz, 0.35);
            if (std::abs (std::log (mode.hz / l.hz)) < 1.0e-4) mode.hz = l.hz;
            if (std::abs (mode.hz - l.hz) > 0.0) computed = false;   // keep gliding next update
            if (mode.hz >= 0.45 * sr || l.hz >= 0.45 * sr || l.hz < 20.0)   // beyond hearing: silent
            {
                mode.gain = 0.0;
                continue;
            }
            const double q = std::max (0.5, pi * mode.hz * l.decay / 6.9);   // amplitude falls 60 dB in 'decay' seconds
            const double g = std::tan (pi * mode.hz / sr);
            mode.k = 1.0 / q;
            mode.a1 = 1.0 / (1.0 + g * (g + mode.k));
            mode.a2 = g * mode.a1;
            mode.a3 = g * mode.a2;
            const double boost = std::min (16.0, std::sqrt (q * sr / (pi * mode.hz)));
            mode.gain = mode.k * std::sqrt (l.power) * norm * boost;
            const double pan = (k % 2 == 0 ? -1.0 : 1.0) * std::min (0.8, 0.15 + 0.06 * k);
            const double angle = (pan + 1.0) * 0.25 * pi;
            mode.panL = std::cos (angle);
            mode.panR = std::sin (angle);
        }
    }

    static bool differs (float a, float b) { return std::abs (a - b) > 1.0e-6f * std::max (1.0f, std::abs (b)); }

    Params target, current;
    std::array<Mode, numLines> modes {};
    float builtRydberg = 0.0f, builtTemperature = 0.0f, builtDecay = 0.0f;
    int builtCharge = 0, builtSeries = 0;
    bool computed = false;
    double sr = 44100.0, glide = 0.0, envelopeCoeff = 0.0, gainCoeff = 0.0;
    float mixStep = 0.0f, level = 0.0f;
    int channels = 2, counter = 0;
    bool ringing = false;
};
