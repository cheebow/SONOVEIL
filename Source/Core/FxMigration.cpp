#include "Core/FxMigration.h"

#include "Core/FxTypes.h"
#include "Core/ParameterRegistry.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace sonoveil::fx
{
namespace
{
bool isProto (const std::string& id) { return id.rfind ("proto.", 0) == 0; }
} // namespace

bool migrateProtoFx (std::vector<state::Entry>& entries, std::vector<mod::Route>& routes)
{
    const bool anyEntry = std::any_of (entries.begin(), entries.end(), [] (const auto& e) { return isProto (e.id); });
    const bool anyRoute = std::any_of (routes.begin(), routes.end(), [] (const auto& r) { return isProto (r.destination); });
    if (! anyEntry && ! anyRoute) return false;

    auto get = [&] (const std::string& id, double def) {
        for (const auto& e : entries)
            if (e.id == id) return e.value;
        return def;
    };
    auto routed = [&] (const std::string& prefix) {
        return std::any_of (routes.begin(), routes.end(), [&] (const auto& r) { return r.destination.rfind (prefix, 0) == 0; });
    };
    // the prototype's defaults (Phase 1-3 registry)
    const double ensMix = get ("proto.ensemble.mix", 0.0), ensRate = get ("proto.ensemble.rate", 0.4), ensDepth = get ("proto.ensemble.depth", 50.0);
    const double hallMix = get ("proto.hall.mix", 0.0), hallSize = get ("proto.hall.size", 60.0), hallDecay = get ("proto.hall.decay", 4.0);
    const double hallPre = get ("proto.hall.predelay", 20.0), hallTone = get ("proto.hall.tone", 50.0);
    const double width = get ("proto.imager.width", 100.0), monoBass = get ("proto.imager.monoBass", 0.0);
    bool layerOn[4];
    for (int l = 0; l < 4; ++l)
    {
        const std::string id = std::string ("layer.") + (char) ('a' + l) + ".enabled";
        const auto* d = params::find (id);
        layerOn[l] = get (id, d != nullptr ? d->defaultValue : 0.0) >= 0.5;
    }

    entries.erase (std::remove_if (entries.begin(), entries.end(), [] (const auto& e) { return isProto (e.id); }), entries.end());
    auto set = [&] (const std::string& id, double v) {
        for (auto& e : entries)
            if (e.id == id) { e.value = v; return; }
        entries.push_back ({ id, v });
    };
    auto setSlot = [&] (int bus, int number, Type t, double mixPercent, std::initializer_list<double> physicalValues) {
        const int slot = firstSlot[(size_t) bus] + number - 1;
        set (slotParamId (slot, "type"), (double) t);
        set (slotParamId (slot, "on"), 1.0);
        set (slotParamId (slot, "mix"), mixPercent);
        const auto& ti = info (t);
        int k = 0;
        for (double v : physicalValues) { set (slotParamId (slot, "p" + std::to_string (k + 1)), (double) normalised (t, k, (float) v)); ++k; }
        for (; k < ti.numParams; ++k) set (slotParamId (slot, "p" + std::to_string (k + 1)), (double) normalised (t, k, ti.params[(size_t) k].defaultValue));
    };

    // Only documents that held the prototype values get FX slots (a Motion preset only has routes).
    if (anyEntry)
    {
        setSlot (busSendA, 1, Type::hall, 100.0, { hallSize, hallDecay, hallPre, hallTone });
        for (int l = 0; l < 4; ++l) set (sendParamId (0, l), hallMix);
        const bool ensemble = ensMix > 0.0 || routed ("proto.ensemble.");
        const bool imager = std::abs (width - 100.0) > 1.0e-6 || monoBass >= 0.5 || routed ("proto.imager.");
        if (ensemble) setSlot (busMaster, 1, Type::ensemble, ensMix, { ensRate, ensDepth, 100.0 });
        if (imager) setSlot (busMaster, 2, Type::stereoImager, 100.0, { width, monoBass >= 0.5 ? 1.0 : 0.0 });
    }

    std::vector<mod::Route> out;
    for (const auto& r : routes)
    {
        if (! isProto (r.destination)) { out.push_back (r); continue; }
        auto to = [&] (const std::string& dest) { auto c = r; c.destination = dest; out.push_back (c); };
        const auto& d = r.destination;
        const int master1 = firstSlot[busMaster], master2 = master1 + 1, hall = firstSlot[busSendA];
        if (d == "proto.ensemble.mix") to (slotParamId (master1, "mix"));
        else if (d == "proto.ensemble.rate") to (slotParamId (master1, "p1"));
        else if (d == "proto.ensemble.depth") to (slotParamId (master1, "p2"));
        else if (d == "proto.hall.mix") { for (int l = 0; l < 4; ++l) if (layerOn[l]) to (sendParamId (0, l)); }
        else if (d == "proto.hall.size") to (slotParamId (hall, "p1"));
        else if (d == "proto.hall.decay") to (slotParamId (hall, "p2"));
        else if (d == "proto.hall.predelay") to (slotParamId (hall, "p3"));
        else if (d == "proto.hall.tone") to (slotParamId (hall, "p4"));
        else if (d == "proto.imager.width") to (slotParamId (master2, "p1"));
        // other proto ids were never modulation destinations
    }
    routes = std::move (out);
    return true;
}

int migrateRemovedTypes (std::vector<state::Entry>& entries, std::vector<mod::Route>& routes)
{
    int turnedOff = 0;
    for (int slot = 0; slot < numSlots; ++slot)
    {
        const auto typeId = slotParamId (slot, "type");
        bool removed = false;
        for (auto& e : entries)
            // (the value that validation would round to 55; a non-finite value is left for validation to reject)
            if (e.id == typeId && std::isfinite (e.value) && e.value >= removedSpectralBlurType - 0.5 && e.value < removedSpectralBlurType + 0.5)
            {
                e.value = (double) Type::off;
                removed = true;
            }
        if (! removed) continue;
        ++turnedOff;
        std::vector<std::string> typeParams;
        for (int k = 1; k <= numSlotParams; ++k) typeParams.push_back (slotParamId (slot, "p" + std::to_string (k)));
        routes.erase (std::remove_if (routes.begin(), routes.end(), [&] (const mod::Route& r) {
                          return std::find (typeParams.begin(), typeParams.end(), r.destination) != typeParams.end();
                      }),
                      routes.end());
    }
    return turnedOff;
}
} // namespace sonoveil::fx
