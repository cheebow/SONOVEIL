// SONOVEIL — a float parameter whose "value from text" can say no (Core/ValueText.h).
// juce::AudioParameterFloat turns any text into a number; text that is not a value ("loud", "12abc34")
// then moves the parameter and is reported to the host as automation. Here such text gives no value:
//   - the UI (ui::valueFromParameterText) keeps the control where it is: no change, no gesture;
//   - a host asking through the plug-in format gets the current value back (the format has no way
//     to report a failure), so applying the answer changes nothing.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

#include <functional>
#include <optional>

namespace sonoveil
{
class CheckedFloatParameter final : public juce::AudioParameterFloat
{
public:
    // Text -> value in the parameter's own (denormalised) units, or nothing.
    using Parser = std::function<std::optional<float> (const juce::String&)>;

    CheckedFloatParameter (const juce::ParameterID& pid, const juce::String& parameterName, juce::NormalisableRange<float> r, float defaultValue,
                           const juce::AudioParameterFloatAttributes& attributes, Parser textParser)
        : juce::AudioParameterFloat (pid, parameterName, std::move (r), defaultValue, attributes), parser (std::move (textParser))
    {
    }

    // The value typed, clamped to the range, or nothing when the text is not a value.
    std::optional<float> valueForText (const juce::String& text) const
    {
        const auto v = parser (text);
        if (! v || ! std::isfinite (*v)) return std::nullopt;
        return range.snapToLegalValue (juce::jlimit (range.start, range.end, *v));
    }

    float getValueForText (const juce::String& text) const override
    {
        const auto v = valueForText (text);
        return convertTo0to1 (v ? *v : get());
    }

private:
    Parser parser;
};
} // namespace sonoveil
