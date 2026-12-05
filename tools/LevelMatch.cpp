// Measures every factory preset's loudness through the real engines and writes the
// Master trim that brings it back to the dry level (tools/preset_levels.json).
//
//   g++ -std=c++17 -O2 -ISource tools/LevelMatch.cpp -o levelmatch && ./levelmatch > tools/preset_levels.json
//   python3 tools/presets.py

#include "ParamInfo.h"
#include "FactoryPresets.h"
#include "TestSignal.h"

#include <cmath>
#include <cstdio>

int main()
{
    const double sr = 48000.0;
    const auto input = TestSignal::guitarChords (sr, 6.0);
    const double inDb = TestSignal::rmsDb (input.l, input.r, (size_t) sr);

    std::printf ("{\n");
    const auto& list = factoryPresets();
    for (size_t n = 0; n < list.size(); ++n)
    {
        auto v = ParamInfo::defaults();
        for (const auto& pv : list[n].values)
            v[(size_t) ParamInfo::indexOf (pv.id)] = pv.value;
        v[ParamInfo::master] = 0.0f;   // measure untrimmed

        const auto out = TestSignal::render (v, input, sr);
        const double change = TestSignal::rmsDb (out.l, out.r, (size_t) sr) - inDb;
        double trim = std::round (-change * 2.0) / 2.0;   // nearest 0.5 dB
        trim = std::fmin (OutputStage::maxMasterDb, std::fmax (OutputStage::minMasterDb, trim));
        std::printf ("  \"%s\": %.1f%s\n", list[n].name, trim, n + 1 < list.size() ? "," : "");
        std::fprintf (stderr, "%-24s %+6.1f dB -> master %+5.1f\n", list[n].name, change, trim);
    }
    std::printf ("}\n");
    return 0;
}
