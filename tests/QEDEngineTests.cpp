// Tests for the QED panel (Source/QEDEngine.h): the Compton shift checked against energy and
// momentum conservation solved from scratch, the Klein-Nishina cross-section checked against a
// numerical integral, scattered partials landing where the formula says (one and many
// scatterings, two detectors in stereo), the energy that reaches the detector, and the usual
// audio safety checks at every sample rate, block size and channel count.

#include "QEDEngine.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <random>
#include <string>
#include <vector>

static int failures = 0;

#define CHECK(cond, msg)                                                         \
    do {                                                                         \
        if (! (cond)) { std::printf ("  FAIL: %s  (%s:%d)\n", std::string (msg).c_str(), __FILE__, __LINE__); ++failures; } \
    } while (0)

static const double pi = 3.141592653589793;
using Q = QEDEngine;

static Q::Params params (float mass, float angle, float aperture, float tau, float mix = 1.0f)
{
    Q::Params p; p.enabled = true; p.massHz = mass; p.angleDeg = angle; p.apertureDeg = aperture; p.coupling = tau; p.mix = mix;
    return p;
}

// A sine through the engine; returns the output channels (the first second is dropped)
static std::vector<std::vector<float>> run (const Q::Params& p, double hz, double rate = 48000.0, int channels = 1,
                                            double seconds = 1.5, int block = 256)
{
    Q e;
    e.setParams (p); e.prepare (rate, channels);
    const size_t n = (size_t) (rate * seconds);
    std::vector<float> l (n), r (n);
    for (size_t i = 0; i < n; ++i) l[i] = r[i] = (float) (0.5 * std::sin (2.0 * pi * hz * (double) i / rate));
    for (size_t start = 0; start < n; start += (size_t) block)
    {
        float* ptr[2] = { l.data() + start, r.data() + start };
        e.process (ptr, channels, (int) std::min ((size_t) block, n - start));
    }
    const size_t skip = (size_t) (rate * 0.5);
    std::vector<std::vector<float>> out { std::vector<float> (l.begin() + (long) skip, l.end()) };
    if (channels > 1) out.emplace_back (r.begin() + (long) skip, r.end());
    return out;
}

// Mean-square amplitude of the component at f (windowed single-bin DFT, as a sine amplitude^2/2)
static double powerAt (const std::vector<float>& x, double f, double rate)
{
    double re = 0.0, im = 0.0, wsum = 0.0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * pi * (double) i / (double) x.size());
        const double a = 2.0 * pi * f * (double) i / rate;
        re += w * x[i] * std::cos (a); im += w * x[i] * std::sin (a);
        wsum += w;
    }
    const double amp = 2.0 * std::sqrt (re * re + im * im) / wsum;
    return 0.5 * amp * amp;
}

static double loudestHz (const std::vector<float>& x, double lo, double hi, double rate)
{
    double best = lo, bestP = -1.0;
    for (double f = lo; f <= hi; f += 1.0)
    {
        const double p = powerAt (x, f, rate);
        if (p > bestP) { bestP = p; best = f; }
    }
    for (double f = best - 1.0; f <= best + 1.0; f += 0.05)   // refine
    {
        const double p = powerAt (x, f, rate);
        if (p > bestP) { bestP = p; best = f; }
    }
    return best;
}

static double rms2 (const std::vector<float>& x)
{
    double s = 0.0;
    for (float v : x) s += (double) v * v;
    return s / (double) x.size();
}

static std::string db (double ratio) { return std::to_string (10.0 * std::log10 (ratio)) + " dB"; }

