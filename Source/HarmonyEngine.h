#pragma once

// Whammy-style harmony: adds a pitch-shifted copy of the input on top of the
// unchanged input, like a second guitar. Each of the nine settings is a pair of
// intervals; the Pedal control bends the harmony note from the first interval
// (heel) to the second (toe). No JUCE dependency, so it can be unit-tested
// (see tests/HarmonyEngineTests.cpp).
//
// The shifter is a phase vocoder: it cuts the sound into overlapping frames,
// measures the exact frequency of every partial with an FFT, moves each partial
// to its shifted frequency and rebuilds the sound. Every note of a chord lands on
// the right pitch, with no warble. Latency: fftSize - hop samples (~32 ms).

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

class HarmonyEngine
{
public:
    static constexpr int numIntervals = 9;
    static constexpr int maxChannels  = 2;

    struct Interval
    {
        const char* heelName;   // pedal heel-down (back) interval
        const char* toeName;    // pedal toe-down (forward) interval
        int heelSemitones;
        int toeSemitones;
    };

    // The HARMONY column of the pedal, top to bottom. Semitones follow the interval
    // names in the pedal's manual (3rd below = minor third, 7th above = major seventh).
    static const std::array<Interval, numIntervals>& intervals()
    {
        static const std::array<Interval, numIntervals> list {{
            { "OCT",  "OCT", -12, +12 },   // oct down  / oct up
            { "5TH",  "4TH",  -7,  -5 },   // 5th down  / 4th down
            { "4TH",  "3RD",  -5,  -3 },   // 4th down  / minor 3rd down
            { "5TH",  "7TH",  +7, +11 },   // 5th up    / major 7th up
            { "5TH",  "6TH",  +7,  +9 },   // 5th up    / major 6th up
            { "4TH",  "5TH",  +5,  +7 },   // 4th up    / 5th up
            { "3RD",  "4TH",  +4,  +5 },   // major 3rd up / 4th up
            { "b3RD", "3RD",  +3,  +4 },   // minor 3rd up / major 3rd up
            { "2ND",  "3RD",  +2,  +4 },   // 2nd up    / major 3rd up
        }};
        return list;
    }

    struct Params
    {
        bool  enabled = false;
        int   interval = 0;      // index into intervals()
        float pedal = 0.0f;      // 0 = heel, 1 = toe
    };

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = std::clamp (numChannels, 1, maxChannels);

        // Keep ~23 Hz frequency resolution at any sample rate: 2048 up to 48 kHz,
        // 4096 at 88.2/96 kHz, 8192 at 176.4/192 kHz
        fftOrder = 11;
        while (fftOrder < 13 && sr / (double) (1 << fftOrder) > 24.0)
            ++fftOrder;
        fftSize = 1 << fftOrder;
        hop = fftSize / overlap;
        latency = fftSize - hop;
        numBins = fftSize / 2 + 1;

