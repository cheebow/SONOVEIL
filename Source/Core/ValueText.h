// SONOVEIL — typed values (a knob's text box, a host's "set value from text") and numbers in files.
// JUCE-free. Text is accepted only when all of it is understood: "loud" is not 0 and "12abc34" is not
// 1234. A caller that gets no value keeps the value it has.
// The numbers are parsed by the CheebowAudioKit SDK's strict parsing with SONOVEIL's rule for long exponents
// (LongExponent::readAsWritten; Kit stage 6F-5, docs/DECISIONS.md D-080). The meanings (choices, on / off, -inf, units) are here.
#pragma once

#include "Core/ParameterDescriptor.h"

#include <optional>
#include <string_view>

namespace sonoveil
{
// True when the whole text is one decimal number: [+-] digits [. digits] [e [+-] digits], at least one
// digit in the mantissa. No spaces, no "inf" / "nan", no hexadecimal, no thousands separators.
bool isDecimalNumber (std::string_view text) noexcept;

// The number, when isDecimalNumber (text) and the value is in the range of a double. The decimal
// separator is always '.', whatever the process locale is. A range error is "no value", never a wrapped
// or clipped number: "1e4294967296" and "1e-4294967296" are refused (so is a magnitude below the
// smallest normal double, which no SONOVEIL writer produces: its numbers are floats).
std::optional<double> parseDecimalNumber (std::string_view text);

// JSON text is checked before juce::JSON::parse with the CheebowAudioKit SDK's jsonHasUnsafeNumber
// (cheebow/audio/JsonSafety.h; docs/DECISIONS.md D-078): exponents of more than 4 digits, integer parts of
// 19 digits or more, and a '-' not followed by a digit, outside the strings. (Until 6-3 this file had a
// check of the exponents only.)

// A level whose minimum is shown as "-inf dB" (silence): a dB range that goes down to -60 dB or below.
// The engine turns exactly these minima into a gain of 0 (layer level, send return, output gain).
bool minimumIsSilence (const ParameterDescriptor& d) noexcept;

// A typed value in the parameter's physical units. Accepted: a number alone, or a number followed by
// the unit the display uses ("2.4 kHz", "2.4k", "300 ms", "-6 dB", "45 %", "4:1"), in any letter case,
// with or without a space before the unit. "-inf" only where minimumIsSilence. A choice accepts one
// of its names or its index. The value is not clamped (the parameter does that); it is finite.
std::optional<float> parseValueText (const ParameterDescriptor& d, std::string_view text);
} // namespace sonoveil
