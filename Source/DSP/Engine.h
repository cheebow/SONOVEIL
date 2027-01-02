// SONOVEIL — synthesis engine, Phase 1 first half (SPEC §4, §18). JUCE-free, real-time safe:
// everything is allocated in prepare(); process() never allocates, locks or does I/O.
//
// Signal flow (SPEC §3, reduced to the Phase 1 audition path):
//   MIDI -> voices (shared note id) -> layer A / B (VA or PM-FM, filter, amp ADSR, per voice)
//        -> per-layer bus (2x oversampled at <= 48 kHz, halfband decimation)
//        -> layer level / pan / width -> prototype Ensemble -> Hall (send) -> Imager -> out
//
// Timing: control-rate updates every `controlInterval` output samples, aligned to the absolute
// sample position, so the result does not depend on the host block size (tested).
#pragma once

#include "Core/ModData.h"
#include "Core/ModRouting.h"
#include "DSP/EngineParams.h"
#include "DSP/FX/FxRack.h"
#include "DSP/Modulation/Modulators.h"
#include "DSP/Space/SpaceDesigner.h"
#include "DSP/Voice/Envelope.h"
#include "DSP/Voice/Filter.h"
#include "DSP/Voice/Halfband.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <limits>
#include <cstdint>
#include <span>
#include <vector>

namespace sonoveil::dsp
{
struct MidiEvent
{
    enum class Type : std::uint8_t { noteOn, noteOff, sustain, pitchBend, allNotesOff, allSoundOff, modWheel, aftertouch };
    int sampleOffset = 0;
    Type type = Type::noteOn;
    int note = 0;
    float value = 0.0f; // velocity 0..1, sustain 0/1, bend -1..1
};

// Small deterministic PRNG (PCG32) so renders are reproducible from a fixed seed (SPEC §14).
struct Pcg32
{
    std::uint64_t state = 0x853c49e6748fea9bULL;
    void seed (std::uint64_t s) noexcept { state = s * 6364136223846793005ULL + 1442695040888963407ULL; }
    std::uint32_t next() noexcept
    {
        const std::uint64_t old = state;
        state = old * 6364136223846793005ULL + 1442695040888963407ULL;
        const auto xorshifted = (std::uint32_t) (((old >> 18u) ^ old) >> 27u);
        const auto rot = (std::uint32_t) (old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((-rot) & 31u));
    }
    float uniform() noexcept { return (float) (next() >> 8) * (1.0f / 16777216.0f); } // [0, 1)
    float bipolar() noexcept { return uniform() * 2.0f - 1.0f; }
};

class Engine
{
public:
    static constexpr int controlInterval = 16;          // output samples (SPEC §9.1 provisional)
    static constexpr int maxPolyphony = 64;
    static constexpr int stealHeadroom = 16;            // extra slots for voices fading out after a steal
    static constexpr int maxVoices = maxPolyphony + stealHeadroom;
    static constexpr std::uint64_t defaultSeed = 0x50E0EULL;
    // Headroom per voice (D-017): 5-6 note chords of full-level layers stay below ~-3 dBFS peak.
    static constexpr float voiceGain = 0.25f; // -12 dB
    static constexpr double dcBlockHz = 5.0;

    Engine();
    void prepare (double sampleRate, int maxBlockSize);
    void reset() noexcept;                              // silence, deterministic state (seeded)
    // Direct parameters (tests, no modulation). Disables the base-value path.
    void setParams (const EngineParams& p) noexcept { params = p; useValues = false; }
    // Base values in registry order (physical units), evaluated with the modulation graph at every
    // control tick (SPEC §9.1). The span must have the registry size.
    void setBaseValues (std::span<const float> values) noexcept;
    void snapBaseValues() noexcept { baseSnap = true; snapRefill = true; } // the next values are taken at once (a preset / state load)
    void setGraph (const mod::CompiledGraph& g) noexcept;
    void setModData (const mod::ModData& d) noexcept { modData = d; }
    void setFxData (const fx::FxData& d) noexcept { fxData = d; }
    // Host transport at the block start (for tempo-synced LFOs).
    void setTransport (double bpm, double ppqAtBlockStart, bool playing, int timeSigNumerator = 4, int timeSigDenominator = 4) noexcept;
    // External sidechain for the envelope followers (this block, or nullptr). Valid until process() returns.
    void setSidechain (const float* l, const float* r) noexcept { sidechainL = l; sidechainR = r; }
    float getSourceValue (int source) const noexcept { return sourceValue[source]; }
    // Renders `numSamples` into outL / outR (overwritten). Events must be sorted by sampleOffset.
    void process (float* outL, float* outR, int numSamples, std::span<const MidiEvent> events) noexcept;