        window.resize ((size_t) fftSize);
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * pi * i / fftSize));   // periodic Hann

        twiddles.resize ((size_t) fftSize / 2);
        for (int i = 0; i < fftSize / 2; ++i)
            twiddles[(size_t) i] = std::polar (1.0f, (float) (-2.0 * pi * i / fftSize));
        bitReversed.resize ((size_t) fftSize);
        for (int i = 0; i < fftSize; ++i)
        {
            int r = 0;
            for (int b = 0; b < fftOrder; ++b)
                if (i & (1 << b)) r |= 1 << (fftOrder - 1 - b);
            bitReversed[(size_t) i] = r;
        }
        spectrum.resize ((size_t) fftSize);
        anaMag.resize ((size_t) numBins);
        anaFreq.resize ((size_t) numBins);
        anaPhase.resize ((size_t) numBins);
        peaks.reserve ((size_t) numBins);

        for (auto& c : state)
        {
            c.inFifo.assign ((size_t) fftSize, 0.0f);
            c.outFifo.assign ((size_t) fftSize, 0.0f);
            c.accum.assign ((size_t) fftSize * 2, 0.0f);
            c.lastPhase.assign ((size_t) numBins, 0.0);
            c.sumPhase.assign ((size_t) numBins, 0.0);
        }

        smoothingStep = (float) (1.0 / (smoothingSeconds * sr));
        fadeStep = (float) (1.0 / (fadeSeconds * sr));
        pedal = targetPedal;
        level = targetLevel;
        reset();
    }

    void reset()
    {
        for (auto& c : state)
        {
            std::fill (c.inFifo.begin(), c.inFifo.end(), 0.0f);
            std::fill (c.outFifo.begin(), c.outFifo.end(), 0.0f);
            std::fill (c.accum.begin(), c.accum.end(), 0.0f);
            std::fill (c.lastPhase.begin(), c.lastPhase.end(), 0.0);
            std::fill (c.sumPhase.begin(), c.sumPhase.end(), 0.0);
        }
        rover = latency;
    }

    void setParams (const Params& p)
    {
        targetLevel = p.enabled ? 1.0f : 0.0f;
        interval = std::clamp (p.interval, 0, numIntervals - 1);
        targetPedal = std::clamp (p.pedal, 0.0f, 1.0f);
    }

    void snapToTarget()
    {
        pedal = targetPedal;
        level = targetLevel;
    }

    // Shift by any amount instead of the pedal's intervals (the Quantum Jumps panel uses the
    // shifter this way). Takes effect at the next frame, without gliding.
    void setFreeShift (float semitones)
    {
        freeShift = std::isfinite (semitones) ? semitones : 0.0f;
        useFreeShift = true;
    }

    // Current shift in semitones (heel interval -> toe interval as the pedal moves)
    float currentSemitones() const
    {
        if (useFreeShift)
            return freeShift;
        const auto& iv = intervals()[(size_t) interval];
        return (float) iv.heelSemitones + pedal * (float) (iv.toeSemitones - iv.heelSemitones);
    }

    int getLatencySamples() const { return latency; }

    // Adds the harmony to each channel in place. While off (and faded out) the
    // input passes through bit-for-bit; the shifter keeps running so turning
    // harmony on is instant and click-free.
    void process (float* const* channelData, int numChannels, int numSamples)
    {
        if (fftSize == 0)
            return;
        numChannels = std::min (numChannels, channels);

        for (int i = 0; i < numSamples; ++i)
        {
            stepToward (pedal, targetPedal, smoothingStep);
            stepToward (level, targetLevel, fadeStep);

            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& c = state[(size_t) ch];
                const float in = channelData[ch][i];
                c.inFifo[(size_t) rover] = std::isfinite (in) ? in : 0.0f;
                const float harmony = c.outFifo[(size_t) (rover - latency)];
                if (level > 0.0f)
                    channelData[ch][i] = in + level * harmony;
            }

            if (++rover >= fftSize)
            {
                rover = latency;
                const float ratio = (float) std::pow (2.0, (double) currentSemitones() / 12.0);
                for (int ch = 0; ch < numChannels; ++ch)
                    processFrame (state[(size_t) ch], ratio);
            }
        }
    }

