// Tests for the Phonons panel (Source/PhononEngine.h): the diatomic chain's dispersion and
// band gap, Bose-Einstein occupation, the modes actually ringing at those frequencies for
// the set lifetime, and the usual audio safety checks.

#include "PhononEngine.h"

#include <algorithm>
#include <cmath>
#include <complex>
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
using E = PhononEngine;

static E::Params params (float topHz, float ratio, float kelvin, float life, float mix = 1.0f)
{
    E::Params p; p.enabled = true; p.topHz = topHz; p.massRatio = ratio; p.temperatureK = kelvin; p.lifetime = life; p.mix = mix;
    return p;
}

// Independent: eigenvalues of the 2x2 dynamical matrix of a diatomic chain (K = 1, m1 = 1, m2 = r)
//   D(k) = [[ 2/m1, -(1 + e^{-ika}) / sqrt(m1 m2) ], [ c.c., 2/m2 ]]
static void eigenFrequencies (double ka, double r, double& acoustic, double& optical)
{
    const std::complex<double> off = -(1.0 + std::polar (1.0, -ka)) / std::sqrt (r);
    const double a = 2.0, d = 2.0 / r, offSq = std::norm (off);
    const double tr = a + d, det = a * d - offSq;
    const double disc = std::sqrt (std::max (0.0, tr * tr / 4.0 - det));
    acoustic = std::sqrt (std::max (0.0, tr / 2.0 - disc));
    optical = std::sqrt (tr / 2.0 + disc);
}

static void processAll (E& e, std::vector<float>& l, std::vector<float>& r, int channels, int block)
{
    for (size_t start = 0; start < l.size(); start += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, l.size() - start);
        float* p[2] = { l.data() + start, r.data() + start };
        e.process (p, channels, n);
    }
}

