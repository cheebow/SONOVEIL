// SONOVEIL — host state blob <-> (id, value) entries (SPEC §12).
// Format (stateVersion 1): JUCE binary-wrapped XML
//   <SONOVEIL_STATE stateVersion="1">
//     <PARAMS><PARAM id="master.outputGainDb" value="0.0"/>...</PARAMS>
//   </SONOVEIL_STATE>
// Values are physical (not normalised), so range changes in later versions stay interpretable.
// Validation and defaults are decided by Core/StateValidation (JUCE-free).
#pragma once

#include "Core/FxData.h"
#include "Core/ModData.h"
#include "Core/ModRouting.h"
#include "Core/StateValidation.h"

#include <juce_core/juce_core.h>

namespace sonoveil::stateio
{
inline constexpr const char* rootTag = "SONOVEIL_STATE";

// Optional metadata (root attributes; absent in older blobs, so stateVersion stays 1).
struct Meta
{
    juce::String presetName, presetUuid;
    juce::String spaceName;         // last loaded Space preset (empty: the sound's own space settings)
    std::vector<mod::Route> routes; // <ROUTES> (absent = no routes)
    juce::String soundJson;         // metadata of the current sound (tags, family, macro names), preset JSON without parameters
    mod::ModData modData = mod::defaultModData(); // <MODDATA> JSON (absent = defaults), D-042
    juce::String motionName, fxName;                // last loaded Motion / FX preset
    fx::FxData fxData {};                           // <FXDATA> JSON (absent = type defaults), D-051
};

juce::MemoryBlock encode (std::span<const state::Entry> entries, const Meta& meta = {});

struct Decoded
{
    bool ok = false;
    juce::String error;
    int stateVersion = 0;
    std::vector<state::Entry> entries;
    Meta meta;
};
// Parses the blob only (structure / types). Semantic checks are done by state::validate.
Decoded decode (const void* data, int sizeInBytes);

// decode + validate in one step.
state::Result read (const void* data, int sizeInBytes, Meta* metaOut = nullptr);
} // namespace sonoveil::stateio
