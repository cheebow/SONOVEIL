#include "Core/ValueText.h"

#include <algorithm>
#include <locale>
#include <sstream>
#include <string>

namespace sonoveil
{
namespace
{
bool isDigit (char c) noexcept { return c >= '0' && c <= '9'; }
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
std::size_t numberPrefix (std::string_view t) noexcept
{
    std::size_t i = 0;
    if (i < t.size() && (t[i] == '+' || t[i] == '-')) ++i;
    std::size_t digits = 0;
    while (i < t.size() && isDigit (t[i])) { ++i; ++digits; }
    if (i < t.size() && t[i] == '.')
    {
        ++i;
        while (i < t.size() && isDigit (t[i])) { ++i; ++digits; }
    }
    if (digits == 0) return 0;
    if (i < t.size() && (t[i] == 'e' || t[i] == 'E'))
    {
        std::size_t j = i + 1;
        if (j < t.size() && (t[j] == '+' || t[j] == '-')) ++j;
        const std::size_t first = j;
        while (j < t.size() && isDigit (t[j])) ++j;
        if (j > first) i = j; // otherwise the 'e' belongs to what follows the number
    }
    return i;
}
} // namespace

bool isDecimalNumber (std::string_view text) noexcept { return ! text.empty() && numberPrefix (text) == text.size(); }

std::optional<double> parseDecimalNumber (std::string_view text)
{
    if (! isDecimalNumber (text)) return std::nullopt;
    std::istringstream in { std::string (text) };
    in.imbue (std::locale::classic());
    double v = 0.0;
    in >> v;
    if (in.fail() || ! std::isfinite (v)) return std::nullopt; // out of the range of a double
    return v;
}

bool jsonHasOversizedExponent (std::string_view t) noexcept
{
    bool inString = false;
    for (std::size_t i = 0; i < t.size(); ++i)
    {
        const char c = t[i];
        if (inString)
        {
            if (c == '\\') ++i; // the escaped character is not the end of the string
            else if (c == '"') inString = false;
            continue;
        }
        if (c == '"') { inString = true; continue; }
        if ((c != 'e' && c != 'E') || i == 0 || ! (isDigit (t[i - 1]) || t[i - 1] == '.')) continue;
        std::size_t j = i + 1;
        if (j < t.size() && (t[j] == '+' || t[j] == '-')) ++j;
        while (j < t.size() && t[j] == '0') ++j;
        std::size_t digits = 0;
        while (j < t.size() && isDigit (t[j])) { ++j; ++digits; }
        if (digits > 4) return true;
        i = j - 1;
    }
    return false;
}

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
