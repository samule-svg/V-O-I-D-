#pragma once

// Finite propagation speed: the sound becomes a source that travels past you, and you
// hear it only once its sound has had time to reach you. No JUCE dependency, so it
// can be unit-tested (see tests/PropagationEngineTests.cpp).
//
// Geometry (seen from above, metres):
//
//        source  <---- Travel ---->  moves to and fro along this line
//   - - - - - - o - - - - - - - - - - - - - -     y = Distance (closest approach)
//                 \     /
//                  \   /    sound travels at Speed (343 m/s = air)
//                   L R     two listening points, micSpacing apart, at y = 0
//
// Everything follows from the physics, nothing is faked:
// - Delay: what you hear now left the source when it was somewhere else. Each ear's
//   delay tau solves  tau = r(t - tau) / c  (the retarded time), solved per sample with
//   Newton's method. A static source is heard exactly Distance / Speed late.
// - Doppler: comes out of the moving delay by itself. Approaching sounds higher, receding
//   lower, by exactly f' = f / (1 + v_r / c) (v_r = radial speed at emission).
// - Stereo: the two ears are at different distances, so the sound reaches one first
//   (the interaural delay grows when the speed of sound is low) and is louder there.
// - Level: falls as 1 / r, scaled so the source is at full level at closest approach.
// - Air absorption: far sounds lose their highs (one-pole low-pass, cutoff ~ 1 / r).
//
// Safety: the source never moves faster than half the speed of sound (no sonic booms),
// and the read heads can never play faster than 2x or slower than 0.5x real time, so
// even fast knob moves only bend the pitch (like a tape machine), never click or reverse.

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

class PropagationEngine
{
public:
    static constexpr float minDistanceM = 1.0f;
    static constexpr float maxDistanceM = 100.0f;
    static constexpr float minSpeed     = 40.0f;      // m/s
    static constexpr float maxSpeed     = 1500.0f;    // about water
    static constexpr float airSpeed     = 343.0f;
    static constexpr float maxTravelM   = 100.0f;
    static constexpr float minRateHz    = 0.01f;
    static constexpr float maxRateHz    = 1.0f;
    static constexpr float maxSourceMach = 0.5f;      // source speed limit, as a fraction of Speed
    static constexpr float micSpacingM  = 2.0f;       // distance between the two listening points
    static constexpr float airScaleM    = 15.0f;      // absorption: cutoff = 20 kHz / (1 + r / airScale)
    static constexpr int   maxChannels  = 2;

    // Longest possible delay: the farthest point of the path at the slowest speed
    static double maxDelaySeconds()
    {
        const double far = std::sqrt ((double) maxDistanceM * maxDistanceM + (double) maxTravelM * maxTravelM)
                         + 0.5 * micSpacingM;
        return far / minSpeed;
    }

