#pragma once

// Sabine's equation: your sound played in a real room, whose reverberation follows the
// equation Wallace Sabine found in 1898 (and used to design Boston Symphony Hall). No JUCE
// dependency, so it can be unit-tested (see tests/SabineEngineTests.cpp).
//
// THE EQUATION
//
//     T60 = (24 ln 10 / c) . V / A,         A = sum_i S_i alpha_i  +  4 m V
//
//   T60      reverberation time: how long the sound takes to die away by 60 dB (a millionth of
//            its energy) once the source stops
//   V        the room's volume (m^3). Bigger rooms hold sound longer: the sound travels further
//            between bounces, so it bounces less often per second
//   S_i      the area of each surface (m^2)
//   alpha_i  how much of the sound energy that surface absorbs at each bounce (0 = a perfect
//            mirror, 1 = an open window). It depends on frequency: carpet eats treble, panels
//            and glass eat bass
//   A        the total absorption, in "sabins" (m^2 of open window that would absorb the same)
//   m        the air's own absorption (per metre, energy). It matters in large rooms and at high
//            frequencies, and depends on temperature and humidity (ISO 9613-1, worked out here
//            from the standard's formula)
//   c        the speed of sound, 331.3 sqrt(1 + T/273.15) m/s. At 20 C, 24 ln 10 / c = 0.161 s/m:
//            the famous "0.161" of the textbook form T60 = 0.161 V / A
//
// Where it comes from: in a "diffuse" room (sound going every way at once) the energy density E
// obeys  V dE/dt = P - (c A / 4) E. With the source off it decays as exp(-c A t / 4V); 60 dB is a
// factor 10^6, so T60 = 4 V ln(10^6) / (c A) = 24 ln 10 . V / (c A).
//
// Sabine assumed the absorption is spread thinly over many bounces. Eyring's correction,
// T60 = (24 ln 10 / c) V / (-S ln(1 - mean alpha) + 4 m V), is more accurate in very absorbent
// rooms; both are worked out and shown, and Sabine's is what you hear.
//
// THE SOUND
//
// - Direct sound, arriving first.
// - Early reflections: the image-source method. Each wall, the floor and the ceiling acts as a
//   mirror; every reflection up to two bounces (24 of them) arrives from its mirror-image source,
//   delayed by the extra distance / c, weakened by spreading (1/distance) and filtered by the
//   absorption of each surface it hit. Panned by where it comes from.
// - The late reverberation: a 16-line feedback delay network whose decay in each octave band
//   (125 Hz .. 4 kHz) is set to exactly the T60 Sabine's equation gives for that band.
// - The balance between them is the room's own: the reverberant field's energy against the
//   direct sound's is 16 pi r^2 / A (r = distance to the source). At the critical distance
//   r_c = sqrt(A / 16 pi) they are equal; further away the room dominates.
//
//   Length 2..50 m   Width 2..40 m   Height 2..20 m   Walls / Floor / Ceiling: 12 materials
//   Humidity 10..100 %   Temperature 0..40 C   Distance 0.5..30 m   Mix 0..1

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

class SabineEngine
{
public:
    static constexpr int numBands = 6;
    static constexpr int numMaterials = 12;
    static constexpr int numLines = 16;
    static constexpr int numImages = 24;     // image sources up to second order
    static constexpr int numGroups = 7;      // which surfaces a reflection hit (W, F, C, WW, WF, WC, FC)
    static constexpr int maxChannels = 2;
    static constexpr float minLength = 2.0f, maxLength = 50.0f, minWidth = 2.0f, maxWidth = 40.0f;
    static constexpr float minHeight = 2.0f, maxHeight = 20.0f;
    static constexpr float minHumidity = 10.0f, maxHumidity = 100.0f, minTemperature = 0.0f, maxTemperature = 40.0f;
    static constexpr float minDistance = 0.5f, maxDistance = 30.0f;
    static constexpr double minT60 = 0.05, maxT60 = 20.0;
    static constexpr double pi = 3.141592653589793;

    static constexpr std::array<double, numBands> bandHz { 125.0, 250.0, 500.0, 1000.0, 2000.0, 4000.0 };
    static constexpr int referenceBand = 3;   // 1 kHz: the band quoted when one number is wanted

    // ---- Materials: absorption coefficients by octave band (125 Hz .. 4 kHz) -------------------
    // Standard published values (architectural-acoustics reference tables)
    struct Material { const char* name; std::array<double, numBands> alpha; };
    enum MaterialIndex { concrete, brick, plaster, glass, gypsum, woodPanel, woodFloor, marble,
                         carpet, curtains, acousticTile, audience };