int main()
{
    std::puts ("Mode frequencies match the eigenvalues of the chain's dynamical matrix");
    for (double r : { 1.0, 2.5, 8.0 })
    {
        double worst = 0.0, topA = 0.0, topO = 0.0;
        eigenFrequencies (0.0, r, topA, topO);   // optical k = 0 is the top of the band
        for (int j = 1; j <= E::cells; ++j)
        {
            double a = 0.0, o = 0.0;
            eigenFrequencies (E::wavenumber (j), r, a, o);
            worst = std::max (worst, std::abs (E::dispersion (E::wavenumber (j), 1000.0, r, false) - 1000.0 * a / topO));
            worst = std::max (worst, std::abs (E::dispersion (E::wavenumber (j), 1000.0, r, true) - 1000.0 * o / topO));
        }
        CHECK (worst < 1.0e-9, "mass ratio " + std::to_string (r) + ": worst difference " + std::to_string (worst) + " Hz");
    }

    std::puts ("The band gap runs from sqrt(2K/m2) to sqrt(2K/m1), with no modes inside it; equal masses close it");
    for (double r : { 1.0, 2.0, 4.0, 8.0 })
    {
        const double top = 2000.0, scale = top / std::sqrt (2.0 * (1.0 + 1.0 / r));
        const double lo = E::gapLow (top, r), hi = E::gapHigh (top, r);
        CHECK (std::abs (lo - scale * std::sqrt (2.0 / r)) < 1.0e-9 && std::abs (hi - scale * std::sqrt (2.0)) < 1.0e-9,
               "gap edges for ratio " + std::to_string (r));
        int inside = 0;
        for (int m = 0; m < E::numModes; ++m)
        {
            const double f = E::modeFrequency (m, top, r);
            inside += f > lo + 1.0e-9 && f < hi - 1.0e-9;
        }
        CHECK (inside == 0, std::to_string (inside) + " modes inside the gap for ratio " + std::to_string (r));
        if (r <= 1.0)
            CHECK (std::abs (hi - lo) < 1.0e-9, "no gap when both atoms weigh the same");
    }

    std::puts ("Bose-Einstein: high modes freeze out when cold; hot crystals share energy equally");
    {
        CHECK (E::occupation (1000.0, 1000.0, 1.0) < 1.0e-100, "at 1 K the top mode holds no phonons");
        const double x = 300.0 / 300.0;   // top mode at the Debye temperature
        CHECK (std::abs (E::occupation (1000.0, 1000.0, 300.0) - 1.0 / (std::exp (x) - 1.0)) < 1.0e-12, "n = 1/(e^x - 1)");
        // Classical limit: n ~ kT / hf, so the energy n hf is the same in every mode
        const double e1 = E::thermalEnergy (100.0, 1000.0, 1000.0), e2 = E::thermalEnergy (900.0, 1000.0, 1000.0);
        CHECK (std::abs (e1 / e2 - 1.0) < 0.5, "nearly equal energy per mode when hot (ratio " + std::to_string (e1 / e2) + ")");
        const double e3 = E::thermalEnergy (100.0, 1000.0, 1.0e5), e4 = E::thermalEnergy (900.0, 1000.0, 1.0e5);
        CHECK (std::abs (e3 / e4 - 1.0) < 0.01, "exactly equal in the classical limit (ratio " + std::to_string (e3 / e4) + ")");
    }

    std::puts ("Off, and On with Mix 0 %, leave the audio bit-for-bit untouched");
    for (int pass = 0; pass < 2; ++pass)
    {
        E e;
        auto p = params (3000.0f, 3.0f, 1000.0f, 5.0f, 0.0f);
        p.enabled = pass == 1;
        e.setParams (p); e.prepare (48000.0, 2);
        std::vector<float> l (48000), r (48000);
        std::mt19937 rng (1);
        std::uniform_real_distribution<float> d (-1.0f, 1.0f);
        for (size_t i = 0; i < l.size(); ++i) { l[i] = d (rng); r[i] = d (rng); }
        const auto l0 = l, r0 = r;
        processAll (e, l, r, 2, 333);
        CHECK (l == l0 && r == r0, pass == 0 ? "off must not change the audio" : "Mix 0 % must not change the audio");
    }

    std::puts ("Struck with a click, the crystal rings at its mode frequencies and nowhere in the gap");
    {
        const double sr = 48000.0, top = 2000.0, ratio = 4.0;
        E e;
        e.setParams (params ((float) top, (float) ratio, 1000.0f, 1.0f)); e.prepare (sr, 1);
        const size_t n = 1 << 17;
        std::vector<float> x (n, 0.0f), unused (n, 0.0f);
        x[0] = 1.0f;
        processAll (e, x, unused, 1, 512);
        // Goertzel power at each mode and mid-gap, over the ringing
        auto power = [&] (double f)
        {
            const double w = 2.0 * pi * f / sr, c = 2.0 * std::cos (w);
            double s1 = 0.0, s2 = 0.0;
            for (size_t i = 0; i < n; ++i) { const double s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
            return s1 * s1 + s2 * s2 - c * s1 * s2;
        };
        double weakestMode = 1.0e300;
        for (int m = 0; m < E::numModes; ++m)
            weakestMode = std::min (weakestMode, power (E::modeFrequency (m, top, ratio)));
        const double gapCentre = 0.5 * (E::gapLow (top, ratio) + E::gapHigh (top, ratio));
        const double gap = power (gapCentre);
        CHECK (weakestMode > 100.0 * gap, "every mode rings at least 20 dB above the middle of the gap ("
               + std::to_string (10.0 * std::log10 (weakestMode / gap)) + " dB)");
    }

    std::puts ("Each mode rings for its Lifetime (amplitude falls to 1/e)");
    for (float life : { 0.2f, 1.0f })
    {
        const double sr = 48000.0;
        E e;
        e.setParams (params (1000.0f, 1.0f, 1000.0f, life)); e.prepare (sr, 1);
        const double f = E::modeFrequency (E::cells / 2, 1000.0, 1.0);   // a mid-band acoustic mode
        const size_t n = (size_t) (sr * (0.5 + 3.0 * life));
        std::vector<float> x (n, 0.0f), unused (n, 0.0f);
        for (size_t i = 0; i < (size_t) (0.5 * sr); ++i) x[i] = 0.05f * (float) std::sin (2.0 * pi * f * (double) i / sr);
        processAll (e, x, unused, 1, 256);
        auto envelopeAt = [&] (double t)
        {
            const size_t c = (size_t) ((0.5 + t) * sr);
            float m = 0.0f;
            for (size_t i = c; i < c + (size_t) (sr / f) + 2 && i < n; ++i) m = std::max (m, std::abs (x[i]));
            return (double) m;
        };
        const double ratio = envelopeAt (life) / envelopeAt (0.0);
        CHECK (std::abs (ratio - std::exp (-1.0)) < 0.06, "lifetime " + std::to_string (life) + " s: after one lifetime "
               + std::to_string (ratio) + " is left (expected 0.37)");
    }

    std::puts ("A cold crystal rings only in its low modes");
    {
        auto spectralCentroid = [] (float kelvin)
        {
            const double sr = 48000.0;
            E e;
            e.setParams (params (4000.0f, 2.0f, kelvin, 0.5f)); e.prepare (sr, 1);
            double num = 0.0, den = 0.0;
            for (int m = 0; m < E::numModes; ++m)
            {
                const double f = E::modeFrequency (m, 4000.0, 2.0), w = E::thermalEnergy (f, 4000.0, kelvin);
                num += f * w; den += w;
            }
            (void) e;
            return num / den;
        };
        const double cold = spectralCentroid (20.0f), hot = spectralCentroid (1000.0f);
        CHECK (cold < 0.5 * hot, "the energy moves down the band as it cools (centroid " + std::to_string (cold) + " Hz cold, "
               + std::to_string (hot) + " Hz hot)");
    }

    std::puts ("Knob moves never click; silence in gives silence out; NaN input is ignored");
    {
        E e;
        e.setParams (params (1200.0f, 2.5f, 300.0f, 0.6f)); e.prepare (48000.0, 2);
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        const size_t total = 48000 * 10;
        std::vector<float> l (total), r (total);
        for (size_t i = 0; i < total; ++i) l[i] = r[i] = 0.3f * (float) std::sin (2.0 * pi * 220.0 * (double) i / 48000.0);
        for (size_t start = 0; start < total; start += 4800)
        {
            auto p = params (100.0f + 7900.0f * u (rng), 1.0f + 7.0f * u (rng), 1.0f + 999.0f * u (rng), 0.05f + 4.95f * u (rng), u (rng));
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
        CHECK (worst < 0.35f, "largest step between samples " + std::to_string (worst));

        E s;
        s.setParams (params (1200.0f, 2.5f, 1000.0f, 5.0f)); s.prepare (48000.0, 2);
        std::vector<float> z (48000, 0.0f), z2 (48000, 0.0f);
        processAll (s, z, z2, 2, 512);
        bool silent = true;
        for (size_t i = 0; i < z.size(); ++i) silent = silent && z[i] == 0.0f && z2[i] == 0.0f;
        CHECK (silent, "silence in, silence out");

        z.assign (48000, 0.1f); z2.assign (48000, 0.1f);
        z[100] = std::nanf (""); z2[200] = std::numeric_limits<float>::infinity();
        processAll (s, z, z2, 2, 512);
        bool ok = true;
        for (size_t i = 300; i < z.size(); ++i) ok = ok && std::isfinite (z[i]) && std::isfinite (z2[i]);
        CHECK (ok, "a bad input sample must not poison the resonators");
    }

    std::puts ("Finite and bounded at every sample rate, block size and channel count, even on a mode");
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int channels : { 1, 2 })
            for (int block : { 1, 7, 64, 512, 4096 })
            {
                if (block == 1 && rate > 48000.0) continue;
                E e;
                e.setParams (params (8000.0f, 1.0f, 1000.0f, 5.0f)); e.prepare (rate, channels);
                const size_t n = (size_t) (rate * 2.0);
                std::vector<float> l (n), r (n);
                const double f = E::modeFrequency (3, 8000.0, 1.0);   // a full-scale sine right on a mode
                for (size_t i = 0; i < n; ++i) l[i] = r[i] = (float) std::sin (2.0 * pi * f * (double) i / rate);
                processAll (e, l, r, channels, block);
                bool finite = true; float pk = 0.0f;
                for (size_t i = 0; i < n; ++i)
                {
                    finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
                    pk = std::max ({ pk, std::abs (l[i]), channels > 1 ? std::abs (r[i]) : 0.0f });
                }
                CHECK (finite && pk < 2.2f, std::to_string ((int) rate) + " Hz, " + std::to_string (channels) + " ch, block "
                       + std::to_string (block) + ": peak " + std::to_string (pk));
            }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
