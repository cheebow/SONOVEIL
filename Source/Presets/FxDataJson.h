// SONOVEIL — FxData (FX slot patterns, D-051) <-> JSON (presets: payload.fxData; host state: <FXDATA>).
//   { "slots": [ { "slot": "master.3", "steps": [1, 0, 1, ...] } ] }
// Only edited patterns (custom) are written, always with all 64 steps. Slots are named by bus and
// number like their parameters ("fx.master.3.*"), so a file stays valid if slot indices move.
#pragma once

#include "Core/FxData.h"

#include <juce_core/juce_core.h>

namespace sonoveil::presets
{
juce::var fxDataToVar (const fx::FxData& d);                    // void when nothing was edited
juce::String fxDataFromVar (const juce::var& v, fx::FxData& out); // starts from the defaults; error or empty
juce::String slotKey (int slot);                                 // "master.3"
int slotFromKey (const juce::String& key);                       // -1 if unknown
} // namespace sonoveil::presets
