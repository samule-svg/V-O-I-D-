// Checks all 250 factory presets: valid, in range, distinct, actually using the
// sections they claim, stable, and level-matched to the dry signal. No JUCE needed.

#include "ParamInfo.h"
#include "FactoryPresets.h"
#include "TestSignal.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>

static int failures = 0;

#define CHECK(cond, msg)                                                         \
    do {                                                                         \
        if (! (cond)) { std::printf ("  FAIL: %s  (%s:%d)\n", std::string (msg).c_str(), __FILE__, __LINE__); ++failures; } \
    } while (0)

static ParamInfo::Values valuesOf (const FactoryPreset& p)
{
    auto v = ParamInfo::defaults();
    for (const auto& pv : p.values)
        if (const int i = ParamInfo::indexOf (pv.id); i >= 0)
            v[(size_t) i] = pv.value;
    return v;
}

static bool differs (float a, float b) { return std::abs (a - b) > 1.0e-6f; }

int main()
{
    using namespace ParamInfo;
    const auto& list = factoryPresets();
    const auto def = defaults();

    std::puts ("there are 50 Harmony, 50 Full and 15 each of Propagation, Shapiro, Thermodynamics, Phonons, Quantum, Heisenberg, String, QED, Sabine and Bohr presets");
    int harmonyCount = 0, fullCount = 0, propagationCount = 0, shapiroCount = 0, thermoCount = 0, phononCount = 0, quantumCount = 0,
        heisCount = 0, stringCount = 0, qedCount = 0, sabineCount = 0, bohrCount = 0;
    std::set<std::string> names;
    for (const auto& p : list)
    {
        const std::string cat = p.category;
        harmonyCount += cat == "Harmony";
        fullCount += cat == "Full";
        propagationCount += cat == "Propagation";
        shapiroCount += cat == "Shapiro";
        thermoCount += cat == "Thermodynamics";
        phononCount += cat == "Phonons";
        quantumCount += cat == "Quantum";
        heisCount += cat == "Heisenberg";
        stringCount += cat == "String";
        qedCount += cat == "QED";
        sabineCount += cat == "Sabine";
        bohrCount += cat == "Bohr";
        CHECK (cat == "Harmony" || cat == "Full" || cat == "Propagation" || cat == "Shapiro" || cat == "Thermodynamics"
               || cat == "Phonons" || cat == "Quantum" || cat == "Heisenberg" || cat == "String" || cat == "QED" || cat == "Sabine" || cat == "Bohr",
               std::string (p.name) + ": unknown category " + cat);
        CHECK (names.insert (p.name).second, std::string ("duplicate name: ") + p.name);
        CHECK (std::string (p.name).size() <= 24, std::string (p.name) + ": name too long for the menu");
    }
    CHECK (harmonyCount == 50 && fullCount == 50 && propagationCount == 15 && shapiroCount == 15 && thermoCount == 15
           && phononCount == 15 && quantumCount == 15 && heisCount == 15 && stringCount == 15 && qedCount == 15 && sabineCount == 15 && bohrCount == 15,
           "counts: " + std::to_string (harmonyCount) + " harmony, " + std::to_string (fullCount) + " full, "
           + std::to_string (propagationCount) + " propagation, " + std::to_string (shapiroCount) + " shapiro, "
           + std::to_string (thermoCount) + " thermodynamics, " + std::to_string (phononCount) + " phonons, "
           + std::to_string (quantumCount) + " quantum, " + std::to_string (heisCount) + " heisenberg, " + std::to_string (stringCount) + " string, " + std::to_string (qedCount) + " qed, " + std::to_string (sabineCount) + " sabine, " + std::to_string (bohrCount) + " bohr");
    CHECK (list.size() == 250, "250 presets in all");

    std::puts ("every value names a real parameter and sits inside its range");
    for (const auto& p : list)
        for (const auto& pv : p.values)
        {
            const int i = indexOf (pv.id);
            const std::string where = std::string (p.name) + " / " + pv.id;
            CHECK (i >= 0, where + ": no such parameter");
            if (i < 0) continue;
            const auto& s = specs()[(size_t) i];
            CHECK (pv.value >= s.min && pv.value <= s.max, where + " = " + std::to_string (pv.value) + " out of range");
            CHECK (i != reference, where + ": presets must not change the tuning reference");
            if (i == harmony || i == unison || i == harmonyinterval || i == unisonvoices || i == propagation || i == shapiro
                || i == thermo || i == thermoparticles || i == phonon || i == quantum || i == quantumatom || i == heis || i == string || i == stringdims || i == qed || i == sabine || i == sabinewalls || i == sabinefloor || i == sabineceiling || i == bohr || i == bohrcharge || i == bohrseries)
                CHECK (std::abs (pv.value - std::round (pv.value)) < 1.0e-6f, where + " must be a whole number");
        }

    std::puts ("T-Dual Pair A and B are different settings that sound exactly alike (T-duality)");
    {
        const FactoryPreset* a = nullptr; const FactoryPreset* b = nullptr;
        for (const auto& p : list) { if (std::string (p.name) == "T-Dual Pair A") a = &p; if (std::string (p.name) == "T-Dual Pair B") b = &p; }
        CHECK (a != nullptr && b != nullptr, "both presets exist");
        if (a != nullptr && b != nullptr)
        {
            const auto va = valuesOf (*a), vb = valuesOf (*b);
            CHECK (std::abs (va[stringradius] * vb[stringradius] - 1.0f) < 1.0e-6f, "their radii are each other's inverse");
            const auto input = TestSignal::guitarChords (48000.0, 2.0);
            const auto oa = TestSignal::render (va, input, 48000.0), ob = TestSignal::render (vb, input, 48000.0);
            float worst = 0.0f;
            for (size_t i = 0; i < oa.l.size(); ++i) worst = std::max ({ worst, std::abs (oa.l[i] - ob.l[i]), std::abs (oa.r[i] - ob.r[i]) });
            CHECK (worst < 1.0e-5f, "and they sound the same (largest difference " + std::to_string (worst) + ")");
        }
    }

    std::puts ("no two presets are identical");
    for (size_t a = 0; a < list.size(); ++a)
        for (size_t b = a + 1; b < list.size(); ++b)
        {
            const auto va = valuesOf (list[a]), vb = valuesOf (list[b]);
            bool same = true;
            for (int i = 0; i < count; ++i)
                if (i != master && differs (va[(size_t) i], vb[(size_t) i])) same = false;
            CHECK (! same, std::string (list[a].name) + " and " + list[b].name + " are the same sound");
        }

    std::puts ("Harmony presets use the harmony, and cover every interval at heel and toe");
    std::set<std::pair<int, int>> covered;   // (interval, heel=0 / toe=1)
    for (const auto& p : list)
    {
        if (std::string (p.category) != "Harmony") continue;
        const auto v = valuesOf (p);
        CHECK (v[harmony] >= 0.5f, std::string (p.name) + ": harmony is off");
        const int iv = (int) std::lround (v[harmonyinterval]);
        if (v[harmonypedal] <= 0.0f)   covered.insert ({ iv, 0 });
        if (v[harmonypedal] >= 100.0f) covered.insert ({ iv, 1 });
    }
    for (int iv = 0; iv < HarmonyEngine::numIntervals; ++iv)
        CHECK (covered.count ({ iv, 0 }) && covered.count ({ iv, 1 }), "interval setting " + std::to_string (iv + 1) + " needs a heel and a toe preset");

    std::puts ("Full presets use at least four of the five sections");
    for (const auto& p : list)
    {
        if (std::string (p.category) != "Full") continue;
        const auto v = valuesOf (p);
        auto any = [&] (std::initializer_list<Index> ids) { for (auto i : ids) if (differs (v[(size_t) i], def[(size_t) i])) return true; return false; };
        const int used = (int) any ({ rate, depth, delay, feedback, width })
                       + (int) any ({ drive, lowcut, midcut, highcut, mix })
                       + (int) (v[harmony] >= 0.5f)
                       + (int) (v[unison] >= 0.5f)
                       + (int) any ({ globalmix, master });
        CHECK (used >= 4, std::string (p.name) + " uses only " + std::to_string (used) + " sections");
    }

    std::puts ("Propagation, Shapiro and Thermodynamics presets use their panel, with delays short enough to level-match");
    for (const auto& p : list)
    {
        const std::string cat = p.category;
        const auto v = valuesOf (p);
        if (cat == "Propagation")
        {
            CHECK (v[propagation] >= 0.5f && v[propmix] > 0.0f, std::string (p.name) + ": propagation is off or silent");
            CHECK (v[shapiro] < 0.5f, std::string (p.name) + ": keep Shapiro presets separate");
        }
        if (cat == "Shapiro")
        {
            CHECK (v[shapiro] >= 0.5f && v[shapiromix] > 0.0f, std::string (p.name) + ": shapiro is off or silent");
            CHECK (v[propagation] < 0.5f, std::string (p.name) + ": keep Propagation presets separate");
        }
        if (cat == "Thermodynamics")
        {
            CHECK (v[thermo] >= 0.5f && v[thermomix] > 0.0f, std::string (p.name) + ": thermodynamics is off or silent");
            CHECK (v[propagation] < 0.5f && v[shapiro] < 0.5f, std::string (p.name) + ": keep the physics panels separate");
        }
        else
        {
            CHECK (v[thermo] < 0.5f, std::string (p.name) + ": only Thermodynamics presets use that panel");
        }
        // Each of the newer panels is used only by its own presets
        CHECK ((v[phonon] >= 0.5f) == (cat == "Phonons"), std::string (p.name) + ": Phonons on exactly in Phonons presets");
        CHECK ((v[quantum] >= 0.5f) == (cat == "Quantum"), std::string (p.name) + ": Quantum Jumps on exactly in Quantum presets");
        CHECK ((v[heis] >= 0.5f) == (cat == "Heisenberg"), std::string (p.name) + ": Heisenberg on exactly in Heisenberg presets");
        if (cat == "Heisenberg") CHECK (v[heismix] > 0.0f, std::string (p.name) + ": heisenberg is silent");
        CHECK ((v[string] >= 0.5f) == (cat == "String"), std::string (p.name) + ": String Theory on exactly in String presets");
        if (cat == "String") CHECK (v[stringmix] > 0.0f, std::string (p.name) + ": the string is silent");
        if (cat == "Phonons") CHECK (v[phononmix] > 0.0f, std::string (p.name) + ": phonons are silent");
        if (cat == "Quantum") CHECK (v[quantummix] > 0.0f || v[quantumphoton] > 0.0f, std::string (p.name) + ": quantum jumps are silent");
        if (cat == "Phonons" || cat == "Quantum" || cat == "Heisenberg" || cat == "String")
            CHECK (v[propagation] < 0.5f && v[shapiro] < 0.5f && v[thermo] < 0.5f, std::string (p.name) + ": keep the panels separate");
        if (cat != "Propagation" && cat != "Shapiro" && cat != "Thermodynamics" && cat != "Phonons" && cat != "Quantum"
            && cat != "Heisenberg" && cat != "String")
            CHECK (v[propagation] < 0.5f && v[shapiro] < 0.5f, std::string (p.name) + ": older presets keep the new panels off");

        // The level is measured from 1 s on, so every delayed sound must arrive well before that
        const double farthest = std::sqrt ((double) v[propdistance] * v[propdistance] + (double) v[proptravel] * v[proptravel])
                              + 0.5 * PropagationEngine::micSpacingM;
        if (v[propagation] >= 0.5f)
            CHECK (farthest / (double) v[propspeed] < 0.8, std::string (p.name) + ": propagation delay too long to level-match");
        if (v[shapiro] >= 0.5f)
        {
            // the faint image at the widest miss this preset reaches is the latest sound
            const double widest = std::sqrt ((double) v[shapiroimpact] * v[shapiroimpact]
                                             + (double) ShapiroEngine::driftRange * ShapiroEngine::driftRange) + ShapiroEngine::parallax;
            const double latest = ShapiroEngine::lens (widest).minusDelay * ShapiroEngine::delayScaleSeconds ((double) v[shapiromass]);
            CHECK (latest < 0.8, std::string (p.name) + ": shapiro delay too long to level-match (" + std::to_string (latest) + " s)");
        }
    }

    std::puts ("every preset is stable and plays at the dry level (within 1.5 dB), without clipping");
    const double sr = 48000.0;
    const auto input = TestSignal::guitarChords (sr, 6.0);
    const double inDb = TestSignal::rmsDb (input.l, input.r, (size_t) sr);
    double worstLevel = 0.0, worstPeak = 0.0;
    for (const auto& p : list)
    {
        const auto out = TestSignal::render (valuesOf (p), input, sr);
        bool finite = true; double pk = 0.0;
        for (size_t i = 0; i < out.l.size(); ++i)
        {
            finite = finite && std::isfinite (out.l[i]) && std::isfinite (out.r[i]);
            pk = std::max ({ pk, (double) std::abs (out.l[i]), (double) std::abs (out.r[i]) });
        }
        const double level = TestSignal::rmsDb (out.l, out.r, (size_t) sr) - inDb;
        worstLevel = std::max (worstLevel, std::abs (level));
        worstPeak = std::max (worstPeak, pk);
        CHECK (finite, std::string (p.name) + ": produced NaN/inf");
        CHECK (std::abs (level) <= 1.5, std::string (p.name) + ": level off by " + std::to_string (level) + " dB (rerun tools/LevelMatch)");
        CHECK (pk < 1.0, std::string (p.name) + ": clips (peak " + std::to_string (pk) + ")");
    }
    std::printf ("    worst level difference %.2f dB, highest peak %.2f dBFS\n", worstLevel, 20.0 * std::log10 (worstPeak));

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
                 failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
