#pragma once

// Every parameter's ID, range and default in one place, plus the conversion from
// knob values to each engine's settings. Shared by the plugin, the factory presets
// and the tests, so they can never disagree. No JUCE dependency.

#include "ChorusEngine.h"
#include "HarmonyEngine.h"
#include "UnisonEngine.h"
#include "OutputStage.h"
#include "PropagationEngine.h"
#include "ShapiroEngine.h"
#include "ThermoEngine.h"
#include "PhononEngine.h"
#include "QuantumEngine.h"
#include "HeisenbergEngine.h"
#include "StringEngine.h"
#include "QEDEngine.h"
#include "SabineEngine.h"
#include "BohrEngine.h"

#include <array>
#include <cmath>
#include <cstring>

namespace ParamInfo
{
    enum Index
    {
        rate, depth, delay, feedback, width, mix,
        drive, lowcut, midcut, midfreq, highcut,
        harmony, harmonyinterval, harmonypedal,
        unison, unisonvoices, unisondetune, unisonspread, unisonblend,
        globalmix, master,
        reference,
        propagation, propdistance, propspeed, proptravel, proprate, propmix,
        shapiro, shapiromass, shapiroimpact, shapirorate, shapirolens, shapiromix,
        thermo, thermotemp, thermodamping, thermospring, thermoparticles, thermomix,
        phonon, phonontop, phononratio, phonontemp, phononlife, phononmix,
        quantum, quantumatom, quantumstep, quantumrate, quantumpump, quantumphoton, quantummix,
        heis, heisfocus, heisplanck, heisdensity, heisspread, heismix,
        string, stringtension, stringradius, stringdims, stringdecay, stringmix,
        qed, qedmass, qedangle, qedaperture, qedcoupling, qedmix,
        sabine, sabinelength, sabinewidth, sabineheight, sabinewalls, sabinefloor, sabineceiling,
        sabinehumidity, sabinetemp, sabinedistance, sabinemix,
        bohr, bohrcharge, bohrseries, bohrrydberg, bohrtemp, bohrdecay, bohrmix,
        count
    };

    struct Spec { const char* id; float min, max, def; };