    int activeVoiceCount() const noexcept;
    // Modulation meters for the knobs' rings (PS-002 R21, D-090): after process(), the value each destination of the
    // graph had at the end of the block, normalised 0..1, into effective[registry index]; only the destinations of
    // the graph are written. A per-voice destination with Poly routes shows the newest sounding voice (its note goes to
    // voiceNote; -1 = no voice, then the value without the per-voice part). Reads only: the sound, the order of the
    // computation and the states do not change. No allocation, no lock.
    void publishModMeters (std::atomic<float>* effective, std::atomic<int>& voiceNote) const noexcept;
    // FX structure (non-RT). buildFx: synchronous, no audio may run (prepare, offline tools, tests).
    // requestFx: concurrent with process(); also deletes units the audio thread has retired.
    static FxTypes fxTypesFrom (std::span<const float> values);
    void buildFx (std::span<const float> values) { fxRack.buildNow (fxTypesFrom (values)); }
    void buildFx (const EngineParams& p)
    {
        FxTypes t {};
        for (int i = 0; i < fx::numSlots; ++i) t[(size_t) i] = p.fx.slots[(size_t) i].type;
        fxRack.buildNow (t);
    }
    void requestFx (std::span<const float> values) { fxRack.request (fxTypesFrom (values)); }
    void requestFxSnap (std::span<const float> values) { fxRack.requestSnap (fxTypesFrom (values)); } // a restored state: FxRack.h
    // The latency the FX of these values would need: always 0 since D-076 (no effect has one). Not reported
    // to the host - SONOVEIL never calls setLatencySamples; kept so the tests can check that it stays 0.
    static int fxLatencyFor (std::span<const float> values, double sampleRate);
    const FxRack& fx() const noexcept { return fxRack; }
    // Tests / diagnostics: the Poly offset (normalised) of the active voice playing `note`, or NaN.
    float polyOffset (int note, int voiceParamSlot) const noexcept
    {
        for (const auto& v : voices)
            if (v.active && ! v.stealing && v.note == note) return v.poly.offset[(size_t) voiceParamSlot];
        return std::numeric_limits<float>::quiet_NaN();
    }
    int oversampling() const noexcept { return osFactor; }
    double getSampleRate() const noexcept { return sampleRate; }

private:
    static constexpr int maxOs = 2;
    static constexpr int maxSegmentOs = controlInterval * maxOs;

    struct UnisonState
    {
        double phase[numFmOps] {};       // VA uses [0], [1]; FM uses all four (cycles 0..1)
        double inc[numFmOps] {};
        float fb1 = 0.0f, fb2 = 0.0f;    // FM feedback history
        float drift = 0.0f, driftTarget = 0.0f;
        float gainL = 1.0f, gainR = 1.0f;
    };

    struct NoiseState
    {
        Pcg32 rng;
        float pink[2][7] {};             // Paul Kellet pink filter state per channel
        float brown[2] {};
        float tiltLp[2] {};
        float bpIc1[2] {}, bpIc2[2] {};  // key-tracked band-pass (TPT SVF)
        float bpG = 0.1f;
        float variation = 1.0f, variationTarget = 1.0f;
    };

    struct AdditiveState
    {
        double phase[maxAdditiveUnison][maxPartials] {};
        double inc[maxAdditiveUnison][maxPartials] {};
        int count[maxAdditiveUnison] {};  // partials below Nyquist for this voice
    };

    struct LayerVoice
    {
        bool active = false;
        EngineType engine = EngineType::va;
        Adsr amp, fenv;
        std::array<Adsr, numFmOps> opEnv;
        StereoFilter filter;
        std::array<UnisonState, maxUnison> uni {};
        int unison = 1;
        float velGain = 1.0f;
        float g = 0.1f, gStep = 0.0f;    // filter coefficient ramp
        int wtLevel = 0;                 // wavetable mip level for this note
        NoiseState noise;
        AdditiveState add;
        // Poly modulation (Phase 4B-3): per-voice ramps / filter used while the layer has voice offsets
        bool poly = false, polyInit = false, polyParams = false, polyFilter = false;
        float pIndex[numFmOps] {}, pIndexStep[numFmOps] {}, pLevel[numFmOps] {}, pLevelStep[numFmOps] {};
        float pWtPos = 0.0f, pWtPosStep = 0.0f;
        float pGain = 1.0f, pGainStep = 0.0f, pPan = 0.0f, pPanStep = 0.0f; // relative to the layer's level / pan
        FilterSettings pFilter {};
    };

