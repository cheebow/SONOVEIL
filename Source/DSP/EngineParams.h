// SONOVEIL — engine parameters as plain values (JUCE-free). Built once per audio block from the
// registry values (physical units) by EngineParamsMapper; the engine never sees parameter ids.
#pragma once

#include "Core/FxTypes.h"

#include <array>
#include <span>
#include <vector>

namespace sonoveil::dsp
{
inline constexpr int numLayers = 4;  // slots A-D (SPEC §4)
inline constexpr int numFmOps = 4;
inline constexpr int maxUnison = 8;
inline constexpr int maxAdditiveUnison = 4;
inline constexpr int maxPartials = 32;

enum class EngineType { va = 0, fm = 1, wavetable = 2, noise = 3, additive = 4 };
enum class VaWave { sine = 0, triangle, saw, pulse };
enum class FmAlgorithm { stack2 = 0, stack3, stack4, pairs, twoIntoOne };

struct AdsrValues
{
    float attack = 0.01f, decay = 1.0f, sustain = 1.0f, release = 0.5f; // seconds, sustain 0..1
    float attackCurve = 0.0f;                                            // -1..1 (0 = linear)
};

struct VaValues
{
    VaWave wave[2] { VaWave::saw, VaWave::saw };
    float pulseWidth[2] { 0.5f, 0.5f };   // 0.05..0.95
    float osc2Semitones = 0.0f, osc2Cents = 0.0f;
    float mix = 0.0f;                     // 0 = osc1 only, 1 = osc2 only
    int unison = 1;
    float detuneCents = 10.0f;            // total spread of the unison stack
    float spread = 0.5f;                  // stereo spread 0..1
    float drift = 0.1f;                   // 0..1
};

struct FmOpValues
{
    float ratio = 1.0f, detuneCents = 0.0f;
    float level = 1.0f;                   // carrier output level 0..1
    float index = 0.0f;                   // modulation index in radians (used when the op is a modulator)
    AdsrValues env;
};

struct FmValues
{
    FmAlgorithm algorithm = FmAlgorithm::stack2;
    float feedback = 0.0f;                // 0..1
    int unison = 1;
    float detuneCents = 5.0f, spread = 0.5f;
    std::array<FmOpValues, numFmOps> ops {};
};

struct WtValues
{
    int table = 0;
    float position = 0.0f;                // 0..1 across the frames
    bool stepped = false;                 // frame interpolation off
    int warp = 0;                         // 0 none, 1 bend, 2 mirror
    float warpAmount = 0.0f;
    int unison = 1;
    float detuneCents = 10.0f, spread = 0.5f;
};

struct NoiseValues
{
    int type = 1;                         // 0 white, 1 pink, 2 brown
    float color = 0.0f;                   // -1..1 tilt
    float resonance = 0.0f;               // 0..1 key-tracked band-pass mix
    float decorrelation = 1.0f;           // 0 mono .. 1 independent L/R
    float variation = 0.0f, variationRate = 0.3f;
};

struct AdditiveValues
{
    int partials = 24;
    float tiltDbPerOct = -6.0f;
    float oddEven = 0.0f;                 // -1 odd only .. +1 even emphasised
    float inharmonicity = 0.0f;           // 0..1
    float octaveMix = 0.0f;               // 0..1
    int unison = 1;
    float detuneCents = 6.0f, spread = 0.5f;
};

struct ArpValues
{
    bool enabled = false;
    int mode = 0;          // Up, Down, Up-Down, Random, As Played, Chord
    int rate = 3;          // 1/4, 1/8, 1/8T, 1/16, 1/16T, 1/32
    int octaves = 1;
    float gate = 0.5f;     // fraction of the step
    float swing = 0.0f;    // 0..0.75 delay of every second step (fraction of a step)
};

struct GateValues
{
    bool enabled = false;
    int pattern = 0xAAAA;  // bit i = step i open
    int length = 16;
    int rate = 1;          // 1/8, 1/16, 1/32
    float depth = 1.0f, smooth = 0.2f;
};

struct LayerValues
{
    bool enabled = false;
    EngineType engine = EngineType::va;
    float levelDb = 0.0f, pan = 0.0f, width = 1.0f;   // pan -1..1, width 0..2
    float transpose = 0.0f, fineCents = 0.0f;
    int keyLow = 0, keyHigh = 127, velLow = 1, velHigh = 127;
    AdsrValues amp;
    float velocitySens = 0.5f;
    int filterType = 0;                   // dsp::FilterMode order
    float cutoffHz = 20000.0f, resonance = 0.0f, drive = 0.0f, keytrack = 0.0f, envOct = 0.0f;
    AdsrValues filterEnv;
    VaValues va;
    FmValues fm;
    WtValues wt;
    NoiseValues noise;
    AdditiveValues add;
    ArpValues arp;
    GateValues gate;
    // Space (SPEC §7, Phase 3): neutral = 0 (transparent)
    float depth = 0.0f;                   // 0 near (as is) .. 1 far
    float elevation = 0.0f;               // -1 grounded .. +1 floating
    float diffusion = 0.0f;               // 0..1 extra decorrelated Side
};

// Global Space Designer (SPEC §7). Neutral values leave the signal unchanged apart from the all-pass
// phase of the band split (flat magnitude, tested).
inline constexpr int numSpaceBands = 4;
struct SpaceValues
{
    float pan = 0.0f;                     // -1..1
    float width = 1.0f;                   // 0..2 (global; band width x global is capped at 2)
    float depth = 0.0f;                   // -1 near .. 0 neutral .. +1 far
    float elevation = 0.0f;               // -1 grounded .. +1 floating
    float diffusion = 0.0f;               // 0..1
    float size = 0.5f;                    // 0..1 (early reflection spacing; 0.5 = neutral)
    float motion = 0.0f;                  // 0..1 slow width / position movement
    float lowMono = 0.0f;                 // 0..1 Side removed in the lowest band
    float crossoverHz[3] { 120.0f, 600.0f, 3000.0f };
    float bandWidth[numSpaceBands] { 1.0f, 1.0f, 1.0f, 1.0f };
    float bandGainDb[numSpaceBands] {};
    bool bandMono[numSpaceBands] {};
    bool bandSolo[numSpaceBands] {};
};

// FX system values (Phase 4A, D-037): slot parameters P1..P8 stay normalised; the FX rack maps them
// to physical units with the slot type's descriptor (Core/FxTypes.h).
struct FxSlotValues
{
    int type = 0;
    bool on = true;
    float mix = 1.0f, inDb = 0.0f, outDb = 0.0f;
    std::array<float, fx::numSlotParams> p {}; // normalised 0..1
};

struct FxValues
{
    std::array<FxSlotValues, fx::numSlots> slots {};
    std::array<int, fx::numBuses> order {};       // Lehmer codes
    std::array<bool, fx::numBuses> bypass {};
    float send[2][4] {};                          // layer -> send A / B (0..1)
    float returnDb[2] {};
    bool bypassAll = false, spillover = true;
};

struct EngineParams
{
    int polyphony = 32;
    float bendRange = 2.0f;
    bool chordSmooth = false;       // SPEC §4 Chord Smoothing (Phase 6-1)
    float chordSmoothMs = 300.0f;   // fade of the released non-common notes (to -60 dB)
    std::array<LayerValues, numLayers> layers {};
    FxValues fx;
    SpaceValues space;
    float outputGainDb = 0.0f;
};

// Maps registry values (span in registry order, physical units) to EngineParams. Construct once
// (non-RT: resolves ids); fill() is RT-safe (no allocation, no lookups).
class EngineParamsMapper
{
public:
    EngineParamsMapper();
    void fill (std::span<const float> values, EngineParams& out) const noexcept;

private:
    std::vector<int> idx; // flat list of registry indices, consumed in a fixed order by fill()
};
} // namespace sonoveil::dsp
