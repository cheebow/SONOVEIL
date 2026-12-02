// SONOVEIL — ModData (MSEG points, step values) <-> JSON (presets: payload.modData; host state:
// <MODDATA> text). Only MSEGs / sequencers that differ from the defaults are written.
//   { "msegs": [ { "index": 1, "points": [[t, v, curve, step], ...], "loop": "off|loop|pingPong",
//                  "loopStart": 0, "loopEnd": 3, "sustain": 2 } ],
//     "seqs":  [ { "index": 1, "steps": [[value, length, glide], ...] } ] }
#pragma once

#include "Core/ModData.h"

#include <juce_core/juce_core.h>

namespace sonoveil::presets
{
juce::var modDataToVar (const mod::ModData& d);           // void when everything is default
juce::String modDataFromVar (const juce::var& v, mod::ModData& out); // starts from the defaults; error or empty
} // namespace sonoveil::presets