    struct Params
    {
        bool  enabled = false;
        float distanceM = 10.0f;
        float speed = airSpeed;
        float travelM = 20.0f;
        float rateHz = 0.1f;
        float mix = 0.5f;
    };

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = std::clamp (numChannels, 1, maxChannels);
        bufferSize = (int) std::ceil (maxDelaySeconds() * sr) + 16;
        buffer.assign ((size_t) bufferSize, 0.0f);
        mixStep = (float) (1.0 / (mixSmoothingSeconds * sr));
        geometryCoeff = 1.0 - std::exp (-1.0 / (geometrySmoothingSeconds * sr));
        reset();
    }

    void reset()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
        phase = 0.0;
        lowpass.fill (0.0f);
        snapToTarget();
    }

    void setParams (const Params& p)
    {
        target.enabled = p.enabled;
        target.distanceM = std::clamp (finiteOr (p.distanceM, 10.0f), minDistanceM, maxDistanceM);
        target.speed = std::clamp (finiteOr (p.speed, airSpeed), minSpeed, maxSpeed);
        target.travelM = std::clamp (finiteOr (p.travelM, 0.0f), 0.0f, maxTravelM);
        target.rateHz = std::clamp (finiteOr (p.rateHz, minRateHz), minRateHz, maxRateHz);
        target.mix = std::clamp (finiteOr (p.mix, 0.0f), 0.0f, 1.0f);
    }

    // Jump straight to the settings (loading a preset) instead of gliding there
    void snapToTarget()
    {
        current = target;
        level = target.enabled ? 1.0f : 0.0f;
        resync = true;
    }

    void process (float* const* channelData, int numChannels, int numSamples)
    {
        if (bufferSize == 0)
            return;
        numChannels = std::min (numChannels, channels);
        const int ears = numChannels > 1 ? 2 : 1;

        for (int i = 0; i < numSamples; ++i)
        {
            // The source is a single point: it emits the mono sum of the input
            float source = channelData[0][i];
            if (numChannels > 1)
                source = 0.5f * (source + channelData[1][i]);
            buffer[(size_t) writePos] = std::isfinite (source) ? source : 0.0f;

            smooth();
            const double omega = angularRate();

            if (level <= 0.0f && ! target.enabled)
            {
                resync = true;   // off: costs next to nothing and leaves the audio untouched
            }
            else
            {
                if (resync)
                {
                    for (int e = 0; e < 2; ++e)
                    {
                        tau[(size_t) e] = distance (phase, earX (e, ears)) / (double) current.speed;
                        for (int k = 0; k < 8; ++k)
                            newtonStep (e, ears, omega);
                        readDelay[(size_t) e] = tau[(size_t) e] * sr;
                        lowpass[(size_t) e] = 0.0f;
                    }
                    resync = false;
                }

                float wet[2] = { 0.0f, 0.0f };
                for (int e = 0; e < ears; ++e)
                {
                    const size_t se = (size_t) e;
                    newtonStep (e, ears, omega);
                    newtonStep (e, ears, omega);

                    // Move the read head toward the physical delay, never faster than 0.5x..2x speed
                    const double wanted = tau[se] * sr;
                    readDelay[se] += std::clamp (wanted - readDelay[se], -maxDelayFall, maxDelayRise);
                    readDelay[se] = std::clamp (readDelay[se], 2.0, (double) bufferSize - 4.0);

                    // Level and air absorption for the distance the sound has actually travelled
                    const double r = std::max ((double) current.distanceM, readDelay[se] / sr * (double) current.speed);
                    const float gain = (float) ((double) current.distanceM / r);
                    const double cutoff = std::min (20000.0 / (1.0 + r / airScaleM), 0.45 * sr);
                    const float a = (float) std::exp (-2.0 * pi * cutoff / sr);
                    lowpass[se] += (1.0f - a) * (read (readDelay[se]) - lowpass[se]);
                    wet[e] = gain * lowpass[se];
                }

                const float w = current.mix * level;
                if (ears == 1)
                {
                    channelData[0][i] = channelData[0][i] * (1.0f - w) + wet[0] * w;
                }
                else
                {
                    channelData[0][i] = channelData[0][i] * (1.0f - w) + wet[0] * w;
                    channelData[1][i] = channelData[1][i] * (1.0f - w) + wet[1] * w;
                }

                if (i == numSamples - 1)
                {
                    lastDelaySeconds = (float) ((readDelay[0] + readDelay[(size_t) (ears - 1)]) * 0.5 / sr);
                    lastRatio = (float) (1.0 - (readDelay[0] - previousDelay));
                }
                previousDelay = readDelay[0];
            }

            phase += omega / sr;
            if (phase > twoPi)
                phase -= twoPi;
            if (++writePos >= bufferSize)
                writePos = 0;
        }

        if (level <= 0.0f && ! target.enabled)
        {
            lastDelaySeconds = (float) (distance (phase, 0.0) / (double) current.speed);
            lastRatio = 1.0f;
        }
    }

    // For the panel readout (and tests): the delay of the sound being heard right now, in
    // seconds, and how fast it is playing (1 = normal, >1 = higher pitch from the Doppler effect)
    float getDelaySeconds() const { return lastDelaySeconds; }
    float getPlaybackRatio() const { return lastRatio; }
    double getReadDelaySamples (int ear) const { return readDelay[(size_t) std::clamp (ear, 0, 1)]; }

    // For the panel's map: where the source is now, and where it was when it made the sound
    // each ear is hearing right now (x along its path, metres), plus the current geometry
    double getSourceX() const { return (double) current.travelM * std::sin (phase); }
    double getHeardFromX (int ear) const
    {
        const double tauSeconds = readDelay[(size_t) std::clamp (ear, 0, 1)] / sr;
        return (double) current.travelM * std::sin (phase - angularRate() * tauSeconds);
    }
    float getDistance() const { return current.distanceM; }
    float getTravel() const { return current.travelM; }
    float getSpeed() const { return current.speed; }

    // The fastest the source may travel, so it never goes faster than maxSourceMach x Speed
    static double effectiveRateHz (double rateHz, double travelM, double speed)
    {
        if (travelM <= 1.0e-9)
            return rateHz;
        return std::min (rateHz, maxSourceMach * speed / (twoPi * travelM));
    }

    // x position of a listening point (2 = stereo pair, 1 = a single point in the middle)
    static double earX (int ear, int ears) { return ears < 2 ? 0.0 : (ear == 0 ? -0.5 : 0.5) * micSpacingM; }

