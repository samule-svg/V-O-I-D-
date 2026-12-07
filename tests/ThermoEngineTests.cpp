// Tests for the Thermodynamics panel (Source/ThermoEngine.h): Brownian motion of the
// particles in a heat bath. The statistics are checked against equipartition, the
// fluctuation-dissipation balance and Newton's law of cooling.

#include "ThermoEngine.h"

#include <algorithm>
#include <array>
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

static ThermoEngine::Params params (float kelvin, float damping, float springHz, int particles, float mix = 1.0f)
{
    ThermoEngine::Params p;
    p.enabled = true; p.temperatureK = kelvin; p.damping = damping; p.springHz = springHz; p.particles = particles; p.mix = mix;
    return p;
}

static void processAll (ThermoEngine& e, std::vector<float>& l, std::vector<float>& r, int channels, int block)
{
    for (size_t start = 0; start < l.size(); start += (size_t) block)
    {
        const int n = (int) std::min ((size_t) block, l.size() - start);
        float* p[2] = { l.data() + start, r.data() + start };
        e.process (p, channels, n);
    }
}

// Runs the particles (on silence) and averages v^2 and x^2 over all particles and time
struct Moments { double v2 = 0.0, x2 = 0.0; };
static Moments measure (ThermoEngine& e, double sr, double seconds, int particles)
{
    Moments m;
    std::vector<float> l (256, 0.0f), r (256, 0.0f);
    long long count = 0;
    for (long long n = 0; n < (long long) (seconds * sr); n += 256)
    {
        float* p[2] = { l.data(), r.data() };
        e.process (p, 2, 256);
        for (int k = 0; k < particles; ++k)
        {
            m.v2 += e.getSpeed (k) * e.getSpeed (k);
            m.x2 += e.getPosition (k) * e.getPosition (k);
            ++count;
        }
    }
    m.v2 /= (double) count; m.x2 /= (double) count;
    return m;
}

