#include "Core/StateValidation.h"

#include "Core/ParameterRegistry.h"

namespace sonoveil::state
{
Result validate (int stateVersion, std::span<const Entry> entries)
{
    return cheebow::audio::state::validate (params::kitTable(), stateVersion, currentStateVersion, entries, "SONOVEIL");
}
} // namespace sonoveil::state
