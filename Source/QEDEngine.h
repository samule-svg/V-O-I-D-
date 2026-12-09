#pragma once

// QED: your sound scatters off electrons (Compton scattering), the basic process of quantum
// electrodynamics. No JUCE dependency, so it can be unit-tested (see tests/QEDEngineTests.cpp).
//
// Every partial of the sound is treated as a stream of photons with energy h f. A photon that
// bounces off a free electron at angle theta gives some of its energy to the electron, so it
// comes out lower in pitch, exactly as Compton measured in 1923:
//
//     1/f' = 1/f + (1 - cos theta) / fc          (lambda' - lambda = lambda_c (1 - cos theta))
//
// fc = m c^2 / h is the electron's Compton frequency: the panel's Mass. Partials far below it
// barely move (the classical, Thomson limit); partials near it drop a long way, and high ones
// drop more than low ones, so a chord is bent out of shape rather than transposed.
//
// How much light reaches the detector at each angle is the Klein-Nishina formula, the first
// result of QED proper (1929):
//
//     dsigma/dOmega = (r_e^2 / 2) P^2 (P + 1/P - sin^2 theta),      P = f'/f
//
// so scattered high partials come out softer than the classical theory says: the sound darkens
// as it shifts.
//
// Coupling is the optical depth tau of the electron cloud: how many times, on average, a photon
// scatters on its way through. Light that scatters n times has n shifts added up
// (1/f_n = 1/f + n (1 - cos theta)/fc); the chance of n scatterings is Poisson, tau^n e^-tau / n!.
// Thick clouds smear each note into a falling ladder of lower and lower copies.
//
// In stereo there are two detectors, at theta + Aperture (left) and theta - Aperture (right),
// so they hear different shifts. The detectors sit off the beam: what you hear at full Mix is
// only scattered light.
//
// The shifting is done in the frequency domain (a phase vocoder, as in the Harmony section):
// each partial's exact frequency is measured and moved to where Compton's formula sends it.
// The scattered sound arrives ~32 ms late (one FFT frame).
//
//   Mass 100..20000 Hz   Angle 0..180 deg   Aperture 0..60 deg   Coupling (tau) 0.05..4   Mix 0..1

#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

class QEDEngine
{
public:
    static constexpr float minMassHz = 100.0f, maxMassHz = 20000.0f;
    static constexpr float maxAngleDeg = 180.0f, maxApertureDeg = 60.0f;
    static constexpr float minCoupling = 0.05f, maxCoupling = 4.0f;
    static constexpr int   maxOrder = 4;          // up to four scatterings
    static constexpr int   maxChannels = 2;
    static constexpr int   numShown = 8;          // partials reported to the view
    static constexpr double pi = 3.141592653589793;

    struct Params
    {
        bool  enabled = false;
        float massHz = 2000.0f;
        float angleDeg = 90.0f;
        float apertureDeg = 15.0f;
        float coupling = 0.5f;
        float mix = 0.5f;
    };

    // ---- The physics ---------------------------------------------------------------------------

    // Frequency after n scatterings at this angle (radians), each one the Compton shift
    static double scatteredHz (double hz, double massHz, double angle, int order = 1)
    {
        if (hz <= 0.0 || massHz <= 0.0)
            return hz;
        return 1.0 / (1.0 / hz + (double) order * (1.0 - std::cos (angle)) / massHz);
    }

    // Klein-Nishina photon cross-section at this angle, relative to the classical (Thomson) one
    // at the same angle; P = f'/f. 1 in the classical limit (P = 1), smaller as P falls.
    static double photonRatio (double P, double angle)
    {
        const double c = std::cos (angle), s2 = 1.0 - c * c;
        return P * P * (P + 1.0 / P - s2) / (1.0 + c * c);
    }

    // The same for the energy that reaches the detector (each photon carries P of its energy)
    static double energyRatio (double P, double angle) { return P * photonRatio (P, angle); }

    // Total Klein-Nishina cross-section over the Thomson one, for photon energy eps = f / fc
    static double totalCrossSection (double eps)
    {
        if (eps < 1.0e-3)
            return 1.0 - 2.0 * eps + 5.2 * eps * eps;   // series: 1 - 2 eps + 26/5 eps^2
        const double a = 1.0 + 2.0 * eps, l = std::log (a);
        return 0.75 * ((1.0 + eps) / (eps * eps * eps) * (2.0 * eps * (1.0 + eps) / a - l)
                       + l / (2.0 * eps) - (1.0 + 3.0 * eps) / (a * a));
    }

