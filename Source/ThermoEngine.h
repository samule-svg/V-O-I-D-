#pragma once

// Thermodynamics: the sound is carried by up to eight tiny particles sitting in a heat
// bath, and their thermal (Brownian) motion moves it. No JUCE dependency, so it can be
// unit-tested (see tests/ThermoEngineTests.cpp).
//
// Each particle is a damped harmonic oscillator kicked by the bath: the Langevin equation
//
//     dv = ( -w0^2 x  -  2 zeta w0 v ) dt  +  sqrt(4 zeta w0 kT/m) dW
//     dx = v dt
//
// x is how far the particle has moved (in seconds of delay), v its speed. The random
// kicks and the friction come from the same bath, balanced exactly (the fluctuation-
// dissipation theorem), so whatever the Damping and Spring, the particles settle at the
// bath's temperature: their mean kinetic energy is kT/2 (equipartition). Hotter = more
// motion, proportional to sqrt(T); at 0 K they come to rest. Change the temperature and
// they heat up or cool down towards it over time (Newton's law of cooling).
//
// Each particle reads the sound through a short delay that it moves, so its motion is
// heard as a gentle, never-repeating pitch drift (its speed v is the pitch change:
// playback runs at 1 - v). The particles are panned across the stereo field.
//
//   Temperature: 0..3000 K   (300 K, about room temperature, gives ~10 cents rms drift)
//   Damping:     0.05..5     damping ratio: below 1 the particles ring, above 1 they creep
//   Spring:      0.5..20 Hz  natural frequency of the trap that holds each particle
//   Particles:   1..8        Mix: 0..1

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

class ThermoEngine
{
public:
    static constexpr float maxTemperatureK  = 3000.0f;
    static constexpr float roomTemperatureK = 300.0f;
    static constexpr float minDamping = 0.05f, maxDamping = 5.0f;
    static constexpr float minSpringHz = 0.5f, maxSpringHz = 20.0f;
    static constexpr int   minParticles = 1, maxParticles = 8;
    static constexpr int   maxChannels = 2;

    static constexpr double roomSpeed        = 0.006;    // rms of v at 300 K (playback 1 +- 0.6 %, ~10 cents)
    static constexpr double baseDelaySeconds = 0.025;    // where the first particle's trap sits
    static constexpr double delayStepSeconds = 0.0017;   // the others sit a little further out
    static constexpr double wallSeconds      = 0.020;    // the box: no particle ever moves further than this
    static constexpr double boltzmann        = 1.380649e-23;   // J/K
    static constexpr double airMoleculeKg    = 4.8096e-26;     // mean mass of an air molecule (28.97 u)

    static double maxDelaySeconds() { return baseDelaySeconds + delayStepSeconds * (maxParticles - 1) + wallSeconds; }

    // rms speed of the particles' motion (as a playback-speed change) at temperature T
    static double rmsSpeed (double kelvin) { return roomSpeed * std::sqrt (std::max (0.0, kelvin) / (double) roomTemperatureK); }

    // ... and the pitch drift that gives, in cents
    static double rmsCents (double kelvin) { return 1200.0 * std::log2 (1.0 + rmsSpeed (kelvin)); }

    // For the readout: how fast real air molecules move at that temperature, sqrt(3kT/m)
    static double airMoleculeSpeed (double kelvin) { return std::sqrt (3.0 * boltzmann * std::max (0.0, kelvin) / airMoleculeKg); }

