#include "Core/StateValidation.h"

#include "Core/ParameterRegistry.h"

#include <cmath>
#include <unordered_set>

namespace sonoveil::state
{
Result validate (int stateVersion, std::span<const Entry> entries)
{
    Result r;
    if (stateVersion < 1)
    {
        r.error = "invalid stateVersion " + std::to_string (stateVersion);
        return r;
    }
    if (stateVersion > currentStateVersion)
    {
        r.error = "state was saved by a newer SONOVEIL (stateVersion " + std::to_string (stateVersion)
                + ", this build reads up to " + std::to_string (currentStateVersion) + ")";
        return r;
    }
    if (entries.size() > maxEntries)
    {
        r.error = "too many parameter entries (" + std::to_string (entries.size()) + ")";
        return r;
    }

    const auto descriptors = params::all();
    std::vector<float> values (descriptors.size());
    std::vector<bool> present (descriptors.size(), false);
    std::unordered_set<std::string> seen;

    for (const auto& e : entries)
    {
        if (! seen.insert (e.id).second)
        {
            r.error = "duplicate parameter id: " + e.id;
            return r;
        }
        if (! std::isfinite (e.value))
        {
            r.error = "non-finite value for " + e.id;
            return r;
        }
        const auto index = params::indexOf (e.id);
        if (! index)
        {
            r.warnings.push_back ("unknown parameter ignored: " + e.id);
            continue;
        }
        const auto& d = descriptors[*index];
        const float sanitised = sanitise (d, (float) e.value);
        if (std::abs ((double) sanitised - e.value) > 1.0e-4 * (double) (d.maxValue - d.minValue))
            r.warnings.push_back ("value adjusted into range: " + e.id);
        values[*index] = sanitised;
        present[*index] = true;
    }

    for (std::size_t i = 0; i < descriptors.size(); ++i)
    {
        if (present[i]) continue;
        values[i] = descriptors[i].defaultValue;
        r.warnings.push_back ("missing parameter set to default: " + std::string (descriptors[i].id));
    }

    r.ok = true;
    r.values = std::move (values);
    return r;
}
} // namespace sonoveil::state
