#pragma once

// The chorus DSP on its own, with no JUCE dependency, so it can be unit-tested
// (see tests/ChorusEngineTests.cpp). PluginProcessor wraps this class.

#include <algorithm>
#include <cmath>
#include <vector>

class ChorusEngine
{
public:
    // Parameter limits, shared with the plugin's parameter ranges
    static constexpr float minRateHz      = 0.05f;
    static constexpr float maxRateHz      = 5.0f;
    static constexpr float maxDepthMs     = 10.0f;
    static constexpr float minBaseDelayMs = 5.0f;
    static constexpr float maxBaseDelayMs = 30.0f;
    static constexpr float maxFeedback    = 0.9f;
    static constexpr int   maxChannels    = 2;

    struct Params
    {
        float rateHz   = 0.8f;
        float depthMs  = 3.0f;
        float delayMs  = 12.0f;
        float feedback = 0.0f;   // -0.9 .. 0.9
        float widthDeg = 90.0f;  // LFO phase offset of right channel
        float mix      = 0.5f;   // 0 .. 1
    };

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = std::clamp (numChannels, 1, maxChannels);

        // Longest possible delay + room for the 4-point interpolator
        bufferSize = (int) std::ceil ((maxBaseDelayMs + maxDepthMs) * 0.001 * sr) + 8;
        for (auto& b : buffers)
            b.assign ((size_t) bufferSize, 0.0f);

        smoothingStep = (float) (1.0 / (smoothingSeconds * sr));
        current = target;
        reset();
    }

    void reset()
    {
        for (auto& b : buffers)
            std::fill (b.begin(), b.end(), 0.0f);
        writePos = 0;
        lfoPhase = 0.0;
    }

    void setParams (const Params& p)
    {
        target.rateHz   = std::clamp (p.rateHz, minRateHz, maxRateHz);
        target.depthMs  = std::clamp (p.depthMs, 0.0f, maxDepthMs);
        target.delayMs  = std::clamp (p.delayMs, minBaseDelayMs, maxBaseDelayMs);
        target.feedback = std::clamp (p.feedback, -maxFeedback, maxFeedback);
        target.widthDeg = std::clamp (p.widthDeg, 0.0f, 180.0f);
        target.mix      = std::clamp (p.mix, 0.0f, 1.0f);
    }

    // Jump straight to the target values (used after loading a preset / on prepare)
    void snapToTarget() { current = target; }

    // Processes numChannels channels in place. Channel pointers may not be null.
    void process (float* const* channelData, int numChannels, int numSamples)
    {
        if (bufferSize == 0)
            return;

        numChannels = std::min (numChannels, channels);
        const double twoPi = 6.283185307179586;
        const float msToSamples = (float) (0.001 * sr);

        for (int i = 0; i < numSamples; ++i)
        {
            smooth();

            const float widthRad = current.widthDeg * 0.017453292519943295f;
            const float wetGain = current.mix;
            const float dryGain = 1.0f - current.mix;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float in = channelData[ch][i];

                const float offset = (ch == 1) ? widthRad : 0.0f;
                const float lfo = (float) std::sin (lfoPhase + offset);

                const float delayMs = current.delayMs + current.depthMs * 0.5f * (1.0f + lfo);
                const float wet = readDelay (ch, delayMs * msToSamples);

                float toWrite = in + current.feedback * wet;
                // Safety net: never let a NaN/inf from the host poison the delay line
                if (! std::isfinite (toWrite))
                    toWrite = 0.0f;
                buffers[(size_t) ch][(size_t) writePos] = toWrite;

                channelData[ch][i] = in * dryGain + wet * wetGain;
            }

            if (++writePos >= bufferSize)
                writePos = 0;

            lfoPhase += twoPi * (double) current.rateHz / sr;
            if (lfoPhase >= twoPi)
                lfoPhase -= twoPi;
        }
    }

    // How long the effect keeps ringing after the input stops (to -90 dB)
    static double tailSeconds()
    {
        const double longestDelay = (maxBaseDelayMs + maxDepthMs) * 0.001;
        const double repeats = std::log (std::pow (10.0, -90.0 / 20.0)) / std::log ((double) maxFeedback);
        return longestDelay * (repeats + 1.0);
    }

    int getBufferSize() const { return bufferSize; }

private:
    // 4-point, 3rd-order Hermite interpolation. Smoother than linear: keeps highs
    // and avoids the dull/"zippery" sound linear interpolation gives a moving delay.
    float readDelay (int ch, float delaySamples) const
    {
        const auto& buf = buffers[(size_t) ch];

        float readPos = (float) writePos - delaySamples;
        if (readPos < 0.0f)
            readPos += (float) bufferSize;

        int         i1 = (int) readPos;
        const float t  = readPos - (float) i1;
        if (i1 >= bufferSize)   // float rounding can land exactly on bufferSize
            i1 -= bufferSize;

        const int i0 = (i1 - 1 + bufferSize) % bufferSize;
        const int i2 = (i1 + 1) % bufferSize;
        const int i3 = (i1 + 2) % bufferSize;

        const float y0 = buf[(size_t) i0], y1 = buf[(size_t) i1];
        const float y2 = buf[(size_t) i2], y3 = buf[(size_t) i3];

        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }

    static void step (float& value, float targetValue, float maxStep)
    {
        const float diff = targetValue - value;
        value = (std::abs (diff) <= maxStep) ? targetValue : value + std::copysign (maxStep, diff);
    }

    // Moves each parameter toward its target so knob moves never click.
    // Each parameter covers its full range in 'smoothingSeconds'.
    void smooth()
    {
        step (current.rateHz,   target.rateHz,   (maxRateHz - minRateHz) * smoothingStep);
        step (current.depthMs,  target.depthMs,  maxDepthMs * smoothingStep);
        // Delay glides 6x slower: sweeping it fast causes a big pitch bend
        step (current.delayMs,  target.delayMs,  (maxBaseDelayMs - minBaseDelayMs) * smoothingStep / 6.0f);
        step (current.feedback, target.feedback, 2.0f * maxFeedback * smoothingStep);
        step (current.widthDeg, target.widthDeg, 180.0f * smoothingStep);
        step (current.mix,      target.mix,      smoothingStep);
    }

    static constexpr double smoothingSeconds = 0.05;

    Params target, current;
    std::vector<float> buffers[maxChannels];
    double sr = 44100.0;
    int channels = 2;
    int bufferSize = 0;
    int writePos = 0;
    double lfoPhase = 0.0;
    float smoothingStep = 0.0f;
};