    // Values are in the units the knobs show (Hz, ms, %, dB ...); switches are 0/1.
    inline const std::array<Spec, count>& specs()
    {
        static const std::array<Spec, count> s {{
            { "rate",            ChorusEngine::minRateHz,      ChorusEngine::maxRateHz,       0.8f },
            { "depth",           0.0f,                         ChorusEngine::maxDepthMs,      3.0f },
            { "delay",           ChorusEngine::minBaseDelayMs, ChorusEngine::maxBaseDelayMs, 12.0f },
            { "feedback",       -ChorusEngine::maxFeedback,    ChorusEngine::maxFeedback,     0.0f },
            { "width",           0.0f,                         180.0f,                       90.0f },
            { "mix",             0.0f,                         100.0f,                       50.0f },
            { "drive",           0.0f,                         100.0f,                        0.0f },
            { "lowcut",          ChorusEngine::minLowCutHz,    ChorusEngine::maxLowCutHz,     ChorusEngine::minLowCutHz },
            { "midcut",          0.0f,                         ChorusEngine::maxMidCutDb,     0.0f },
            { "midfreq",         ChorusEngine::minMidFreqHz,   ChorusEngine::maxMidFreqHz,    ChorusEngine::defaultMidFreqHz },
            { "highcut",         ChorusEngine::minHighCutHz,   ChorusEngine::maxHighCutHz,    ChorusEngine::maxHighCutHz },
            { "harmony",         0.0f,                         1.0f,                          0.0f },
            { "harmonyinterval", 0.0f,                         (float) HarmonyEngine::numIntervals - 1.0f, 0.0f },
            { "harmonypedal",    0.0f,                         100.0f,                        0.0f },
            { "unison",          0.0f,                         1.0f,                          0.0f },
            { "unisonvoices",    (float) UnisonEngine::minVoices, (float) UnisonEngine::maxVoices, 4.0f },
            { "unisondetune",    0.0f,                         UnisonEngine::maxDetuneCents, 12.0f },
            { "unisonspread",    0.0f,                         100.0f,                       70.0f },
            { "unisonblend",     0.0f,                         100.0f,                       50.0f },
            { "globalmix",       0.0f,                         100.0f,                      100.0f },
            { "master",          OutputStage::minMasterDb,     OutputStage::maxMasterDb,      0.0f },
            { "reference",       415.0f,                       466.0f,                      440.0f },
            { "propagation",     0.0f,                         1.0f,                          0.0f },
            { "propdistance",    PropagationEngine::minDistanceM, PropagationEngine::maxDistanceM, 10.0f },
            { "propspeed",       PropagationEngine::minSpeed,  PropagationEngine::maxSpeed,   PropagationEngine::airSpeed },
            { "proptravel",      0.0f,                         PropagationEngine::maxTravelM, 20.0f },
            { "proprate",        PropagationEngine::minRateHz, PropagationEngine::maxRateHz,  0.1f },
            { "propmix",         0.0f,                         100.0f,                       50.0f },
            { "shapiro",         0.0f,                         1.0f,                          0.0f },
            { "shapiromass",     ShapiroEngine::minMassSolar,  ShapiroEngine::maxMassSolar, 500.0f },
            { "shapiroimpact",   0.0f,                         ShapiroEngine::maxImpact,      0.5f },
            { "shapirorate",     ShapiroEngine::minRateHz,     ShapiroEngine::maxRateHz,      0.2f },
            { "shapirolens",     0.0f,                         100.0f,                       50.0f },
            { "shapiromix",      0.0f,                         100.0f,                       50.0f },
            { "thermo",          0.0f,                         1.0f,                          0.0f },
            { "thermotemp",      0.0f,                         ThermoEngine::maxTemperatureK, ThermoEngine::roomTemperatureK },
            { "thermodamping",   ThermoEngine::minDamping,     ThermoEngine::maxDamping,      0.3f },
            { "thermospring",    ThermoEngine::minSpringHz,    ThermoEngine::maxSpringHz,     2.0f },
            { "thermoparticles", (float) ThermoEngine::minParticles, (float) ThermoEngine::maxParticles, 4.0f },
            { "thermomix",       0.0f,                         100.0f,                       50.0f },
            { "phonon",          0.0f,                         1.0f,                          0.0f },
            { "phonontop",       PhononEngine::minTopHz,       PhononEngine::maxTopHz,     1200.0f },
            { "phononratio",     PhononEngine::minMassRatio,   PhononEngine::maxMassRatio,    2.5f },
            { "phonontemp",      PhononEngine::minTemperatureK, PhononEngine::maxTemperatureK, 300.0f },
            { "phononlife",      PhononEngine::minLifetime,    PhononEngine::maxLifetime,     0.6f },
            { "phononmix",       0.0f,                         100.0f,                       35.0f },
            { "quantum",         0.0f,                         1.0f,                          0.0f },
            { "quantumatom",     0.0f,                         (float) QuantumEngine::numAtoms - 1.0f, (float) QuantumEngine::hydrogen },
            { "quantumstep",     0.0f,                         QuantumEngine::maxStepSemitones, 7.0f },
            { "quantumrate",     QuantumEngine::minRateHz,     QuantumEngine::maxRateHz,      1.5f },
            { "quantumpump",     0.0f,                         100.0f,                       50.0f },
            { "quantumphoton",   0.0f,                         100.0f,                       30.0f },
            { "quantummix",      0.0f,                         100.0f,                       50.0f },
            { "heis",            0.0f,                         1.0f,                          0.0f },
            { "heisfocus",       0.0f,                         100.0f,                       50.0f },
            { "heisplanck",      HeisenbergEngine::minPlanck,  HeisenbergEngine::maxPlanck,     5.0f },
            { "heisdensity",     HeisenbergEngine::minDensity, HeisenbergEngine::maxDensity,    4.0f },
            { "heisspread",      0.0f,                         100.0f,                       70.0f },
            { "heismix",         0.0f,                         100.0f,                       50.0f },
            { "string",          0.0f,                         1.0f,                          0.0f },
            { "stringtension",   StringEngine::minTension,     StringEngine::maxTension,    110.0f },
            { "stringradius",    StringEngine::minRadius,      StringEngine::maxRadius,       0.7f },
            { "stringdims",      (float) StringEngine::minDimensions, (float) StringEngine::maxDimensions, 1.0f },
            { "stringdecay",     StringEngine::minDecay,       StringEngine::maxDecay,        1.2f },
            { "stringmix",       0.0f,                         100.0f,                       40.0f },
            { "qed",             0.0f,                         1.0f,                          0.0f },
            { "qedmass",         QEDEngine::minMassHz,         QEDEngine::maxMassHz,       2000.0f },
            { "qedangle",        0.0f,                         QEDEngine::maxAngleDeg,       90.0f },
            { "qedaperture",     0.0f,                         QEDEngine::maxApertureDeg,    15.0f },
            { "qedcoupling",     QEDEngine::minCoupling,       QEDEngine::maxCoupling,        0.5f },
            { "qedmix",          0.0f,                         100.0f,                       50.0f },
            { "sabine",          0.0f,                         1.0f,                          0.0f },
            { "sabinelength",    SabineEngine::minLength,      SabineEngine::maxLength,      12.0f },
            { "sabinewidth",     SabineEngine::minWidth,       SabineEngine::maxWidth,        8.0f },
            { "sabineheight",    SabineEngine::minHeight,      SabineEngine::maxHeight,       4.0f },
            { "sabinewalls",     0.0f,                         (float) SabineEngine::numMaterials - 1.0f, (float) SabineEngine::plaster },
            { "sabinefloor",     0.0f,                         (float) SabineEngine::numMaterials - 1.0f, (float) SabineEngine::woodFloor },
            { "sabineceiling",   0.0f,                         (float) SabineEngine::numMaterials - 1.0f, (float) SabineEngine::plaster },
            { "sabinehumidity",  SabineEngine::minHumidity,    SabineEngine::maxHumidity,    50.0f },
            { "sabinetemp",      SabineEngine::minTemperature, SabineEngine::maxTemperature, 20.0f },
            { "sabinedistance",  SabineEngine::minDistance,    SabineEngine::maxDistance,     4.0f },
            { "sabinemix",       0.0f,                         100.0f,                       40.0f },
            { "bohr",            0.0f,                         1.0f,                          0.0f },
            { "bohrcharge",      (float) BohrEngine::minZ,     (float) BohrEngine::maxZ,      1.0f },
            { "bohrseries",      0.0f,                         (float) BohrEngine::numSeries - 1.0f, 1.0f },
            { "bohrrydberg",     BohrEngine::minRydberg,       BohrEngine::maxRydberg,     4000.0f },
            { "bohrtemp",        BohrEngine::minTemperature,   BohrEngine::maxTemperature, 10000.0f },
            { "bohrdecay",       BohrEngine::minDecay,         BohrEngine::maxDecay,          1.0f },
            { "bohrmix",         0.0f,                         100.0f,                       40.0f },
        }};
        return s;
    }