private:
    struct ChannelState
    {
        std::vector<float> inFifo, outFifo, accum;
        std::vector<double> lastPhase, sumPhase;
    };

    static void stepToward (float& v, float target, float maxStep)
    {
        const float d = target - v;
        v = std::abs (d) <= maxStep ? target : v + std::copysign (maxStep, d);
    }

    void fft (bool inverse)
    {
        for (int size = 2; size <= fftSize; size <<= 1)
        {
            const int half = size / 2, step = fftSize / size;
            for (int start = 0; start < fftSize; start += size)
                for (int j = 0; j < half; ++j)
                {
                    auto w = twiddles[(size_t) (j * step)];
                    if (inverse) w = std::conj (w);
                    auto& a = spectrum[(size_t) (start + j)];
                    auto& b = spectrum[(size_t) (start + j + half)];
                    const auto t = b * w;
                    b = a - t;
                    a = a + t;
                }
        }
    }

    void loadBitReversed (const std::vector<std::complex<float>>& src)
    {
        static thread_local std::vector<std::complex<float>> tmp;
        tmp = src;
        for (int i = 0; i < fftSize; ++i)
            spectrum[(size_t) bitReversed[(size_t) i]] = tmp[(size_t) i];
    }

    void processFrame (ChannelState& c, float ratio)
    {
        const double binHz = sr / fftSize;
        const double expected = 2.0 * pi * (double) hop / (double) fftSize;   // phase advance of bin 1 per hop

        // ---- Analysis: exact frequency and level of each bin ----
        for (int i = 0; i < fftSize; ++i)
            spectrum[(size_t) bitReversed[(size_t) i]] = { c.inFifo[(size_t) i] * window[(size_t) i], 0.0f };
        fft (false);

        for (int k = 0; k < numBins; ++k)
        {
            const auto v = spectrum[(size_t) k];
            const double mag = std::abs (v);
            const double phase = std::arg (v);
            double dp = phase - c.lastPhase[(size_t) k] - (double) k * expected;
            c.lastPhase[(size_t) k] = phase;
            dp = std::remainder (dp, 2.0 * pi);                     // wrap to -pi..pi
            anaMag[(size_t) k] = (float) mag;
            anaPhase[(size_t) k] = phase;
            anaFreq[(size_t) k] = (float) (((double) k + dp * overlap / (2.0 * pi)) * binHz);
        }

        // ---- Phase-locked shift (Laroche & Dolson) ----
        // Each spectral peak and the bins around it (its "region") move together by
        // the same number of bins, keeping their phase relationships. This rebuilds
        // each partial at its true level and avoids the hollow "phasey" sound of
        // shifting every bin independently.
        peaks.clear();
        float loudest = 0.0f;
        for (int k = 0; k < numBins; ++k)
            loudest = std::max (loudest, anaMag[(size_t) k]);
        // A peak only has to beat its immediate neighbours: chord notes can sit just
        // two or three bins apart.
        for (int k = 1; k < numBins - 1; ++k)
        {
            const float m = anaMag[(size_t) k];
            if (m > loudest * 1.0e-6f && m > anaMag[(size_t) k - 1] && m >= anaMag[(size_t) k + 1])
                peaks.push_back (k);
        }

        // Advance every bin's synthesis phase at its shifted frequency (peaks use theirs)
        for (int k = 0; k < numBins; ++k)
        {
            double& ph = c.sumPhase[(size_t) k];
            ph = std::remainder (ph + 2.0 * pi * (double) anaFreq[(size_t) k] * ratio * hop / sr, 2.0 * pi);
        }

        std::vector<std::complex<float>>& bins = synthScratch;
        bins.assign ((size_t) fftSize, { 0.0f, 0.0f });
        for (size_t j = 0; j < peaks.size(); ++j)
        {
            const int p = peaks[j];
            const int lo = j == 0 ? 0 : (peaks[j - 1] + p + 1) / 2;
            const int hi = j + 1 == peaks.size() ? numBins - 1 : (p + peaks[j + 1]) / 2;
            const int shift = (int) std::lround ((double) p * ((double) ratio - 1.0));
            const double peakPhase = c.sumPhase[(size_t) p];
            for (int k = lo; k <= hi; ++k)
            {
                const int t = k + shift;
                if (t < 0 || t >= numBins)
                    continue;
                const double phase = peakPhase + (anaPhase[(size_t) k] - anaPhase[(size_t) p]);
                bins[(size_t) t] += std::polar (anaMag[(size_t) k], (float) phase);
            }
        }

        loadBitReversed (bins);
        fft (true);

        // Real part, windowed, overlap-added. Only positive frequencies were rebuilt, so
        // the inverse FFT returns N * (A/2) * window; Hann^2 at 4x overlap sums to 1.5.
        const float scale = 2.0f / (float) fftSize / 1.5f;
        for (int i = 0; i < fftSize; ++i)
            c.accum[(size_t) i] += window[(size_t) i] * spectrum[(size_t) i].real() * scale;

        for (int i = 0; i < hop; ++i)
            c.outFifo[(size_t) i] = c.accum[(size_t) i];
        std::copy (c.accum.begin() + hop, c.accum.end(), c.accum.begin());
        std::fill (c.accum.end() - hop, c.accum.end(), 0.0f);
        std::copy (c.inFifo.begin() + hop, c.inFifo.end(), c.inFifo.begin());
    }

    static constexpr double pi = 3.141592653589793;
    static constexpr int overlap = 4;
    static constexpr double smoothingSeconds = 0.05;   // full pedal sweep can't happen faster than this
    static constexpr double fadeSeconds = 0.02;        // on/off fade

    std::array<ChannelState, maxChannels> state;
    std::vector<float> window, anaMag, anaFreq;
    std::vector<double> anaPhase;
    std::vector<int> peaks;
    std::vector<std::complex<float>> twiddles, spectrum, synthScratch;
    std::vector<int> bitReversed;
    double sr = 44100.0;
    float pedal = 0.0f, targetPedal = 0.0f, level = 0.0f, targetLevel = 0.0f;
    float smoothingStep = 0.0f, fadeStep = 0.0f;
    int interval = 0, channels = 2;
    float freeShift = 0.0f;
    bool useFreeShift = false;
    int fftOrder = 11, fftSize = 0, hop = 0, latency = 0, numBins = 0, rover = 0;
};
