#include "Core/ValueText.h"

#include <cheebow/audio/StrictNumberText.h>

#include <algorithm>
#include <cmath>
#include <string>

namespace sonoveil
{
namespace
{
namespace strict = cheebow::audio::strict;

// The numbers are those of the CheebowAudioKit SDK's strict parsing (cheebow/audio/StrictNumberText.h, SDK 0.8.0; Kit K-8,
// its D-058; Kit stage 6F-5, docs/DECISIONS.md D-080), with SONOVEIL's rule for long exponents: an exponent of 5 digits or
// more is a number as written ("0e99999" is 0, "1e99999" is out of range: no value). FMLUME, POLYBRISK and FXtend refuse it.
constexpr strict::Policy numbers { strict::LongExponent::readAsWritten };

bool isSpace (char c) noexcept { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }

std::string_view trimmed (std::string_view t) noexcept
{
    while (! t.empty() && isSpace (t.front())) t.remove_prefix (1);
    while (! t.empty() && isSpace (t.back())) t.remove_suffix (1);
    return t;
}

std::string lowered (std::string_view t)
{
    std::string s (t);
    for (auto& c : s)
        if (c >= 'A' && c <= 'Z') c = (char) (c - 'A' + 'a');
    return s;
}

// Length of the decimal number at the start of `t` (0 = none).
std::size_t numberPrefix (std::string_view t) noexcept { return strict::decimalPrefixLength (t, numbers); }
} // namespace

bool isDecimalNumber (std::string_view text) noexcept { return strict::isDecimal (text, numbers); }

std::optional<double> parseDecimalNumber (std::string_view text) { return strict::parseDecimal (text, numbers); }

bool minimumIsSilence (const ParameterDescriptor& d) noexcept
{
    return d.kind == ParamKind::continuous && d.unit == "dB" && d.minValue <= -60.0f;
}

std::optional<float> parseValueText (const ParameterDescriptor& d, std::string_view text)
{
    const auto lower = lowered (trimmed (text));
    const std::string_view t (lower);
    if (t.empty()) return std::nullopt;

    if (d.kind == ParamKind::choice)
    {
        for (std::size_t i = 0; i < d.choices.size(); ++i)
            if (lowered (d.choices[i]) == lower) return (float) i;
        const auto n = parseDecimalNumber (t);
        if (! n || *n != std::floor (*n) || *n < 0.0 || *n >= (double) d.choices.size()) return std::nullopt;
        return (float) *n;
    }
    if (d.kind == ParamKind::toggle)
    {
        if (t == "on" || t == "1") return 1.0f;
        if (t == "off" || t == "0") return 0.0f;
        return std::nullopt;
    }

    const auto unit = lowered (d.unit);
    if (minimumIsSilence (d) && (t == "-inf" || t == "-inf db" || t == "-infdb")) return d.minValue;

    const auto length = numberPrefix (t);
    if (length == 0) return std::nullopt;
    const auto number = parseDecimalNumber (t.substr (0, length));
    if (! number) return std::nullopt;
    const auto suffix = trimmed (t.substr (length));

    double v = *number;
    if (unit == "hz")
    {
        if (suffix == "khz" || suffix == "k") v *= 1000.0;
        else if (! suffix.empty() && suffix != "hz") return std::nullopt;
    }
    else if (unit == "s")
    {
        if (suffix == "ms") v *= 0.001;
        else if (suffix.empty())
        {
            // a bare number beyond the range in seconds was meant in ms ("500" on a knob showing "300 ms")
            if (v > (double) d.maxValue) v *= 0.001;
        }
        else if (suffix != "s") return std::nullopt;
    }
    else if (! suffix.empty() && suffix != unit)
        return std::nullopt;

    const auto result = (float) v;
    if (! std::isfinite (result)) return std::nullopt;
    return result;
}
} // namespace sonoveil
