// SONOVEIL — migration of the Phase 1 prototype FX (proto.*) to the Phase 4A FX system (D-038).
// JUCE-free; used by the host state reader and the preset parser before validation.
//
//   proto.hall.*      -> Send A slot 1 = Hall (size / decay / pre-delay / tone keep their ranges),
//                        Hall Mix -> each layer's Send A level (the reverb is linear, so
//                        "mix x Hall Mix into the Hall" equals "each layer x Hall Mix into Send A")
//   proto.ensemble.*  -> Master slot 1 = Ensemble (Mix keeps the equal-power law)
//   proto.imager.*    -> Master slot 2 = Stereo Imager
// Routes to proto.* are retargeted (Hall Mix: one route per enabled layer). Master slots are only
// created when the prototype effect did something (or is modulated).
#pragma once

#include "Core/ModRouting.h"
#include "Core/StateValidation.h"

#include <vector>

namespace sonoveil::fx
{
// Returns true if anything was migrated. Entries are physical values (state / preset convention).
bool migrateProtoFx (std::vector<state::Entry>& entries, std::vector<mod::Route>& routes);

// FX type numbers that were removed before the first release. 55 was Spectral Blur (D-076: SONOVEIL
// reports no latency). Validation would clamp it into range - to 54, Multiband Stereo Imager - so it is
// turned into Off first. Its routes to the slot's type parameters (p1..p8) are dropped: they meant the
// removed effect and would move whatever type is put in that slot later. Nothing else changes (the
// slot's on / mix / in / out and their routes, other slots, other types). Returns how many slots it
// turned off. Run before validation, on every path that reads entries (host state, presets).
inline constexpr int removedSpectralBlurType = 55;
int migrateRemovedTypes (std::vector<state::Entry>& entries, std::vector<mod::Route>& routes);
} // namespace sonoveil::fx
