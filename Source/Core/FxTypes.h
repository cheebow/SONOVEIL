// SONOVEIL — FX type registry and slot layout (SPEC §8). JUCE-free.
//
// 32 slots: layers A-D x 4 (inserts), Send A / Send B x 4 (100 % wet returns), Master x 8.
// A slot is identified by its bus and position-independent slot number ("fx.master.3"); the bus
// `order` parameter says in which order the slots run, so automation follows the effect when the
// chain is reordered (D-037).
//
// Each slot has generic parameters P1..P8 (normalised 0..1, host-visible). Their meaning comes from
// the slot's type: `TypeInfo::params[k]` maps the normalised value to physical units with the same
// range / skew semantics as ParameterDescriptor, so modulation in the normalised domain behaves like
// it does for any other parameter.
//
// Rules (like D-005): type ids ("reverb.hall") are stable forever; the Type enum / choice list only
// grows at the end; a type's parameter k keeps its meaning and range once released.
#pragma once

#include "Core/ParameterDescriptor.h"

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace sonoveil::fx
{
inline constexpr int numBuses = 7;
inline constexpr int numSlots = 32;
inline constexpr int numSlotParams = 8;
inline constexpr int maxSlotsPerBus = 8;

enum Bus : std::uint8_t { busA = 0, busB, busC, busD, busSendA, busSendB, busMaster };
inline constexpr std::array<int, numBuses> slotsPerBus { 4, 4, 4, 4, 4, 4, 8 };
inline constexpr std::array<int, numBuses> firstSlot { 0, 4, 8, 12, 16, 20, 24 };
std::string_view busId (int bus);       // "a", "b", "c", "d", "sendA", "sendB", "master"
std::string_view busName (int bus);     // "Layer A", ..., "Send A", "Send B", "Master"
inline int busOfSlot (int slot) noexcept { int b = 0; while (b + 1 < numBuses && slot >= firstSlot[(size_t) b + 1]) ++b; return b; }

enum class Type : std::uint8_t
{
    off = 0,
    hall, room, plate,
    stereoDelay, pingPongDelay,
    chorus, ensemble,
    parametricEq, tiltEq,
    compressor, limiter,
    stereoImager,
    // Phase 5-1: reverbs
    chamber, cathedral, darkReverb, shimmer, cloud, reverseReverb, freezeReverb,
    // Phase 5-2: delays
    tapeDelay, diffusionDelay, reverseDelay, modulatedDelay, multiTapDelay,
    // Phase 5-3: modulation
    dimension, flanger, phaser, tremolo, autoPan, vibrato, rotary, microPitch, freqShifter,
    // Phase 5-4: texture
    tubeSaturation, tapeSaturation, softClip, exciter, bitCrusher, lofi, waveShaper, resonator, combFilter, formantFilter,
    // Phase 5-5: dynamics / rhythm
    transientShaper, tranceGate, volumeShaper, sidechainDucker, envelopeFilter,
    // Phase 5-6: EQ / spatial
    midSideEq, vocalSpace, bassMono, stereoDecorrelator, depthDesigner, multibandImager,
    // (55, Phase 5-7 Spectral Blur, was removed before the first release: SONOVEIL reports no latency, D-076.
    // A stored 55 is read as Off: fx::migrateRemovedTypes. A new type would take 55 - give it another
    // number only if old states must not turn into it.)
    count
};
inline constexpr int numTypes = (int) Type::count;

struct TypeInfo
{
    std::string_view id;        // stable, e.g. "reverb.hall"
    std::string_view name;      // "Hall"
    std::string_view category;  // "Reverb", "Delay", "Modulation", "EQ", "Dynamics", "Spatial"
    int numParams = 0;
    std::array<ParameterDescriptor, numSlotParams> params {}; // id = short key, name = label
    bool hasTail = false;       // reverb / delay: may ring after the input stops (spillover)
    float defaultMix = 1.0f;    // suggested Mix when the type is chosen in an insert slot (0..1)
    double latencySeconds = 0.0; // always 0: SONOVEIL has no processing latency to report or compensate (D-076)
};

const TypeInfo& info (Type t) noexcept;
inline const TypeInfo& info (int t) noexcept { return info ((Type) (t < 0 || t >= numTypes ? 0 : t)); }
std::span<const std::string_view> typeNames();   // choice list for the slot type parameter (index = Type)
std::span<const int> menuOrder();                 // types (without Off) grouped by category, for menus
std::span<const std::string_view> shimmerIntervals(); // Shimmer "Interval" choices
float shimmerSemitones (int index) noexcept;
int typeFromId (std::string_view id);            // -1 if unknown
int latencySamples (Type t, double sampleRate) noexcept;

// P_k of a slot: normalised 0..1 <-> physical value of the type's parameter k.
float physical (Type t, int k, float normalised) noexcept;
float normalised (Type t, int k, float value) noexcept;
std::string formatParam (Type t, int k, float normalised);   // "4.0 s", "1/8", "On"

// Delay sync divisions (beats). Index 0 = off (free time).
std::span<const std::string_view> syncNames();
double syncBeats (int index) noexcept;

// Trance Gate / Volume Shaper step lengths and Sidechain Ducker internal rates (beats).
double patternStepBeats (int index) noexcept;   // "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4"
double duckRateBeats (int index) noexcept;      // "1/8", "1/4", "1/2", "1 bar"

// Chain order: a permutation of the bus's slots, stored in one integer parameter (Lehmer code).
// order[pos] = slot number within the bus (0-based). Code 0 = natural order.
void decodeOrder (int code, int count, int* order) noexcept;
int encodeOrder (const int* order, int count) noexcept;
int maxOrderCode (int count) noexcept;  // count! - 1

// Parameter ids
std::string slotParamId (int slot, std::string_view key);   // "fx.master.3.mix"
std::string busParamId (int bus, std::string_view key);     // "fx.sendA.order"
std::string sendParamId (int send, int layer);               // "fx.sendA.fromA"
} // namespace sonoveil::fx
