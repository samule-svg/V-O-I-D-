#pragma once

// Unison: stacks 2-8 slightly detuned copies ("voices") of the sound and spreads
// them across the stereo field, like a synth's unison or a studio micro-pitch
// doubler. No JUCE dependency, so it can be unit-tested (see tests/UnisonEngineTests.cpp).
//
// Each voice is a delay-line pitch shifter: two read heads sweep a short buffer
// at the detuned speed, crossfaded with sin^2 windows that always sum to one.
// For the small shifts unison uses (up to +-50 cents) each head takes seconds to
// sweep the 50 ms buffer, so crossfades are rare and inaudible (the warble that
// rules this method out for big intervals doesn't arise here). Voices also get
// slightly different base delays so they don't line up with each other.
//
//   Voices: 2..8      Detune: 0..50 cents (outer voices at +-Detune, the rest evenly between)
//   Spread: 0..1      stereo width of the voices (0 = all centre)
//   Blend:  0..1      0 = original only, 1 = unison voices only

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

class UnisonEngine
{
public:
    static constexpr int minVoices = 2;
    static constexpr int maxVoices = 8;
    static constexpr float maxDetuneCents = 50.0f;
    static constexpr int maxChannels = 2;

    struct Params
    {
        bool  enabled = false;
        int   voices = 4;
        float detuneCents = 12.0f;
        float spread = 0.7f;
        float blend = 0.5f;
    };

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = std::clamp (numChannels, 1, maxChannels);
        windowSamples = (float) (windowSeconds * sr);
        for (int v = 0; v < maxVoices; ++v)
            baseDelay[(size_t) v] = (float) ((firstDelaySeconds + v * delayStepSeconds) * sr);
        bufferSize = (int) std::ceil (baseDelay[maxVoices - 1] + windowSamples) + 8;
        buffer.assign ((size_t) bufferSize, 0.0f);

        smoothingStep = (float) (1.0 / (smoothingSeconds * sr));
        current = target;
        level = target.enabled ? 1.0f : 0.0f;
        ratio.fill (1.0);
        updateVoiceTargets();
        for (int v = 0; v < maxVoices; ++v)
        {
            gainL[(size_t) v] = targetL[(size_t) v];
            gainR[(size_t) v] = targetR[(size_t) v];
            gainMono[(size_t) v] = targetMono[(size_t) v];
        }
        reset();
    }

    void reset()
    {
        std::fill (buffer.begin(), buffer.end(), 0.0f);
        writePos = 0;
        // Start the voices at different points in their sweep so they never crossfade together
        for (int v = 0; v < maxVoices; ++v)
            phase[(size_t) v] = (double) v / maxVoices;
    }

    void setParams (const Params& p)
    {
        target.enabled = p.enabled;
        target.voices = std::clamp (p.voices, minVoices, maxVoices);
        target.detuneCents = std::clamp (p.detuneCents, 0.0f, maxDetuneCents);
        target.spread = std::clamp (p.spread, 0.0f, 1.0f);
        target.blend = std::clamp (p.blend, 0.0f, 1.0f);
    }

    void snapToTarget()
    {
        current = target;
        level = target.enabled ? 1.0f : 0.0f;
        updateVoiceTargets();
        gainL = targetL; gainR = targetR; gainMono = targetMono;
    }

    // Detune of voice v (cents) for a given voice count: outer voices at +-detune
    static float voiceDetune (int v, int voices, float detuneCents)
    {
        return voices < 2 ? 0.0f : detuneCents * (2.0f * (float) v / (float) (voices - 1) - 1.0f);
    }

    // Pan position of voice v (-1 left .. +1 right)
    static float voicePan (int v, int voices, float spread)
    {
        return voices < 2 ? 0.0f : spread * (2.0f * (float) v / (float) (voices - 1) - 1.0f);
    }

    void process (float* const* channelData, int numChannels, int numSamples)
    {
        if (bufferSize == 0)
            return;
        numChannels = std::min (numChannels, channels);

        for (int i = 0; i < numSamples; ++i)
        {
            smooth();

            // Voices are built from the mono sum (the original keeps its own stereo image)
            float source = channelData[0][i];
            if (numChannels > 1)
                source = 0.5f * (source + channelData[1][i]);
            buffer[(size_t) writePos] = std::isfinite (source) ? source : 0.0f;

            if (level > 0.0f)
            {
                float sumL = 0.0f, sumR = 0.0f, sumMono = 0.0f;
                for (int v = 0; v < maxVoices; ++v)
                {
                    const size_t sv = (size_t) v;
                    if (gainL[sv] <= 0.0f && gainR[sv] <= 0.0f && gainMono[sv] <= 0.0f && targetMono[sv] <= 0.0f)
                        continue;   // voice switched off and faded out on every output

                    const double p1 = phase[sv];
                    const double p2 = p1 + 0.5 - std::floor (p1 + 0.5);
                    const float s1 = (float) std::sin (pi * p1);
                    const float g1 = s1 * s1;
                    const float voice = g1 * read (baseDelay[sv] + (float) p1 * windowSamples)
                                      + (1.0f - g1) * read (baseDelay[sv] + (float) p2 * windowSamples);
                    sumL += gainL[sv] * voice;
                    sumR += gainR[sv] * voice;
                    sumMono += gainMono[sv] * voice;
                }

                const float wet = current.blend * level;
                if (numChannels == 1)
                {
                    channelData[0][i] = channelData[0][i] * (1.0f - wet) + sumMono * wet;
                }
                else
                {
                    channelData[0][i] = channelData[0][i] * (1.0f - wet) + sumL * wet;
                    channelData[1][i] = channelData[1][i] * (1.0f - wet) + sumR * wet;
                }
            }

            // Advance every voice's read heads at its detuned speed (even when off, so
            // turning unison on is seamless)
            for (int v = 0; v < maxVoices; ++v)
            {
                double& ph = phase[(size_t) v];
                ph += (1.0 - ratio[(size_t) v]) / (double) windowSamples;
                ph -= std::floor (ph);
            }

            if (++writePos >= bufferSize)
                writePos = 0;
        }
    }