    using Values = std::array<float, count>;

    inline Values defaults()
    {
        Values v {};
        for (int i = 0; i < count; ++i)
            v[(size_t) i] = specs()[(size_t) i].def;
        return v;
    }

    // Index of a parameter ID, or -1 if there is no such parameter
    inline int indexOf (const char* id)
    {
        for (int i = 0; i < count; ++i)
            if (std::strcmp (specs()[(size_t) i].id, id) == 0)
                return i;
        return -1;
    }

    inline float get (const Values& v, Index i) { return v[(size_t) i]; }

    // ---- Knob values -> engine settings --------------------------------------

    inline ChorusEngine::Params chorus (const Values& v)
    {
        ChorusEngine::Params p;
        p.rateHz    = get (v, rate);
        p.depthMs   = get (v, depth);
        p.delayMs   = get (v, delay);
        p.feedback  = get (v, feedback);
        p.widthDeg  = get (v, width);
        p.mix       = get (v, mix) * 0.01f;      // knob is 0-100 %
        p.drive     = get (v, drive) * 0.01f;    // knob is 0-100 %
        p.lowCutHz  = get (v, lowcut);
        p.midCutDb  = get (v, midcut);
        p.midFreqHz = get (v, midfreq);
        p.highCutHz = get (v, highcut);
        return p;
    }

    inline HarmonyEngine::Params harmonyParams (const Values& v)
    {
        HarmonyEngine::Params p;
        p.enabled  = get (v, harmony) >= 0.5f;
        p.interval = (int) std::lround (get (v, harmonyinterval));
        p.pedal    = get (v, harmonypedal) * 0.01f;
        return p;
    }

    inline UnisonEngine::Params unisonParams (const Values& v)
    {
        UnisonEngine::Params p;
        p.enabled     = get (v, unison) >= 0.5f;
        p.voices      = (int) std::lround (get (v, unisonvoices));
        p.detuneCents = get (v, unisondetune);
        p.spread      = get (v, unisonspread) * 0.01f;
        p.blend       = get (v, unisonblend) * 0.01f;
        return p;
    }

    inline OutputStage::Params outputParams (const Values& v)
    {
        OutputStage::Params p;
        p.mix      = get (v, globalmix) * 0.01f;
        p.masterDb = get (v, master);
        return p;
    }

    inline PropagationEngine::Params propagationParams (const Values& v)
    {
        PropagationEngine::Params p;
        p.enabled   = get (v, propagation) >= 0.5f;
        p.distanceM = get (v, propdistance);
        p.speed     = get (v, propspeed);
        p.travelM   = get (v, proptravel);
        p.rateHz    = get (v, proprate);
        p.mix       = get (v, propmix) * 0.01f;
        return p;
    }