    // Modulator states (one set for the Global evaluation, one per voice for Poly nodes)
    struct ModStates
    {
        std::array<modn::LfoState, mod::numLfos> lfo {};
        std::array<modn::MsegState, mod::numMsegs> mseg {};
        std::array<modn::RandomState, mod::numRandoms> random {};
        std::array<modn::SeqState, mod::numSeqs> seq {};
        std::array<modn::MathState, mod::numMaths> math {};
    };
    struct PolyState
    {
        ModStates st;
        float src[mod::numSources] {};
        bool bip[mod::numSources] {};
        std::array<float, mod::numVoiceParams> offset {};
        std::array<float, mod::maxRoutes> smooth {};
        std::uint64_t serial = 0;
        float noteRandom = 0.0f;
        double startBeats = 0.0;
    };

    struct Voice
    {
        bool active = false;
        int note = 60;
        float velocity = 1.0f;
        bool held = false, sustained = false;
        bool stealing = false;
        float stealGain = 1.0f, stealStep = 0.0f;
        bool chordFading = false;        // Chord Smoothing: a released note the next chord does not contain
        float chordGain = 1.0f, chordCoef = 1.0f;
        std::uint64_t age = 0;
        int arpLayer = -1;               // >= 0: an arpeggiator voice that sounds only on this layer
        int arpRemaining = 0;            // output samples until the arp note is released
        std::array<LayerVoice, numLayers> layers {};
        PolyState poly;
        std::array<LayerValues, numLayers> vp {};       // the layer's values with this voice's offsets
        std::array<bool, numLayers> layerPoly {};
    };

    struct HeldNote
    {
        int note = 0;
        float velocity = 0.0f;
        std::uint64_t order = 0;
        bool sustained = false;          // key released while the pedal is down
    };

    struct ArpState
    {
        std::int64_t lastStep = -1;
        int rate = -1;                   // the rate `lastStep` was counted with
        double lastStart = -1.0e300;     // head of the last step played (beats): a rate change does not play that place again
        int index = 0;
        bool restart = true;             // first step plays immediately on the first key
    };

    struct GateState
    {
        float gain = 1.0f;
    };

    // Per-layer values shared by all voices, refreshed at each control tick.
    struct LayerControl
    {
        AdsrCoefficients amp, fenv;
        std::array<AdsrCoefficients, numFmOps> op;
        FilterSettings filter;
        // FM index / level ramps across one control interval (radians / linear)
        float index[numFmOps] {}, indexStep[numFmOps] {};
        float level[numFmOps] {}, levelStep[numFmOps] {};
        bool initialised = false;
        bool mixReady = false; // layer gain / pan / width have taken their first targets
        // additive spectrum (shared by voices; per-voice Nyquist cut in AdditiveState::count)
        float partialAmp[maxPartials] {};
        double partialRatio[maxPartials] {};
        // wavetable frame position (smoothed across the control interval)
        float wtPos = 0.0f, wtPosStep = 0.0f;
        // layer mixer (output rate), smoothed per sample
        float gain = 0.0f, pan = 0.0f, width = 1.0f;
        // DC blocker state (PM with integer ratios such as 1:1 produces DC, as in FMLUME)
        float dcX[2] {}, dcY[2] {};
    };

    void handleEvent (const MidiEvent& e) noexcept;
    void noteOn (int note, float velocity) noexcept;
    // Chord Smoothing (SPEC §4): notes starting within 30 ms form a chord; when that window closes, released
    // voices whose pitch class the chord does not contain fade out over chordSmoothMs. Notes are never delayed.
    void chordNote (int note) noexcept;
    void closeChord() noexcept;
    bool chordOpen = false;
    std::uint64_t chordEnd = 0;          // sampleCounter at which the window closes
    std::array<bool, 12> chordPitch {};
    void noteOff (int note) noexcept;
    void releaseVoice (Voice& v) noexcept;
    Voice* allocateVoice() noexcept;
    void startLayer (Voice& v, int layerIndex) noexcept;
    void controlTick() noexcept;
    void updateVoiceLayer (Voice& v, int layerIndex, bool firstUpdate) noexcept;
    void renderSegment (int offset, int length) noexcept;
    void renderVa (LayerVoice& lv, const LayerValues& lp, float* bufL, float* bufR, int n) noexcept;
    void renderFm (LayerVoice& lv, const LayerValues& lp, const LayerControl& lc, float* bufL, float* bufR, int n) noexcept;
    void renderWavetable (LayerVoice& lv, const LayerValues& lp, const LayerControl& lc, float* bufL, float* bufR, int n) noexcept;
    void renderNoise (LayerVoice& lv, const LayerValues& lp, float* bufL, float* bufR, int n) noexcept;
    void renderAdditive (LayerVoice& lv, const LayerControl& lc, float* bufL, float* bufR, int n) noexcept;
    void mixLayersAndFx (float* outL, float* outR, int numSamples) noexcept;
    void evaluateModulation() noexcept;