    // Share of the scattered light that scattered exactly n times (Poisson, n = 1..maxOrder)
    static double orderWeight (int n, double tau)
    {
        if (n < 1 || n > maxOrder)
            return 0.0;
        double term = 1.0, sum = 0.0, mine = 0.0;
        for (int k = 1; k <= maxOrder; ++k)
        {
            term *= tau / (double) k;   // tau^k / k!
            sum += term;
            if (k == n) mine = term;
        }
        return sum > 0.0 ? mine / sum : (n == 1 ? 1.0 : 0.0);
    }

    // Energy (relative to the input) that a partial at hz carries to a detector at this angle
    // after n scatterings: the Poisson share times the Klein-Nishina factor of every bounce
    static double scatteredEnergy (double hz, double massHz, double angle, int n, double tau)
    {
        double weight = orderWeight (n, tau), f = hz;
        for (int k = 0; k < n && weight > 0.0; ++k)
        {
            const double next = scatteredHz (f, massHz, angle);
            weight *= energyRatio (f > 0.0 ? next / f : 1.0, angle);
            f = next;
        }
        return weight;
    }

    // Detector angle (radians) for an output channel: two detectors in stereo, one in mono
    static double detectorAngle (double angleDeg, double apertureDeg, int channel, int numChannels)
    {
        const double side = numChannels < 2 ? 0.0 : (channel == 0 ? 1.0 : -1.0);
        return std::clamp (angleDeg + side * apertureDeg, 0.0, 180.0) * pi / 180.0;
    }

    static double tailSeconds() { return 0.1; }   // one FFT frame (at most ~46 ms)

    // ---- Audio ---------------------------------------------------------------------------------

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = std::clamp (numChannels, 1, maxChannels);

        fftOrder = 11;   // ~23 Hz resolution at any rate, as in HarmonyEngine
        while (fftOrder < 13 && sr / (double) (1 << fftOrder) > 24.0)
            ++fftOrder;
        fftSize = 1 << fftOrder;
        hop = fftSize / overlap;
        latency = fftSize - hop;
        numBins = fftSize / 2 + 1;

        window.resize ((size_t) fftSize);
        for (int i = 0; i < fftSize; ++i)
            window[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * pi * i / fftSize));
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
        spectrum.assign ((size_t) fftSize, {});
        synth.assign ((size_t) fftSize, {});
        anaMag.assign ((size_t) numBins, 0.0f);
        anaFreq.assign ((size_t) numBins, 0.0f);
        anaPhase.assign ((size_t) numBins, 0.0);
        peaks.reserve ((size_t) numBins);
        for (auto& c : state)
        {
            c.inFifo.assign ((size_t) fftSize, 0.0f);
            c.outFifo.assign ((size_t) fftSize, 0.0f);
            c.accum.assign ((size_t) fftSize * 2, 0.0f);
            c.lastPhase.assign ((size_t) numBins, 0.0);
            for (auto& s : c.sumPhase)
                s.assign ((size_t) numBins, 0.0);
        }
        mixStep = (float) (1.0 / (0.03 * sr));
        glideCoeff = 1.0 - std::exp (-(double) hop / (0.05 * sr));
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
            for (auto& s : c.sumPhase)
                std::fill (s.begin(), s.end(), 0.0);
        }
        rover = latency;
        current = target;
        level = target.enabled ? 1.0f : 0.0f;
        running = false;
        shownCount = 0;
    }

    void setParams (const Params& p)
    {
        target.enabled = p.enabled;
        target.massHz = std::clamp (finiteOr (p.massHz, 2000.0f), minMassHz, maxMassHz);
        target.angleDeg = std::clamp (finiteOr (p.angleDeg, 90.0f), 0.0f, maxAngleDeg);
        target.apertureDeg = std::clamp (finiteOr (p.apertureDeg, 15.0f), 0.0f, maxApertureDeg);
        target.coupling = std::clamp (finiteOr (p.coupling, 0.5f), minCoupling, maxCoupling);
        target.mix = std::clamp (finiteOr (p.mix, 0.0f), 0.0f, 1.0f);
    }

    void snapToTarget()
    {
        current = target;
        level = target.enabled ? 1.0f : 0.0f;
    }

    void process (float* const* channelData, int numChannels, int numSamples)
    {
        if (fftSize == 0)
            return;
        numChannels = std::min (numChannels, channels);
        for (int i = 0; i < numSamples; ++i)
        {
            step (level, target.enabled ? 1.0f : 0.0f);
            step (current.mix, target.mix);
            if (level <= 0.0f && ! target.enabled)
            {
                if (running)
                    reset();   // off and faded out: forget everything, the input passes untouched
                continue;
            }
            running = true;

            const float w = current.mix * level;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                auto& c = state[(size_t) ch];
                const float in = channelData[ch][i];
                c.inFifo[(size_t) rover] = std::isfinite (in) ? in : 0.0f;
                if (w > 0.0f)
                    channelData[ch][i] = in * (1.0f - w) + c.outFifo[(size_t) (rover - latency)] * w;
            }

            if (++rover >= fftSize)
            {
                rover = latency;
                glideTowardTarget();
                for (int ch = 0; ch < numChannels; ++ch)
                    processFrame (state[(size_t) ch], detectorAngle (current.angleDeg, current.apertureDeg, ch, numChannels), ch == 0);
            }
        }
    }

    // For the panel's view and readout
    Params getCurrent() const { return current; }
    int getLatencySamples() const { return latency; }
    int getShownCount() const { return shownCount; }
    double getShownHz (int k) const { return shownHz[(size_t) std::clamp (k, 0, numShown - 1)]; }
    float getShownLevel (int k) const { return shownLevel[(size_t) std::clamp (k, 0, numShown - 1)]; }

