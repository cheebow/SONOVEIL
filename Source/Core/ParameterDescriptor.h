// SONOVEIL — parameter descriptor contract (SPEC §2, §8, §9.1).
// JUCE-independent. Every host-visible or preset-visible parameter is described here once;
// the APVTS layout, state codec, tests and docs/PARAMETER_IDS.md are all derived from it.
//
// Rules (docs/DECISIONS.md D-005):
//  - `id` is stable forever once released. Never rename or reuse an id.
//  - Choice lists may only grow at the end.
//  - The descriptor's value is the *base* value (host / UI). Modulation is applied on top in the
//    normalised domain and is never written back (SPEC §9.1).
#pragma once

#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <string_view>

namespace sonoveil
{
enum class ParamKind : std::uint8_t
{
    continuous, // float in [minValue, maxValue]
    toggle,     // 0 or 1
    choice      // integer index into `choices`
};

struct ParameterDescriptor
{
    std::string_view id;          // stable id, e.g. "macro.sound.1"
    std::string_view name;        // host-facing default name
    std::string_view group;       // display / doc grouping, e.g. "Master"
    ParamKind kind = ParamKind::continuous;
    float minValue = 0.0f;
    float maxValue = 1.0f;
    float defaultValue = 0.0f;
    // Physical value shown at the normalised mid-point (0.5); NaN = linear mapping.
    float skewCentre = std::numeric_limits<float>::quiet_NaN();
    float interval = 0.0f;        // 0 = continuous
    std::string_view unit;        // "dB", "Hz", "%", "" ...
    float smoothingMs = 0.0f;     // 0 = not smoothed (structural / discrete)
    bool automatable = true;      // exposed for host automation
    bool modulatable = false;     // may be a Mod Matrix destination (SPEC §9.1)
    int versionHint = 1;          // juce::ParameterID version hint (AU / VST3 ordering)
    std::span<const std::string_view> choices {};

    bool isSkewed() const noexcept { return ! std::isnan (skewCentre); }
};

// --- value mapping (normalised 0..1 <-> physical). Matches juce::NormalisableRange semantics
// for (start, end, interval, skew-from-centre) so host text and preset values agree.
float skewExponent (const ParameterDescriptor& d) noexcept;
float toNormalised (const ParameterDescriptor& d, float value) noexcept;
float fromNormalised (const ParameterDescriptor& d, float normalised) noexcept;
// Clamps to range and snaps to interval / integral steps. Non-finite input yields the default.
float sanitise (const ParameterDescriptor& d, float value) noexcept;
} // namespace sonoveil