    static const std::array<Material, numMaterials>& materials()
    {
        static const std::array<Material, numMaterials> list {{
            { "Concrete",      { 0.01,  0.01,  0.02, 0.02, 0.02, 0.03 } },   // unpainted, poured
            { "Brick",         { 0.03,  0.03,  0.03, 0.04, 0.05, 0.07 } },   // unglazed
            { "Plaster",       { 0.013, 0.015, 0.02, 0.03, 0.04, 0.05 } },   // on brick
            { "Glass",         { 0.18,  0.06,  0.04, 0.03, 0.02, 0.02 } },   // large heavy panes
            { "Gypsum Board",  { 0.29,  0.10,  0.05, 0.04, 0.07, 0.09 } },   // 1/2 inch on studs
            { "Wood Panel",    { 0.28,  0.22,  0.17, 0.09, 0.10, 0.11 } },   // 3/8 inch plywood
            { "Wood Floor",    { 0.15,  0.11,  0.10, 0.07, 0.06, 0.07 } },   // on joists
            { "Marble / Tile", { 0.01,  0.01,  0.01, 0.01, 0.02, 0.02 } },   // glazed
            { "Carpet",        { 0.02,  0.06,  0.14, 0.37, 0.60, 0.65 } },   // heavy, on concrete
            { "Curtains",      { 0.14,  0.35,  0.55, 0.72, 0.70, 0.65 } },   // heavy velour, draped
            { "Acoustic Tile", { 0.70,  0.66,  0.72, 0.92, 0.88, 0.75 } },   // suspended ceiling
            { "Audience",      { 0.60,  0.74,  0.88, 0.96, 0.93, 0.85 } },   // seated, upholstered seats
        }};
        return list;
    }

    // ---- The physics ---------------------------------------------------------------------------

    // Speed of sound in air (m/s) at this temperature (C)
    static double speedOfSound (double celsius) { return 331.3 * std::sqrt (1.0 + celsius / 273.15); }

    // The constant in Sabine's equation, 24 ln 10 / c (s/m): 0.161 at 20 C
    static double sabineConstant (double celsius) { return 24.0 * std::log (10.0) / speedOfSound (celsius); }

    // Air absorption (dB per metre) at sea level, from ISO 9613-1: oxygen and nitrogen molecules
    // relax (soak up energy) at frequencies set by how much water vapour there is
    static double airAbsorptionDb (double hz, double celsius, double humidityPercent)
    {
        const double T = celsius + 273.15, T0 = 293.15, T01 = 273.16, pa = 1.0;   // pressure in atmospheres
        const double C = -6.8346 * std::pow (T01 / T, 1.261) + 4.6151;
        const double h = humidityPercent * std::pow (10.0, C) / pa;                 // molar concentration of water vapour, %
        const double frO = pa * (24.0 + 4.04e4 * h * (0.02 + h) / (0.391 + h));
        const double frN = pa * std::pow (T / T0, -0.5) * (9.0 + 280.0 * h * std::exp (-4.170 * (std::pow (T / T0, -1.0 / 3.0) - 1.0)));
        const double f2 = hz * hz;
        return 8.686 * f2 * (1.84e-11 / pa * std::sqrt (T / T0)
                             + std::pow (T / T0, -2.5) * (0.01275 * std::exp (-2239.1 / T) / (frO + f2 / frO)
                                                         + 0.1068 * std::exp (-3352.0 / T) / (frN + f2 / frN)));
    }

    // The same as the energy attenuation coefficient m (per metre) that Sabine's 4 m V uses
    static double airM (double hz, double celsius, double humidityPercent)
    {
        return airAbsorptionDb (hz, celsius, humidityPercent) / (10.0 * std::log10 (std::exp (1.0)));
    }

    // Everything the equation says about a room
    struct Acoustics
    {
        double c = 343.0, constant = 0.161, volume = 0.0, surface = 0.0;
        double wallArea = 0.0, floorArea = 0.0, ceilingArea = 0.0;
        std::array<double, numBands> wallsA {}, floorA {}, ceilingA {}, airA {};   // sabins (m^2) from each
        std::array<double, numBands> airM {}, totalA {}, meanAlpha {}, sabine {}, eyring {};
        double meanFreePath = 0.0;        // 4 V / S (m): the average distance between bounces
        double criticalDistance = 0.0;    // sqrt(A / 16 pi) at 1 kHz (m)
        double schroederHz = 0.0;         // 2000 sqrt(T60 / V): above it the room is diffuse
    };

    using Alphas = std::array<double, numBands>;

    static Acoustics analyse (double length, double width, double height, const Alphas& walls, const Alphas& floor,
                              const Alphas& ceiling, double celsius, double humidityPercent)
    {
        Acoustics a;
        a.c = speedOfSound (celsius);
        a.constant = 24.0 * std::log (10.0) / a.c;
        a.volume = length * width * height;
        a.floorArea = a.ceilingArea = length * width;
        a.wallArea = 2.0 * (length + width) * height;
        a.surface = a.wallArea + a.floorArea + a.ceilingArea;
        for (int b = 0; b < numBands; ++b)
        {
            const size_t k = (size_t) b;
            a.wallsA[k] = a.wallArea * walls[k];
            a.floorA[k] = a.floorArea * floor[k];
            a.ceilingA[k] = a.ceilingArea * ceiling[k];
            a.airM[k] = airM (bandHz[k], celsius, humidityPercent);
            a.airA[k] = 4.0 * a.airM[k] * a.volume;
            const double surfaces = a.wallsA[k] + a.floorA[k] + a.ceilingA[k];
            a.totalA[k] = surfaces + a.airA[k];
            a.meanAlpha[k] = surfaces / a.surface;
            a.sabine[k] = a.constant * a.volume / a.totalA[k];
            a.eyring[k] = a.constant * a.volume / (-a.surface * std::log (1.0 - std::min (a.meanAlpha[k], 0.999)) + a.airA[k]);
        }
        a.meanFreePath = 4.0 * a.volume / a.surface;
        a.criticalDistance = std::sqrt (a.totalA[referenceBand] / (16.0 * pi));
        a.schroederHz = 2000.0 * std::sqrt (a.sabine[referenceBand] / a.volume);
        return a;
    }

