#pragma once

// Turns audio into "colours of notes" for the chromesthesia map.
// No JUCE dependency, so it can be unit-tested (see tests/ChromaAnalyzerTests.cpp).
//
// - Runs an FFT over the most recent audio.
// - Adds up the energy of every frequency into its musical note (C, C#, D ... B),
//   ignoring octave: that's the "chroma".
// - Gives every note a colour. Colours follow the circle of fifths
//   (C red -> G orange -> D yellow -> A green -> E cyan ...), so notes that
//   sound good together get neighbouring colours, much like Scriabin's
//   colour-to-key system.

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <limits>
#include <vector>

class ChromaAnalyzer
{
public:
    // The FFT grows with the sample rate so frequency detail stays ~5.4-5.9 Hz
    // (fine enough to separate low notes): 8192 up to 48 kHz, 16384 at 96 kHz, 32768 at 192 kHz.
    static constexpr int   minFftOrder = 13;
    static constexpr int   maxFftOrder = 15;
    static constexpr float chromaMinHz = 100.0f;       // below this, bins are too wide to tell notes apart
    static constexpr float chromaMaxHz = 5000.0f;
    static constexpr float floorDb  = -100.0f;

    ChromaAnalyzer() { setSampleRate (44100.0); }

    void setSampleRate (double newRate)
    {
        if (newRate <= 0.0 || ! (newRate < sampleRate || newRate > sampleRate))   // unchanged
            return;
        sampleRate = newRate;

        fftOrder = minFftOrder;
        while (fftOrder < maxFftOrder && newRate / (double) (1 << fftOrder) > 6.0)
            ++fftOrder;
        fftSize = 1 << fftOrder;
        numBins = fftSize / 2;

        history.assign ((size_t) fftSize, 0.0f);
        writePos = 0;

        window.resize ((size_t) fftSize);
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = 0.5f - 0.5f * (float) std::cos (2.0 * pi * i / (fftSize - 1));

        twiddles.resize ((size_t) fftSize / 2);
        for (int i = 0; i < fftSize / 2; ++i)
            twiddles[(size_t) i] = std::polar (1.0, -2.0 * pi * i / fftSize);

        bitReversed.resize ((size_t) fftSize);
        for (int i = 0; i < fftSize; ++i)
        {
            int r = 0;
            for (int b = 0; b < fftOrder; ++b)
                if (i & (1 << b)) r |= 1 << (fftOrder - 1 - b);
            bitReversed[(size_t) i] = r;
        }

        work.resize ((size_t) fftSize);
        levelDb.assign ((size_t) numBins, floorDb);

        buildNoteTable();
    }

    // Tuning reference: the frequency of A4 (440 Hz standard). Every note name,
    // colour and cents reading follows it.
    static constexpr float minReferenceHz = 415.0f;
    static constexpr float maxReferenceHz = 466.0f;

    void setReferenceHz (float hz)
    {
        hz = std::clamp (hz, minReferenceHz, maxReferenceHz);
        if (! (hz < referenceHz || hz > referenceHz))   // unchanged
            return;
        referenceHz = hz;
        buildNoteTable();
    }

    float getReferenceHz() const { return referenceHz; }

    int getFftSize() const { return fftSize; }

    double getSampleRate() const { return sampleRate; }

    // Feed new audio (any amount). Only the newest fftSize samples are kept.
    void pushSamples (const float* data, int n)
    {
        for (int i = 0; i < n; ++i)
        {
            history[(size_t) writePos] = data[i];
            if (++writePos == fftSize) writePos = 0;
        }
    }

    // Analyse the newest audio. 'release' (0..1) is how much of the previous
    // chroma survives each call, so the colours fade out smoothly instead of flickering.
    void analyse (float release = 0.85f)
    {
        // Oldest-to-newest, windowed, into bit-reversed order for the FFT
        for (int i = 0; i < fftSize; ++i)
        {
            const float s = history[(size_t) ((writePos + i) % fftSize)] * window[(size_t) i];
            work[(size_t) bitReversed[(size_t) i]] = { (double) s, 0.0 };
        }
        fft();

        // Scale so a full-scale sine reads 0 dB (Hann window: |X| = A * N / 4)
        const double scale = 4.0 / fftSize;
        std::array<double, 12> energy {};
        for (int k = 1; k < numBins; ++k)
        {
            const double mag = std::abs (work[(size_t) k]) * scale;
            levelDb[(size_t) k] = (float) std::max ((double) floorDb, 20.0 * std::log10 (mag + 1.0e-12));

            if (const int pc = binPitchClass[(size_t) k]; pc >= 0)
                energy[(size_t) pc] += mag * mag;
        }
        levelDb[0] = floorDb;

        // Energy -> 0..1 brightness on a dB scale (-70 dB = dark, 0 dB = full)
        for (int pc = 0; pc < 12; ++pc)
        {
            // Hann main lobe spreads a sine's energy by 1.5x; undo that so a pure tone reads its true level
            const double amp = std::sqrt (energy[(size_t) pc] / 1.5);
            const double db  = 20.0 * std::log10 (amp + 1.0e-12);
            const float  target = (float) std::clamp ((db + 70.0) / 70.0, 0.0, 1.0);

            float& c = chroma[(size_t) pc];
            c = std::max (target, c * release);   // jump up instantly, fade down slowly
        }
    }

    // 0..1 brightness of a note (0 = C ... 11 = B)
    float getChroma (int pitchClass) const { return chroma[(size_t) ((pitchClass % 12 + 12) % 12)]; }

    int getDominantPitchClass() const
    {
        return (int) (std::max_element (chroma.begin(), chroma.end()) - chroma.begin());
    }

