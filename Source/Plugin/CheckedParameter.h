// SONOVEIL — a float parameter whose "value from text" can say no (Core/ValueText.h).
// juce::AudioParameterFloat turns any text into a number; text that is not a value ("loud", "12abc34")
// then moves the parameter and is reported to the host as automation. Here such text gives no value:
//   - the UI (ui::parseParameterText, bound by kit::bindParameterText) keeps the control where it is: no change, no gesture;
//   - a host asking through the plug-in format gets the current value back (the format has no way
//     to report a failure), so applying the answer changes nothing.
// The parameter type is the Kit's (cheebow/audio/plugin/CheckedParameter.h, SDK 0.9.0): it keeps the current
// value for text that is not one. What text means (units, choices, the FX slot's type) and the limit to the
// range are SONOVEIL's, given to it as the rule below.
#pragma once

#include <cheebow/audio/plugin/CheckedParameter.h>

#include <cmath>
#include <functional>
#include <optional>

namespace sonoveil
{
using CheckedFloatParameter = cheebow::audio::plugin::CheckedFloatParameter;

// Text -> value in the parameter's own (denormalised) units, or nothing.
using TextParser = std::function<std::optional<float> (const juce::String&)>;

// The rule of a SONOVEIL parameter: the value typed, clamped to the range and snapped, or nothing when the
// text is not a value.
inline cheebow::audio::plugin::ValueFromText clampedToRange (TextParser parser)
{
    return [parse = std::move (parser)] (const juce::RangedAudioParameter& p, const juce::String& text) -> std::optional<float>
    {
        const auto v = parse (text);
        if (! v || ! std::isfinite (*v)) return std::nullopt;
        const auto& range = p.getNormalisableRange();
        return range.snapToLegalValue (juce::jlimit (range.start, range.end, *v));
    };
}
} // namespace sonoveil
