// SONOVEIL — helper for tools/make_fx_presets.py (Phase 5-8). JUCE-free, links sonoveil_core.
//   fxnorm --types          prints "index typeId" per FX type
//   fxnorm --defaults       prints "typeId paramIndex(1-based) defaultPhysical" for every parameter of every type
//   fxnorm < lines          "typeId paramIndex(1-based) physical" -> the normalised slot value (ERR if out of range)
#include "Core/FxTypes.h"

#include <cstdio>
#include <iostream>
#include <string>

int main (int argc, char** argv)
{
    using namespace sonoveil;
    if (argc > 1 && std::string (argv[1]) == "--types")
    {
        for (int t = 0; t < fx::numTypes; ++t) std::printf ("%d %s\n", t, std::string (fx::info (t).id).c_str());
        return 0;
    }
    if (argc > 1 && std::string (argv[1]) == "--defaults")
    {
        for (int t = 1; t < fx::numTypes; ++t)
            for (int k = 0; k < fx::info (t).numParams; ++k)
                std::printf ("%s %d %.6f\n", std::string (fx::info (t).id).c_str(), k + 1, (double) fx::info (t).params[(size_t) k].defaultValue);
        return 0;
    }
    std::string id;
    int k = 0;
    float v = 0.0f;
    while (std::cin >> id >> k >> v)
    {
        const int t = fx::typeFromId (id);
        if (t < 0 || k < 1 || k > fx::info (t).numParams) { std::printf ("ERR\n"); continue; }
        const auto& p = fx::info (t).params[(size_t) k - 1];
        if (v < p.minValue || v > p.maxValue) { std::printf ("ERR\n"); continue; }
        std::printf ("%.6f\n", (double) fx::normalised ((fx::Type) t, k - 1, v));
    }
    return 0;
}