    struct Params
    {
        bool  enabled = false;
        float temperatureK = roomTemperatureK;
        float damping = 0.3f;
        float springHz = 2.0f;
        int   particles = 4;
        float mix = 0.5f;
    };

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        dt = 1.0 / sr;
        channels = std::clamp (numChannels, 1, maxChannels);
        bufferSize = (int) std::ceil (maxDelaySeconds() * sr) + 16;
        buffer.assign ((size_t) bufferSize, 0.0f);
        mixStep = (float) (1.0 / (mixSmoothingSeconds * sr));
        glideCoeff = 1.0 - std::exp (-1.0 / (glideSeconds * sr));
        kineticCoeff = 1.0 - std::exp (-1.0 / (kineticSeconds * sr));
        reset();
    }

    void reset()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
        rng = 0x9e3779b97f4a7c15ULL;
        spareGaussian = false;
        current = target;
        level = target.enabled ? 1.0f : 0.0f;
        updateGainTargets();
        gainL = targetL; gainR = targetR; gainMono = targetMono;

        // Start every particle in thermal equilibrium with the bath (no warm-up)
        const double w0 = twoPi * (double) current.springHz;
        const double s = rmsSpeed ((double) current.temperatureK);
        for (auto& p : particles)
        {
            p.v = s * gaussian();
            p.x = std::clamp (s / w0 * gaussian(), -0.5 * wallSeconds, 0.5 * wallSeconds);
        }
        kinetic = s * s;
    }

    void setParams (const Params& p)
    {
        target.enabled = p.enabled;
        target.temperatureK = std::clamp (finiteOr (p.temperatureK, roomTemperatureK), 0.0f, maxTemperatureK);
        target.damping = std::clamp (finiteOr (p.damping, 0.3f), minDamping, maxDamping);
        target.springHz = std::clamp (finiteOr (p.springHz, 2.0f), minSpringHz, maxSpringHz);
        target.particles = std::clamp (p.particles, minParticles, maxParticles);
        target.mix = std::clamp (finiteOr (p.mix, 0.0f), 0.0f, 1.0f);
    }

    // Loading a preset: jump to the new settings. The particles keep their motion and
    // simply heat up or cool down to the new temperature, as real ones would.
    void snapToTarget()
    {
        const auto keepParticles = current.particles;
        current = target;
        level = target.enabled ? 1.0f : 0.0f;
        current.particles = keepParticles;
        updateGainTargets();
        gainL = targetL; gainR = targetR; gainMono = targetMono;
    }

    void process (float* const* channelData, int numChannels, int numSamples)
    {
        if (bufferSize == 0)
            return;
        numChannels = std::min (numChannels, channels);

        for (int i = 0; i < numSamples; ++i)
        {
            float source = channelData[0][i];
            if (numChannels > 1)
                source = 0.5f * (source + channelData[1][i]);
            buffer[(size_t) writePos] = std::isfinite (source) ? source : 0.0f;

            smooth();
            stepParticles();   // the particles always move, so switching on is seamless

            if (level > 0.0f || target.enabled)
            {
                float sumL = 0.0f, sumR = 0.0f, sumMono = 0.0f;
                for (int k = 0; k < maxParticles; ++k)
                {
                    const size_t sk = (size_t) k;
                    if (gainL[sk] <= 0.0f && gainR[sk] <= 0.0f && gainMono[sk] <= 0.0f && targetMono[sk] <= 0.0f)
                        continue;   // switched off and fully faded out on every output
                    const double delay = (baseDelaySeconds + delayStepSeconds * k + particles[sk].x) * sr;
                    const float voice = read (delay);
                    sumL += gainL[sk] * voice;
                    sumR += gainR[sk] * voice;
                    sumMono += gainMono[sk] * voice;
                }

                const float w = current.mix * level;
                if (numChannels == 1)
                {
                    channelData[0][i] = channelData[0][i] * (1.0f - w) + sumMono * w;
                }
                else
                {
                    channelData[0][i] = channelData[0][i] * (1.0f - w) + sumL * w;
                    channelData[1][i] = channelData[1][i] * (1.0f - w) + sumR * w;
                }
            }

            if (++writePos >= bufferSize)
                writePos = 0;
        }
    }

    // Readouts and the particle view (read on the audio thread, published by the processor)
    double getKineticTemperature() const { return (double) roomTemperatureK * kinetic / (roomSpeed * roomSpeed); }
    double getPosition (int k) const { return particles[(size_t) std::clamp (k, 0, maxParticles - 1)].x; }
    double getSpeed (int k) const    { return particles[(size_t) std::clamp (k, 0, maxParticles - 1)].v; }
    int getActiveParticles() const   { return current.particles; }

