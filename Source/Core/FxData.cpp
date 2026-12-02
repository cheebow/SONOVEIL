#include "Core/FxData.h"

#include <cmath>

namespace sonoveil::fx
{
namespace
{
std::array<float, maxPatternSteps> repeat (std::initializer_list<float> cycle)
{
    std::array<float, maxPatternSteps> a {};
    const auto n = cycle.size();
    for (size_t i = 0; i < a.size(); ++i) a[i] = *(cycle.begin() + (std::ptrdiff_t) (i % n));
    return a;
}
} // namespace

const std::array<float, maxPatternSteps>& defaultSteps (Type t) noexcept
{
    // a classic 1/16 trance gate, two bars of accents that still let a pad breathe
    static const auto gate = repeat ({ 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.7f, 0.0f });
    // one beat (4 x 1/16): duck at the beat and swell back (a "pump" without a sidechain)
    static const auto shaper = repeat ({ 0.0f, 0.55f, 0.85f, 1.0f });
    static const auto flat = repeat ({ 1.0f });
    switch (t)
    {
        case Type::tranceGate: return gate;
        case Type::volumeShaper: return shaper;
        default: return flat;
    }
}

bool isDefault (const FxData& d) noexcept
{
    for (const auto& p : d.slots)
        if (p.custom) return false;
    return true;
}

std::string validate (const FxData& d)
{
    for (size_t s = 0; s < d.slots.size(); ++s)
        for (const float v : d.slots[s].steps)
            if (! std::isfinite (v) || v < 0.0f || v > 1.0f)
                return "slot " + std::to_string (s) + ": step value out of 0..1";
    return {};
}
} // namespace sonoveil::fx
