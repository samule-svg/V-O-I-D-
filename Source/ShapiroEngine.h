#pragma once

// Shapiro time delay: the sound passes close to a heavy mass on its way to you and is
// slowed by the curved spacetime around it (Irwin Shapiro's "fourth test" of general
// relativity). The mass drifts across the line of sight, so the delay rises and falls
// and the pitch bends with it. Very close passes also split the sound into two images
// (gravitational lensing) that arrive at different times. No JUCE dependency, so it can be
// unit-tested (see tests/ShapiroEngineTests.cpp).
//
// The physics is the standard point-mass lens, in units of the Einstein radius:
//   u            how far the line of sight misses the mass (Impact, plus the drift)
//   theta+-      the two image positions:  theta^2 - u theta - 1 = 0
//   delay        T * [ (theta - u)^2 / 2 - ln|theta| ]   (geometric path + Shapiro delay)
//   T            4 G M / c^3 = 19.7 microseconds per solar mass (Mass knob, 10 .. 5000)
//   magnification  mu+- = (u^2 + 2) / (2 u sqrt(u^2 + 4)) +- 1/2
// The bright (+) image arrives first; the faint (-) image arrives later and is heard
// only near alignment (Lens sets how loud). Delays are measured from a line of sight
// 10 Einstein radii out, where the mass hardly matters. The source has a small size
// (0.1 Einstein radii), which keeps the magnification finite on perfect alignment.
//
// Each stereo channel keeps its own signal; the two channels look from slightly
// different places (parallax), so the delays differ a little and the image moves.
// Like Propagation, the read heads never play faster than 2x or slower than 0.5x.

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

class ShapiroEngine
{
public:
    static constexpr float minMassSolar = 10.0f;
    static constexpr float maxMassSolar = 5000.0f;
    static constexpr float maxImpact    = 2.0f;     // Einstein radii
    static constexpr float driftRange   = 2.0f;     // the mass drifts +-2 Einstein radii across the line of sight
    static constexpr float minRateHz    = 0.01f;
    static constexpr float maxRateHz    = 2.0f;
    static constexpr double sunDelaySeconds = 1.9708e-5;   // 4 G M_sun / c^3
    static constexpr double sourceSize  = 0.1;      // Einstein radii
    static constexpr double parallax    = 0.15;     // each channel's viewpoint offset, Einstein radii
    static constexpr double referenceU  = 10.0;     // delays are measured from here
    static constexpr int    maxChannels = 2;

    struct Params
    {
        bool  enabled = false;
        float massSolar = 500.0f;
        float impact = 0.5f;
        float rateHz = 0.2f;
        float lens = 0.5f;    // level of the second image, 0..1
        float mix = 0.5f;
    };

    // Both images for a given miss distance u (Einstein radii). Delays are in units of T.
    struct Images { double plusDelay, minusDelay, plusGain, minusGain; };

    static double imagePlus (double u)  { return 0.5 * (u + std::sqrt (u * u + 4.0)); }
    static double imageMinus (double u) { return 0.5 * (u - std::sqrt (u * u + 4.0)); }
    static double fermat (double theta, double u) { return 0.5 * (theta - u) * (theta - u) - std::log (std::abs (theta)); }

    static Images lens (double u)
    {
        const double ue = std::sqrt (u * u + sourceSize * sourceSize);
        const double s = std::sqrt (ue * ue + 4.0);
        const double reference = fermat (imagePlus (referenceU), referenceU);
        const double mu = (ue * ue + 2.0) / (2.0 * ue * s);
        return { fermat (imagePlus (ue), ue) - reference,
                 fermat (imageMinus (ue), ue) - reference,
                 mu + 0.5, mu - 0.5 };
    }

    static double delayScaleSeconds (double massSolar) { return sunDelaySeconds * massSolar; }