    static const Alphas& alphasOf (int material)
    {
        return materials()[(size_t) std::clamp (material, 0, numMaterials - 1)].alpha;
    }

    // ---- Geometry: where the source and the listener stand, and the mirror-image sources ----

    struct Point { double x = 0.0, y = 0.0, z = 0.0; };

    // Source and listener on a line along the room's length, the distance apart (as far as the
    // room allows), at head heights and a little off the centre line so reflections don't coincide
    static void positions (double length, double width, double height, double distance, Point& source, Point& listener)
    {
        const double r = std::min (distance, 0.8 * length);
        source = { 0.5 * (length - r), 0.42 * width, std::min (1.5, 0.45 * height) };
        listener = { 0.5 * (length + r), 0.55 * width, std::min (1.2, 0.40 * height) };
    }

    struct Image { int nx, ny, nz, walls, floors, ceilings; };

    // The 24 mirror images up to two bounces: (nx, ny, nz) counts reflections across each pair of
    // opposite surfaces. Also which surfaces each one bounced off.
    static const std::array<Image, numImages>& images()
    {
        static const std::array<Image, numImages> list = []
        {
            std::array<Image, numImages> out {};
            int count = 0;
            for (int nx = -2; nx <= 2; ++nx)
                for (int ny = -2; ny <= 2; ++ny)
                    for (int nz = -2; nz <= 2; ++nz)
                    {
                        const int order = std::abs (nx) + std::abs (ny) + std::abs (nz);
                        if (order < 1 || order > 2 || count >= numImages)
                            continue;
                        // along z: positive images bounce off the ceiling first, negative off the floor
                        const int up = nz > 0 ? (nz + 1) / 2 : -nz / 2, down = nz > 0 ? nz / 2 : (-nz + 1) / 2;
                        out[(size_t) count++] = { nx, ny, nz, std::abs (nx) + std::abs (ny), down, up };
                    }
            return out;
        }();
        return list;
    }

    // Position of the image of a coordinate s (room size L) after n reflections along that axis
    static double imageCoordinate (int n, double s, double L) { return (double) n * L + ((n % 2 == 0) ? s : L - s); }

    static Point imageOf (const Image& im, const Point& s, double length, double width, double height)
    {
        return { imageCoordinate (im.nx, s.x, length), imageCoordinate (im.ny, s.y, width), imageCoordinate (im.nz, s.z, height) };
    }

    static double distanceBetween (const Point& a, const Point& b)
    {
        return std::sqrt ((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z));
    }

    static int groupOf (const Image& im)
    {
        if (im.walls == 1 && im.floors == 0 && im.ceilings == 0) return 0;
        if (im.walls == 0 && im.floors == 1 && im.ceilings == 0) return 1;
        if (im.walls == 0 && im.floors == 0 && im.ceilings == 1) return 2;
        if (im.walls == 2) return 3;
        if (im.walls == 1 && im.floors == 1) return 4;
        if (im.walls == 1 && im.ceilings == 1) return 5;
        return 6;   // floor and ceiling
    }

    // Direct and reverberant gains (amplitude) for a listener at this distance: their energies
    // stand in the ratio A / (16 pi r^2) : 1 and add up to 1
    static void directAndReverberant (double distance, double absorption, double& direct, double& reverberant)
    {
        const double d = 1.0 / (distance * distance), r = 16.0 * pi / std::max (absorption, 1.0e-6);
        direct = std::sqrt (d / (d + r));
        reverberant = std::sqrt (r / (d + r));
    }

    // The longest the room can ring, for the plugin's tail
    static double tailSeconds (double t60) { return 1.25 * std::min (t60, maxT60) + 0.6; }
    static double maxTailSeconds() { return tailSeconds (maxT60); }

    // ---- Audio ---------------------------------------------------------------------------------

    struct Params
    {
        bool  enabled = false;
        float length = 12.0f, width = 8.0f, height = 4.0f;
        int   walls = plaster, floor = woodFloor, ceiling = plaster;
        float humidity = 50.0f, temperature = 20.0f, distance = 4.0f;
        float mix = 0.4f;
    };

    void prepare (double sampleRate, int numChannels)
    {
        sr = sampleRate;
        channels = std::clamp (numChannels, 1, maxChannels);
        mixStep = (float) (1.0 / (0.03 * sr));
        glide = 1.0 - std::exp (-(double) updateInterval / (0.12 * sr));
        envelopeCoeff = 1.0 - std::exp (-1.0 / (0.01 * sr));
        lineSize = (int) std::ceil (0.11 * sr) + 4;
        earlySize = (int) std::ceil (0.75 * sr) + 4;
        for (auto& l : lines) l.buffer.assign ((size_t) lineSize, 0.0);
        early.assign ((size_t) earlySize, 0.0);
        designShapes();
        reset();
    }