    inline ShapiroEngine::Params shapiroParams (const Values& v)
    {
        ShapiroEngine::Params p;
        p.enabled   = get (v, shapiro) >= 0.5f;
        p.massSolar = get (v, shapiromass);
        p.impact    = get (v, shapiroimpact);
        p.rateHz    = get (v, shapirorate);
        p.lens      = get (v, shapirolens) * 0.01f;
        p.mix       = get (v, shapiromix) * 0.01f;
        return p;
    }

    inline ThermoEngine::Params thermoParams (const Values& v)
    {
        ThermoEngine::Params p;
        p.enabled      = get (v, thermo) >= 0.5f;
        p.temperatureK = get (v, thermotemp);
        p.damping      = get (v, thermodamping);
        p.springHz     = get (v, thermospring);
        p.particles    = (int) std::lround (get (v, thermoparticles));
        p.mix          = get (v, thermomix) * 0.01f;
        return p;
    }

    inline PhononEngine::Params phononParams (const Values& v)
    {
        PhononEngine::Params p;
        p.enabled      = get (v, phonon) >= 0.5f;
        p.topHz        = get (v, phonontop);
        p.massRatio    = get (v, phononratio);
        p.temperatureK = get (v, phonontemp);
        p.lifetime     = get (v, phononlife);
        p.mix          = get (v, phononmix) * 0.01f;
        return p;
    }

    inline QuantumEngine::Params quantumParams (const Values& v)
    {
        QuantumEngine::Params p;
        p.enabled       = get (v, quantum) >= 0.5f;
        p.atom          = (int) std::lround (get (v, quantumatom));
        p.stepSemitones = get (v, quantumstep);
        p.rateHz        = get (v, quantumrate);
        p.pump          = get (v, quantumpump) * 0.01f;
        p.photon        = get (v, quantumphoton) * 0.01f;
        p.mix           = get (v, quantummix) * 0.01f;
        return p;
    }

    inline HeisenbergEngine::Params heisenbergParams (const Values& v)
    {
        HeisenbergEngine::Params p;
        p.enabled = get (v, heis) >= 0.5f;
        p.focus   = get (v, heisfocus) * 0.01f;
        p.planck  = get (v, heisplanck);
        p.density = get (v, heisdensity);
        p.spread  = get (v, heisspread) * 0.01f;
        p.mix     = get (v, heismix) * 0.01f;
        return p;
    }

    inline StringEngine::Params stringParams (const Values& v)
    {
        StringEngine::Params p;
        p.enabled    = get (v, string) >= 0.5f;
        p.tensionHz  = get (v, stringtension);
        p.radius     = get (v, stringradius);
        p.dimensions = (int) std::lround (get (v, stringdims));
        p.decay      = get (v, stringdecay);
        p.mix        = get (v, stringmix) * 0.01f;
        return p;
    }

    inline QEDEngine::Params qedParams (const Values& v)
    {
        QEDEngine::Params p;
        p.enabled     = get (v, qed) >= 0.5f;
        p.massHz      = get (v, qedmass);
        p.angleDeg    = get (v, qedangle);
        p.apertureDeg = get (v, qedaperture);
        p.coupling    = get (v, qedcoupling);
        p.mix         = get (v, qedmix) * 0.01f;
        return p;
    }

    inline SabineEngine::Params sabineParams (const Values& v)
    {
        SabineEngine::Params p;
        p.enabled     = get (v, sabine) >= 0.5f;
        p.length      = get (v, sabinelength);
        p.width       = get (v, sabinewidth);
        p.height      = get (v, sabineheight);
        p.walls       = (int) std::lround (get (v, sabinewalls));
        p.floor       = (int) std::lround (get (v, sabinefloor));
        p.ceiling     = (int) std::lround (get (v, sabineceiling));
        p.humidity    = get (v, sabinehumidity);
        p.temperature = get (v, sabinetemp);
        p.distance    = get (v, sabinedistance);
        p.mix         = get (v, sabinemix) * 0.01f;
        return p;
    }

    inline BohrEngine::Params bohrParams (const Values& v)
    {
        BohrEngine::Params p;
        p.enabled     = get (v, bohr) >= 0.5f;
        p.charge      = (int) std::lround (get (v, bohrcharge));
        p.series      = (int) std::lround (get (v, bohrseries)) + 1;   // the menu's first entry is Lyman (n1 = 1)
        p.rydbergHz   = get (v, bohrrydberg);
        p.temperature = get (v, bohrtemp);
        p.decay       = get (v, bohrdecay);
        p.mix         = get (v, bohrmix) * 0.01f;
        return p;
    }
}
