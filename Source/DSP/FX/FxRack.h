// SONOVEIL — the 32 FX slots on 7 buses (SPEC §8, Phase 4A, D-037).
//
// Structure (which unit sits in a slot) changes off the audio thread: request() builds and prepares
// the units for changed slot types and hands them over through one atomic pointer per slot; the
// audio thread swaps them in at a block boundary after fading the slot to dry, and hands the old
// unit back for deletion (collect()). buildNow() does the same synchronously when no audio runs
// (prepare, offline tools, tests).
//
// Slot signal flow (per sample, all gains smoothed):
//   unitIn  = x * In * inGate
//   y       = x' * ((1 - e) + e * dry(Mix) * Out) + unit(unitIn) * wet(Mix) * Out * w
// x' = x delayed by the unit's latency (look-ahead units keep the dry path aligned even when off),
// e = engaged (0..1), w = wet weight (follows e; with tail spillover it stays 1 after the slot is
// turned off while the input gate closes, until the tail is silent). dry / wet = cos / sin (equal
// power, the prototype Ensemble's law).
//
// Reordering a bus fades its chain to dry (inserts) or to silence (sends) over 5 ms, switches the
// order and fades back. Slots whose input and output stay silent for 0.25 s stop processing.
#pragma once

#include "Core/FxTypes.h"
#include "DSP/EngineParams.h"
#include "DSP/FX/FxUnits.h"

#include <array>
#include <atomic>
#include <memory>
#include <mutex>
#include <span>
#include <vector>

namespace sonoveil::dsp
{
using FxTypes = std::array<int, fx::numSlots>;

class FxRack
{
public:
    FxRack();
    ~FxRack();
    FxRack (const FxRack&) = delete;
    FxRack& operator= (const FxRack&) = delete;

    // ---- non-RT
    void prepare (double sampleRate, int maxBlock);   // re-prepares the existing units, allocates scratch
    void buildNow (const FxTypes& types);             // no audio may run concurrently
    void request (const FxTypes& types);              // concurrent with process(); call collect() too
    // As request(), for a whole state that replaces the sound (a host's state restore): the audio thread
    // takes the new units at its next block without the 10 ms fades in every slot that is silent at that
    // moment (nothing was rendered since prepare / reset, or its last block was silent in and out) - the
    // first block after the restore then sounds as if the state had been there before prepare. A slot
    // that is sounding keeps the fades of request().
    void requestSnap (const FxTypes& types);
    void collect();                                   // deletes units retired by the audio thread
    static int latencyFor (const FxTypes& types, int bus, double sampleRate); // by type (always 0 since D-076)

    // ---- RT
    void reset() noexcept;
    void beginBlock (const FxValues& values, const fxunits::Context& context) noexcept;
    void processBus (int bus, float* l, float* r, int n) noexcept;
    int busLatency (int bus) const noexcept;          // of the units currently in the bus
    bool slotProcessing (int slot) const noexcept { return slots[(size_t) slot].processing; } // diagnostics / tests
    // the type of the unit the audio thread runs in a slot (0: none). Diagnostics / tests, on the audio thread.
    int slotUnitType (int slot) const noexcept { return slots[(size_t) slot].unit ? (int) slots[(size_t) slot].unit->type : 0; }

private:
    struct Slot
    {
        std::unique_ptr<fxunits::Unit> unit;
        std::atomic<fxunits::Unit*> pending { nullptr };
        std::atomic<fxunits::Unit*> retired { nullptr };
        std::atomic<bool> stale { false }; // a pending unit was dropped as stale: build the wanted type again
        int requested = 0;                // type last requested (message thread)
        float engaged = 0.0f, inGate = 0.0f, wetW = 0.0f;
        float mixNow = 1.0f, inNow = 1.0f, outNow = 1.0f;
        bool init = false, tail = false, processing = false;
        bool snapEngage = true;           // first block after build / reset: start engaged; after a swap: fade in
        int quiet = 0;                    // samples with silent input and output
        int tailQuiet = 0;
        float phys[fx::numSlotParams] {};
    };
    struct BusState
    {
        int order[fx::maxSlotsPerBus] {};
        int code = 0, wantCode = 0;
        float fade = 1.0f;
        int fadeDir = 0;                  // -1 fading out, +1 fading in
    };

    void processSlot (int slot, float* l, float* r, int n, bool busOff, bool passDry) noexcept;
    void requestLocked (const FxTypes& types);
    bool slotSilent (const Slot& s) const noexcept { return ! s.unit || ! s.init || ! s.processing || s.quiet > 0; }
    void adopt (Slot& s, fxunits::Unit* u);
    void adoptIfDue (Slot& s, int want, bool snap) noexcept;

    double sampleRate = 48000.0;
    int maxBlock = 0;
    std::array<Slot, fx::numSlots> slots;
    std::array<BusState, fx::numBuses> buses {};
    std::atomic<bool> snapRequested { false };        // requestSnap -> the next block
    bool snapBlock = false;                           // audio thread: this block takes silent slots at once
    std::vector<float> dryL, dryR, wetL, wetR, busDryL, busDryR;
    const FxValues* values = nullptr;
    fxunits::Context ctx;
    float smoothCoef = 0.01f, mixCoef = 0.01f, fadeStep = 0.01f, busFadeStep = 0.01f;
    int quietLimit = 12000;
    std::mutex structureLock; // non-RT callers only (timer vs. host state on another thread); never taken by the audio thread
};
} // namespace sonoveil::dsp