    void runArpeggiators() noexcept;
    void triggerArpNote (int layer, int note, float velocity, double stepSeconds) noexcept;
    double beatAtTick() const noexcept;
    void addHeld (int note, float velocity) noexcept;
    void releaseHeld (int note) noexcept;
    double noteToHz (double semitones) const noexcept;

    EngineParams params;
    // ---- modulation (SPEC §9): base values are copied, modulated copies feed `params`
    EngineParamsMapper mapper;
    bool useValues = false;
    std::vector<float> baseValues, modValues, normScratch;
    // parameter glide (see setBaseValues): the host's values, per-parameter one-pole coefficient at the
    // control rate (1 = follow at once: discrete parameters) and the distance below which a glide ends
    std::vector<float> targetValues, baseCoef, baseEpsilon;
    bool baseSnap = true;
    bool snapRefill = false; // after snapBaseValues(): a note before the next control tick must see the new sound (D-110)
    std::vector<std::uint8_t> touched;
    mod::CompiledGraph graph;
    mod::ModData modData = mod::defaultModData();   // MSEG points / step values (audio-thread copy)
    fx::FxData fxData {};                            // FX slot patterns (audio-thread copy, D-051)
    float sourceValue[mod::numSources] {};
    // ---- modulators (Phase 4B, Modulation/Modulators.h): registry indices and the Global states
    struct LfoIdx { int rate, shape, sync, division, phase, scope, mode, offset, delay, fade, smooth, voicePhase; };
    struct MsegIdx { int scope, mode, time, sync, division; };
    struct RandomIdx { int scope, mode, type, rate, sync, division, smooth, seed; };
    struct SeqIdx { int rate, length, glide, scope, mode; };
    struct FollowerIdx { int input, attack, release, gain; };
    struct MathIdx { int op, inA, inB, amount; };
    std::array<LfoIdx, mod::numLfos> lfoIdx {};
    std::array<MsegIdx, mod::numMsegs> msegIdx {};
    std::array<RandomIdx, mod::numRandoms> randomIdx {};
    std::array<SeqIdx, mod::numSeqs> seqIdx {};
    std::array<FollowerIdx, mod::numFollowers> followerIdx {};
    std::array<MathIdx, mod::numMaths> mathIdx {};
    int speedIdx = 0;
    ModStates globalStates;
    std::uint64_t voiceSerial = 0;
    bool srcBipolar[mod::numSources] {};
    std::array<float, mod::maxRoutes> routeSmooth {}; // smoothed contribution per compiled route (Global)
    bool routeSmoothPrime = false;  // the next tick sets the smoothing states to the current values (after a new graph)
    float motionSpeedNow = 100.0f;  // mod.speed with its modulation, from the previous tick
    bool motionSpeedReady = false;
    // Poly plan (built in setGraph): the Poly routes and Poly nodes in evaluation order, and the
    // per-voice parameter slots they reach. Op >= 0: route index; op < 0: node -(op + 1).
    std::array<std::int16_t, mod::maxRoutes + mod::numSources> polyOps {};
    int numPolyOps = 0;
    std::array<std::uint8_t, mod::numVoiceParams> polySlotUsed {};
    std::array<float, mod::numVoiceParams> polyBaseNorm {};   // per tick: normalised (base + Global) value of each used slot
    bool globalTrigger = false;      // first key after silence: Global Note Trigger modulators restart
    double modSeconds = 0.0;         // free-running modulation clock (seconds since reset)
    double barBeats = 4.0;           // time signature (beats per bar)
    // Envelope followers (SPEC §9: observe a defined point one fixed delay back, so the modulation
    // graph never depends on audio of the same block): per-sample envelopes in a ring.
    std::array<std::vector<float>, mod::numFollowers> followerRing;
    std::array<float, mod::numFollowers> followerEnv {};
    int followerDelay = 1024, followerMask = 0;
    const float* sidechainL = nullptr;
    const float* sidechainR = nullptr;
    modn::Clock modClock() const noexcept;
    // Computes one modulation node from its parameters (modValues) into src[node]. Global: the shared
    // states; Poly: a voice's states (gate = that note, extraPhase = its LFO phase spread).
    void updateNode (int node, ModStates& st, float* src, bool* bip, bool gate, double extraPhase, std::uint64_t seedSalt, double triggerBeats) noexcept;
    void initPoly (Voice& v) noexcept;
    void refreshPolyBase() noexcept;
    bool polyBaseReady = false;
    void evaluatePoly (Voice& v) noexcept;
    const LayerValues& layerValuesFor (const Voice& v, int l) const noexcept { return v.layerPoly[(size_t) l] ? v.vp[(size_t) l] : params.layers[(size_t) l]; }
    void feedFollowers (int input, const float* l, const float* r, int n, std::uint64_t blockStart) noexcept;
    int macroIndex[16] {};
    int xyIndex[4] {};
    double bpm = 120.0, ppqBlockStart = 0.0, ppqTick = 0.0;
    bool playing = false;
    int samplesIntoBlock = 0;
    // free-running beat clock (used when the host is not playing): anchored to the first key press
    std::uint64_t freeAnchorSample = 0; // beats = offset + (samples since the anchor) / sr * bpm / 60 (exact, block-size independent)
    double freeBeatOffset = 0.0;        // the beats run before the last tempo change (the anchor moves there)
    double freeBeatsAt (std::int64_t sample) const noexcept { return freeBeatOffset + (double) (sample - (std::int64_t) freeAnchorSample) / sampleRate * bpm / 60.0; }
    double modBeats = 0.0;              // free-running modulation clock in beats (accumulated at the current tempo)
    float driftChance = 0.02f, driftCoef = 0.01f; // VA drift per control tick (sample-rate independent)
    bool layerSounds (int layer, int note, float velocity, int arpLayer) const noexcept; // the layer plays this note (ranges, arpeggiator)
    // held keys (for the arpeggiators), pattern clocks
    std::array<HeldNote, 64> held {};
    int numHeld = 0;
    std::uint64_t heldOrder = 0;
    std::array<ArpState, numLayers> arps {};
    std::array<GateState, numLayers> gates {};
    std::array<int, 128> arpSequence {};
    bool suppressArp = false;        // no arpeggiator steps while a voice is being started