    void reset()
    {
        for (auto& l : lines) { std::fill (l.buffer.begin(), l.buffer.end(), 0.0); for (auto& f : l.eq.f) f.clear(); }
        std::fill (early.begin(), early.end(), 0.0);
        for (auto& g : groups) for (auto& ch : g.eq) for (auto& f : ch.f) f.clear();
        writePos = earlyPos = 0;
        current = target;
        alphaWalls = alphasOf (target.walls); alphaFloor = alphasOf (target.floor); alphaCeiling = alphasOf (target.ceiling);
        level = target.enabled ? 1.0f : 0.0f;
        running = false;
        envelope = 0.0;
        counter = 0;
        computeRoom (true);
    }

    void setParams (const Params& p)
    {
        target.enabled = p.enabled;
        target.length = std::clamp (finiteOr (p.length, 12.0f), minLength, maxLength);
        target.width = std::clamp (finiteOr (p.width, 8.0f), minWidth, maxWidth);
        target.height = std::clamp (finiteOr (p.height, 4.0f), minHeight, maxHeight);
        target.walls = std::clamp (p.walls, 0, numMaterials - 1);
        target.floor = std::clamp (p.floor, 0, numMaterials - 1);
        target.ceiling = std::clamp (p.ceiling, 0, numMaterials - 1);
        target.humidity = std::clamp (finiteOr (p.humidity, 50.0f), minHumidity, maxHumidity);
        target.temperature = std::clamp (finiteOr (p.temperature, 20.0f), minTemperature, maxTemperature);
        target.distance = std::clamp (finiteOr (p.distance, 4.0f), minDistance, maxDistance);
        target.mix = std::clamp (finiteOr (p.mix, 0.0f), 0.0f, 1.0f);
    }

    void snapToTarget()
    {
        const float mixNow = current.mix;
        current = target;
        current.mix = mixNow;
        alphaWalls = alphasOf (target.walls); alphaFloor = alphasOf (target.floor); alphaCeiling = alphasOf (target.ceiling);
        level = target.enabled ? 1.0f : 0.0f;
        computeRoom (true);
    }

    void process (float* const* channelData, int numChannels, int numSamples)
    {
        if (lineSize == 0)
            return;
        numChannels = std::min (numChannels, channels);
        for (int i = 0; i < numSamples; ++i)
        {
            step (level, target.enabled ? 1.0f : 0.0f);
            step (current.mix, target.mix);
            if (level <= 0.0f && ! target.enabled)
            {
                if (running) clearAudio();
                running = false;
                continue;
            }
            running = true;
            if (++counter >= updateInterval)
            {
                counter = 0;
                glideTowardTarget();
            }

            float xl = channelData[0][i], xr = numChannels > 1 ? channelData[1][i] : xl;
            const double l = std::isfinite (xl) ? (double) xl : 0.0, r = std::isfinite (xr) ? (double) xr : 0.0;
            const double mono = 0.5 * (l + r);

            // ---- Early reflections ----
            early[(size_t) earlyPos] = mono;
            std::array<double, numGroups> gl {}, gr {};
            for (int k = 0; k < numImages; ++k)
            {
                auto& tap = taps[(size_t) k];
                tap.delay += tapGlide * (tap.targetDelay - tap.delay);
                const double v = readEarly (tap.delay);
                gl[(size_t) tap.group] += v * tap.gainL;
                gr[(size_t) tap.group] += v * tap.gainR;
            }
            double earlyL = 0.0, earlyR = 0.0;
            for (int g = 0; g < numGroups; ++g)
            {
                auto& grp = groups[(size_t) g];
                earlyL += grp.eq[0].run (gl[(size_t) g]);
                earlyR += grp.eq[1].run (gr[(size_t) g]);
            }

            // ---- Late reverberation: 16 lines, a Hadamard mixing matrix, each line losing exactly
            // what Sabine's T60 says for its length, band by band ----
            const double lateIn = readEarly (lateDelay);
            std::array<double, numLines> y {};
            double lateL = 0.0, lateR = 0.0;
            for (int k = 0; k < numLines; ++k)
            {
                auto& line = lines[(size_t) k];
                line.length += lineGlide * (line.targetLength - line.length);
                if (std::abs (line.length - line.targetLength) < 1.0e-3) line.length = line.targetLength;
                y[(size_t) k] = line.eq.run (readLine (line, line.length));
                lateL += y[(size_t) k] * outL[(size_t) k];
                lateR += y[(size_t) k] * outR[(size_t) k];
            }
            hadamard (y);
            for (int k = 0; k < numLines; ++k)
                lines[(size_t) k].buffer[(size_t) writePos] = y[(size_t) k] + inGain[(size_t) k] * lateIn;
            if (++writePos >= lineSize) writePos = 0;
            if (++earlyPos >= earlySize) earlyPos = 0;
            lateL *= lateGain; lateR *= lateGain;
            envelope += envelopeCoeff * (0.5 * (lateL * lateL + lateR * lateR) - envelope);

            const float w = current.mix * level;
            if (w <= 0.0f)
                continue;
            if (numChannels == 1)
            {
                const double wet = directGain * l + 0.70710678 * (earlyL + earlyR + lateL + lateR);
                channelData[0][i] = (float) ((double) xl * (1.0 - w) + wet * w);
            }
            else
            {
                channelData[0][i] = (float) ((double) xl * (1.0 - w) + (directGain * l + earlyL + lateL) * w);
                channelData[1][i] = (float) ((double) xr * (1.0 - w) + (directGain * r + earlyR + lateR) * w);
            }
        }
    }