private:
    struct Particle { double x = 0.0, v = 0.0; };

    static float finiteOr (float v, float fallback) { return std::isfinite (v) ? v : fallback; }

    void stepParticles()
    {
        const double w0 = twoPi * (double) current.springHz;
        const double gamma = 2.0 * (double) current.damping * w0;
        const double s = rmsSpeed ((double) current.temperatureK);
        const double kick = std::sqrt (2.0 * gamma * s * s * dt);   // fluctuation-dissipation: noise matches friction
        double energy = 0.0;
        for (int k = 0; k < maxParticles; ++k)
        {
            auto& p = particles[(size_t) k];
            // Semi-implicit (symplectic) Euler: stable and energy-accurate at audio rates
            p.v += (-w0 * w0 * p.x - gamma * p.v) * dt + kick * gaussian();
            p.v = std::clamp (p.v, -maxSpeed, maxSpeed);
            p.x += p.v * dt;
            if (p.x > wallSeconds)       { p.x = 2.0 * wallSeconds - p.x;  p.v = -p.v; }   // elastic bounce off the box
            else if (p.x < -wallSeconds) { p.x = -2.0 * wallSeconds - p.x; p.v = -p.v; }
            if (k < current.particles)
                energy += p.v * p.v;
        }
        kinetic += kineticCoeff * (energy / (double) current.particles - kinetic);
    }

    // xorshift64* and Box-Muller: fast, allocation-free, and identical on every platform
    double uniform()
    {
        rng ^= rng >> 12; rng ^= rng << 25; rng ^= rng >> 27;
        return (double) ((rng * 0x2545F4914F6CDD1DULL) >> 11) * (1.0 / 9007199254740992.0);
    }

    double gaussian()
    {
        if (spareGaussian) { spareGaussian = false; return spare; }
        double u1 = uniform();
        while (u1 <= 1.0e-300) u1 = uniform();
        const double r = std::sqrt (-2.0 * std::log (u1)), a = twoPi * uniform();
        spare = r * std::sin (a);
        spareGaussian = true;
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

    // Equal-power pans across the stereo field, scaled so the level holds whatever the count
    void updateGainTargets()
    {
        const int n = current.particles;
        const float norm = std::sqrt (2.0f / (float) n);
        for (int k = 0; k < maxParticles; ++k)
        {
            const size_t sk = (size_t) k;
            if (k < n)
            {
                const float pan = n < 2 ? 0.0f : 2.0f * (float) k / (float) (n - 1) - 1.0f;
                const float angle = (pan + 1.0f) * 0.25f * (float) pi;
                targetL[sk] = norm * std::cos (angle);
                targetR[sk] = norm * std::sin (angle);
                targetMono[sk] = 1.0f / std::sqrt ((float) n);
            }
            else
            {
                targetL[sk] = targetR[sk] = targetMono[sk] = 0.0f;
            }
        }
    }

    void smooth()
    {
        const float st = mixStep;
        auto step = [st] (float& v, float t)
        {
            const float d = t - v;
            v = std::abs (d) <= st ? t : v + std::copysign (st, d);
        };
        step (level, target.enabled ? 1.0f : 0.0f);
        step (current.mix, target.mix);

        auto glide = [this] (float& v, float t) { v = (float) ((double) v + glideCoeff * ((double) t - (double) v)); };
        glide (current.temperatureK, target.temperatureK);
        glide (current.damping, target.damping);
        glide (current.springHz, target.springHz);

        if (current.particles != target.particles)
        {
            current.particles = target.particles;
            updateGainTargets();
        }
        for (int k = 0; k < maxParticles; ++k)   // particles fade in and out, never click
        {
            const size_t sk = (size_t) k;
            step (gainL[sk], targetL[sk]);
            step (gainR[sk], targetR[sk]);
            step (gainMono[sk], targetMono[sk]);
        }
    }

    static constexpr double pi = 3.141592653589793;
    static constexpr double twoPi = 2.0 * pi;
    static constexpr double maxSpeed = 0.5;            // playback never leaves 0.5x .. 1.5x
    static constexpr double mixSmoothingSeconds = 0.03;
    static constexpr double glideSeconds = 0.1;
    static constexpr double kineticSeconds = 0.5;      // averaging time of the measured temperature

    Params target, current;
    std::vector<float> buffer;
    std::array<Particle, maxParticles> particles {};
    std::array<float, maxParticles> gainL {}, gainR {}, gainMono {}, targetL {}, targetR {}, targetMono {};
    double sr = 44100.0, dt = 1.0 / 44100.0, glideCoeff = 0.0, kineticCoeff = 0.0, kinetic = 0.0, spare = 0.0;
    std::uint64_t rng = 0x9e3779b97f4a7c15ULL;
    float mixStep = 0.0f, level = 0.0f;
    int channels = 2, bufferSize = 0, writePos = 0;
    bool spareGaussian = false;
};