int main()
{
    std::puts ("Off leaves the audio bit-for-bit untouched, and so does On with Mix 0 %");
    for (int pass = 0; pass < 2; ++pass)
    {
        ThermoEngine e;
        auto p = params (3000.0f, 0.05f, 20.0f, 8, 0.0f);
        p.enabled = pass == 1;
        e.setParams (p); e.prepare (48000.0, 2);
        std::vector<float> l (48000), r (48000);
        std::mt19937 rng (1);
        std::uniform_real_distribution<float> d (-1.0f, 1.0f);
        for (size_t i = 0; i < l.size(); ++i) { l[i] = d (rng); r[i] = d (rng); }
        const auto l0 = l, r0 = r;
        processAll (e, l, r, 2, 300);
        CHECK (l == l0 && r == r0, pass == 0 ? "off must not change the audio" : "Mix 0 % must not change the audio");
    }

    std::puts ("Equipartition: the particles settle at the bath temperature, whatever the damping and spring");
    // (simulated at a low sample rate so a long run is quick; the physics doesn't depend on it)
    const double simRate = 4000.0;
    for (auto setup : { std::array<float, 2> { 0.1f, 2.0f }, { 0.7f, 5.0f }, { 3.0f, 3.0f }, { 0.3f, 0.8f } })
    {
        ThermoEngine e;
        e.setParams (params (300.0f, setup[0], setup[1], 8)); e.prepare (simRate, 2);
        const auto m = measure (e, simRate, 400.0, 8);
        const double s2 = ThermoEngine::rmsSpeed (300.0) * ThermoEngine::rmsSpeed (300.0);
        const double w0 = 2.0 * pi * setup[1];
        const std::string tag = "damping " + std::to_string (setup[0]) + ", spring " + std::to_string (setup[1]) + " Hz";
        CHECK (std::abs (m.v2 / s2 - 1.0) < 0.08, tag + ": <v^2> is " + std::to_string (m.v2 / s2) + " x kT/m");
        CHECK (std::abs (m.x2 * w0 * w0 / s2 - 1.0) < 0.10, tag + ": <x^2> is " + std::to_string (m.x2 * w0 * w0 / s2) + " x kT/k");
    }

    std::puts ("Motion grows as sqrt(T): four times the temperature, four times the variance");
    {
        double v2[2] {};
        for (int k = 0; k < 2; ++k)
        {
            ThermoEngine e;
            e.setParams (params (k == 0 ? 300.0f : 1200.0f, 0.5f, 3.0f, 8)); e.prepare (simRate, 2);
            v2[k] = measure (e, simRate, 300.0, 8).v2;
        }
        CHECK (std::abs (v2[1] / v2[0] - 4.0) < 0.4, "variance ratio " + std::to_string (v2[1] / v2[0]));
    }

    std::puts ("At 0 K the particles are perfectly still, and the sound is a fixed set of delayed copies");
    {
        ThermoEngine e;
        e.setParams (params (0.0f, 0.5f, 3.0f, 4)); e.prepare (48000.0, 2);
        std::vector<float> l (48000, 0.0f), r (48000, 0.0f);
        l[100] = r[100] = 1.0f;
        processAll (e, l, r, 2, 512);
        bool still = true;
        for (int k = 0; k < 8; ++k) still = still && std::abs (e.getPosition (k)) < 1.0e-15 && std::abs (e.getSpeed (k)) < 1.0e-15;
        CHECK (still, "no motion at absolute zero");
        // particle 0 is 25 ms behind: the click arrives exactly then
        const size_t at = 100 + (size_t) std::lround (ThermoEngine::baseDelaySeconds * 48000.0);
        CHECK (std::abs (l[at]) > 0.3f && std::abs (l[at - 3]) < 1.0e-6f, "first copy arrives exactly 25 ms later");
    }

    std::puts ("Newton's law of cooling: from 3000 K to 0 K the particles cool exponentially");
    {
        ThermoEngine e;
        const float damping = 0.2f, spring = 4.0f;
        e.setParams (params (3000.0f, damping, spring, 8)); e.prepare (simRate, 2);
        measure (e, simRate, 20.0, 8);
        const double hot = e.getKineticTemperature();
        e.setParams (params (0.0f, damping, spring, 8));
        // Energy decays at rate 2 zeta w0 (averaged over the swing): after one time constant ~37 % is left
        const double tau = 1.0 / (2.0 * damping * 2.0 * pi * spring);
        measure (e, simRate, 5.0 * tau, 8);
        double energy = 0.0;
        for (int k = 0; k < 8; ++k)
            energy += e.getSpeed (k) * e.getSpeed (k) + std::pow (2.0 * pi * spring * e.getPosition (k), 2.0);
        energy /= 8.0 * 2.0 * ThermoEngine::rmsSpeed (3000.0) * ThermoEngine::rmsSpeed (3000.0);   // 1 = hot equilibrium
        CHECK (hot > 2500.0 && hot < 3500.0, "settled near 3000 K first (" + std::to_string (hot) + " K)");
        CHECK (energy < 0.03, "after five time constants " + std::to_string (energy * 100.0) + " % of the heat is left (expected < 3 %)");
        measure (e, simRate, 20.0, 8);
        CHECK (e.getKineticTemperature() < 5.0, "and it ends cold (" + std::to_string (e.getKineticTemperature()) + " K)");
    }

    std::puts ("Light damping rings at the spring frequency; heavy damping creeps without ringing");
    for (float damping : { 0.08f, 3.0f })
    {
        ThermoEngine e;
        const float spring = 2.0f;
        e.setParams (params (300.0f, damping, spring, 1)); e.prepare (simRate, 1);
        std::vector<float> x (1, 0.0f), unused (1, 0.0f);
        std::vector<double> v;
        for (int n = 0; n < (int) (simRate * 600.0); ++n)
        {
            float* p[2] = { x.data(), unused.data() };
            e.process (p, 1, 1);
            if (n % 20 == 0) v.push_back (e.getSpeed (0));
        }
        // velocity autocorrelation half a period later: strongly negative when it rings
        const double rate = simRate / 20.0;
        const size_t lag = (size_t) std::lround (0.5 / spring * rate);
        double c0 = 0.0, c = 0.0;
        for (size_t i = 0; i + lag < v.size(); ++i) { c0 += v[i] * v[i]; c += v[i] * v[i + lag]; }
        const double rho = c / c0;
        if (damping < 1.0f)
            CHECK (rho < -0.5, "light damping: correlation half a period on is " + std::to_string (rho) + " (rings)");
        else
            CHECK (rho > -0.15, "heavy damping: correlation half a period on is " + std::to_string (rho) + " (no ringing)");
    }

    std::puts ("Room-temperature air molecules move at about 500 m/s (sqrt(3kT/m))");
    {
        const double v = ThermoEngine::airMoleculeSpeed (300.0);
        CHECK (v > 500.0 && v < 520.0, std::to_string (v) + " m/s");
        CHECK (ThermoEngine::airMoleculeSpeed (0.0) == 0.0, "still at absolute zero");
        CHECK (std::abs (ThermoEngine::rmsCents (300.0) - 10.36) < 0.1, "about 10 cents of drift at room temperature");
    }

    std::puts ("The particles stay inside their box, and playback stays within 0.5x .. 1.5x");
    {
        ThermoEngine e;
        e.setParams (params (3000.0f, 0.05f, 0.5f, 8)); e.prepare (48000.0, 2);
        std::vector<float> l (1, 0.0f), r (1, 0.0f);
        double far = 0.0, fast = 0.0;
        for (int n = 0; n < 48000 * 60; ++n)
        {
            float* p[2] = { l.data(), r.data() };
            e.process (p, 2, 1);
            for (int k = 0; k < 8; ++k) { far = std::max (far, std::abs (e.getPosition (k))); fast = std::max (fast, std::abs (e.getSpeed (k))); }
        }
        CHECK (far <= ThermoEngine::wallSeconds + 1.0e-12, "furthest " + std::to_string (far * 1000.0) + " ms");
        CHECK (fast <= 0.5, "fastest " + std::to_string (fast));
    }

    std::puts ("Knob moves and particle counts never click");
    {
        ThermoEngine e;
        e.setParams (params (300.0f, 0.3f, 2.0f, 4)); e.prepare (48000.0, 2);
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        const size_t total = 48000 * 20;
        std::vector<float> l (total), r (total);
        for (size_t i = 0; i < total; ++i) l[i] = r[i] = 0.5f * (float) std::sin (2.0 * pi * 200.0 * (double) i / 48000.0);
        for (size_t start = 0; start < total; start += 4800)
        {
            auto p = params (3000.0f * u (rng), 0.05f + 4.95f * u (rng), 0.5f + 19.5f * u (rng), 1 + (int) (8.0f * u (rng)), u (rng));
            p.enabled = u (rng) < 0.8f;
            e.setParams (p);
            float* ptr[2] = { l.data() + start, r.data() + start };
            e.process (ptr, 2, 4800);
        }
        float worst = 0.0f;
        for (size_t i = 1; i < total; ++i) worst = std::max ({ worst, std::abs (l[i] - l[i - 1]), std::abs (r[i] - r[i - 1]) });
        CHECK (worst < 0.06f, "largest step between samples " + std::to_string (worst));
    }

    std::puts ("Silence in gives silence out; NaN input is ignored");
    {
        ThermoEngine e;
        e.setParams (params (3000.0f, 0.1f, 10.0f, 8)); e.prepare (48000.0, 2);
        std::vector<float> l (96000, 0.0f), r (96000, 0.0f);
        processAll (e, l, r, 2, 512);
        bool silent = true;
        for (size_t i = 0; i < l.size(); ++i) silent = silent && l[i] == 0.0f && r[i] == 0.0f;
        CHECK (silent, "output must be exactly zero");

        l.assign (48000, 0.1f); r.assign (48000, 0.1f);
        l[100] = std::nanf (""); r[200] = std::numeric_limits<float>::infinity();
        processAll (e, l, r, 2, 512);
        bool finite = true;
        for (size_t i = 6000; i < l.size(); ++i) finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
        CHECK (finite, "a bad input sample must not poison the delay line");
    }

    std::puts ("Finite and bounded at every sample rate, block size and channel count");
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int channels : { 1, 2 })
            for (int block : { 1, 7, 64, 512, 4096 })
            {
                if (block == 1 && rate > 48000.0) continue;
                ThermoEngine e;
                e.setParams (params (3000.0f, 0.05f, 20.0f, 8)); e.prepare (rate, channels);
                const size_t n = (size_t) (rate * 2.0);
                std::vector<float> l (n), r (n);
                std::mt19937 rng (11);
                std::uniform_real_distribution<float> d (-1.0f, 1.0f);
                for (size_t i = 0; i < n; ++i) { l[i] = d (rng); r[i] = d (rng); }
                processAll (e, l, r, channels, block);
                bool finite = true; float pk = 0.0f;
                for (size_t i = 0; i < n; ++i)
                {
                    finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
                    pk = std::max ({ pk, std::abs (l[i]), channels > 1 ? std::abs (r[i]) : 0.0f });
                }
                CHECK (finite && pk < 3.5f, std::to_string ((int) rate) + " Hz, " + std::to_string (channels) + " ch, block "
                       + std::to_string (block) + ": peak " + std::to_string (pk));
            }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