    // For the panel's view and readout
    Params getCurrent() const { return current; }
    const Acoustics& getAcoustics() const { return acoustics; }
    double getLateLevel() const { return envelope; }   // mean-square of the reverberant sound right now
    double getDirectGain() const { return directGain; }
    double getLateDelaySeconds() const { return lateDelay / sr; }
    double getLineSeconds (int k) const { return lines[(size_t) std::clamp (k, 0, numLines - 1)].length / sr; }

    // ---- A graphic equaliser of six bands: the tool that makes each line lose the right amount
    // at every octave. Low shelf, four peaks and a high shelf (RBJ biquads), with their gains
    // solved so the response hits six targets at once (Valimaki & Liski's method). -------------

    struct Biquad
    {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0, s1 = 0.0, s2 = 0.0;
        double run (double x)
        {
            const double y = b0 * x + s1;
            s1 = b1 * x - a1 * y + s2;
            s2 = b2 * x - a2 * y;
            return y;
        }
        void clear() { s1 = s2 = 0.0; }
        double magnitude (double w) const   // |H(e^jw)|
        {
            return magnitudeAt (std::cos (w), std::sin (w), std::cos (2.0 * w), std::sin (2.0 * w));
        }
        double magnitudeAt (double c1, double s1w, double c2, double s2w) const
        {
            const double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1w + b2 * s2w);
            const double dr = 1.0 + a1 * c1 + a2 * c2, di = -(a1 * s1w + a2 * s2w);
            return std::sqrt ((nr * nr + ni * ni) / (dr * dr + di * di));
        }
    };

    struct Equaliser
    {
        std::array<Biquad, numBands> f;
        double gain = 1.0;
        double run (double x)
        {
            for (auto& b : f) x = b.run (x);
            return gain * x;
        }
    };

    // Sets e to the six target gains (dB at 125 .. 4k)
    void design (Equaliser& e, const std::array<double, numBands>& targetDb) const
    {
        std::array<double, numFit> t {};
        for (int j = 0; j < numFit; ++j) t[(size_t) j] = 0.5 * (targetDb[(size_t) fitLo[(size_t) j]] + targetDb[(size_t) fitHi[(size_t) j]]);
        std::array<double, numBands + 1> x {};
        solve (t, x);
        apply (e, x);
        // Correction passes: the filters don't add up exactly in dB at large gains, so measure
        // the miss and solve again (small targets need none, large ones a few)
        for (int pass = 0; pass < 6; ++pass)
        {
            std::array<double, numFit> err {};
            double worst = 0.0;
            for (int j = 0; j < numFit; ++j)
            {
                const auto& tr = fitTrig[(size_t) j];
                double m = e.gain;
                for (const auto& b : e.f) m *= b.magnitudeAt (tr[0], tr[1], tr[2], tr[3]);
                err[(size_t) j] = t[(size_t) j] - 20.0 * std::log10 (std::max (m, 1.0e-12));
                if (fitLo[(size_t) j] == fitHi[(size_t) j] && j > 0 && j < numFit - 1) worst = std::max (worst, std::abs (err[(size_t) j]) / std::max (0.1, std::abs (t[(size_t) j])));
            }
            if (worst < 0.01)
                break;
            std::array<double, numBands + 1> dx {};
            solve (err, dx);
            for (size_t k = 0; k < x.size(); ++k) x[k] += dx[k];
            apply (e, x);
        }
    }

    double responseDb (const Equaliser& e, double hz) const
    {
        const double w = 2.0 * pi * hz / sr;
        double m = e.gain;
        for (const auto& b : e.f) m *= b.magnitude (w);
        return 20.0 * std::log10 (std::max (m, 1.0e-12));
    }

    double getSampleRate() const { return sr; }

