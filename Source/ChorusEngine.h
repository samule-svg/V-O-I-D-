#pragma once

// The chorus DSP on its own, with no JUCE dependency, so it can be unit-tested
// (see tests/ChorusEngineTests.cpp). PluginProcessor wraps this class.
//
// Signal flow (per channel):
//
//   in ──┬───────────────────────────────────────────────── x dry ──┐
//        │                                                           + ── out
//        └─> [modulated delay] ─┬─> Drive ─> Low Cut ─> Mid Cut ─> High Cut ── x wet ──┘
//               ^               │
//               └── feedback ───┘
//
// Low Cut at its minimum and High Cut at its maximum are "off" (a true bypass).
// Drive and the three filters shape only the chorus voices (the "wet" signal),
// so Mix = 0 % always gives the untouched dry signal. Feedback is taken before
// Drive so the loop can never run away.

#include <algorithm>
#include <cmath>
#include <vector>

#include "Oversampler2x.h"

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
    static constexpr float maxDriveDb     = 24.0f;    // input gain into the saturator at 100 %
    static constexpr float minLowCutHz    = 20.0f;
    static constexpr float maxLowCutHz    = 1000.0f;
    static constexpr float minHighCutHz   = 1000.0f;
    static constexpr float maxHighCutHz   = 20000.0f;
    static constexpr float maxMidCutDb    = 18.0f;
    static constexpr float minMidFreqHz   = 200.0f;   // range of the mid scoop's centre
    static constexpr float maxMidFreqHz   = 5000.0f;
    static constexpr float defaultMidFreqHz = 800.0f;
    static constexpr float midCutQ        = 0.7f;     // wide, musical scoop
    static constexpr int   maxChannels    = 2;

    struct Params
    {
        float rateHz    = 0.8f;
        float depthMs   = 3.0f;
        float delayMs   = 12.0f;
        float feedback  = 0.0f;      // -0.9 .. 0.9
        float widthDeg  = 90.0f;     // LFO phase offset of right channel
        float mix       = 0.5f;      // 0 .. 1
        float drive     = 0.0f;      // 0 .. 1
        float lowCutHz  = 20.0f;
        float highCutHz = 20000.0f;
        float midCutDb  = 0.0f;      // 0 .. 18 dB of cut
        float midFreqHz = 800.0f;    // centre of the cut, 200 .. 5000 Hz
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
        updateFilters (true);
        reset();
    }

    void reset()
    {
        for (auto& b : buffers)
            std::fill (b.begin(), b.end(), 0.0f);
        for (auto& c : chanState)
        {
            c.lowCut = c.midCut = c.highCut = {};
            c.oversampler.reset();
            c.prevDriven = 0.0;
            c.prevLogCosh = 0.0;
        }
        writePos = 0;
        lfoPhase = 0.0;
    }

    void setParams (const Params& p)
    {
        target.rateHz    = std::clamp (p.rateHz, minRateHz, maxRateHz);
        target.depthMs   = std::clamp (p.depthMs, 0.0f, maxDepthMs);
        target.delayMs   = std::clamp (p.delayMs, minBaseDelayMs, maxBaseDelayMs);
        target.feedback  = std::clamp (p.feedback, -maxFeedback, maxFeedback);
        target.widthDeg  = std::clamp (p.widthDeg, 0.0f, 180.0f);
        target.mix       = std::clamp (p.mix, 0.0f, 1.0f);
        target.drive     = std::clamp (p.drive, 0.0f, 1.0f);
        target.lowCutHz  = std::clamp (p.lowCutHz, minLowCutHz, maxLowCutHz);
        target.highCutHz = std::clamp (p.highCutHz, minHighCutHz, maxHighCutHz);
        target.midCutDb  = std::clamp (p.midCutDb, 0.0f, maxMidCutDb);
        target.midFreqHz = std::clamp (p.midFreqHz, minMidFreqHz, maxMidFreqHz);
    }

    // Jump straight to the target values (used after loading a preset / on prepare)
    void snapToTarget()
    {
        current = target;
        updateFilters (true);
    }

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
            updateFilters (false);

            const float widthRad = current.widthDeg * 0.017453292519943295f;
            const float wetGain = current.mix;
            const float dryGain = 1.0f - current.mix;

            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float in = channelData[ch][i];

                const float offset = (ch == 1) ? widthRad : 0.0f;
                const float lfo = (float) std::sin (lfoPhase + offset);

                const float delayMs = current.delayMs + current.depthMs * 0.5f * (1.0f + lfo);
                const float delayed = readDelay (ch, delayMs * msToSamples);

                float toWrite = in + current.feedback * delayed;
                // Safety net: never let a NaN/inf from the host poison the delay line
                if (! std::isfinite (toWrite))
                    toWrite = 0.0f;
                buffers[(size_t) ch][(size_t) writePos] = toWrite;

                // The drive path runs through the oversampler, which adds a fixed delay.
                // Feed it a slightly earlier read so it lines up exactly with 'delayed'.
                const float early = readDelay (ch, delayMs * msToSamples - driveLatency);

                const float wet = shapeWet (chanState[(size_t) ch], delayed, early);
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

    // ---- Saturation curve, public so tests can compare against it ----------

    // log(cosh(u)), written so it never overflows for large u
    static double logCosh (double u)
    {
        const double a = std::abs (u);
        return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453;
    }

    // Gain that keeps a -12 dBFS signal at about the same level at any drive
    static float driveMakeup (float inputGain)
    {
        return 0.25f / std::tanh (0.25f * inputGain);
    }

