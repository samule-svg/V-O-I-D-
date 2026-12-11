// Tests for the Sabine panel (Source/SabineEngine.h): the air absorption checked against the
// published ISO 9613 table, Sabine's constant and a worked example by hand, Eyring's correction,
// the image sources checked against plain geometry, the equaliser that sets each band's decay,
// the reverberation time measured from the sound itself (Schroeder's backward integration, per
// octave) against the equation, the direct / reverberant balance against 16 pi r^2 / A, and the
// usual audio safety checks at every sample rate, block size and channel count.

#include "SabineEngine.h"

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
using S = SabineEngine;

static S::Params room (float L, float W, float H, int walls, int floor, int ceiling, float distance, float mix = 1.0f)
{
    S::Params p; p.enabled = true; p.length = L; p.width = W; p.height = H;
    p.walls = walls; p.floor = floor; p.ceiling = ceiling; p.distance = distance; p.mix = mix;
    return p;
}

static S::Acoustics analyse (const S::Params& p)
{
    return S::analyse (p.length, p.width, p.height, S::alphasOf (p.walls), S::alphasOf (p.floor), S::alphasOf (p.ceiling),
                       p.temperature, p.humidity);
}

// A mono impulse through the engine (mix 100 %)
static std::vector<double> impulse (const S::Params& p, double seconds, double rate = 48000.0)
{
    S e;
    e.setParams (p); e.prepare (rate, 1);
    const size_t n = (size_t) (seconds * rate);
    std::vector<float> x (n, 0.0f), unused (n, 0.0f);
    x[0] = 1.0f;
    for (size_t start = 0; start < n; start += 512)
    {
        float* ptr[2] = { x.data() + start, unused.data() + start };
        e.process (ptr, 1, (int) std::min ((size_t) 512, n - start));
    }
    return std::vector<double> (x.begin(), x.end());
}

// Octave band filter for the measurements: two RBJ band-pass sections in series (the test's own,
// not the engine's equaliser)
static std::vector<double> octave (const std::vector<double>& x, double hz, double rate)
{
    std::vector<double> y = x;
    for (int pass = 0; pass < 2; ++pass)
    {
        const double w0 = 2.0 * pi * hz / rate, alpha = std::sin (w0) * std::sinh (std::log (2.0) / 2.0 * 1.0 * w0 / std::sin (w0));
        const double a0 = 1.0 + alpha, b0 = alpha / a0, b2 = -alpha / a0, a1 = -2.0 * std::cos (w0) / a0, a2 = (1.0 - alpha) / a0;
        double x1 = 0.0, x2 = 0.0, y1 = 0.0, y2 = 0.0;
        for (auto& v : y)
        {
            const double in = v, out = b0 * in + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1; x1 = in; y2 = y1; y1 = out;
            v = out;
        }
    }
    return y;
}

// Reverberation time from a decay, Schroeder's way: integrate the energy backwards, fit the
// -5 .. -25 dB part with a straight line (T20), extend to 60 dB
static double measureT60 (const std::vector<double>& band, double rate)
{
    std::vector<double> edc (band.size());
    double sum = 0.0;
    for (size_t i = band.size(); i-- > 0;) { sum += band[i] * band[i]; edc[i] = sum; }
    const double total = edc[0];
    double sx = 0.0, sy = 0.0, sxx = 0.0, sxy = 0.0;
    int n = 0;
    for (size_t i = 0; i < band.size(); ++i)
    {
        const double db = 10.0 * std::log10 (edc[i] / total + 1.0e-30);
        if (db > -5.0 || db < -25.0) continue;
        const double t = (double) i / rate;
        sx += t; sy += db; sxx += t * t; sxy += t * db; ++n;
    }
    const double slope = (n * sxy - sx * sy) / (n * sxx - sx * sx);   // dB per second
    return -60.0 / slope;
}

