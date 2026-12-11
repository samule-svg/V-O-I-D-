// Tests for the Bohr panel (Source/BohrEngine.h): the spectral lines against measured
// wavelengths (hydrogen and ionised helium), Bohr's radius, speed and energies, the
// correspondence principle, Kramers' oscillator strengths against the exact quantum values,
// Einstein A coefficients against the tabulated ones, Boltzmann populations, the atom ringing
// at its lines, and the usual audio safety checks.

#include "BohrEngine.h"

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
using B = BohrEngine;

static B::Params params (int Z, int series, float rydberg, float kelvin, float decay, float mix = 1.0f)
{
    B::Params p; p.enabled = true; p.charge = Z; p.series = series; p.rydbergHz = rydberg; p.temperature = kelvin; p.decay = decay; p.mix = mix;
    return p;
}

int main()
{
    std::puts ("Spectral lines match measured (vacuum) wavelengths");
    {
        struct L { int n1, n2, Z; double nm; const char* name; };
        const L measured[] = {
            { 1, 2, 1, 121.567, "Lyman alpha" },     { 1, 3, 1, 102.572, "Lyman beta" },
            { 2, 3, 1, 656.470, "H-alpha" },         { 2, 4, 1, 486.271, "H-beta" },
            { 2, 5, 1, 434.169, "H-gamma" },         { 2, 6, 1, 410.290, "H-delta" },
            { 3, 4, 1, 1875.6, "Paschen alpha" },     { 4, 5, 1, 4052.3, "Brackett alpha" },
            { 1, 2, 2, 30.378, "He II Lyman alpha" }, { 3, 4, 2, 468.71, "He II 4686" },
        };
        for (const auto& l : measured)
        {
            const double got = B::wavelengthNm (l.n1, l.n2, l.Z);
            // Bohr leaves out fine structure, which grows as Z^4: a few parts in 10^5 for helium
            CHECK (std::abs (got / l.nm - 1.0) < (l.Z == 1 ? 2.0e-5 : 1.0e-4), std::string (l.name) + ": " + std::to_string (got) + " nm, measured " + std::to_string (l.nm));
        }
        // the Balmer series limit, where the lines crowd together
        CHECK (std::abs (1.0e9 / (B::rydbergFor (1) / 4.0) - 364.70) < 0.02, "Balmer limit 364.7 nm");
    }

    std::puts ("Bohr's orbits: radius, speed, energy");
    CHECK (std::abs (B::radiusNm (1, 1) - 0.0529177) < 1.0e-6, "hydrogen ground state: the Bohr radius");
    CHECK (std::abs (B::radiusNm (3, 1) / B::radiusNm (1, 1) - 9.0) < 1.0e-12 && std::abs (B::radiusNm (1, 2) * 2.0 - B::radiusNm (1, 1)) < 1.0e-12,
           "r = n^2 a0 / Z");
    CHECK (std::abs (B::speedKmPerS (1, 1) - 2187.69) < 0.05, "v1 = alpha c = 2188 km/s (" + std::to_string (B::speedKmPerS (1, 1)) + ")");
    CHECK (std::abs (B::energyEv (1, 1) + 13.6057) < 1.0e-4 && std::abs (B::energyEv (2, 1) + 3.4014) < 1.0e-4, "E = -13.6 / n^2 eV");
    {
        // From first principles: m v r = n hbar and m v^2 / r = k Z e^2 / r^2 give r = n^2 hbar^2 / (m k Z e^2)
        const double hbar = 1.054571817e-34, m = 9.1093837e-31, k = 8.9875517923e9, e = 1.602176634e-19;
        const double r = hbar * hbar / (m * k * e * e) * 1.0e9;
        CHECK (std::abs (r / B::radiusNm (1, 1) - 1.0) < 1.0e-6, "the Bohr radius from m v r = hbar and Coulomb's law: " + std::to_string (r) + " nm");
        const double E = -0.5 * m * std::pow (k * e * e / hbar, 2.0) / e;   // -m (k e^2)^2 / (2 hbar^2), in eV
        CHECK (std::abs (E / B::energyEv (1, 1) - 1.0) < 1.0e-5, "and the ground-state energy: " + std::to_string (E) + " eV");
    }
    CHECK (std::abs (B::orbitalHz (1, 1) - 6.5797e15) < 1.0e11, "orbital frequency of the ground state 6.58e15 Hz");

    std::puts ("The correspondence principle: high up, the jump n -> n-1 sounds at the orbit's own frequency");
    for (int n : { 10, 100, 1000 })
    {
        const double jump = B::rydbergInfinity * B::lightSpeed * (1.0 / ((n - 1.0) * (n - 1.0)) - 1.0 / ((double) n * n));
        const double ratio = jump / B::orbitalHz (n, 1);
        CHECK (std::abs (ratio - 1.0) < 2.0 / n, "n = " + std::to_string (n) + ": jump / orbit = " + std::to_string (ratio));
    }

    std::puts ("Kramers' oscillator strengths: within the Gaunt factor of the exact quantum values");
    {
        struct F { int n1, n2; double exact; };
        const F table[] = { { 1, 2, 0.4164 }, { 1, 3, 0.07914 }, { 1, 4, 0.02901 }, { 2, 3, 0.6407 }, { 2, 4, 0.1193 },
                            { 2, 5, 0.04467 }, { 3, 4, 0.8421 }, { 3, 5, 0.1506 } };
        for (const auto& f : table)
        {
            const double g = f.exact / B::oscillatorStrength (f.n1, f.n2);
            CHECK (g > 0.65 && g < 1.0, std::to_string (f.n1) + " -> " + std::to_string (f.n2) + ": exact / Kramers = " + std::to_string (g));
        }
        CHECK (std::abs (B::oscillatorStrength (2, 50) / B::oscillatorStrength (2, 100) - 8.0) < 0.1, "high in a series, f falls as 1 / n^3");
    }

    std::puts ("Einstein A coefficients from the tabulated oscillator strengths match the tabulated rates");
    CHECK (std::abs (B::einsteinA (2, 3, 1, 0.6407) / 4.41e7 - 1.0) < 0.01, "H-alpha 4.41e7 /s (" + std::to_string (B::einsteinA (2, 3, 1, 0.6407)) + ")");
    CHECK (std::abs (B::einsteinA (1, 2, 1, 0.4164) / 4.699e8 - 1.0) < 0.01, "Lyman alpha (n = 2 averaged) 4.70e8 /s");
    CHECK (B::einsteinA (2, 3, 2) > 15.0 * B::einsteinA (2, 3, 1), "ionised helium: Z^4 faster");

    std::puts ("Boltzmann populations");
    CHECK (std::abs (B::population (3, 1, 10000.0) / B::population (2, 1, 10000.0) - 2.25 * std::exp (-1.88968 / (B::boltzmannEv * 10000.0))) < 1.0e-4,
           "N3 / N2 at 10000 K");
    {
        const auto cool = B::lines (1, 2, 4000.0, 5000.0, 1.0), hot = B::lines (1, 2, 4000.0, 50000.0, 1.0);
        CHECK (cool[0].power > cool[1].power && cool[1].power > cool[2].power, "H-alpha brightest, then H-beta ...");
        CHECK (hot[5].power / hot[0].power > 10.0 * cool[5].power / cool[0].power, "a hotter gas lights the high lines");
        CHECK (cool[0].decay < cool[6].decay, "longer-lived upper levels ring longer");
        const auto heavy = B::lines (10, 1, 4000.0, 2000.0, 1.0);   // a huge energy gap, a cold gas: nothing may underflow to 0 / 0
        bool finite = true;
        for (const auto& l : heavy) finite = finite && std::isfinite (l.power) && std::isfinite (l.decay);
        CHECK (finite, "Ne9+ at 2000 K: every number finite");
    }

    std::puts ("The atom rings at its lines: struck, the Balmer series sounds at Rydberg x (1/4 - 1/n^2)");
    {
        const double sr = 48000.0;
        B e;
        e.setParams (params (1, 2, 4000.0f, 30000.0f, 1.0f)); e.prepare (sr, 1);
        const size_t n = 1 << 17;
        std::vector<float> x (n, 0.0f), unused (n, 0.0f);
        x[0] = 1.0f;
        float* p[2] = { x.data(), unused.data() };
        e.process (p, 1, (int) n);
        auto power = [&] (double f)
        {
            const double w = 2.0 * pi * f / sr, c = 2.0 * std::cos (w);
            double s1 = 0.0, s2 = 0.0;
            for (size_t i = 0; i < n; ++i) { const double s0 = x[i] + c * s1 - s2; s2 = s1; s1 = s0; }
            return s1 * s1 + s2 * s2 - c * s1 * s2;
        };
        for (int u = 3; u <= 6; ++u)
        {
            const double f = 4000.0 * (0.25 - 1.0 / (u * u)), fNext = 4000.0 * (0.25 - 1.0 / ((u + 1.0) * (u + 1.0)));
            const double on = power (f), between = power (0.5 * (f + fNext));
            CHECK (on > 30.0 * between, "line " + std::to_string (u) + " -> 2 at " + std::to_string (f) + " Hz rings "
                   + std::to_string (10.0 * std::log10 (on / between)) + " dB above the gap");
        }
        CHECK (std::abs (e.getLineHz (0) - 4000.0 * (0.25 - 1.0 / 9.0)) < 1.0e-6, "the view gets the line pitches");
    }

    std::puts ("Off, and On with Mix 0 %, leave the audio bit-for-bit untouched");
    for (int pass = 0; pass < 2; ++pass)
    {
        B e;
        auto p = params (3, 1, 20000.0f, 100000.0f, 5.0f, 0.0f);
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

    std::puts ("Moving every control never clicks; silence in, silence out; NaN ignored");
    {
        B e;
        e.setParams (params (1, 2, 4000.0f, 10000.0f, 1.0f)); e.prepare (48000.0, 2);
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        const size_t total = 48000 * 10;
        std::vector<float> l (total), r (total);
        for (size_t i = 0; i < total; ++i) l[i] = r[i] = 0.3f * (float) std::sin (2.0 * pi * 220.0 * (double) i / 48000.0);
        for (size_t start = 0; start < total; start += 4800)
        {
            // Lines stay below ~10 kHz here, so a big step between samples can only be a click
            // (a clean tone near Nyquist steps by up to twice its amplitude every sample)
            auto p = params (1 + (int) (3.0f * u (rng)) % 3, 1 + (int) (5.0f * u (rng)) % 5, 50.0f * std::pow (20.0f, u (rng)),
                             2000.0f + 98000.0f * u (rng), 0.05f + 4.95f * u (rng), u (rng));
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

        B s;
        s.setParams (params (1, 5, 20000.0f, 100000.0f, 5.0f)); s.prepare (48000.0, 2);
        std::vector<float> z (48000, 0.0f), z2 (48000, 0.0f);
        float* zp[2] = { z.data(), z2.data() };
        s.process (zp, 2, (int) z.size());
        bool silent = true;
        for (size_t i = 0; i < z.size(); ++i) silent = silent && z[i] == 0.0f && z2[i] == 0.0f;
        CHECK (silent, "silence in, silence out");
        z.assign (48000, 0.1f); z2.assign (48000, 0.1f);
        z[100] = std::nanf (""); z2[200] = std::numeric_limits<float>::infinity();
        s.process (zp, 2, (int) z.size());
        bool ok = true;
        for (size_t i = 300; i < z.size(); ++i) ok = ok && std::isfinite (z[i]) && std::isfinite (z2[i]);
        CHECK (ok, "a bad input sample must not poison the atom");
    }

    std::puts ("Finite and bounded at every sample rate, block size and channel count, even on a line");
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int channels : { 1, 2 })
            for (int block : { 1, 7, 64, 512, 4096 })
            {
                if (block == 1 && rate > 48000.0) continue;
                B e;
                e.setParams (params (1, 2, 4000.0f, 100000.0f, 5.0f)); e.prepare (rate, channels);
                const size_t n = (size_t) (rate * 2.0);
                std::vector<float> l (n), r (n);
                const double f = 4000.0 * (0.25 - 1.0 / 9.0);   // a full-scale sine right on H-alpha
                for (size_t i = 0; i < n; ++i) l[i] = r[i] = (float) std::sin (2.0 * pi * f * (double) i / rate);
                for (size_t start = 0; start < n; start += (size_t) block)
                {
                    float* p[2] = { l.data() + start, r.data() + start };
                    e.process (p, channels, (int) std::min ((size_t) block, n - start));
                }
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