    double sampleRate = 48000.0;
    double osRate = 96000.0;
    int osFactor = 2;
    int maxBlock = 0;
    std::uint64_t sampleCounter = 0, ageCounter = 0;
    float bend = 0.0f, bendTarget = 0.0f;
    bool sustainPedal = false;
    Pcg32 rng;

    std::vector<Voice> voices = std::vector<Voice> ((size_t) maxVoices); // heap: ~1 MB, allocated at construction (non-RT)
    std::array<LayerControl, numLayers> control {};
    std::array<std::array<HalfbandDecimator, 2>, numLayers> decimators {};

    // scratch: one segment of a voice (OS rate) and the layer buses (OS rate)
    float voiceL[maxSegmentOs] {}, voiceR[maxSegmentOs] {};
    float busOsL[numLayers][maxSegmentOs] {}, busOsR[numLayers][maxSegmentOs] {};
    // layer buses for the whole block at output rate
    std::vector<float> layerL[numLayers], layerR[numLayers];

    // FX system (Phase 4A): 32 slots on the layer / send / master buses, plus latency compensation of
    // the parallel paths (layers against each other, dry against the send returns).
    FxRack fxRack;
    struct CompDelay
    {
        std::vector<float> buf[2];
        int pos = 0;
        void prepare (int capacity) { for (auto& b : buf) b.assign ((size_t) std::max (1, capacity), 0.0f); pos = 0; }
        void reset() noexcept { for (auto& b : buf) std::fill (b.begin(), b.end(), 0.0f); pos = 0; }
        void process (float* l, float* r, int n, int delay) noexcept;
    };
    std::array<CompDelay, numLayers> layerComp {};
    CompDelay dryComp, returnComp[2];
    std::vector<float> sendBL, sendBR;
    float sendNow[2][numLayers] {};
    float returnNow[2] { -1.0f, -1.0f };
    // Space Designer (Phase 3)
    std::array<space::LayerSpace, numLayers> layerSpace {};
    space::GlobalSpace globalSpace;
    std::vector<float> sendL, sendR, layerSendL, layerSendR; // sendL / R = Send A bus input
    float hallScaleNow = -1.0f;      // < 0: take the target on the first block
};
} // namespace sonoveil::dsp
