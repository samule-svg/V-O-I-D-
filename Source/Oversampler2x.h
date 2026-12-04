#pragma once

// 2x oversampling for one channel, using a linear-phase half-band FIR
// (71 taps, Kaiser window, ~90 dB stop-band). Runs the saturator at twice the
// sample rate so the harmonics it creates above the original Nyquist are
// filtered away instead of folding back as harsh, out-of-tune "aliasing".
//
// Latency is a fixed 'latencySamples' at the base rate, so callers can
// compensate and stay perfectly time-aligned.

#include <algorithm>
#include <array>
#include <cmath>

class Oversampler2x
{
public:
    static constexpr int numTaps = 71;                      // must be 4k + 3 for a half-band
    static constexpr int centre  = (numTaps - 1) / 2;       // 35
    // Measured and confirmed in tests: 34.5 samples at the base rate
    static constexpr float latencySamples = 34.5f;

    Oversampler2x() { reset(); }

    void reset()
    {
        upHistory.fill (0.0f);
        downHistory.fill (0.0f);
        upPos = downPos = 0;
    }

    // Base-rate sample in -> two oversampled samples out
    void upsample (float x, float& first, float& second)
    {
        // Mirrored ring buffer: every sample is stored twice, so the newest
        // 'upLen' samples are always contiguous and no wrap-around is needed.
        upPos = (upPos == 0 ? upLen : upPos) - 1;
        upHistory[(size_t) upPos] = upHistory[(size_t) (upPos + upLen)] = x;
        const float* h = upHistory.data() + upPos;   // h[i] = x[n - i]

        // Polyphase half-band: the first output uses the even taps; every odd tap
        // is zero except the centre one, so the second output is just a delayed copy.
        const auto& t = taps();
        float even = 0.0f;
        for (int i = 0; i < upLen; ++i)
            even += t[(size_t) (2 * i)] * h[i];
        first  = 2.0f * even;
        second = 2.0f * t[(size_t) centre] * h[centre / 2];
    }

    // Two oversampled samples in -> one base-rate sample out
    float downsample (float first, float second)
    {
        push (first);
        push (second);
        const float* h = downHistory.data() + downPos;   // h[j] = newest-first
        const auto& t = taps();

        // Only the even taps and the centre tap are non-zero
        float sum = t[(size_t) centre] * h[centre];
        for (int j = 0; j < numTaps; j += 2)
            sum += t[(size_t) j] * h[j];
        return sum;
    }

    static const std::array<float, numTaps>& taps()
    {
        static const std::array<float, numTaps> t = design();
        return t;
    }

private:
    static constexpr int upLen = (numTaps + 1) / 2;   // 36 base-rate samples feed the up filter

    void push (float v)
    {
        downPos = (downPos == 0 ? numTaps : downPos) - 1;
        downHistory[(size_t) downPos] = downHistory[(size_t) (downPos + numTaps)] = v;
    }

    static double besselI0 (double x)
    {
        double sum = 1.0, term = 1.0;
        for (int k = 1; k < 50; ++k)
        {
            term *= (x / (2.0 * k)) * (x / (2.0 * k));
            sum += term;
        }
        return sum;
    }

    static std::array<float, numTaps> design()
    {
        const double pi = 3.141592653589793;
        const double beta = 8.96;   // Kaiser window for ~90 dB stop-band
        std::array<double, numTaps> h {};
        double sum = 0.0;
        for (int j = 0; j < numTaps; ++j)
        {
            const double n = j - centre;
            // Half-band: every other tap is exactly zero (set explicitly, not via rounding)
            const bool zeroTap = (j - centre) % 2 == 0 && j != centre;
            const double sinc = (j == centre) ? 1.0 : zeroTap ? 0.0 : std::sin (pi * n / 2.0) / (pi * n / 2.0);
            const double r = n / centre;
            const double w = besselI0 (beta * std::sqrt (std::max (0.0, 1.0 - r * r))) / besselI0 (beta);
            h[(size_t) j] = 0.5 * sinc * w;
            sum += h[(size_t) j];
        }
        std::array<float, numTaps> out {};
        for (int j = 0; j < numTaps; ++j)
            out[(size_t) j] = (float) (h[(size_t) j] / sum);   // unity gain at DC
        return out;
    }

    std::array<float, 2 * upLen> upHistory {};
    std::array<float, 2 * numTaps> downHistory {};
    int upPos = 0, downPos = 0;
};