private:
    float read (float delaySamples) const
    {
        float readPos = (float) writePos - delaySamples;
        if (readPos < 0.0f)
            readPos += (float) bufferSize;
        int i1 = (int) readPos;
        const float t = readPos - (float) i1;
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

    static void step (float& v, float t, float maxStep)
    {
        const float d = t - v;
        v = std::abs (d) <= maxStep ? t : v + std::copysign (maxStep, d);
    }

    static bool differs (float a, float b) { return a < b || a > b; }

    // Per-voice pan gains and pitch ratios for the current settings
    void updateVoiceTargets()
    {
        const int n = current.voices;
        // Equal-power pan, scaled so each channel keeps the input's level whatever the voice count
        const float norm = std::sqrt (2.0f / (float) n);
        for (int v = 0; v < maxVoices; ++v)
        {
            const size_t sv = (size_t) v;
            if (v < n)
            {
                const float angle = (voicePan (v, n, current.spread) + 1.0f) * 0.25f * (float) pi;
                targetL[sv] = norm * std::cos (angle);
                targetR[sv] = norm * std::sin (angle);
                targetMono[sv] = 1.0f / std::sqrt ((float) n);
                ratio[sv] = std::pow (2.0, (double) voiceDetune (v, n, current.detuneCents) / 1200.0);
            }
            else
            {
                targetL[sv] = targetR[sv] = targetMono[sv] = 0.0f;
            }
        }
        builtVoices = n;
        builtDetune = current.detuneCents;
        builtSpread = current.spread;
    }

    void smooth()
    {
        step (level, target.enabled ? 1.0f : 0.0f, smoothingStep);
        step (current.blend, target.blend, smoothingStep);
        step (current.spread, target.spread, smoothingStep);
        step (current.detuneCents, target.detuneCents, maxDetuneCents * smoothingStep);
        current.voices = target.voices;

        if (current.voices != builtVoices || differs (current.detuneCents, builtDetune) || differs (current.spread, builtSpread))
            updateVoiceTargets();

        // Voices fade in/out and pan smoothly (changing the voice count never clicks)
        for (int v = 0; v < maxVoices; ++v)
        {
            const size_t sv = (size_t) v;
            step (gainL[sv], targetL[sv], smoothingStep);
            step (gainR[sv], targetR[sv], smoothingStep);
            step (gainMono[sv], targetMono[sv], smoothingStep);
        }
    }

    static constexpr double pi = 3.141592653589793;
    static constexpr double windowSeconds = 0.050;
    static constexpr double firstDelaySeconds = 0.003;
    static constexpr double delayStepSeconds = 0.0023;
    static constexpr double smoothingSeconds = 0.03;

    Params target, current;
    std::vector<float> buffer;
    std::array<float, maxVoices> baseDelay {}, gainL {}, gainR {}, gainMono {}, targetL {}, targetR {}, targetMono {};
    std::array<double, maxVoices> phase {}, ratio {};
    double sr = 44100.0;
    float windowSamples = 2205.0f, smoothingStep = 0.0f, level = 0.0f;
    float builtDetune = -1.0f, builtSpread = -1.0f;
    int builtVoices = -1, channels = 2, bufferSize = 0, writePos = 0;
};