int main()
{
    std::puts ("Air absorption matches the published ISO 9613-2 table (dB/km, 63 Hz .. 8 kHz)");
    {
        struct Row { double celsius, humidity; std::array<double, 8> dbPerKm; };
        const Row table[] = {
            { 10.0, 70.0, { 0.1, 0.4, 1.0, 1.9, 3.7, 9.7, 32.8, 117.0 } },
            { 20.0, 70.0, { 0.1, 0.3, 1.1, 2.8, 5.0, 9.0, 22.9, 76.6 } },
            { 30.0, 70.0, { 0.1, 0.3, 1.0, 3.1, 7.4, 12.7, 23.1, 59.3 } },
            { 15.0, 20.0, { 0.3, 0.6, 1.2, 2.7, 8.2, 28.2, 88.8, 202.0 } },
            { 15.0, 50.0, { 0.1, 0.5, 1.2, 2.2, 4.2, 10.8, 36.2, 129.0 } },
            { 15.0, 80.0, { 0.1, 0.3, 1.1, 2.4, 4.1, 8.3, 23.7, 82.8 } },
        };
        const double hz[8] = { 63.0, 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0, 8000.0 };
        for (const auto& row : table)
            for (int k = 0; k < 8; ++k)
            {
                // The table gives the formula at exact octave frequencies, rounded to 0.1 dB/km
                const double got = 1000.0 * S::airAbsorptionDb (hz[k], row.celsius, row.humidity), want = row.dbPerKm[(size_t) k];
                CHECK (std::abs (got - want) < 0.06 + 0.04 * want, std::to_string ((int) row.celsius) + " C, " + std::to_string ((int) row.humidity)
                       + " %, " + std::to_string ((int) hz[k]) + " Hz: " + std::to_string (got) + " dB/km, table " + std::to_string (want));
            }
        CHECK (std::abs (S::airM (1000.0, 20.0, 50.0) * 4.342944819 / S::airAbsorptionDb (1000.0, 20.0, 50.0) - 1.0) < 1.0e-9, "m is the dB figure / 4.343");
    }

    std::puts ("Sabine's constant: 24 ln 10 / c = 0.161 s/m at 20 C; sound is faster when warm");
    CHECK (std::abs (S::speedOfSound (20.0) - 343.2) < 0.1, "343 m/s at 20 C (" + std::to_string (S::speedOfSound (20.0)) + ")");
    CHECK (std::abs (S::sabineConstant (20.0) - 0.161) < 0.0005, "0.161 at 20 C (" + std::to_string (S::sabineConstant (20.0)) + ")");
    CHECK (S::sabineConstant (0.0) > S::sabineConstant (40.0), "colder air: slower sound, a longer T60 for the same room");

    std::puts ("A worked example, by hand: 10 x 6 x 3 m, concrete walls, wood floor, acoustic-tile ceiling");
    {
        auto p = room (10.0f, 6.0f, 3.0f, S::concrete, S::woodFloor, S::acousticTile, 3.0f);
        const auto a = analyse (p);
        // 1 kHz: walls 2 (10 + 6) 3 = 96 m^2 x 0.02, floor and ceiling 60 m^2 x 0.07 and x 0.92
        const double surfaces = 96.0 * 0.02 + 60.0 * 0.07 + 60.0 * 0.92;   // 61.32 sabins
        const double air = 4.0 * S::airM (1000.0, 20.0, 50.0) * 180.0;
        const double byHand = 24.0 * std::log (10.0) / (331.3 * std::sqrt (1.0 + 20.0 / 273.15)) * 180.0 / (surfaces + air);
        CHECK (std::abs (a.volume - 180.0) < 1.0e-9 && std::abs (a.surface - 216.0) < 1.0e-9, "V = 180 m^3, S = 216 m^2");
        CHECK (std::abs (a.sabine[3] - byHand) < 1.0e-9, "T60(1 kHz) = " + std::to_string (a.sabine[3]) + " s, by hand " + std::to_string (byHand));
        CHECK (std::abs (a.meanFreePath - 4.0 * 180.0 / 216.0) < 1.0e-12, "mean free path 4V/S");
        CHECK (std::abs (a.criticalDistance - std::sqrt (a.totalA[3] / (16.0 * pi))) < 1.0e-12, "critical distance sqrt(A / 16 pi)");
        CHECK (std::abs (a.schroederHz - 2000.0 * std::sqrt (a.sabine[3] / 180.0)) < 1.0e-9, "Schroeder frequency 2000 sqrt(T/V)");
    }

    std::puts ("Eyring: always a little shorter than Sabine, the same for nearly-reflective rooms");
    for (int m = 0; m < S::numMaterials; ++m)
    {
        const auto a = analyse (room (15.0f, 10.0f, 5.0f, m, m, m, 4.0f));
        bool shorter = true;
        for (int b = 0; b < S::numBands; ++b) shorter = shorter && a.eyring[(size_t) b] <= a.sabine[(size_t) b] * (1.0 + 1.0e-12);
        CHECK (shorter, std::string ("Eyring <= Sabine for ") + S::materials()[(size_t) m].name);
        if (m == S::marble || m == S::concrete)
            CHECK (std::abs (a.eyring[3] / a.sabine[3] - 1.0) < 0.02, std::string ("within 2 % for ") + S::materials()[(size_t) m].name);
        if (m == S::audience)
            CHECK (a.eyring[3] < 0.7 * a.sabine[3], "very absorbent rooms: Eyring much shorter (Sabine overestimates)");
    }

    std::puts ("Air absorption matters in big rooms: a dry hall loses its treble");
    {
        auto wet = room (50.0f, 40.0f, 20.0f, S::marble, S::marble, S::marble, 10.0f), dry = wet;
        wet.humidity = 80.0f; dry.humidity = 15.0f;
        const auto aw = analyse (wet), ad = analyse (dry);
        CHECK (ad.sabine[5] < 0.8 * aw.sabine[5], "4 kHz: " + std::to_string (ad.sabine[5]) + " s at 15 % against " + std::to_string (aw.sabine[5]) + " s at 80 %");
        CHECK (aw.airA[5] > aw.wallsA[5] + aw.floorA[5] + aw.ceilingA[5], "in a marble hall at 4 kHz the air absorbs more than the walls");
    }

    std::puts ("Image sources agree with plain geometry");
    {
        S::Point src, lis;
        S::positions (12.0, 8.0, 4.0, 4.0, src, lis);
        CHECK (src.x > 0 && src.x < 12 && lis.x > 0 && lis.x < 12 && src.y > 0 && src.y < 8 && lis.z > 0 && lis.z < 4, "both inside the room");
        int first = 0, second = 0;
        for (const auto& im : S::images())
        {
            const int order = std::abs (im.nx) + std::abs (im.ny) + std::abs (im.nz);
            first += order == 1; second += order == 2;
            CHECK (im.walls + im.floors + im.ceilings == order, "each bounce is off one surface");
        }
        CHECK (first == 6 && second == 18, "6 first-order and 18 second-order images");
        // The floor image: the source mirrored below the floor, z -> -z
        for (const auto& im : S::images())
            if (im.nx == 0 && im.ny == 0 && im.nz == -1)
            {
                const auto p = S::imageOf (im, src, 12.0, 8.0, 4.0);
                const double want = std::sqrt ((src.x - lis.x) * (src.x - lis.x) + (src.y - lis.y) * (src.y - lis.y) + (src.z + lis.z) * (src.z + lis.z));
                CHECK (std::abs (S::distanceBetween (p, lis) - want) < 1.0e-12 && im.floors == 1, "floor reflection path");
            }
            else if (im.nx == 1 && im.ny == 0 && im.nz == 1)
            {
                const auto p = S::imageOf (im, src, 12.0, 8.0, 4.0);   // far end wall, then ceiling
                CHECK (std::abs (p.x - (24.0 - src.x)) < 1.0e-12 && std::abs (p.z - (8.0 - src.z)) < 1.0e-12 && im.walls == 1 && im.ceilings == 1,
                       "end wall + ceiling image");
            }
    }

    std::puts ("The equaliser hits all six band targets, small or large");
    {
        S e;
        e.prepare (48000.0, 2);
        for (const auto& t : { std::array<double, 6> { -0.05, -0.08, -0.1, -0.12, -0.2, -0.4 },
                               std::array<double, 6> { -1.0, -0.5, -2.0, -3.0, -6.0, -9.0 },
                               std::array<double, 6> { -6.0, -3.0, -1.5, -1.0, -0.8, -0.6 } })
        {
            S::Equaliser q;
            e.design (q, t);
            double worst = 0.0;
            for (int b = 0; b < 6; ++b) worst = std::max (worst, std::abs (e.responseDb (q, S::bandHz[(size_t) b]) - t[(size_t) b]) / std::max (0.1, std::abs (t[(size_t) b])));
            CHECK (worst < 0.12, "worst relative error " + std::to_string (worst));
        }
    }

    std::puts ("The sound's own reverberation time, measured per octave (Schroeder), matches the equation");
    for (const auto& p : { room (12.0f, 8.0f, 4.0f, S::plaster, S::woodFloor, S::plaster, 6.0f),
                           room (6.0f, 5.0f, 3.0f, S::gypsum, S::carpet, S::acousticTile, 3.0f),
                           room (30.0f, 20.0f, 12.0f, S::brick, S::audience, S::woodPanel, 12.0f) })
    {
        const auto a = analyse (p);
        double longest = 0.0;
        for (double t : a.sabine) longest = std::max (longest, t);
        const auto ir = impulse (p, std::min (14.0, 1.3 * longest + 0.5));   // long enough not to cut the decay short
        for (int b = 1; b < S::numBands; ++b)   // 250 Hz .. 4 kHz (125 Hz needs more modes than a test run can resolve)
        {
            const double got = measureT60 (octave (ir, S::bandHz[(size_t) b], 48000.0), 48000.0), want = a.sabine[(size_t) b];
            std::printf ("    %2d m room, %4d Hz: measured %.3f s, Sabine %.3f s\n", (int) p.length, (int) S::bandHz[(size_t) b], got, want);
            CHECK (std::abs (got / want - 1.0) < 0.12, std::to_string ((int) p.length) + " m room, " + std::to_string ((int) S::bandHz[(size_t) b])
                   + " Hz: measured " + std::to_string (got) + " s, Sabine " + std::to_string (want) + " s");
        }
    }

    std::puts ("The direct sound arrives first; the floor reflection when the geometry says");
    {
        const auto p = room (12.0f, 8.0f, 4.0f, S::plaster, S::marble, S::plaster, 4.0f);
        const auto ir = impulse (p, 0.2);
        S::Point src, lis;
        S::positions (12.0, 8.0, 4.0, 4.0, src, lis);
        const double d0 = S::distanceBetween (src, lis);
        double direct = 0.0, reverberant = 0.0;
        S::directAndReverberant (d0, analyse (p).totalA[3], direct, reverberant);
        CHECK (std::abs (ir[0] - direct) < 1.0e-6, "sample 0 is the direct sound, at its gain (" + std::to_string (ir[0]) + " vs " + std::to_string (direct) + ")");
        const double dFloor = std::sqrt ((src.x - lis.x) * (src.x - lis.x) + (src.y - lis.y) * (src.y - lis.y) + (src.z + lis.z) * (src.z + lis.z));
        const size_t at = (size_t) std::lround ((dFloor - d0) / S::speedOfSound (20.0) * 48000.0);
        double peak = 0.0;
        for (size_t i = at - 2; i <= at + 2; ++i) peak = std::max (peak, std::abs (ir[i]));
        CHECK (peak > 0.5 * direct * d0 / dFloor, "the floor reflection at sample " + std::to_string (at) + " (" + std::to_string (peak) + ")");
        double before = 0.0;
        for (size_t i = 1; i + 3 < at; ++i) before = std::max (before, std::abs (ir[i]));
        CHECK (before < 0.1 * peak, "nothing before the first reflection (" + std::to_string (before) + ")");
    }

    std::puts ("The room's balance: reverberant energy / direct energy = 16 pi r^2 / A (plus the early reflections), at 1 kHz");
    for (float r : { 1.0f, 4.0f, 10.0f })
    {
        const auto p = room (20.0f, 14.0f, 6.0f, S::brick, S::woodFloor, S::gypsum, r);
        const auto a = analyse (p);
        const auto ir = impulse (p, 4.0);
        S::Point src, lis;
        S::positions (20.0, 14.0, 6.0, r, src, lis);
        const double d0 = S::distanceBetween (src, lis);
        double direct = 0.0, reverberant = 0.0;
        S::directAndReverberant (d0, a.totalA[3], direct, reverberant);
        // Early reflections' energy at 1 kHz, from the geometry
        double early = 0.0;
        for (const auto& im : S::images())
        {
            const double d = S::distanceBetween (S::imageOf (im, src, 20.0, 14.0, 6.0), lis);
            const double refl = std::pow (1.0 - S::alphasOf (p.walls)[3], im.walls) * std::pow (1.0 - S::alphasOf (p.floor)[3], im.floors)
                              * std::pow (1.0 - S::alphasOf (p.ceiling)[3], im.ceilings);
            early += direct * direct * (d0 / d) * (d0 / d) * refl;
        }
        auto rest = ir;
        rest[0] = 0.0;
        std::vector<double> unit (ir.size(), 0.0);
        unit[0] = 1.0;
        double eRest = 0.0, eUnit = 0.0;
        for (double v : octave (rest, 1000.0, 48000.0)) eRest += v * v;
        for (double v : octave (unit, 1000.0, 48000.0)) eUnit += v * v;
        const double measured = eRest / (direct * direct * eUnit), expected = (reverberant * reverberant + early) / (direct * direct);
        CHECK (std::abs (10.0 * std::log10 (measured / expected)) < 1.5, "r = " + std::to_string (r) + " m: measured "
               + std::to_string (10.0 * std::log10 (measured)) + " dB, expected " + std::to_string (10.0 * std::log10 (expected)) + " dB");
    }

    std::puts ("Off, and On with Mix 0 %, leave the audio bit-for-bit untouched");
    for (int pass = 0; pass < 2; ++pass)
    {
        S e;
        auto p = room (30.0f, 20.0f, 10.0f, S::marble, S::marble, S::marble, 10.0f, 0.0f);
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
        S e;
        e.setParams (room (12.0f, 8.0f, 4.0f, S::plaster, S::woodFloor, S::plaster, 4.0f)); e.prepare (48000.0, 2);
        std::mt19937 rng (7);
        std::uniform_real_distribution<float> u (0.0f, 1.0f);
        const size_t total = 48000 * 10;
        std::vector<float> l (total), r (total);
        for (size_t i = 0; i < total; ++i) l[i] = r[i] = 0.3f * (float) std::sin (2.0 * pi * 220.0 * (double) i / 48000.0);
        for (size_t start = 0; start < total; start += 4800)
        {
            auto p = room (2.0f + 48.0f * u (rng), 2.0f + 38.0f * u (rng), 2.0f + 18.0f * u (rng), (int) (12.0f * u (rng)) % 12,
                           (int) (12.0f * u (rng)) % 12, (int) (12.0f * u (rng)) % 12, 0.5f + 29.5f * u (rng), u (rng));
            p.humidity = 10.0f + 90.0f * u (rng); p.temperature = 40.0f * u (rng);
            p.enabled = u (rng) < 0.8f;
            e.setParams (p);
            float* ptr[2] = { l.data() + start, r.data() + start };
            e.process (ptr, 2, 4800);
        }
        float worst = 0.0f, peak = 0.0f;
        bool finite = true;
        for (size_t i = 1; i < total; ++i)
        {
            worst = std::max ({ worst, std::abs (l[i] - l[i - 1]), std::abs (r[i] - r[i - 1]) });
            peak = std::max ({ peak, std::abs (l[i]), std::abs (r[i]) });
            finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
        }
        CHECK (finite, "finite under random control moves");
        CHECK (worst < 0.25f, "largest step between samples " + std::to_string (worst));
        CHECK (peak < 2.0f, "bounded (" + std::to_string (peak) + ")");

        S s;
        s.setParams (room (50.0f, 40.0f, 20.0f, S::marble, S::marble, S::marble, 30.0f)); s.prepare (48000.0, 2);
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
        CHECK (ok, "a bad input sample must not poison the room");
    }

    std::puts ("Finite and bounded at every sample rate, block size and channel count, in the most reverberant room");
    for (double rate : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        for (int channels : { 1, 2 })
            for (int block : { 1, 7, 64, 512, 4096 })
            {
                if (block == 1 && rate > 48000.0) continue;
                S e;
                e.setParams (room (50.0f, 40.0f, 20.0f, S::marble, S::marble, S::marble, 30.0f)); e.prepare (rate, channels);
                const size_t n = (size_t) (rate * 2.0);
                std::vector<float> l (n), r (n);
                std::mt19937 rng (3);
                std::uniform_real_distribution<float> d (-1.0f, 1.0f);
                for (size_t i = 0; i < n; ++i) l[i] = r[i] = d (rng);
                for (size_t start = 0; start < n; start += (size_t) block)
                {
                    float* ptr[2] = { l.data() + start, r.data() + start };
                    e.process (ptr, channels, (int) std::min ((size_t) block, n - start));
                }
                bool finite = true; float pk = 0.0f;
                for (size_t i = 0; i < n; ++i)
                {
                    finite = finite && std::isfinite (l[i]) && std::isfinite (r[i]);
                    pk = std::max ({ pk, std::abs (l[i]), channels > 1 ? std::abs (r[i]) : 0.0f });
                }
                CHECK (finite && pk < 4.0f, std::to_string ((int) rate) + " Hz, " + std::to_string (channels) + " ch, block "
                       + std::to_string (block) + ": peak " + std::to_string (pk));
            }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