    // Longest possible delay: the faint image at the widest miss, with the heaviest mass
    static double maxDelaySeconds()
    {
        const double widest = std::sqrt ((double) maxImpact * maxImpact + (double) driftRange * driftRange) + parallax;
        return lens (widest).minusDelay * delayScaleSeconds (maxMassSolar);
    }

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = std::clamp (numChannels, 1, maxChannels);
        bufferSize = (int) std::ceil (maxDelaySeconds() * sr) + 16;
        for (auto& b : buffers)
            b.assign ((size_t) bufferSize, 0.0f);
        mixStep = (float) (1.0 / (mixSmoothingSeconds * sr));
        geometryCoeff = 1.0 - std::exp (-1.0 / (geometrySmoothingSeconds * sr));
        reset();
    }

    void reset()
    {
        for (auto& b : buffers)
            std::fill (b.begin(), b.end(), 0.0f);
        writePos = 0;
        phase = 0.0;
        snapToTarget();
    }

    void setParams (const Params& p)
    {
        target.enabled = p.enabled;
        target.massSolar = std::clamp (finiteOr (p.massSolar, 500.0f), minMassSolar, maxMassSolar);
        target.impact = std::clamp (finiteOr (p.impact, 0.5f), 0.0f, maxImpact);
        target.rateHz = std::clamp (finiteOr (p.rateHz, minRateHz), minRateHz, maxRateHz);
        target.lens = std::clamp (finiteOr (p.lens, 0.0f), 0.0f, 1.0f);
        target.mix = std::clamp (finiteOr (p.mix, 0.0f), 0.0f, 1.0f);
    }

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

        for (int i = 0; i < numSamples; ++i)
        {
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float x = channelData[ch][i];
                buffers[(size_t) ch][(size_t) writePos] = std::isfinite (x) ? x : 0.0f;
            }

            smooth();

            if (level <= 0.0f && ! target.enabled)
            {
                resync = true;   // off: the audio is left untouched
            }
            else
            {
                const double scale = delayScaleSeconds ((double) current.massSolar) * sr;   // T in samples
                const double drift = (double) driftRange * std::sin (phase);

                for (int ch = 0; ch < numChannels; ++ch)
                {
                    const size_t sc = (size_t) ch;
                    const double offset = numChannels > 1 ? (ch == 0 ? -parallax : parallax) : 0.0;
                    const double across = drift + offset;
                    const double u = std::sqrt ((double) current.impact * current.impact + across * across);
                    const auto img = lens (u);

                    const double wantPlus = img.plusDelay * scale, wantMinus = img.minusDelay * scale;
                    if (resync)
                    {
                        plusDelay[sc] = wantPlus;
                        minusDelay[sc] = wantMinus;
                    }
                    follow (plusDelay[sc], wantPlus);
                    follow (minusDelay[sc], wantMinus);

                    // Bright image plus (Lens x) faint image, weighted by their magnifications;
                    // normalised so the level stays put as the images brighten and fade
                    const double gp = img.plusGain, gm = (double) current.lens * img.minusGain;
                    const float wet = (float) ((gp * read (ch, plusDelay[sc]) + gm * read (ch, minusDelay[sc])) / (gp + gm));

                    const float w = current.mix * level;
                    channelData[ch][i] = channelData[ch][i] * (1.0f - w) + wet * w;
                }
                resync = false;

                if (i == numSamples - 1)
                {
                    const size_t last = (size_t) (numChannels - 1);
                    lastDelaySeconds = (float) ((plusDelay[0] + plusDelay[last]) * 0.5 / sr);
                    lastGapSeconds = (float) ((minusDelay[0] - plusDelay[0]) / sr);
                    lastMiss = (float) std::sqrt ((double) current.impact * current.impact + drift * drift);
                }
            }

            phase += twoPi * (double) current.rateHz / sr;
            if (phase > twoPi)
                phase -= twoPi;
            if (++writePos >= bufferSize)
                writePos = 0;
        }

        if (level <= 0.0f && ! target.enabled)
        {
            const double drift = (double) driftRange * std::sin (phase);
            const double u = std::sqrt ((double) current.impact * current.impact + drift * drift);
            const auto img = lens (u);
            const double scale = delayScaleSeconds ((double) current.massSolar);
            lastDelaySeconds = (float) (img.plusDelay * scale);
            lastGapSeconds = (float) ((img.minusDelay - img.plusDelay) * scale);
            lastMiss = (float) u;
        }
    }

    // For the panel readout (and tests)
    float getDelaySeconds() const { return lastDelaySeconds; }      // bright image
    float getImageGapSeconds() const { return lastGapSeconds; }     // faint image arrives this much later
    float getMissDistance() const { return lastMiss; }              // Einstein radii
    double getPlusDelaySamples (int ch) const  { return plusDelay[(size_t) std::clamp (ch, 0, 1)]; }

    // For the panel's lens diagram: the source's position relative to the mass, in Einstein
    // radii (across = the drift, along = the Impact)
    double getDrift() const { return (double) driftRange * std::sin (phase); }
    float getImpact() const { return current.impact; }
    double getMinusDelaySamples (int ch) const { return minusDelay[(size_t) std::clamp (ch, 0, 1)]; }

private:
    static float finiteOr (float v, float fallback) { return std::isfinite (v) ? v : fallback; }

    void follow (double& delay, double wanted) const
    {
        delay += std::clamp (wanted - delay, -maxDelayFall, maxDelayRise);
        delay = std::clamp (delay, 2.0, (double) bufferSize - 4.0);
    }

    float read (int ch, double delaySamples) const
    {
        const auto& buffer = buffers[(size_t) ch];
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
        step (current.lens, target.lens);

        auto glide = [this] (float& v, float t) { v = (float) ((double) v + geometryCoeff * ((double) t - (double) v)); };
        glide (current.impact, target.impact);
        glide (current.rateHz, target.rateHz);
        current.massSolar = (float) std::exp (std::log ((double) current.massSolar)
                                              + geometryCoeff * (std::log ((double) target.massSolar) - std::log ((double) current.massSolar)));
    }

    static constexpr double twoPi = 2.0 * 3.141592653589793;
    static constexpr double mixSmoothingSeconds = 0.03;
    static constexpr double geometrySmoothingSeconds = 0.15;
    static constexpr double maxDelayRise = 0.5;
    static constexpr double maxDelayFall = 1.0;

    Params target, current;
    std::array<std::vector<float>, maxChannels> buffers;
    std::array<double, maxChannels> plusDelay {}, minusDelay {};
    double sr = 44100.0, phase = 0.0, geometryCoeff = 0.0;
    float mixStep = 0.0f, level = 0.0f, lastDelaySeconds = 0.0f, lastGapSeconds = 0.0f, lastMiss = 0.0f;
    int channels = 2, bufferSize = 0, writePos = 0;
    bool resync = true;
};
