// SONOVEIL — host-state validation (SPEC §12). JUCE-independent.
// The plugin layer decodes the host blob into (id, value) entries; this module decides whether the
// state is acceptable and produces a complete value set in registry order. Application is
// all-or-nothing: if validation fails, the caller keeps its previous state untouched.
//
// Policy (docs/DECISIONS.md D-006):
//  - stateVersion < 1 or newer than currentStateVersion -> rejected (explicit error)
//  - duplicate id, non-finite value, too many entries   -> rejected
//  - unknown id                                          -> ignored, reported as warning
//  - missing id                                          -> default value, reported as warning
//  - out-of-range value                                  -> clamped / snapped, reported as warning
//
// The checks are the CheebowAudioKit SDK's (cheebow/audio/StateValidation.h, taken from this file; the same
// policy, messages and limits; docs/DECISIONS.md D-078). SONOVEIL owns the table (params::all()), the state
// version, and every migration from older states (FxMigration, ModData), which runs before validate().
#pragma once

#include <cheebow/audio/StateValidation.h>

#include <span>

namespace sonoveil::state
{
inline constexpr int currentStateVersion = 1;
using cheebow::audio::state::maxEntries; // 65536

using Entry = cheebow::audio::state::Entry;   // { std::string id; double value; }
using Result = cheebow::audio::state::Result; // { ok, error, values (registry order, sanitised), warnings }

Result validate (int stateVersion, std::span<const Entry> entries);
} // namespace sonoveil::state
