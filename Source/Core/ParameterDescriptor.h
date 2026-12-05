// SONOVEIL — parameter descriptor contract (SPEC §2, §8, §9.1).
// JUCE-independent. Every host-visible or preset-visible parameter is described here once;
// the APVTS layout, state codec, tests and docs/PARAMETER_IDS.md are all derived from it.
//
// Rules (docs/DECISIONS.md D-005):
//  - `id` is stable forever once released. Never rename or reuse an id.
//  - Choice lists may only grow at the end.
//  - The descriptor's value is the *base* value (host / UI). Modulation is applied on top in the
//    normalised domain and is never written back (SPEC §9.1).
//
// The common part of a descriptor and its value mapping come from the CheebowAudioKit SDK
// (cheebow/audio/ParameterDescriptor.h, docs/DECISIONS.md D-078). It is the same contract and the
// same arithmetic SONOVEIL had (the Kit took them from here): id, name, group, kind, range, default,
// skew centre, interval, unit, automatable, version hint, choices; toNormalised / fromNormalised /
// sanitise as juce::NormalisableRange. The Kit's `silentAtMinimum` is not used by SONOVEIL (its
// "-inf dB" rule is minimumIsSilence in Core/ValueText.h). SONOVEIL adds smoothing and the Mod Matrix flag.
#pragma once

#include <cheebow/audio/ParameterDescriptor.h>

namespace sonoveil
{
using ParamKind = cheebow::audio::ParamKind; // continuous / toggle / choice

struct ParameterDescriptor : cheebow::audio::ParameterDescriptor
{
    float smoothingMs = 0.0f;     // 0 = not smoothed (structural / discrete)
    bool modulatable = false;     // may be a Mod Matrix destination (SPEC §9.1)
};

// --- value mapping (normalised 0..1 <-> physical). Matches juce::NormalisableRange semantics
// for (start, end, interval, skew-from-centre) so host text and preset values agree.
// Clamps to range and snaps to interval / integral steps (a value exactly between two steps goes up,
// as the host parameter does). Non-finite input yields the default.
using cheebow::audio::skewExponent;
using cheebow::audio::toNormalised;
using cheebow::audio::fromNormalised;
using cheebow::audio::sanitise;
} // namespace sonoveil
