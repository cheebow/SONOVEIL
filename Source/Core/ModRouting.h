// SONOVEIL — modulation routing (SPEC §9, §9.1). JUCE-free.
// Routes are structure, not host parameters: they live in the state / presets and are compiled
// off the audio thread into a CompiledGraph (fixed size, no allocation) that the engine evaluates.
//   effective(dest) = clamp (base_norm + sum (amount * shaped(source) * via), 0, 1)   in the normalised domain,
// then mapped to physical units by the destination's descriptor. Base values are never written.
//
// Sources (Phase 4B, D-041): modulators LFO 1-8, MSEG 1-8, Random 1-4, Step 1-4, Follower 1-2,
// Math 1-8; controllers (mod wheel, aftertouch, macros 1-16, XY axes 1-4); per-note sources
// (velocity, key, note random, the layers' amp / filter envelopes).
// A route is Poly when its source or via is Poly: a per-note source, an LFO / MSEG / Random / Step
// whose scope is Poly, or a Math node with a Poly input. Poly routes may only target the per-voice
// parameters (voiceSlot() >= 0); Poly -> Global is rejected (SPEC §9.1).
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace sonoveil::mod
{
inline constexpr int maxRoutes = 128;   // SPEC §9.1 (to be reviewed after performance tests)
inline constexpr int numLfos = 8, numMsegs = 8, numRandoms = 4, numSeqs = 4, numFollowers = 2, numMaths = 8;

// Source nodes. Files store the ids (sourceId); the enum order is also the order of the Math input
// choice list, so new sources are only ever appended before numSources.
enum Source : std::uint8_t
{
    lfo1 = 0, lfo2, lfo8 = lfo1 + numLfos - 1,
    mseg1, mseg8 = mseg1 + numMsegs - 1,
    random1, random4 = random1 + numRandoms - 1,
    seq1, seq4 = seq1 + numSeqs - 1,
    follower1, follower2,
    math1, math8 = math1 + numMaths - 1,
    modWheel, aftertouch,
    macroSound1, macroSound8 = macroSound1 + 7,
    macroFx1, macroFx8 = macroFx1 + 7,
    xy1x, xy1y, xy2x, xy2y,
    velocity, key, noteRandom,
    ampEnvA, ampEnvD = ampEnvA + 3,
    filterEnvA, filterEnvD = filterEnvA + 3,
    numSources
};
std::string_view sourceId (int source);            // "lfo1", "mseg3", "random1", "math2", "velocity", "env.amp.a", ...
std::string_view sourceName (int source);          // "LFO 1", "Velocity", "Amp Env A", ...
int sourceFromId (std::string_view id);            // -1 if unknown
inline bool isModulator (int s) noexcept { return s >= lfo1 && s <= math8; }
inline bool isPerNote (int s) noexcept { return s >= velocity && s <= filterEnvD; }   // always Poly
inline bool hasScope (int s) noexcept { return s >= lfo1 && s <= seq4; }            // Global / Poly selectable
// Natural range of a source's value: true = -1..1, false = 0..1 (Math: decided at run time).
bool isBipolarSource (int s) noexcept;
// A new route (drag and drop, the MACROS list) takes the source's own polarity: an LFO swings both ways
// around the knob, a 0..1 source (macro, XY, MSEG, envelope, follower, velocity, wheel) pushes one way.
inline bool defaultRouteBipolar (int s) noexcept { return isBipolarSource (s); }

// Registry prefix of a modulator's own parameters ("mod.lfo3."), empty for other sources.
std::string modulatorPrefix (int source);

// Route curve (SPEC §9.1), applied to the source magnitude before the amount.
enum Curve : std::uint8_t { linear = 0, exponential, logarithmic, sCurve, numCurves };
std::string_view curveId (int curve);              // "linear", "exp", "log", "s"
int curveFromId (std::string_view id);             // -1 if unknown
float applyCurve (int curve, float value) noexcept; // value -1..1 (sign kept) or 0..1

struct Route
{
    std::string source, destination, via;         // via empty = none
    float amount = 0.0f;                           // -1..1
    bool bipolar = true;                           // false: source mapped to 0..1 first
    bool enabled = true;
    int curve = linear;
    float smoothing = 0.0f;                        // 0..1 (0 = none, 1 = 500 ms), SPEC §9.1
};

// The source moves something: an enabled route has it as its source or as its via (a macro that only
// scales other routes counts). The Simple page shows a macro / XY axis without this as unassigned.
inline bool sourceInUse (const std::vector<Route>& routes, std::string_view id)
{
    for (const auto& r : routes)
        if (r.enabled && (r.source == id || r.via == id)) return true;
    return false;
}

// Per-voice parameters (Poly destinations): layer level, pan, fine, filter, oscillator shape, FM
// index / level / feedback, wavetable position, noise colour. Slot = layer * voiceParamsPerLayer + k.
inline constexpr int voiceParamsPerLayer = 20;
inline constexpr int numVoiceParams = 4 * voiceParamsPerLayer;
std::span<const std::string_view> voiceParamKeys();   // "level", "pan", "fine", "filter.cutoff", ...
int voiceSlot (int registryIndex) noexcept;           // -1: not a per-voice parameter
int voiceSlotRegistryIndex (int slot) noexcept;

struct CompiledRoute
{
    std::uint8_t source = 0;
    std::uint8_t via = 0xff;                       // 0xff = none
    bool bipolar = true;
    bool poly = false;                             // evaluated per voice
    std::uint16_t destination = 0;                 // registry index
    std::int16_t voiceSlot = -1;                   // per-voice parameter slot of the destination (or -1)
    float amount = 0.0f;
    float smoothing = 0.0f;                        // one-pole coefficient per control tick (0 = off)
    std::uint8_t curve = linear;
};

// What the compiler needs to know besides the routes (current parameter values, message thread).
struct Context
{
    std::array<bool, numSources> polyScope {};     // LFO / MSEG / Random / Step with scope = Poly
    std::array<int, numMaths> mathA {}, mathB {};  // Math inputs (source index, -1 = none)
    double controlRate = 48000.0 / 16.0;           // ticks per second (route smoothing)
};

struct CompiledGraph
{
    // Evaluation plan: for each step, routes [begin, end) feed `node` (or the sinks when node < 0),
    // then the node value is computed. Steps are in topological order; `polyNode` marks nodes that
    // are evaluated per voice.
    struct Step
    {
        std::int8_t node = -1;
        bool polyNode = false;
        std::uint16_t begin = 0, end = 0;
    };
    std::array<CompiledRoute, maxRoutes> routes {};
    std::array<Step, numSources + 1> steps {};
    std::array<bool, numSources> poly {};          // node is Poly
    int numRoutes = 0, numSteps = 0, numPolyRoutes = 0;
};

// Compiles routes. Returns an empty string on success; on error `out` is untouched.
// Errors: unknown source / destination, destination not modulatable, amount not finite, too many
// routes, Poly -> Global, or a cycle through routes, vias or Math inputs (SPEC §9.1: reject cycles,
// keep the previous graph).
std::string compile (std::span<const Route> routes, const Context& context, CompiledGraph& out);
std::string compile (std::span<const Route> routes, CompiledGraph& out); // all Global, no Math inputs

// Source node that owns a parameter (modulating it changes that node), or -1.
int ownerNode (std::string_view parameterId);

// Which nodes are Poly with these modulator settings: per-note sources, LFO / MSEG / Random / Step whose scope is
// Poly, a Math node with a Poly input (followed through the Math inputs). The same rule as compile(), for the
// editing screens (a route is Poly when its source or via is). A cycle through Math inputs ends the walk.
std::array<bool, numSources> polyNodes (const Context& context);
} // namespace sonoveil::mod