private:
    // ---- Wet-path tone shaping -------------------------------------------

    // Topology-preserving state-variable filter (Cytomic / A. Simper). Stays
    // stable and click-free while its frequency is being moved.
    struct SvfCoeffs { float a1 = 1, a2 = 0, a3 = 0, m0 = 1, m1 = 0, m2 = 0; };
    struct SvfState  { float ic1 = 0, ic2 = 0; };

    struct ChannelState
    {
        SvfState lowCut, midCut, highCut;
        Oversampler2x oversampler;
        double prevDriven = 0.0;   // previous saturator input (oversampled), for anti-aliasing
        double prevLogCosh = 0.0;  // logCosh (prevDriven), cached
    };

    static float runSvf (const SvfCoeffs& c, SvfState& s, float v0)
    {
        const float v3 = v0 - s.ic2;
        const float v1 = c.a1 * s.ic1 + c.a2 * v3;
        const float v2 = s.ic2 + c.a2 * s.ic1 + c.a3 * v3;
        s.ic1 = 2.0f * v1 - s.ic1;
        s.ic2 = 2.0f * v2 - s.ic2;
        return c.m0 * v0 + c.m1 * v1 + c.m2 * v2;
    }

    SvfCoeffs makeSvf (float hz, float k) const
    {
        const float nyquistSafe = (float) (0.45 * sr);
        const float g = (float) std::tan (3.141592653589793 * std::min (hz, nyquistSafe) / sr);
        SvfCoeffs c;
        c.a1 = 1.0f / (1.0f + g * (g + k));
        c.a2 = g * c.a1;
        c.a3 = g * c.a2;
        return c;
    }

    void updateFilters (bool force)
    {
        if (force || differs (current.drive, builtDrive))
        {
            driveGain = std::pow (10.0f, current.drive * maxDriveDb / 20.0f);
            driveMakeupGain = driveMakeup (driveGain);
            builtDrive = current.drive;
        }
        if (force || differs (current.lowCutHz, builtLowCut))
        {
            const float k = 1.4142135f;   // Butterworth, 12 dB/octave
            lowCutCoeffs = makeSvf (current.lowCutHz, k);
            lowCutCoeffs.m0 = 1.0f; lowCutCoeffs.m1 = -k; lowCutCoeffs.m2 = -1.0f;
            builtLowCut = current.lowCutHz;
        }
        if (force || differs (current.highCutHz, builtHighCut))
        {
            highCutCoeffs = makeSvf (current.highCutHz, 1.4142135f);
            highCutCoeffs.m0 = 0.0f; highCutCoeffs.m1 = 0.0f; highCutCoeffs.m2 = 1.0f;
            builtHighCut = current.highCutHz;
        }
        if (force || differs (current.midCutDb, builtMidCut) || differs (current.midFreqHz, builtMidFreq))
        {
            const float A = std::pow (10.0f, -current.midCutDb / 40.0f);   // bell, negative gain
            const float k = 1.0f / (midCutQ * A);
            midCutCoeffs = makeSvf (current.midFreqHz, k);
            midCutCoeffs.m0 = 1.0f; midCutCoeffs.m1 = k * (A * A - 1.0f); midCutCoeffs.m2 = 0.0f;
            builtMidCut = current.midCutDb;
            builtMidFreq = current.midFreqHz;
        }
    }

    // Saturates one oversampled sample. First-order antiderivative anti-aliasing
    // (ADAA) averages tanh between samples instead of point-sampling it.
    static double adaaTanh (double u, double& prev, double& prevF)
    {
        const double f = logCosh (u);
        const double du = u - prev;
        const double out = std::abs (du) > 1.0e-5 ? (f - prevF) / du
                                                  : std::tanh (0.5 * (u + prev));
        prev = u;
        prevF = f;
        return out;
    }

    // x: the delayed signal; early: the same signal read 'driveLatency' samples sooner
    float shapeWet (ChannelState& s, float x, float early) const
    {
        // The saturator always runs (2x oversampled + ADAA) so it is warmed up and
        // perfectly in time when Drive is turned up; at 0 % its output is simply not used.
        float a, b;
        s.oversampler.upsample (early, a, b);
        a = (float) adaaTanh ((double) (driveGain * a), s.prevDriven, s.prevLogCosh) * driveMakeupGain;
        b = (float) adaaTanh ((double) (driveGain * b), s.prevDriven, s.prevLogCosh) * driveMakeupGain;
        const float shaped = s.oversampler.downsample (a, b);

        // Drive blends clean -> saturated, so 0 % is exactly the clean signal
        float y = x + current.drive * (shaped - x);

        // Low Cut fully down and High Cut fully up mean "off": the filter is skipped,
        // so the extremes are a true bypass. Their states are kept in the condition a
        // running filter would have, so switching them back on never clicks.
        if (current.lowCutHz > minLowCutHz)
            y = runSvf (lowCutCoeffs, s.lowCut, y);
        else
            s.lowCut = {};                       // high-pass at rest: passes the signal as-is

        if (current.midCutDb > 0.0f)
            y = runSvf (midCutCoeffs, s.midCut, y);
        else
            s.midCut = {};                       // bell at rest

        if (current.highCutHz < maxHighCutHz)
            y = runSvf (highCutCoeffs, s.highCut, y);
        else
            s.highCut = { 0.0f, y };             // low-pass settled on the current sample

        return y;
    }

    // ---- Delay line ----------------------------------------------------------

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

    // ---- Parameter smoothing -------------------------------------------------

    // Exact "has this value changed?" test, written without == on floats
    static bool differs (float a, float b) { return a < b || a > b; }

    static void step (float& value, float targetValue, float maxStep)
    {
        const float diff = targetValue - value;
        value = (std::abs (diff) <= maxStep) ? targetValue : value + std::copysign (maxStep, diff);
    }

    // Frequencies glide in octaves, so a sweep sounds even across the range
    static void stepOctaves (float& hz, float targetHz, float maxOctaves)
    {
        if (! differs (hz, targetHz))
            return;
        float o = std::log2 (hz);
        step (o, std::log2 (targetHz), maxOctaves);
        hz = (std::abs (o - std::log2 (targetHz)) < 1.0e-6f) ? targetHz : std::exp2 (o);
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
        step (current.drive,    target.drive,    smoothingStep);
        step (current.midCutDb, target.midCutDb, maxMidCutDb * smoothingStep);
        stepOctaves (current.midFreqHz, target.midFreqHz, std::log2 (maxMidFreqHz / minMidFreqHz) * smoothingStep);
        stepOctaves (current.lowCutHz,  target.lowCutHz,  std::log2 (maxLowCutHz / minLowCutHz) * smoothingStep);
        stepOctaves (current.highCutHz, target.highCutHz, std::log2 (maxHighCutHz / minHighCutHz) * smoothingStep);
    }

    static constexpr double smoothingSeconds = 0.05;
    // Oversampler delay + ADAA's half-sample (at 2x) delay, in base-rate samples
    static constexpr float driveLatency = Oversampler2x::latencySamples + 0.25f;

    Params target, current;
    std::vector<float> buffers[maxChannels];
    ChannelState chanState[maxChannels];
    SvfCoeffs lowCutCoeffs, midCutCoeffs, highCutCoeffs;
    float builtLowCut = -1.0f, builtHighCut = -1.0f, builtMidCut = -1.0f, builtMidFreq = -1.0f, builtDrive = -1.0f;
    float driveGain = 1.0f, driveMakeupGain = 1.0f;
    double sr = 44100.0;
    int channels = 2;
    int bufferSize = 0;
    int writePos = 0;
    double lfoPhase = 0.0;
    float smoothingStep = 0.0f;
};