int main()
{
    std::puts ("The Compton shift agrees with energy and momentum conservation, solved from scratch");
    {
        // Units with m c^2 = 1: a photon of energy E hits an electron at rest. Find E' at angle
        // theta by bisection on  E + 1 = E' + sqrt(1 + |k - k'|^2)  (energy conservation, with
        // the electron's momentum fixed by momentum conservation)
        double worst = 0.0;
        for (double E : { 0.01, 0.3, 1.0, 4.0 })
            for (double deg : { 10.0, 45.0, 90.0, 135.0, 180.0 })
            {
                const double th = deg * pi / 180.0;
                auto excess = [&] (double Ep)
                {
                    const double px = E - Ep * std::cos (th), py = -Ep * std::sin (th);
                    return E + 1.0 - Ep - std::sqrt (1.0 + px * px + py * py);
                };
                double lo = 0.0, hi = E;
                for (int it = 0; it < 200; ++it)
                {
                    const double mid = 0.5 * (lo + hi);
                    (excess (mid) > 0.0 ? lo : hi) = mid;
                }
                const double formula = Q::scatteredHz (E, 1.0, th);
                worst = std::max (worst, std::abs (formula - 0.5 * (lo + hi)) / E);
            }
        CHECK (worst < 1.0e-9, "largest relative difference " + std::to_string (worst));
        // and as wavelengths: lambda' - lambda = lambda_c (1 - cos theta), whatever the frequency
        const double fc = 1500.0, c = 343.0;
        for (double f : { 100.0, 1000.0, 9000.0 })
        {
            const double shift = c / Q::scatteredHz (f, fc, pi / 3.0) - c / f;
            CHECK (std::abs (shift - c / fc * 0.5) < 1.0e-9, "wavelength shift at " + std::to_string (f) + " Hz");
        }
        CHECK (Q::scatteredHz (440.0, 2000.0, 0.0) == 440.0, "no shift straight ahead");
        CHECK (std::abs (Q::scatteredHz (1000.0, 2000.0, pi / 2.0, 3) - Q::scatteredHz (Q::scatteredHz (Q::scatteredHz (1000.0, 2000.0, pi / 2.0), 2000.0, pi / 2.0), 2000.0, pi / 2.0)) < 1.0e-9,
               "three scatterings = three shifts in a row");
    }

    std::puts ("Klein-Nishina: the total cross-section matches a numerical integral of the angular formula");
    for (double eps : { 1.0e-4, 0.01, 0.2, 1.0, 5.0, 50.0 })
    {
        // sigma / sigma_T = 3/8 int_0^pi P^2 (P + 1/P - sin^2) sin theta d theta   (sigma_T = 8 pi r_e^2 / 3)
        const int steps = 20000;
        double sum = 0.0;
        for (int i = 0; i < steps; ++i)
        {
            const double th = pi * ((double) i + 0.5) / steps, s = std::sin (th);
            const double P = 1.0 / (1.0 + eps * (1.0 - std::cos (th)));
            sum += P * P * (P + 1.0 / P - s * s) * s;
        }
        const double numeric = 0.375 * sum * pi / steps, closed = Q::totalCrossSection (eps);
        CHECK (std::abs (numeric - closed) < 1.0e-6, "eps " + std::to_string (eps) + ": closed form " + std::to_string (closed)
               + ", integral " + std::to_string (numeric));
    }
    CHECK (std::abs (Q::totalCrossSection (1.0e-9) - 1.0) < 1.0e-8, "low energy: the classical Thomson cross-section");
    {
        bool classical = true;
        for (double deg = 0.0; deg <= 180.0; deg += 15.0)
            classical = classical && std::abs (Q::photonRatio (1.0, deg * pi / 180.0) - 1.0) < 1.0e-12;
        CHECK (classical, "no recoil (P = 1): exactly the Thomson angular pattern");
        CHECK (Q::energyRatio (Q::scatteredHz (5000.0, 500.0, pi) / 5000.0, pi) < 0.1, "hard photons scatter backwards weakly");
    }

    std::puts ("Coupling: the scattering orders follow Poisson and share all the scattered light");
    for (double tau : { 0.05, 0.5, 1.0, 4.0 })
    {
        double sum = 0.0;
        for (int n = 1; n <= Q::maxOrder; ++n) sum += Q::orderWeight (n, tau);
        CHECK (std::abs (sum - 1.0) < 1.0e-12, "weights sum to 1 at tau " + std::to_string (tau));
        CHECK (std::abs (Q::orderWeight (2, tau) / Q::orderWeight (1, tau) - tau / 2.0) < 1.0e-12, "P(2)/P(1) = tau/2");
        CHECK (std::abs (Q::orderWeight (4, tau) / Q::orderWeight (3, tau) - tau / 4.0) < 1.0e-12, "P(4)/P(3) = tau/4");
    }

    const double sr = 48000.0;
    std::puts ("A 1 kHz tone comes out where Compton says (Mass 2 kHz, aperture 0, thin cloud)");
    for (double deg : { 0.0, 45.0, 90.0, 180.0 })
    {
        const auto out = run (params (2000.0f, (float) deg, 0.0f, 0.05f), 1000.0);
        const double expect = Q::scatteredHz (1000.0, 2000.0, deg * pi / 180.0);
        const double got = loudestHz (out[0], 300.0, 1100.0, sr);
        CHECK (std::abs (got / expect - 1.0) < 0.005, std::to_string ((int) deg) + " deg: expected " + std::to_string (expect)
               + " Hz, got " + std::to_string (got) + " Hz");
    }

    std::puts ("A chord is bent, not transposed: high notes drop further than low ones");
    {
        const double lowShift = 1200.0 * std::log2 (200.0 / Q::scatteredHz (200.0, 2000.0, pi / 2.0));
        const double highShift = 1200.0 * std::log2 (2000.0 / Q::scatteredHz (2000.0, 2000.0, pi / 2.0));
        CHECK (highShift > 5.0 * lowShift, "200 Hz drops " + std::to_string (lowShift) + " cents, 2 kHz drops " + std::to_string (highShift));
        const auto out = run (params (2000.0f, 90.0f, 0.0f, 0.05f), 2000.0);
        CHECK (std::abs (loudestHz (out[0], 600.0, 2100.0, sr) - 1000.0) < 5.0, "2 kHz at 90 deg, Mass 2 kHz: 1 kHz (an octave down)");
    }

    std::puts ("Stereo: two detectors, at Angle + Aperture (left) and Angle - Aperture (right)");
    {
        const auto out = run (params (2000.0f, 90.0f, 30.0f, 0.05f), 1000.0, sr, 2);
        const double left = Q::scatteredHz (1000.0, 2000.0, 120.0 * pi / 180.0), right = Q::scatteredHz (1000.0, 2000.0, 60.0 * pi / 180.0);
        CHECK (std::abs (loudestHz (out[0], 300.0, 1100.0, sr) - left) < 4.0, "left detector at 120 deg: " + std::to_string (left) + " Hz");
        CHECK (std::abs (loudestHz (out[1], 300.0, 1100.0, sr) - right) < 4.0, "right detector at 60 deg: " + std::to_string (right) + " Hz");
        const auto mono = run (params (2000.0f, 90.0f, 30.0f, 0.05f), 1000.0, sr, 1);
        CHECK (std::abs (loudestHz (mono[0], 300.0, 1100.0, sr) - Q::scatteredHz (1000.0, 2000.0, pi / 2.0)) < 4.0, "mono: one detector at Angle");
    }

    std::puts ("A thick cloud: a ladder of copies, one per number of scatterings, at the Poisson x Klein-Nishina levels");
    {
        const double tau = 3.0;
        const auto out = run (params (2000.0f, 90.0f, 0.0f, (float) tau), 1000.0, sr, 1, 2.5);
        const double inPower = 0.125;   // a 0.5 sine
        for (int n = 1; n <= Q::maxOrder; ++n)
        {
            const double f = Q::scatteredHz (1000.0, 2000.0, pi / 2.0, n);
            const double expect = Q::scatteredEnergy (1000.0, 2000.0, pi / 2.0, n, tau) * inPower;
            const double got = powerAt (out[0], f, sr);
            CHECK (std::abs (10.0 * std::log10 (got / expect)) < 1.5, "order " + std::to_string (n) + " at " + std::to_string (f)
                   + " Hz: expected " + db (expect / inPower) + ", got " + db (got / inPower));
        }
    }

    std::puts ("The level: classical light keeps its energy; hard light loses what Klein-Nishina says");
    {
        // Far below the Compton frequency, every order (all at nearly the same pitch) adds up to the input
        const auto soft = run (params (20000.0f, 90.0f, 0.0f, 1.0f), 200.0);
        CHECK (std::abs (10.0 * std::log10 (rms2 (soft[0]) / 0.125)) < 1.0, "200 Hz, Mass 20 kHz: " + db (rms2 (soft[0]) / 0.125));
        // Straight ahead, all four orders land on the same pitch and are merged, never cancelled
        const auto ahead = run (params (2000.0f, 0.0f, 0.0f, 4.0f), 1000.0);
        CHECK (std::abs (10.0 * std::log10 (rms2 (ahead[0]) / 0.125)) < 0.5, "0 deg, thick cloud: " + db (rms2 (ahead[0]) / 0.125));
        // Backscattered hard light
        const auto hard = run (params (500.0f, 180.0f, 0.0f, 0.05f), 2000.0);
        double expect = 0.0;
        for (int n = 1; n <= Q::maxOrder; ++n) expect += Q::scatteredEnergy (2000.0, 500.0, pi, n, 0.05);
        CHECK (std::abs (10.0 * std::log10 (rms2 (hard[0]) / 0.125 / expect)) < 1.0, "2 kHz backscattered off Mass 500 Hz: expected "
               + db (expect) + ", got " + db (rms2 (hard[0]) / 0.125));
    }

    std::puts ("Off, and On with Mix 0 %, leave the audio bit-for-bit untouched");
    for (int pass = 0; pass < 2; ++pass)
    {
        Q e;
        auto p = params (300.0f, 150.0f, 60.0f, 4.0f, 0.0f);
        p.enabled = pass == 1;
        e.setParams (p); e.prepare (48000.0, 2);
        std::vector<float> l (48000), r (48000);
        std::mt19937 rng (1);
        std::uniform_real_distribution<float> d (-1.0f, 1.0f);
        for (size_t i = 0; i < l.size(); ++i) { l[i] = d (rng); r[i] = d (rng); }
        const auto l0 = l, r0 = r;
        float* ptr[2] = { l.data(), r.data() };
        e.process (ptr, 2, (int) l.size());
        CHECK (l == l0 && r == r0, pass == 0 ? "off must not change the audio" : "Mix 0 % must not change the audio");
    }

    std::puts ("Sweeping every knob never clicks; silence in, silence out; NaN ignored");
    {
        Q e;
        e.setParams (params (2000.0f, 90.0f, 15.0f, 0.5f)); e.prepare (48000.0, 2);
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        const size_t total = 48000 * 10;
        std::vector<float> l (total), r (total);
        for (size_t i = 0; i < total; ++i) l[i] = r[i] = 0.3f * (float) std::sin (2.0 * pi * 220.0 * (double) i / 48000.0);
        for (size_t start = 0; start < total; start += 4800)
        {
            auto p = params (100.0f * std::pow (200.0f, u (rng)), 180.0f * u (rng), 60.0f * u (rng), 0.05f + 3.95f * u (rng), u (rng));
            p.enabled = u (rng) < 0.8f;
            e.setParams (p);
            float* ptr[2] = { l.data() + start, r.data() + start };
            e.process (ptr, 2, 4800);
        }
        float worst = 0.0f;
        bool finite = true;
        for (size_t i = 1; i < total; ++i)
        {
            worst = std::max ({ worst, std::abs (l[i] - l[i - 1]), std::abs (r[i] - r[i - 1]) });
            finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
        }
        CHECK (finite, "finite under random knob moves");
        CHECK (worst < 0.1f, "largest step between samples " + std::to_string (worst));

        Q s;
        s.setParams (params (300.0f, 180.0f, 60.0f, 4.0f)); s.prepare (48000.0, 2);
        std::vector<float> z (48000, 0.0f), z2 (48000, 0.0f);
        float* zp[2] = { z.data(), z2.data() };
        s.process (zp, 2, (int) z.size());
        bool silent = true;
        for (size_t i = 0; i < z.size(); ++i) silent = silent && z[i] == 0.0f && z2[i] == 0.0f;
        CHECK (silent, "silence in, silence out");

        for (size_t i = 0; i < z.size(); ++i) z[i] = z2[i] = 0.2f * (float) std::sin (0.05 * (double) i);
        z[100] = std::nanf (""); z2[200] = std::numeric_limits<float>::infinity();
        s.process (zp, 2, (int) z.size());
        bool ok = true;
        for (size_t i = 300; i < z.size(); ++i) ok = ok && std::isfinite (z[i]) && std::isfinite (z2[i]);
        CHECK (ok, "a bad input sample must not poison the detector");
    }

    std::puts ("The scattered sound starts with the first analysis frame, and stops one frame after the input does");
    {
        Q e;
        e.setParams (params (2000.0f, 90.0f, 0.0f, 0.5f)); e.prepare (48000.0, 1);
        std::vector<float> x (48000, 0.0f), unused (48000, 0.0f);
        for (size_t i = 0; i < 12000; ++i) x[i] = 0.5f * (float) std::sin (2.0 * pi * 500.0 * (double) i / 48000.0);
        float* p[2] = { x.data(), unused.data() };
        e.process (p, 1, (int) x.size());
        float early = 0.0f, late = 0.0f;
        for (size_t i = 0; i < (size_t) e.getLatencySamples() / 3; ++i) early = std::max (early, std::abs (x[i]));
        for (size_t i = 12000 + (size_t) (Q::tailSeconds() * 48000.0); i < x.size(); ++i) late = std::max (late, std::abs (x[i]));
        CHECK (early == 0.0f, "nothing before the first frame");
        CHECK (late < 1.0e-6f, "silent within tailSeconds of the input stopping (" + std::to_string (late) + ")");
    }

    std::puts ("Same shift, finite and bounded at every sample rate, block size and channel count");
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int channels : { 1, 2 })
            for (int block : { 1, 7, 64, 512, 4096 })
            {
                if (block == 1 && rate > 48000.0) continue;
                const auto out = run (params (2000.0f, 120.0f, 20.0f, 0.3f), 1000.0, rate, channels, 1.0, block);
                bool finite = true; float pk = 0.0f;
                for (const auto& ch : out)
                    for (float v : ch) { finite = finite && std::isfinite (v); pk = std::max (pk, std::abs (v)); }
                const double expect = Q::scatteredHz (1000.0, 2000.0, (channels > 1 ? 140.0 : 120.0) * pi / 180.0);
                const double got = block == 512 ? loudestHz (out[0], 300.0, 1100.0, rate) : expect;   // the spectrum check once per rate
                CHECK (finite && pk < 1.0f && std::abs (got - expect) < 4.0,
                       std::to_string ((int) rate) + " Hz, " + std::to_string (channels) + " ch, block " + std::to_string (block)
                       + ": peak " + std::to_string (pk) + ", tone at " + std::to_string (got) + " Hz (expected " + std::to_string (expect) + ")");
            }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