    // Level (dB, 0 = full-scale sine) at any frequency, interpolated between bins
    float getLevelDbAt (float hz) const
    {
        const float pos = hz * (float) fftSize / (float) sampleRate;
        if (pos < 1.0f || pos >= (float) (numBins - 1))
            return floorDb;
        const int k = (int) pos;
        const float t = pos - (float) k;
        return levelDb[(size_t) k] + t * (levelDb[(size_t) k + 1] - levelDb[(size_t) k]);
    }

    // The frequency of the spectral peak that 'hz' sits on (walks uphill from hz's
    // FFT bin, then refines with parabolic interpolation). Used to colour a whole
    // note's line in one colour instead of striping it across neighbouring notes.
    float getPeakHzNear (float hz) const
    {
        const float pos = hz * (float) fftSize / (float) sampleRate;
        if (pos < 2.0f || pos >= (float) (numBins - 2))
            return hz;

        int k = (int) std::lround (pos);
        for (int i = 0; i < 8; ++i)
        {
            if (levelDb[(size_t) k + 1] > levelDb[(size_t) k])      ++k;
            else if (levelDb[(size_t) k - 1] > levelDb[(size_t) k]) --k;
            else break;
            if (k < 1 || k >= numBins - 1)
                return hz;
        }

        const float a = levelDb[(size_t) k - 1], b = levelDb[(size_t) k], c = levelDb[(size_t) k + 1];
        const float denom = a - 2.0f * b + c;
        const float offset = denom < 0.0f ? std::clamp (0.5f * (a - c) / denom, -0.5f, 0.5f) : 0.0f;
        return ((float) k + offset) * (float) sampleRate / (float) fftSize;
    }

    float binToHz (int bin) const { return (float) (bin * sampleRate / fftSize); }

    // ---- Note helpers --------------------------------------------------------

    // Nearest note to a frequency: 0 = C, 1 = C# ... 9 = A ... 11 = B
    static int pitchClassOf (float hz, float referenceA4 = 440.0f)
    {
        const double midi = 69.0 + 12.0 * std::log2 ((double) hz / (double) referenceA4);
        const int nearest = (int) std::lround (midi);
        return ((nearest % 12) + 12) % 12;
    }

    // How far a frequency is from its nearest note, in cents (-50 .. +50)
    static float centsFromNearestNote (float hz, float referenceA4 = 440.0f)
    {
        const double midi = 69.0 + 12.0 * std::log2 ((double) hz / (double) referenceA4);
        return (float) ((midi - std::round (midi)) * 100.0);
    }

    // Frequency of C in a given octave (C4 = middle C) under a reference
    static float cFrequency (int octave, float referenceA4 = 440.0f)
    {
        return referenceA4 * (float) std::pow (2.0, (double) (12 * (octave - 4) - 9) / 12.0);
    }

    // The note this analyzer would call 'hz', using its own reference
    int noteOf (float hz) const { return pitchClassOf (hz, referenceHz); }

    // How sharp (+) or flat (-) the strongest note is against the reference, in cents.
    // Returns NaN when nothing clear is playing.
    float getDominantCents() const
    {
        const int pc = getDominantPitchClass();
        if (getChroma (pc) < 0.05f)
            return std::numeric_limits<float>::quiet_NaN();

        int best = -1;
        for (int k = 1; k < numBins; ++k)
            if (binPitchClass[(size_t) k] == pc && (best < 0 || levelDb[(size_t) k] > levelDb[(size_t) best]))
                best = k;
        if (best < 0 || levelDb[(size_t) best] < -70.0f)
            return std::numeric_limits<float>::quiet_NaN();

        const float peakHz = getPeakHzNear (binToHz (best));
        if (pitchClassOf (peakHz, referenceHz) != pc)   // peak sits across a note boundary
            return std::numeric_limits<float>::quiet_NaN();
        return centsFromNearestNote (peakHz, referenceHz);
    }

    // Colour hue (0..1) of a note, arranged around the circle of fifths so
    // musically close notes get close colours. C = 0 (red).
    static float hueOf (int pitchClass)
    {
        const int stepOnCircleOfFifths = (((pitchClass % 12 + 12) % 12) * 7) % 12;
        return (float) stepOnCircleOfFifths / 12.0f;
    }

    static const char* noteName (int pitchClass)
    {
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return names[((pitchClass % 12) + 12) % 12];
    }

private:
    void fft()
    {
        for (int size = 2; size <= fftSize; size <<= 1)
        {
            const int half = size / 2, step = fftSize / size;
            for (int start = 0; start < fftSize; start += size)
                for (int j = 0; j < half; ++j)
                {
                    auto& a = work[(size_t) (start + j)];
                    auto& b = work[(size_t) (start + j + half)];
                    const auto t = b * twiddles[(size_t) (j * step)];
                    b = a - t;
                    a = a + t;
                }
        }
    }

    void buildNoteTable()
    {
        // Which note each FFT bin belongs to (-1 = outside the note range)
        binPitchClass.assign ((size_t) numBins, -1);
        for (int k = 1; k < numBins; ++k)
        {
            const float hz = binToHz (k);
            if (hz >= chromaMinHz && hz <= chromaMaxHz)
                binPitchClass[(size_t) k] = pitchClassOf (hz, referenceHz);
        }
    }

    static constexpr double pi = 3.141592653589793;
    float referenceHz = 440.0f;

    double sampleRate = 0.0;
    int fftOrder = minFftOrder, fftSize = 1 << minFftOrder, numBins = fftSize / 2;
    std::vector<float> history, window, levelDb;
    std::vector<std::complex<double>> work, twiddles;
    std::vector<int> bitReversed, binPitchClass;
    std::array<float, 12> chroma {};
    int writePos = 0;
};
