// SONOVEIL — Sound Explorer (SPEC §6, Phase 6-2, D-058). Builds candidate Full Sounds from the chosen tags
// by rules, without any external service: the tags set a handful of traits (brightness, warmth, glass,
// air, density, motion, width, distance, softness), the traits pick the layer structure (VA body, FM
// sparkle or body, Wavetable motion, Noise air) and the parameter values within safe ranges, and the
// Motion / Space / FX parts are the factory presets whose tags fit best. Each candidate carries the
// standard Sound macro assignments (as the factory sounds do) and is level-matched by a short offline
// render of the voices (FX bypassed).
//
// Deterministic: the same request (tags, seed, options, locks, current sound) gives the same eight
// candidates. Message thread or a worker thread (no shared state).
#pragma once

#include <atomic>

#include "Presets/PresetLibrary.h"

namespace sonoveil::presets
{
struct ExploreRequest
{
    juce::StringArray tags;                  // chosen tags (any vocabulary tag)
    std::uint32_t seed = 1;
    bool practical = true;                   // Background / Support limits (SPEC: on by default)
    std::array<bool, 4> lockLayer {};        // keep the current sound's layer A..D as it is
    bool lockMotion = false, lockSpace = false, lockFx = false;
};

inline constexpr int exploreCount = 8;

// Candidate `index` (0..7). `current` (the sound as it is now, a captured Full Sound) provides the
// locked parts; without it, locks are ignored. `levelMatch`: render briefly and trim the layer levels
// so the candidates play at about the factory sounds' level.
// cancel (a worker that is being stopped): looked at between the render blocks of the level match; once
// it is set the function returns soon and what it returns is not a candidate (the caller drops it).
Preset exploreCandidate (const ExploreRequest& request, int index, const Preset* current, bool levelMatch = true,
                         const std::atomic<bool>* cancel = nullptr);

// Steady RMS (dBFS) of a sound's voices on a reference chord (FX bypassed): the level-match measure.
double voiceLevelDb (const Preset& sound, const std::atomic<bool>* cancel = nullptr);

// The level candidates are matched to (the median of the factory sounds, measured the same way).
inline constexpr double exploreTargetDb = -17.3;
} // namespace sonoveil::presets
