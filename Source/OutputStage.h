#pragma once

// The plugin's last stage: the global Mix (blend between the completely untouched
// input and the fully processed sound) and the Master output level.
// No JUCE dependency, so it can be unit-tested (see tests/OutputStageTests.cpp).

#include <algorithm>
#include <cmath>

class OutputStage
{
public:
    static constexpr float minMasterDb = -24.0f;
    static constexpr float maxMasterDb = 12.0f;

    struct Params
    {
        float mix = 1.0f;        // 0 = untouched input, 1 = fully processed
        float masterDb = 0.0f;   // output level
    };

    void prepare (double sampleRate)
    {
        step = (float) (1.0 / (smoothingSeconds * sampleRate));
        mix = targetMix;
        gain = targetGain;
    }

    void setParams (const Params& p)
    {
        targetMix = std::clamp (p.mix, 0.0f, 1.0f);
        targetGain = std::pow (10.0f, std::clamp (p.masterDb, minMasterDb, maxMasterDb) / 20.0f);
    }

    void snapToTarget()
    {
        mix = targetMix;
        gain = targetGain;
    }

    // processed: the plugin's output so far (written in place); dry: the untouched input
    void process (float* const* processed, const float* const* dry, int numChannels, int numSamples)
    {
        // Nothing to do at the defaults (100 % mix, 0 dB): leave the audio bit-for-bit alone
        if (isUnity (mix) && isUnity (targetMix) && isUnity (gain) && isUnity (targetGain))
            return;

        for (int i = 0; i < numSamples; ++i)
        {
            moveToward (mix, targetMix);
            moveToward (gain, targetGain);
            for (int ch = 0; ch < numChannels; ++ch)
                processed[ch][i] = (dry[ch][i] * (1.0f - mix) + processed[ch][i] * mix) * gain;
        }
    }

private:
    static bool isUnity (float v) { return ! (v < 1.0f || v > 1.0f); }

    void moveToward (float& v, float target) const
    {
        const float d = target - v;
        v = std::abs (d) <= step ? target : v + std::copysign (step, d);
    }

    static constexpr double smoothingSeconds = 0.03;
    float mix = 1.0f, targetMix = 1.0f, gain = 1.0f, targetGain = 1.0f, step = 0.0f;
};
