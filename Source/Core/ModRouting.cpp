#include "Core/ModRouting.h"

#include "Core/ParameterRegistry.h"

#include <algorithm>
#include <cmath>

namespace sonoveil::mod
{
namespace
{
struct Names
{
    std::array<std::string, numSources> id, name;
};

const Names& names()
{
    static const Names table = [] {
        Names t;
        auto set = [&] (int s, std::string id, std::string name) { t.id[(size_t) s] = std::move (id); t.name[(size_t) s] = std::move (name); };
        for (int i = 0; i < numLfos; ++i) set (lfo1 + i, "lfo" + std::to_string (i + 1), "LFO " + std::to_string (i + 1));
        for (int i = 0; i < numMsegs; ++i) set (mseg1 + i, "mseg" + std::to_string (i + 1), "MSEG " + std::to_string (i + 1));
        for (int i = 0; i < numRandoms; ++i) set (random1 + i, "random" + std::to_string (i + 1), "Random " + std::to_string (i + 1));
        for (int i = 0; i < numSeqs; ++i) set (seq1 + i, "seq" + std::to_string (i + 1), "Step Seq " + std::to_string (i + 1));
        for (int i = 0; i < numFollowers; ++i) set (follower1 + i, "follower" + std::to_string (i + 1), "Follower " + std::to_string (i + 1));
        for (int i = 0; i < numMaths; ++i) set (math1 + i, "math" + std::to_string (i + 1), "Math " + std::to_string (i + 1));
        set (modWheel, "modWheel", "Mod Wheel");
        set (aftertouch, "aftertouch", "Aftertouch");
        for (int i = 0; i < 8; ++i)
        {
            set (macroSound1 + i, params::soundMacroId (i + 1), "Macro " + std::to_string (i + 1));
            set (macroFx1 + i, params::fxMacroId (i + 1), "FX Macro " + std::to_string (i + 1));
        }
        set (xy1x, "xy.1.x", "XY 1 X");
        set (xy1y, "xy.1.y", "XY 1 Y");
        set (xy2x, "xy.2.x", "XY 2 X");
        set (xy2y, "xy.2.y", "XY 2 Y");
        set (velocity, "velocity", "Velocity");
        set (key, "key", "Key");
        set (noteRandom, "noteRandom", "Note Random");
        for (int i = 0; i < 4; ++i)
        {
            const char layer = (char) ('a' + i);
            set (ampEnvA + i, std::string ("env.amp.") + layer, std::string ("Amp Env ") + (char) ('A' + i));
            set (filterEnvA + i, std::string ("env.filter.") + layer, std::string ("Filter Env ") + (char) ('A' + i));
        }
        return t;
    }();
    return table;
}

constexpr std::string_view voiceKeys[voiceParamsPerLayer] = {
    "level", "pan", "fine", "filter.cutoff", "filter.resonance", "filter.drive", "va.osc1.pw", "va.osc2.pw", "va.mix", "fm.feedback",
    "fm.op1.index", "fm.op2.index", "fm.op3.index", "fm.op4.index", "fm.op1.level", "fm.op2.level", "fm.op3.level", "fm.op4.level",
    "wt.position", "noise.color"
};

struct VoiceTable
{
    std::vector<int> slotOfIndex;                   // registry index -> slot
    std::array<int, numVoiceParams> indexOfSlot {};
};

const VoiceTable& voiceTable()
{
    static const VoiceTable t = [] {
        VoiceTable v;
        v.slotOfIndex.assign (params::all().size(), -1);
        for (int layer = 0; layer < 4; ++layer)
            for (int k = 0; k < voiceParamsPerLayer; ++k)
            {
                const auto id = std::string ("layer.") + (char) ('a' + layer) + "." + std::string (voiceKeys[k]);
                const int slot = layer * voiceParamsPerLayer + k;
                const auto index = params::indexOf (id);
                v.indexOfSlot[(size_t) slot] = index ? (int) *index : -1;
                if (index) v.slotOfIndex[*index] = slot;
            }
        return v;
    }();
    return t;
}
} // namespace

std::span<const std::string_view> voiceParamKeys() { return voiceKeys; }

int voiceSlot (int registryIndex) noexcept
{
    const auto& t = voiceTable();
    return registryIndex >= 0 && registryIndex < (int) t.slotOfIndex.size() ? t.slotOfIndex[(size_t) registryIndex] : -1;
}

int voiceSlotRegistryIndex (int slot) noexcept { return slot >= 0 && slot < numVoiceParams ? voiceTable().indexOfSlot[(size_t) slot] : -1; }

bool isBipolarSource (int s) noexcept
{
    return (s >= lfo1 && s <= lfo8) || (s >= random1 && s <= seq4) || (s >= math1 && s <= math8) || s == key;
}

std::string modulatorPrefix (int s)
{
    if (s >= lfo1 && s <= lfo8) return "mod.lfo" + std::to_string (s - lfo1 + 1) + ".";
    if (s >= mseg1 && s <= mseg8) return "mod.mseg" + std::to_string (s - mseg1 + 1) + ".";
    if (s >= random1 && s <= random4) return "mod.random" + std::to_string (s - random1 + 1) + ".";
    if (s >= seq1 && s <= seq4) return "mod.seq" + std::to_string (s - seq1 + 1) + ".";
    if (s >= follower1 && s <= follower2) return "mod.follower" + std::to_string (s - follower1 + 1) + ".";
    if (s >= math1 && s <= math8) return "mod.math" + std::to_string (s - math1 + 1) + ".";
    return {};
}

std::string_view curveId (int curve)
{
    static constexpr std::string_view n[] = { "linear", "exp", "log", "s" };
    return curve >= 0 && curve < numCurves ? n[curve] : std::string_view();
}

int curveFromId (std::string_view id)
{
    for (int c = 0; c < numCurves; ++c)
        if (curveId (c) == id) return c;
    return -1;
}

float applyCurve (int curve, float value) noexcept
{
    const float m = std::min (1.0f, std::abs (value));
    float shaped = m;
    switch (curve)
    {
        case exponential: shaped = m * m; break;
        case logarithmic: shaped = std::sqrt (m); break;
        case sCurve: shaped = m * m * (3.0f - 2.0f * m); break;
        default: break;
    }
    return value < 0.0f ? -shaped : shaped;
}

std::string_view sourceId (int source) { return source >= 0 && source < numSources ? std::string_view (names().id[(size_t) source]) : std::string_view(); }
std::string_view sourceName (int source) { return source >= 0 && source < numSources ? std::string_view (names().name[(size_t) source]) : std::string_view(); }

int sourceFromId (std::string_view id)
{
    for (int i = 0; i < numSources; ++i)
        if (names().id[(size_t) i] == id) return i;
    return -1;
}

int ownerNode (std::string_view parameterId)
{
    if (! parameterId.starts_with ("mod.")) return sourceFromId (parameterId); // a macro / XY parameter is its own node
    for (int s = lfo1; s <= math8; ++s)
        if (parameterId.starts_with (modulatorPrefix (s))) return s;
    return -1;
}

std::array<bool, numSources> polyNodes (const Context& ctx)
{
    std::array<bool, numSources> poly {};
    for (int n = 0; n < numSources; ++n)
    {
        if (isPerNote (n)) poly[(size_t) n] = true;
        else if (hasScope (n)) poly[(size_t) n] = ctx.polyScope[(size_t) n];
    }
    for (int pass = 0; pass < numMaths; ++pass) // a Math input may be another Math node: at most numMaths steps
    {
        bool changed = false;
        for (int m = 0; m < numMaths; ++m)
        {
            auto& p = poly[(size_t) (math1 + m)];
            if (p) continue;
            for (int in : { ctx.mathA[(size_t) m], ctx.mathB[(size_t) m] })
                if (in >= 0 && in < numSources && poly[(size_t) in]) { p = true; changed = true; }
        }
        if (! changed) break;
    }
    return poly;
}

std::string compile (std::span<const Route> routes, CompiledGraph& out) { return compile (routes, Context {}, out); }

std::string compile (std::span<const Route> routes, const Context& ctx, CompiledGraph& out)
{
    struct Pending
    {
        CompiledRoute r;
        int owner;
    };
    std::vector<Pending> list;
    // dependency edges: source node -> owner node of the destination; Math inputs -> Math
    std::array<std::array<bool, numSources>, numSources> edge {};
    for (int m = 0; m < numMaths; ++m)
        for (int in : { ctx.mathA[(size_t) m], ctx.mathB[(size_t) m] })
            if (in >= 0 && in < numSources) edge[(size_t) in][(size_t) (math1 + m)] = true;

    for (const auto& r : routes)
    {
        if (! r.enabled) continue;
        const int src = sourceFromId (r.source);
        if (src < 0) return "unknown modulation source: " + r.source;
        int via = -1;
        if (! r.via.empty())
        {
            via = sourceFromId (r.via);
            if (via < 0) return "unknown via source: " + r.via;
        }
        const auto index = params::indexOf (r.destination);
        if (! index) return "unknown destination: " + r.destination;
        if (! params::all()[*index].modulatable) return "destination is not modulatable: " + r.destination;
        if (! std::isfinite (r.amount) || ! std::isfinite (r.smoothing)) return "amount is not finite: " + r.destination;
        if ((int) list.size() >= maxRoutes) return "too many routes (max " + std::to_string (maxRoutes) + ")";
        if (r.curve < 0 || r.curve >= numCurves) return "unknown curve for " + r.destination;
        CompiledRoute c;
        c.source = (std::uint8_t) src;
        c.via = via < 0 ? (std::uint8_t) 0xff : (std::uint8_t) via;
        c.bipolar = r.bipolar;
        c.destination = (std::uint16_t) *index;
        c.voiceSlot = (std::int16_t) voiceSlot ((int) *index);
        c.amount = std::clamp (r.amount, -1.0f, 1.0f);
        c.curve = (std::uint8_t) r.curve;
        const double seconds = 0.5 * std::clamp ((double) r.smoothing, 0.0, 1.0);
        c.smoothing = seconds > 0.0 ? (float) (1.0 - std::exp (-1.0 / (seconds * ctx.controlRate))) : 0.0f;
        const int owner = ownerNode (r.destination);
        list.push_back ({ c, owner });
        if (owner >= 0)
        {
            edge[(size_t) src][(size_t) owner] = true;
            if (via >= 0) edge[(size_t) via][(size_t) owner] = true;
        }
    }

    // Topological order of the nodes (Kahn). Any node left over is part of a cycle.
    std::array<int, numSources> indegree {};
    for (int a = 0; a < numSources; ++a)
        for (int b = 0; b < numSources; ++b)
            if (edge[(size_t) a][(size_t) b]) ++indegree[(size_t) b];
    std::vector<int> order, ready;
    for (int n = 0; n < numSources; ++n)
        if (indegree[(size_t) n] == 0) ready.push_back (n);
    while (! ready.empty())
    {
        const int n = ready.front();
        ready.erase (ready.begin());
        order.push_back (n);
        for (int b = 0; b < numSources; ++b)
            if (edge[(size_t) n][(size_t) b] && --indegree[(size_t) b] == 0) ready.push_back (b);
    }
    if ((int) order.size() != numSources)
    {
        for (int n = 0; n < numSources; ++n)
            if (indegree[(size_t) n] > 0) return "modulation cycle involving " + std::string (sourceName (n));
    }

    // Poly propagation in topological order: per-note sources, Poly-scoped modulators, Math with a Poly input
    std::array<bool, numSources> poly {};
    for (int n : order)
    {
        if (isPerNote (n)) poly[(size_t) n] = true;
        else if (hasScope (n)) poly[(size_t) n] = ctx.polyScope[(size_t) n];
        else if (n >= math1 && n <= math8)
        {
            const int m = n - math1;
            for (int in : { ctx.mathA[(size_t) m], ctx.mathB[(size_t) m] })
                if (in >= 0 && in < numSources && poly[(size_t) in]) poly[(size_t) n] = true;
        }
    }
    for (auto& p : list)
    {
        const bool srcPoly = poly[p.r.source] || (p.r.via != 0xff && poly[p.r.via]);
        p.r.poly = srcPoly;
        if (! srcPoly) continue;
        const auto& d = params::all()[p.r.destination];
        if (p.r.voiceSlot < 0)
            return "a per-voice (Poly) source cannot modulate a global parameter: " + std::string (sourceName (p.r.source)) + " -> " + std::string (d.id)
                 + " (SPEC 9.1: Poly -> Global is not allowed)";
    }

    CompiledGraph g;
    g.poly = poly;
    int k = 0, s = 0, numPoly = 0;
    auto emit = [&] (int node) {
        CompiledGraph::Step step;
        step.node = (std::int8_t) node;
        step.polyNode = node >= 0 && poly[(size_t) node];
        step.begin = (std::uint16_t) k;
        for (const auto& p : list)
            if (p.owner == node) { g.routes[(size_t) k++] = p.r; if (p.r.poly) ++numPoly; }
        step.end = (std::uint16_t) k;
        g.steps[(size_t) s++] = step;
    };
    for (int node : order) emit (node);
    emit (-1); // the sinks: everything that is not a modulation node
    g.numRoutes = k;
    g.numSteps = s;
    g.numPolyRoutes = numPoly;
    out = g;
    return {};
}
} // namespace sonoveil::mod
