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
#pragma once

#include <span>
#include <string>
#include <vector>

namespace sonoveil::state
{
inline constexpr int currentStateVersion = 1;
inline constexpr std::size_t maxEntries = 65536;

struct Entry
{
    std::string id;
    double value = 0.0;
};

struct Result
{
    bool ok = false;
    std::string error;                 // set when !ok
    std::vector<float> values;         // registry order, sanitised (when ok)
    std::vector<std::string> warnings; // non-fatal findings
};

Result validate (int stateVersion, std::span<const Entry> entries);
} // namespace sonoveil::state