private:
    struct Line
    {
        std::vector<double> buffer;
        double length = 1000.0, targetLength = 1000.0;
        Equaliser eq;
    };
    struct Tap { double delay = 0.0, targetDelay = 0.0, gainL = 0.0, gainR = 0.0; int group = 0; };
    struct Group { std::array<Equaliser, 2> eq; };

    static constexpr int updateInterval = 32;
    // Fit points: the six band centres, the half-way points between them (where the target is
    // the average of its neighbours, so the response doesn't ripple between bands), and 63 Hz
    // and 8 kHz to hold the ends
    static constexpr int numFit = 13;
    static constexpr std::array<double, numFit> fitHz { 63.0, 125.0, 176.8, 250.0, 353.6, 500.0, 707.1, 1000.0,
                                                        1414.2, 2000.0, 2828.4, 4000.0, 8000.0 };
    static constexpr std::array<int, numFit> fitLo { 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5 };
    static constexpr std::array<int, numFit> fitHi { 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 5 };
    static constexpr std::array<double, numFit> fitWeight { 0.05, 1.0, 0.5, 1.0, 0.5, 1.0, 0.5, 1.0, 0.5, 1.0, 0.5, 1.0, 0.05 };

    static float finiteOr (float v, float fallback) { return std::isfinite (v) ? v : fallback; }

    void step (float& v, float t) const
    {
        const float d = t - v;
        v = std::abs (d) <= mixStep ? t : v + std::copysign (mixStep, d);
    }

    // The filters of the equaliser at gains x (dB): x[0] broadband, then the six filters
    void setFilter (Biquad& b, int k, double gainDb) const
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        if (k == 0 || k == numBands - 1)
        {
            const double f0 = k == 0 ? std::sqrt (125.0 * 250.0) : std::sqrt (2000.0 * 4000.0);
            const double w0 = 2.0 * pi * std::min (f0, 0.45 * sr) / sr, cw = std::cos (w0), alpha = std::sin (w0) / 2.0 * std::sqrt (2.0);
            const double sa = 2.0 * std::sqrt (A) * alpha;
            double b0, b1, b2, a0, a1, a2;
            if (k == 0)   // low shelf
            {
                b0 = A * ((A + 1) - (A - 1) * cw + sa); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - sa);
                a0 = (A + 1) + (A - 1) * cw + sa;       a1 = -2 * ((A - 1) + (A + 1) * cw);    a2 = (A + 1) + (A - 1) * cw - sa;
            }
            else          // high shelf
            {
                b0 = A * ((A + 1) + (A - 1) * cw + sa); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - sa);
                a0 = (A + 1) - (A - 1) * cw + sa;       a1 = 2 * ((A - 1) - (A + 1) * cw);      a2 = (A + 1) - (A - 1) * cw - sa;
            }
            b.b0 = b0 / a0; b.b1 = b1 / a0; b.b2 = b2 / a0; b.a1 = a1 / a0; b.a2 = a2 / a0;
            return;
        }
        const double w0 = 2.0 * pi * std::min (bandHz[(size_t) k], 0.45 * sr) / sr, cw = std::cos (w0);
        const double alpha = std::sin (w0) / (2.0 * 0.9);   // wide enough that neighbours blend smoothly
        const double a0 = 1.0 + alpha / A;
        b.b0 = (1.0 + alpha * A) / a0; b.b1 = -2.0 * cw / a0; b.b2 = (1.0 - alpha * A) / a0;
        b.a1 = -2.0 * cw / a0;         b.a2 = (1.0 - alpha / A) / a0;
    }

    void apply (Equaliser& e, const std::array<double, numBands + 1>& x) const
    {
        e.gain = std::pow (10.0, x[0] / 20.0);
        for (int k = 0; k < numBands; ++k)
            setFilter (e.f[(size_t) k], k, x[(size_t) k + 1]);
    }

    // Least squares: x = pseudo-inverse . t (pseudo-inverse worked out in designShapes)
    void solve (const std::array<double, numFit>& t, std::array<double, numBands + 1>& x) const
    {
        for (size_t r = 0; r < x.size(); ++r)
        {
            double s = 0.0;
            for (size_t j = 0; j < (size_t) numFit; ++j) s += pinv[r][j] * t[j];
            x[r] = s;
        }
    }

    // Each filter's response (dB) at the fit frequencies for a 1 dB setting, then the
    // pseudo-inverse of that matrix (with a column of ones for the broadband gain)
    void designShapes()
    {
        std::array<std::array<double, numBands + 1>, numFit> B {};
        for (int j = 0; j < numFit; ++j)
        {
            B[(size_t) j][0] = 1.0;
            const double w = 2.0 * pi * std::min (fitHz[(size_t) j], 0.49 * sr) / sr;
            fitTrig[(size_t) j] = { std::cos (w), std::sin (w), std::cos (2.0 * w), std::sin (2.0 * w) };
            for (int k = 0; k < numBands; ++k)
            {
                Biquad b;
                setFilter (b, k, 1.0);
                B[(size_t) j][(size_t) k + 1] = 20.0 * std::log10 (b.magnitude (w));
            }
        }
        // (B^T W B)^-1 B^T W (weighted least squares) by Gauss-Jordan
        constexpr int n = numBands + 1;
        std::array<std::array<double, 2 * n>, n> m {};
        for (int r = 0; r < n; ++r)
        {
            for (int c = 0; c < n; ++c)
            {
                double s = 0.0;
                for (int j = 0; j < numFit; ++j) s += fitWeight[(size_t) j] * B[(size_t) j][(size_t) r] * B[(size_t) j][(size_t) c];
                m[(size_t) r][(size_t) c] = s + (r == c && r > 0 ? 1.0e-6 : 0.0);
            }
            m[(size_t) r][(size_t) (n + r)] = 1.0;
        }
        for (int c = 0; c < n; ++c)
        {
            int p = c;
            for (int r = c + 1; r < n; ++r) if (std::abs (m[(size_t) r][(size_t) c]) > std::abs (m[(size_t) p][(size_t) c])) p = r;
            std::swap (m[(size_t) c], m[(size_t) p]);
            const double d = m[(size_t) c][(size_t) c];
            for (auto& v : m[(size_t) c]) v /= d;
            for (int r = 0; r < n; ++r)
                if (r != c)
                {
                    const double f = m[(size_t) r][(size_t) c];
                    for (int k = 0; k < 2 * n; ++k) m[(size_t) r][(size_t) k] -= f * m[(size_t) c][(size_t) k];
                }
        }
        for (int r = 0; r < n; ++r)
            for (int j = 0; j < numFit; ++j)
            {
                double s = 0.0;
                for (int k = 0; k < n; ++k) s += m[(size_t) r][(size_t) (n + k)] * B[(size_t) j][(size_t) k];
                pinv[(size_t) r][(size_t) j] = s * fitWeight[(size_t) j];
            }
    }

    void clearAudio()
    {
        for (auto& l : lines) { std::fill (l.buffer.begin(), l.buffer.end(), 0.0); for (auto& f : l.eq.f) f.clear(); }
        std::fill (early.begin(), early.end(), 0.0);
        for (auto& g : groups) for (auto& ch : g.eq) for (auto& f : ch.f) f.clear();
        envelope = 0.0;
    }

    double readEarly (double delay) const
    {
        double pos = (double) earlyPos - delay;
        while (pos < 0.0) pos += earlySize;
        const int i0 = (int) pos;
        const double frac = pos - i0;
        const int i1 = i0 + 1 >= earlySize ? 0 : i0 + 1;
        return early[(size_t) i0] + frac * (early[(size_t) i1] - early[(size_t) i0]);
    }

    double readLine (const Line& l, double delay) const
    {
        double pos = (double) writePos - delay;
        while (pos < 0.0) pos += lineSize;
        const int i0 = (int) pos;
        const double frac = pos - i0;
        const int i1 = i0 + 1 >= lineSize ? 0 : i0 + 1;
        return l.buffer[(size_t) i0] + frac * (l.buffer[(size_t) i1] - l.buffer[(size_t) i0]);
    }

    static void hadamard (std::array<double, numLines>& v)
    {
        for (int h = 1; h < numLines; h <<= 1)
            for (int i = 0; i < numLines; i += 2 * h)
                for (int j = i; j < i + h; ++j)
                {
                    const double a = v[(size_t) j], b = v[(size_t) (j + h)];
                    v[(size_t) j] = a + b;
                    v[(size_t) (j + h)] = a - b;
                }
        for (auto& x : v) x *= 0.25;   // 1 / sqrt(16): the matrix keeps energy exactly
    }

    void glideTowardTarget()
    {
        auto logGlide = [this] (float& v, float t)
        {
            v = (float) std::exp (std::log ((double) v) + glide * (std::log ((double) t) - std::log ((double) v)));
        };
        const Params before = current;
        logGlide (current.length, target.length);
        logGlide (current.width, target.width);
        logGlide (current.height, target.height);
        logGlide (current.distance, target.distance);
        current.humidity += (float) glide * (target.humidity - current.humidity);
        current.temperature += (float) glide * (target.temperature - current.temperature);
        current.walls = target.walls; current.floor = target.floor; current.ceiling = target.ceiling;
        current.enabled = target.enabled;
        bool moved = std::abs (before.length - current.length) > 1.0e-6f || std::abs (before.width - current.width) > 1.0e-6f
                  || std::abs (before.height - current.height) > 1.0e-6f || std::abs (before.distance - current.distance) > 1.0e-6f
                  || std::abs (before.humidity - current.humidity) > 1.0e-5f || std::abs (before.temperature - current.temperature) > 1.0e-5f;
        auto glideAlphas = [this, &moved] (Alphas& a, int material)
        {
            const auto& t = alphasOf (material);
            for (size_t k = 0; k < a.size(); ++k)
            {
                const double next = std::abs (t[k] - a[k]) < 1.0e-6 ? t[k] : a[k] + glide * (t[k] - a[k]);
                moved = moved || std::abs (next - a[k]) > 0.0;
                a[k] = next;
            }
        };
        glideAlphas (alphaWalls, current.walls);
        glideAlphas (alphaFloor, current.floor);
        glideAlphas (alphaCeiling, current.ceiling);
        if (moved)
            computeRoom (false);
    }

    // Everything that follows from the room: Sabine's T60 per band, the line lengths and their
    // losses, the image sources, and the direct / reverberant balance
    void computeRoom (bool snap)
    {
        const double L = current.length, W = current.width, H = current.height;
        acoustics = analyse (L, W, H, alphaWalls, alphaFloor, alphaCeiling, current.temperature, current.humidity);
        const auto& a = acoustics;

        Point src, lis;
        positions (L, W, H, current.distance, src, lis);
        const double d0 = distanceBetween (src, lis);
        double reverberant = 0.0;
        directAndReverberant (d0, a.totalA[referenceBand], directGain, reverberant);

        // Late reverberation: line lengths spread around the time between bounces
        const double between = std::clamp (a.meanFreePath / a.c, 0.006, 0.05);
        double total = 0.0;
        for (int k = 0; k < numLines; ++k)
        {
            const double spread = std::exp (std::log (0.55) + std::log (1.8 / 0.55) * k / (numLines - 1.0));
            const double len = std::min (between * spread * (1.0 + 0.03 * std::sin (7.1 * k)) * sr, (double) lineSize - 4.0);
            auto& line = lines[(size_t) k];
            line.targetLength = std::round (len);
            if (snap) line.length = line.targetLength;
            total += line.targetLength;
        }
        for (int k = 0; k < numLines; ++k)
        {
            auto& line = lines[(size_t) k];
            std::array<double, numBands> lossDb {};
            for (int b = 0; b < numBands; ++b)
            {
                const double t60 = std::clamp (a.sabine[(size_t) b], minT60, maxT60);
                lossDb[(size_t) b] = -60.0 * (line.targetLength / sr) / t60;   // 60 dB per T60
            }
            design (line.eq, lossDb);
        }
        // Energy of the late sound for a unit impulse is T60 sr / (6 ln 10 . total length);
        // scale it so the reverberant field sits where 16 pi r^2 / A puts it against the direct sound
        const double t60ref = std::clamp (a.sabine[referenceBand], minT60, maxT60);
        lateGain = reverberant / std::sqrt (t60ref * sr / (6.0 * std::log (10.0) * total));
        lateDelay = std::clamp (a.meanFreePath / a.c * sr, 1.0, (double) earlySize - 2.0);

        // Early reflections: the mirror images
        std::array<std::array<double, numBands>, numGroups> groupDb {};
        auto reflectDb = [] (const Alphas& al, int b) { return 10.0 * std::log10 (std::max (1.0 - al[(size_t) b], 0.01)); };
        for (int k = 0; k < numImages; ++k)
        {
            const auto& im = images()[(size_t) k];
            const auto p = imageOf (im, src, L, W, H);
            const double d = distanceBetween (p, lis);
            auto& tap = taps[(size_t) k];
            tap.group = groupOf (im);
            tap.targetDelay = std::clamp ((d - d0) / a.c * sr, 1.0, (double) earlySize - 2.0);
            if (snap) tap.delay = tap.targetDelay;
            const double g = directGain * d0 / d;
            const double side = std::clamp ((p.y - lis.y) / d, -1.0, 1.0);   // where it comes from, side to side
            const double angle = (side + 1.0) * 0.25 * pi;
            tap.gainL = g * std::sin (angle) * 1.41421356;
            tap.gainR = g * std::cos (angle) * 1.41421356;
            if (channels < 2) { tap.gainL = tap.gainR = g * 0.70710678; }
            for (int b = 0; b < numBands; ++b)
                groupDb[(size_t) tap.group][(size_t) b] = im.walls * reflectDb (alphaWalls, b) + im.floors * reflectDb (alphaFloor, b)
                                                         + im.ceilings * reflectDb (alphaCeiling, b);
        }
        for (int g = 0; g < numGroups; ++g)
        {
            Equaliser e;
            design (e, groupDb[(size_t) g]);
            for (auto& ch : groups[(size_t) g].eq)   // keep the filter state, change only the coefficients
            {
                ch.gain = e.gain;
                for (int k = 0; k < numBands; ++k)
                {
                    auto& f = ch.f[(size_t) k];
                    const auto& n = e.f[(size_t) k];
                    f.b0 = n.b0; f.b1 = n.b1; f.b2 = n.b2; f.a1 = n.a1; f.a2 = n.a2;
                }
            }
        }
    }

    // Injection and output gains: fixed patterns of signs (orthogonal-ish, unit length)
    static constexpr std::array<double, numLines> inGain { 0.25, 0.25, -0.25, 0.25, -0.25, -0.25, 0.25, -0.25,
                                                           0.25, -0.25, -0.25, -0.25, 0.25, 0.25, 0.25, -0.25 };
    static constexpr std::array<double, numLines> outL { 0.25, -0.25, 0.25, 0.25, -0.25, 0.25, -0.25, -0.25,
                                                         0.25, 0.25, -0.25, 0.25, 0.25, -0.25, -0.25, 0.25 };
    static constexpr std::array<double, numLines> outR { -0.25, 0.25, 0.25, -0.25, 0.25, 0.25, -0.25, 0.25,
                                                         0.25, -0.25, 0.25, 0.25, -0.25, -0.25, 0.25, 0.25 };

    Params target, current;
    Alphas alphaWalls {}, alphaFloor {}, alphaCeiling {};
    Acoustics acoustics;
    std::array<Line, numLines> lines;
    std::array<Tap, numImages> taps {};
    std::array<Group, numGroups> groups {};
    std::vector<double> early;
    std::array<std::array<double, numFit>, numBands + 1> pinv {};
    std::array<std::array<double, 4>, numFit> fitTrig {};
    double sr = 44100.0, glide = 0.0, envelopeCoeff = 0.0, envelope = 0.0;
    double directGain = 1.0, lateGain = 0.0, lateDelay = 1.0;
    static constexpr double tapGlide = 0.0005, lineGlide = 0.0005;
    float mixStep = 0.0f, level = 0.0f;
    int channels = 2, lineSize = 0, earlySize = 0, writePos = 0, earlyPos = 0, counter = 0;
    bool running = false;
};
