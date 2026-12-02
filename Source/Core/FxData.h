// SONOVEIL — FX structure data that is not a host parameter (SPEC §8 "Gate/Shaper: tempo-synced,
// editable up to 64 steps / curve", D-051): one pattern of 64 step values per FX slot, used by
// Trance Gate (step levels) and Volume Shaper (curve points). Stored in the host state (<FXDATA>)
// and in Full Sound / FX presets (payload.fxData); published to the audio thread as one POD.
// JUCE-free.
//
// A slot whose pattern was never edited (custom = false) uses its type's default pattern, so choosing
// Trance Gate or Volume Shaper in an empty slot gives a useful rhythm at once. The number of steps
// in use is the type's "Steps" parameter (automatable); the pattern always keeps all 64 values, so
// shortening and lengthening it again loses nothing.
#pragma once

#include "Core/FxTypes.h"

#include <array>
#include <string>

namespace sonoveil::fx
{
inline constexpr int maxPatternSteps = 64;

struct Pattern
{
    bool custom = false;                            // false: the slot's type default is used
    std::array<float, maxPatternSteps> steps {};    // 0..1
};

struct FxData
{
    std::array<Pattern, numSlots> slots {};
};

// Default steps of a type (Trance Gate: a 16-step 1/16 gate; Volume Shaper: a rise over each beat;
// other types: all 1). Repeats to fill 64 steps.
const std::array<float, maxPatternSteps>& defaultSteps (Type t) noexcept;
// The steps a unit plays: the slot's own pattern if it was edited, otherwise the type default.
inline const std::array<float, maxPatternSteps>& stepsFor (const Pattern* p, Type t) noexcept
{
    return p != nullptr && p->custom ? p->steps : defaultSteps (t);
}
bool isDefault (const FxData& d) noexcept;   // nothing to save
std::string validate (const FxData& d);      // empty = valid (finite, 0..1)
} // namespace sonoveil::fx