private:
    struct ChannelState
    {
        std::vector<float> inFifo, outFifo, accum;
        std::vector<double> lastPhase;
        std::array<std::vector<double>, maxOrder> sumPhase;   // synthesis phase, per scattering order
    };

    static float finiteOr (float v, float fallback) { return std::isfinite (v) ? v : fallback; }

    void step (float& v, float t) const
    {
        const float d = t - v;
        v = std::abs (d) <= mixStep ? t : v + std::copysign (mixStep, d);
    }

    void glideTowardTarget()
    {
        const double g = glideCoeff;
        current.massHz = (float) std::exp (std::log ((double) current.massHz) + g * (std::log ((double) target.massHz) - std::log ((double) current.massHz)));
        current.angleDeg += (float) g * (target.angleDeg - current.angleDeg);
        current.apertureDeg += (float) g * (target.apertureDeg - current.apertureDeg);
        current.coupling += (float) g * (target.coupling - current.coupling);
        current.enabled = target.enabled;
    }

    void fft (std::vector<std::complex<float>>& data, bool inverse) const
    {
        for (int size = 2; size <= fftSize; size <<= 1)
        {
            const int half = size / 2, stride = fftSize / size;
            for (int start = 0; start < fftSize; start += size)
                for (int j = 0; j < half; ++j)
                {
                    auto w = twiddles[(size_t) (j * stride)];
                    if (inverse) w = std::conj (w);
                    auto& a = data[(size_t) (start + j)];
                    auto& b = data[(size_t) (start + j + half)];
                    const auto t = b * w;
                    b = a - t;
                    a = a + t;
                }
        }
    }

    void processFrame (ChannelState& c, double angle, bool report)
    {
        const double binHz = sr / fftSize;
        const double expected = 2.0 * pi * (double) hop / (double) fftSize;
        const double mass = (double) current.massHz, tau = (double) current.coupling;

        // ---- Analysis: the exact frequency and level of every bin ----
        for (int i = 0; i < fftSize; ++i)
            spectrum[(size_t) bitReversed[(size_t) i]] = { c.inFifo[(size_t) i] * window[(size_t) i], 0.0f };
        fft (spectrum, false);
        float loudest = 0.0f;
        for (int k = 0; k < numBins; ++k)
        {
            const auto v = spectrum[(size_t) k];
            const double phase = std::arg (v);
            const double dp = std::remainder (phase - c.lastPhase[(size_t) k] - (double) k * expected, 2.0 * pi);
            c.lastPhase[(size_t) k] = phase;
            anaMag[(size_t) k] = std::abs (v);
            anaPhase[(size_t) k] = phase;
            anaFreq[(size_t) k] = (float) (((double) k + dp * overlap / (2.0 * pi)) * binHz);
            loudest = std::max (loudest, anaMag[(size_t) k]);
        }

        // Every bin's synthesis phase runs on at its scattered frequency, for each order
        for (int n = 0; n < maxOrder; ++n)
            for (int k = 0; k < numBins; ++k)
            {
                const double f = (double) anaFreq[(size_t) k];
                const double out = f > 1.0 ? scatteredHz (f, mass, angle, n + 1) : f;
                double& ph = c.sumPhase[(size_t) n][(size_t) k];
                ph = std::remainder (ph + 2.0 * pi * out * hop / sr, 2.0 * pi);
            }

        peaks.clear();
        for (int k = 1; k < numBins - 1; ++k)
        {
            const float m = anaMag[(size_t) k];
            if (m > loudest * 1.0e-6f && m > anaMag[(size_t) k - 1] && m >= anaMag[(size_t) k + 1])
                peaks.push_back (k);
        }

        // ---- Scatter: each partial (a peak and the bins around it) moves as a block to where
        // Compton sends it, once per order, at the strength Klein-Nishina and Poisson give.
        // Orders that land on the same bin (no shift at theta = 0) are merged into one, with
        // their energies added, so they can never cancel each other.
        std::fill (synth.begin(), synth.end(), std::complex<float> {});
        for (size_t j = 0; j < peaks.size(); ++j)
        {
            const int p = peaks[j];
            const int lo = j == 0 ? 0 : (peaks[j - 1] + p + 1) / 2;
            const int hi = j + 1 == peaks.size() ? numBins - 1 : (p + peaks[j + 1]) / 2;
            const double f = std::max (1.0, (double) anaFreq[(size_t) p]);

            std::array<int, maxOrder> shift {};
            std::array<double, maxOrder> energy {};
            for (int n = 0; n < maxOrder; ++n)
            {
                shift[(size_t) n] = (int) std::lround ((scatteredHz (f, mass, angle, n + 1) - f) / binHz);   // keep the partial's true place within its bins
                energy[(size_t) n] = scatteredEnergy (f, mass, angle, n + 1, tau);
            }
            for (int n = 0; n < maxOrder; ++n)
            {
                if (energy[(size_t) n] <= 0.0)
                    continue;
                double e = energy[(size_t) n];
                for (int m = n + 1; m < maxOrder; ++m)
                    if (shift[(size_t) m] == shift[(size_t) n])
                    {
                        e += energy[(size_t) m];
                        energy[(size_t) m] = 0.0;
                    }
                const float amp = (float) std::sqrt (e);
                const double peakPhase = c.sumPhase[(size_t) n][(size_t) p];
                for (int k = lo; k <= hi; ++k)
                {
                    const int t = k + shift[(size_t) n];
                    if (t < 0 || t >= numBins)
                        continue;
                    const double phase = peakPhase + (anaPhase[(size_t) k] - anaPhase[(size_t) p]);
                    synth[(size_t) t] += std::polar (anaMag[(size_t) k] * amp, (float) phase);
                }
            }
        }

        if (report)
            reportPeaks();

        // ---- Back to sound ----
        for (int i = 0; i < fftSize; ++i)
            spectrum[(size_t) bitReversed[(size_t) i]] = synth[(size_t) i];
        fft (spectrum, true);
        const float scale = 2.0f / (float) fftSize / 1.5f;   // positive frequencies only; Hann^2 at 4x overlap sums to 1.5
        for (int i = 0; i < fftSize; ++i)
            c.accum[(size_t) i] += window[(size_t) i] * spectrum[(size_t) i].real() * scale;
        for (int i = 0; i < hop; ++i)
            c.outFifo[(size_t) i] = c.accum[(size_t) i];
        std::copy (c.accum.begin() + hop, c.accum.end(), c.accum.begin());
        std::fill (c.accum.end() - hop, c.accum.end(), 0.0f);
        std::copy (c.inFifo.begin() + hop, c.inFifo.end(), c.inFifo.begin());
    }

    // The loudest few incoming partials, with their levels (sine amplitude), for the view
    void reportPeaks()
    {
        std::array<int, numShown> best {};
        int count = 0;
        for (int p : peaks)
        {
            if (anaMag[(size_t) p] * 4.0f / (float) fftSize < 1.0e-4f)
                continue;   // below -80 dBFS: not worth drawing
            int pos = count;
            if (count < numShown)
                ++count;
            else if (anaMag[(size_t) best[(size_t) numShown - 1]] >= anaMag[(size_t) p])
                continue;
            else
                pos = numShown - 1;   // replaces the quietest so far
            while (pos > 0 && anaMag[(size_t) best[(size_t) pos - 1]] < anaMag[(size_t) p])
            {
                best[(size_t) pos] = best[(size_t) pos - 1];
                --pos;
            }
            best[(size_t) pos] = p;
        }
        shownCount = count;
        for (int k = 0; k < count; ++k)
        {
            shownHz[(size_t) k] = (double) anaFreq[(size_t) best[(size_t) k]];
            shownLevel[(size_t) k] = anaMag[(size_t) best[(size_t) k]] * 4.0f / (float) fftSize;   // Hann: peak = A N / 4
        }
    }

    static constexpr int overlap = 4;

    Params target, current;
    std::array<ChannelState, maxChannels> state;
    std::vector<float> window, anaMag, anaFreq;
    std::vector<double> anaPhase;
    std::vector<int> peaks;
    std::vector<std::complex<float>> twiddles, spectrum, synth;
    std::vector<int> bitReversed;
    std::array<double, numShown> shownHz {};
    std::array<float, numShown> shownLevel {};
    double sr = 44100.0, glideCoeff = 0.0;
    float mixStep = 0.0f, level = 0.0f;
    int channels = 2, fftOrder = 11, fftSize = 0, hop = 0, latency = 0, numBins = 0, rover = 0, shownCount = 0;
    bool running = false;
};