private:
    static float finiteOr (float v, float fallback) { return std::isfinite (v) ? v : fallback; }

    double angularRate() const
    {
        return twoPi * effectiveRateHz (current.rateHz, current.travelM, current.speed);
    }

    // Distance from the source (at motion phase ph) to a listening point at x = ex
    double distance (double ph, double ex) const
    {
        const double dx = (double) current.travelM * std::sin (ph) - ex;
        return std::sqrt ((double) current.distanceM * current.distanceM + dx * dx);
    }

    // One Newton step on  f(tau) = tau - r(phase - omega tau) / c = 0
    void newtonStep (int ear, int ears, double omega)
    {
        const size_t se = (size_t) ear;
        const double ex = earX (ear, ears);
        const double c = (double) current.speed;
        const double ph = phase - omega * tau[se];
        const double x = (double) current.travelM * std::sin (ph);
        const double dx = x - ex;
        const double r = std::sqrt ((double) current.distanceM * current.distanceM + dx * dx);
        const double drdph = dx * (double) current.travelM * std::cos (ph) / r;
        const double f = tau[se] - r / c;
        const double df = 1.0 + omega * drdph / c;   // 0.5 .. 1.5 because the source is subsonic
        tau[se] = std::max (0.0, tau[se] - f / df);
    }

    float read (double delaySamples) const
    {
        double readPos = (double) writePos - delaySamples;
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

    void smooth()
    {
        const float s = mixStep;
        auto step = [s] (float& v, float t)
        {
            const float d = t - v;
            v = std::abs (d) <= s ? t : v + std::copysign (s, d);
        };
        step (level, target.enabled ? 1.0f : 0.0f);
        step (current.mix, target.mix);

        // Geometry glides (a knob move is the source moving somewhere else)
        auto glide = [this] (float& v, float t) { v = (float) ((double) v + geometryCoeff * ((double) t - (double) v)); };
        glide (current.distanceM, target.distanceM);
        glide (current.travelM, target.travelM);
        glide (current.rateHz, target.rateHz);
        current.speed = (float) std::exp (std::log ((double) current.speed)
                                          + geometryCoeff * (std::log ((double) target.speed) - std::log ((double) current.speed)));
    }

    static constexpr double pi = 3.141592653589793;
    static constexpr double twoPi = 2.0 * pi;
    static constexpr double mixSmoothingSeconds = 0.03;
    static constexpr double geometrySmoothingSeconds = 0.15;
    static constexpr double maxDelayRise = 0.5;   // read head slows to no less than 0.5x
    static constexpr double maxDelayFall = 1.0;   // and speeds up to no more than 2x

    Params target, current;
    std::vector<float> buffer;
    std::array<double, 2> tau {}, readDelay {};
    std::array<float, 2> lowpass {};
    double sr = 44100.0, phase = 0.0, geometryCoeff = 0.0, previousDelay = 0.0;
    float mixStep = 0.0f, level = 0.0f, lastDelaySeconds = 0.0f, lastRatio = 1.0f;
    int channels = 2, bufferSize = 0, writePos = 0;
    bool resync = true;
};
