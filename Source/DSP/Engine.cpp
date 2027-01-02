#include "DSP/Engine.h"

#include "DSP/Voice/Oscillator.h"
#include "DSP/Voice/Wavetables.h"
#include "Core/ParameterRegistry.h"

#include <algorithm>
#include <cmath>

namespace sonoveil::dsp
{
namespace
{
constexpr double twoPi = 6.283185307179586476925286766559;
constexpr float sqrt2 = 1.41421356f;

// Sine lookup (as in FMLUME Source/DSP/Util/Tables.h: 4096 points, linear interpolation).
struct SineTable
{
    static constexpr int size = 4096;
    float v[size + 1];
    SineTable()
    {
        for (int i = 0; i <= size; ++i) v[i] = (float) std::sin (twoPi * (double) i / (double) size);
    }
    // phase in cycles (any real value)
    float operator() (double phaseCycles) const noexcept
    {
        const double t = (phaseCycles - std::floor (phaseCycles)) * (double) size;
        const int i = (int) t;
        const float fr = (float) (t - (double) i);
        return v[i] + fr * (v[i + 1] - v[i]);
    }
};
const SineTable& sineTable()
{
    static const SineTable table; // built on first use from prepare() (non-RT)
    return table;
}

float dbToGain (float db) noexcept { return db <= -59.9f ? 0.0f : std::pow (10.0f, db * 0.05f); }

AdsrParams toAdsr (const AdsrValues& a) noexcept { return { a.attack, a.decay, a.sustain, a.release, a.attackCurve }; }

float sanitise (float x) noexcept { return std::isfinite (x) && std::abs (x) < 1.0e4f ? x : 0.0f; }

// Algorithm topology (SPEC §4.1: fixed algorithms). op index 0 = op1.
struct Topology
{
    int count;                 // operators used (from op1)
    int target[numFmOps];      // modulation target of each op (-1 = carrier)
    bool feedback[numFmOps];   // ops that receive the feedback amount (top of each chain)
};
constexpr Topology topologies[] = {
    { 2, { -1, 0, -1, -1 }, { false, true, false, false } },   // 2>1
    { 3, { -1, 0, 1, -1 }, { false, false, true, false } },    // 3>2>1
    { 4, { -1, 0, 1, 2 }, { false, false, false, true } },     // 4>3>2>1
    { 4, { -1, 0, -1, 2 }, { false, true, false, true } },     // 2>1 + 4>3
    { 3, { -1, 0, 0, -1 }, { false, true, true, false } },     // 2+3>1
};
} // namespace

// ============================================================================ setup
Engine::Engine()
{
    const auto n = params::all().size();
    baseValues.assign (n, 0.0f);
    modValues.assign (n, 0.0f);
    normScratch.assign (n, 0.0f);
    touched.assign (n, 0);
    for (size_t i = 0; i < n; ++i) baseValues[i] = params::all()[i].defaultValue;
    targetValues = baseValues;
    baseCoef.assign (n, 1.0f);
    baseEpsilon.assign (n, 0.0f);
    auto idx = [] (const std::string& id) { return (int) params::indexOf (id).value_or (0); };
    for (int i = 0; i < mod::numLfos; ++i)
    {
        const auto p = mod::modulatorPrefix (mod::lfo1 + i);
        lfoIdx[(size_t) i] = { idx (p + "rate"), idx (p + "shape"), idx (p + "sync"), idx (p + "division"), idx (p + "phase"), idx (p + "scope"),
                               idx (p + "mode"), idx (p + "offset"), idx (p + "delay"), idx (p + "fade"), idx (p + "smooth"), idx (p + "voicePhase") };
    }
    for (int i = 0; i < mod::numMsegs; ++i)
    {
        const auto p = mod::modulatorPrefix (mod::mseg1 + i);
        msegIdx[(size_t) i] = { idx (p + "scope"), idx (p + "mode"), idx (p + "time"), idx (p + "sync"), idx (p + "division") };
    }
    for (int i = 0; i < mod::numRandoms; ++i)
    {
        const auto p = mod::modulatorPrefix (mod::random1 + i);
        randomIdx[(size_t) i] = { idx (p + "scope"), idx (p + "mode"), idx (p + "type"), idx (p + "rate"), idx (p + "sync"), idx (p + "division"), idx (p + "smooth"), idx (p + "seed") };
    }
    for (int i = 0; i < mod::numSeqs; ++i)
    {
        const auto p = mod::modulatorPrefix (mod::seq1 + i);
        seqIdx[(size_t) i] = { idx (p + "rate"), idx (p + "length"), idx (p + "glide"), idx (p + "scope"), idx (p + "mode") };
    }
    for (int i = 0; i < mod::numFollowers; ++i)
    {
        const auto p = mod::modulatorPrefix (mod::follower1 + i);
        followerIdx[(size_t) i] = { idx (p + "input"), idx (p + "attack"), idx (p + "release"), idx (p + "gain") };
    }
    for (int i = 0; i < mod::numMaths; ++i)
    {
        const auto p = mod::modulatorPrefix (mod::math1 + i);
        mathIdx[(size_t) i] = { idx (p + "op"), idx (p + "inA"), idx (p + "inB"), idx (p + "amount") };
    }
    for (int i = 0; i < 4; ++i) xyIndex[i] = idx (std::string (mod::sourceId (mod::xy1x + i)));
    speedIdx = idx ("mod.speed");
    for (int sIdx = 0; sIdx < mod::numSources; ++sIdx) srcBipolar[sIdx] = mod::isBipolarSource (sIdx);
    for (int i = 0; i < 8; ++i)
    {
        macroIndex[i] = (int) params::indexOf (params::soundMacroId (i + 1)).value_or (0);
        macroIndex[8 + i] = (int) params::indexOf (params::fxMacroId (i + 1)).value_or (0);
    }
}

void Engine::setGraph (const mod::CompiledGraph& g) noexcept
{
    graph = g;
    // a new graph (any route edit) must not drop the smoothed contributions to 0 and ramp them back:
    // the next tick takes each route's current value as its smoothing state
    routeSmoothPrime = true;
    polyBaseReady = false;
    numPolyOps = 0;
    polySlotUsed.fill (0);
    for (int k = 0; k < graph.numSteps; ++k)
    {
        const auto& step = graph.steps[(size_t) k];
        for (int i = step.begin; i < step.end; ++i)
        {
            const auto& r = graph.routes[(size_t) i];
            if (r.poly && r.voiceSlot >= 0)
            {
                polyOps[(size_t) numPolyOps++] = (std::int16_t) i;
                polySlotUsed[(size_t) r.voiceSlot] = 1;
            }
        }
        if (step.polyNode) polyOps[(size_t) numPolyOps++] = (std::int16_t) -(step.node + 1);
    }
}

void Engine::setBaseValues (std::span<const float> values) noexcept
{
    if (values.size() != baseValues.size()) return;
    // The host's values are targets: the continuous parameters glide to them at the control rate
    // (evaluateModulation), so a knob or automation move at a large buffer is not a staircase at the
    // block rate. The first values after prepare / reset, and after snapBaseValues(), are taken at once.
    std::copy (values.begin(), values.end(), targetValues.begin());
    if (baseSnap) { std::copy (values.begin(), values.end(), baseValues.begin()); baseSnap = false; }
    if (! useValues) { mapper.fill (baseValues, params); useValues = true; }
}

void Engine::setTransport (double newBpm, double ppqAtBlockStart, bool isPlaying, int num, int den) noexcept
{
    barBeats = num > 0 && den > 0 ? (double) num * 4.0 / (double) den : 4.0;
    const double nextBpm = newBpm > 1.0 ? newBpm : 120.0;
    if (! (nextBpm == bpm))
    {
        // a tempo change: the free-running pattern clock goes on from where it is (no jump)
        freeBeatOffset = freeBeatsAt ((std::int64_t) sampleCounter);
        freeAnchorSample = sampleCounter;
    }
    bpm = nextBpm;
    ppqBlockStart = ppqAtBlockStart;
    playing = isPlaying;
}

// ============================================================================ clocks, held keys, arpeggiators (D-028)
double Engine::beatAtTick() const noexcept
{
    if (playing) return ppqTick;
    return freeBeatsAt ((std::int64_t) sampleCounter);
}

void Engine::addHeld (int note, float velocity) noexcept
{
    for (int i = 0; i < numHeld; ++i)
        if (held[(size_t) i].note == note) { held[(size_t) i].velocity = velocity; held[(size_t) i].sustained = false; held[(size_t) i].order = ++heldOrder; return; }
    if (numHeld == 0)
    {
        // first key: patterns start here when the host transport is not running
        freeAnchorSample = sampleCounter;
        freeBeatOffset = 0.0;
        for (auto& a : arps) a.restart = true;
        globalTrigger = true; // Global Note Trigger modulators restart at the next control tick
    }
    if (numHeld < (int) held.size()) held[(size_t) numHeld++] = { note, velocity, ++heldOrder, false };
}

void Engine::releaseHeld (int note) noexcept
{
    for (int i = 0; i < numHeld; ++i)
        if (held[(size_t) i].note == note)
        {
            if (sustainPedal) { held[(size_t) i].sustained = true; return; }
            held[(size_t) i] = held[(size_t) --numHeld];
            return;
        }
}

void Engine::triggerArpNote (int layer, int note, float velocity, double stepSeconds) noexcept
{
    note = std::clamp (note, 0, 127);
    velocity = std::clamp (velocity, 0.0f, 1.0f);
    if (! layerSounds (layer, note, velocity, layer)) return; // outside the layer's key / velocity range: no voice is taken
    Voice* v = allocateVoice();
    if (v == nullptr) return;
    v->active = true;
    v->note = note;
    v->velocity = velocity;
    v->held = true;
    v->sustained = false;
    v->stealing = false;
    v->stealGain = 1.0f;
    v->chordFading = false;
    v->chordGain = 1.0f;
    v->age = ++ageCounter;
    v->arpLayer = layer;
    const double gate = std::clamp ((double) params.layers[(size_t) layer].arp.gate, 0.05, 1.0);
    v->arpRemaining = std::max (1, (int) std::lround (std::max (0.005, gate * stepSeconds) * sampleRate));
    initPoly (*v);
    bool any = false;
    for (int l = 0; l < numLayers; ++l)
    {
        startLayer (*v, l);
        any = any || v->layers[(size_t) l].active;
    }
    if (! any) { v->active = false; v->arpLayer = -1; }
}

void Engine::runArpeggiators() noexcept
{
    static constexpr double rateBeats[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    for (int l = 0; l < numLayers; ++l)
    {
        const auto& lp = params.layers[(size_t) l];
        auto& st = arps[(size_t) l];
        if (! lp.enabled || ! lp.arp.enabled || numHeld == 0)
        {
            st.lastStep = -1;
            st.restart = true;
            st.index = 0;
            st.lastStart = -1.0e300;
            continue;
        }
        const double stepBeats = rateBeats[std::clamp (lp.arp.rate, 0, 5)];
        const double pos = beatAtTick() / stepBeats; // negative before bar 1 (count-in, pre-roll): the steps keep running
        auto k = (std::int64_t) std::floor (pos);
        if ((k & 1) != 0 && pos - (double) k < (double) lp.arp.swing) --k; // swing delays every second step
        if (st.restart) { st.restart = false; st.index = 0; st.lastStep = k; }
        else if (lp.arp.rate != st.rate)
        {
            // The rate changed with keys held (M9-Bugfix-1, D-103). The step number is counted in steps of the rate, so
            // the old number says nothing about the new grid: compared as it is, the change itself looked like a new
            // step and played an extra note in the middle of a step. The keys and the place in the pattern stay; the
            // next note is the next step of the new grid (at once only if the change falls on the head of a step).
            // A change in the tick right after a step was played finds the same place at the head of a step of the
            // new grid: that place has been played (M9-Bugfix-2). After a jump back (loop) the old place says nothing.
            const double tickBeats = bpm / 60.0 * (double) controlInterval / sampleRate;
            const bool played = pos * stepBeats >= st.lastStart && (double) k * stepBeats <= st.lastStart + 1.0e-7;
            if (played || (pos - (double) k) * stepBeats > tickBeats) { st.rate = lp.arp.rate; st.lastStep = k; continue; }
        }
        else if (k == st.lastStep) continue;
        st.lastStep = k;
        st.rate = lp.arp.rate;
        st.lastStart = (double) k * stepBeats;

        // notes: ascending, or in the order they were pressed
        int notes[64];
        float vels[64];
        std::uint64_t orders[64];
        const int n = numHeld;
        for (int i = 0; i < n; ++i) { notes[i] = held[(size_t) i].note; vels[i] = held[(size_t) i].velocity; orders[i] = held[(size_t) i].order; }
        const bool asPlayed = lp.arp.mode == 4;
        for (int i = 1; i < n; ++i) // insertion sort (n <= 64)
            for (int j = i; j > 0 && (asPlayed ? orders[j] < orders[j - 1] : notes[j] < notes[j - 1]); --j)
            {
                std::swap (notes[j], notes[j - 1]);
                std::swap (vels[j], vels[j - 1]);
                std::swap (orders[j], orders[j - 1]);
            }
        const double stepSeconds = stepBeats * 60.0 / bpm;
        if (lp.arp.mode == 5) // Chord: all held notes on every step
        {
            for (int i = 0; i < n; ++i) triggerArpNote (l, notes[i], vels[i], stepSeconds);
            continue;
        }
        const int oct = std::clamp (lp.arp.octaves, 1, 4);
        int len = 0;
        for (int o = 0; o < oct; ++o)
            for (int i = 0; i < n && len < (int) arpSequence.size(); ++i) arpSequence[(size_t) len++] = (o << 8) | i; // (octave, note index)
        int pick = 0;
        switch (lp.arp.mode)
        {
            case 1: pick = len - 1 - st.index % len; break;                       // Down
            case 2:                                                                // Up-Down (ends not repeated)
            {
                const int cycle = len > 1 ? 2 * len - 2 : 1;
                const int p = st.index % cycle;
                pick = p < len ? p : cycle - p;
                break;
            }
            case 3: pick = (int) (rng.uniform() * (float) len) % len; break;      // Random (seeded)
            default: pick = st.index % len; break;                                 // Up, As Played
        }
        ++st.index;
        const int entry = arpSequence[(size_t) pick];
        triggerArpNote (l, notes[entry & 0xff] + 12 * (entry >> 8), vels[entry & 0xff], stepSeconds);
    }
}

modn::Clock Engine::modClock() const noexcept
{
    modn::Clock c;
    c.dt = (double) controlInterval / sampleRate;
    c.bpm = bpm;
    c.playing = playing;
    c.songBeats = ppqTick;
    c.freeBeats = beatAtTick();
    c.barBeats = barBeats;
    return c;
}

// Computes the value of one modulation node after the routes into its parameters were applied.
void Engine::updateNode (int node, ModStates& st, float* src, bool* bip, bool gate, double extraPhase, std::uint64_t seedSalt, double triggerBeats) noexcept
{
    const auto descriptors = params::all();
    auto v = [this] (int index) { return modValues[(size_t) index]; };
    const auto clock = modClock();
    const float speed = std::clamp (motionSpeedNow * 0.01f, 0.25f, 4.0f); // Motion Speed (with its modulation): free-running time only
    if (node >= mod::lfo1 && node <= mod::lfo8)
    {
        const int i = node - mod::lfo1;
        const auto& x = lfoIdx[(size_t) i];
        modn::LfoParams p;
        p.rate = v (x.rate) * speed; p.shape = (int) v (x.shape); p.sync = v (x.sync) >= 0.5f; p.division = (int) v (x.division);
        p.phase = v (x.phase) * 0.01f; p.mode = (int) v (x.mode); p.offset = v (x.offset) * 0.01f;
        p.delay = v (x.delay); p.fade = v (x.fade); p.smooth = v (x.smooth) * 0.01f;
        src[node] = modn::lfoTick (st.lfo[(size_t) i], p, clock, extraPhase * (double) v (x.voicePhase) * 0.01, defaultSeed + (std::uint64_t) node + seedSalt);
    }
    else if (node >= mod::mseg1 && node <= mod::mseg8)
    {
        const int i = node - mod::mseg1;
        const auto& x = msegIdx[(size_t) i];
        modn::MsegParams p { (int) v (x.mode), v (x.time) / speed, v (x.sync) >= 0.5f, (int) v (x.division) };
        src[node] = modn::msegTick (st.mseg[(size_t) i], p, modData.msegs[(size_t) i], clock, gate);
    }
    else if (node >= mod::random1 && node <= mod::random4)
    {
        const int i = node - mod::random1;
        const auto& x = randomIdx[(size_t) i];
        modn::RandomParams p;
        p.type = (int) v (x.type); p.rate = v (x.rate) * speed; p.sync = v (x.sync) >= 0.5f; p.division = (int) v (x.division);
        p.smooth = v (x.smooth) * 0.01f; p.seed = (std::uint64_t) v (x.seed) + seedSalt; p.mode = (int) v (x.mode);
        src[node] = modn::randomTick (st.random[(size_t) i], p, clock);
    }
    else if (node >= mod::seq1 && node <= mod::seq4)
    {
        const int i = node - mod::seq1;
        const auto& x = seqIdx[(size_t) i];
        modn::SeqParams p { (int) v (x.rate), (int) v (x.length), v (x.glide) * 0.01f, (int) v (x.mode) };
        const double beats = p.mode == modn::transport ? clock.freeBeats : modBeats;
        (void) triggerBeats;
        src[node] = modn::seqTick (st.seq[(size_t) i], p, modData.seqs[(size_t) i], clock, beats);
    }
    else if (node >= mod::follower1 && node <= mod::follower2)
    {
        const int i = node - mod::follower1;
        const auto& ring = followerRing[(size_t) i];
        float env = 0.0f;
        if (! ring.empty() && sampleCounter >= (std::uint64_t) followerDelay)
            env = ring[(size_t) ((sampleCounter - (std::uint64_t) followerDelay) & (std::uint64_t) followerMask)];
        const float db = 20.0f * std::log10 (std::max (env, 1.0e-6f)) + v (followerIdx[(size_t) i].gain);
        src[node] = std::clamp ((db + 60.0f) / 60.0f, 0.0f, 1.0f); // -60 dBFS .. 0 dBFS -> 0 .. 1
    }
    else if (node >= mod::math1 && node <= mod::math8)
    {
        const int i = node - mod::math1;
        const auto& x = mathIdx[(size_t) i];
        const int a = (int) v (x.inA) - 1, b = (int) v (x.inB) - 1;
        const float va = a >= 0 && a < mod::numSources ? src[a] : 0.0f;
        const float vb = b >= 0 && b < mod::numSources ? src[b] : 0.0f;
        const bool aBip = a >= 0 && a < mod::numSources && bip[a];
        const bool bBip = b >= 0 && b < mod::numSources && bip[b];
        const int op = (int) v (x.op);
        src[node] = modn::mathTick (st.math[(size_t) i], op, va, vb, aBip, v (x.amount) * 0.01f, clock.dt);
        // two-input operations are bipolar if either input is; the others follow input A
        bip[node] = op <= modn::maxOp ? (aBip || bBip) : aBip;
    }
    else if (node >= mod::macroSound1 && node <= mod::macroFx8)
    {
        const int m = node - mod::macroSound1;
        src[node] = toNormalised (descriptors[(size_t) macroIndex[m]], modValues[(size_t) macroIndex[m]]);
    }
    else if (node >= mod::xy1x && node <= mod::xy2y)
    {
        const int a = node - mod::xy1x;
        src[node] = toNormalised (descriptors[(size_t) xyIndex[a]], modValues[(size_t) xyIndex[a]]);
    }
}

void Engine::refreshPolyBase() noexcept
{
    const auto descriptors = params::all();
    const auto& values = useValues ? modValues : baseValues;
    for (int slot = 0; slot < mod::numVoiceParams; ++slot)
        if (polySlotUsed[(size_t) slot])
        {
            const int index = mod::voiceSlotRegistryIndex (slot);
            polyBaseNorm[(size_t) slot] = toNormalised (descriptors[(size_t) index], values[(size_t) index]);
        }
}

void Engine::initPoly (Voice& v) noexcept
{
    auto& p = v.poly;
    p.st = ModStates {};
    for (auto& l : p.st.lfo) l.trigger (true); // a new note: Delay / Fade In of a Poly LFO start here (D-043)
    p.serial = ++voiceSerial;
    p.noteRandom = 0.5f + 0.5f * modn::hashBipolar (defaultSeed ^ 0xA5A5ULL, (std::int64_t) p.serial);
    p.startBeats = modBeats;
    for (auto& s : p.st.seq) s.trigger (p.startBeats);
    p.offset.fill (0.0f);
    p.smooth.fill (0.0f);
    v.layerPoly.fill (false);
    for (auto& lv : v.layers)
    {
        lv.poly = false;
        lv.polyInit = false;
        lv.pGain = 1.0f; // nothing of the note that used this voice before
        lv.pPan = 0.0f;
        lv.pGainStep = lv.pPanStep = 0.0f;
    }
    if (graph.numPolyRoutes > 0)
    {
        if (! polyBaseReady) refreshPolyBase();
        evaluatePoly (v);
    }
}

// Per-voice pass: Poly nodes and Poly routes in the graph's topological order; the offsets land on
// the voice's copy of its layers' values (SPEC §9.1: Global -> Poly and Poly -> Poly).
void Engine::evaluatePoly (Voice& v) noexcept
{
    auto& p = v.poly;
    std::copy (std::begin (sourceValue), std::end (sourceValue), std::begin (p.src));
    std::copy (std::begin (srcBipolar), std::end (srcBipolar), std::begin (p.bip));
    p.src[mod::velocity] = v.velocity;
    p.src[mod::key] = std::clamp ((float) (v.note - 60) / 60.0f, -1.0f, 1.0f);
    p.src[mod::noteRandom] = p.noteRandom;
    for (int l = 0; l < numLayers; ++l)
    {
        p.src[mod::ampEnvA + l] = v.layers[(size_t) l].amp.getLevel();
        p.src[mod::filterEnvA + l] = v.layers[(size_t) l].fenv.getLevel();
    }
    p.offset.fill (0.0f);
    const bool gate = v.held || v.sustained;
    const double spread = modn::frac ((double) p.serial * 0.6180339887498949);
    for (int o = 0; o < numPolyOps; ++o)
    {
        const int op = polyOps[(size_t) o];
        if (op < 0)
        {
            updateNode (-op - 1, p.st, p.src, p.bip, gate, spread, p.serial * 0x9E3779B9ULL, p.startBeats);
            continue;
        }
        const auto& r = graph.routes[(size_t) op];
        float x = p.src[r.source];
        const bool native = p.bip[r.source];
        if (r.bipolar && ! native) x = x * 2.0f - 1.0f;
        else if (! r.bipolar && native) x = (x + 1.0f) * 0.5f;
        if (r.curve != mod::linear) x = mod::applyCurve (r.curve, x);
        float via = 1.0f;
        if (r.via != 0xff) via = p.bip[r.via] ? (p.src[r.via] + 1.0f) * 0.5f : p.src[r.via];
        float add = r.amount * x * via;
        if (r.smoothing > 0.0f)
        {
            auto& sm = p.smooth[(size_t) op];
            sm += (add - sm) * r.smoothing;
            add = sm;
        }
        p.offset[(size_t) r.voiceSlot] += add;
    }
    // the voice's layer values: base (+ Global modulation) + this voice's offsets, normalised domain
    const auto descriptors = params::all();
    for (int l = 0; l < numLayers; ++l)
    {
        bool any = false;
        for (int k = 0; k < mod::voiceParamsPerLayer; ++k) any = any || std::abs (p.offset[(size_t) (l * mod::voiceParamsPerLayer + k)]) > 1.0e-7f;
        v.layerPoly[(size_t) l] = any;
        if (! any) continue;
        auto& lp = v.vp[(size_t) l];
        lp = params.layers[(size_t) l];
        for (int k = 0; k < mod::voiceParamsPerLayer; ++k)
        {
            const float off = p.offset[(size_t) (l * mod::voiceParamsPerLayer + k)];
            if (std::abs (off) <= 1.0e-7f) continue;
            const int slot = l * mod::voiceParamsPerLayer + k;
            const int index = mod::voiceSlotRegistryIndex (slot);
            const auto& d = descriptors[(size_t) index];
            const float x = fromNormalised (d, std::clamp (polyBaseNorm[(size_t) slot] + off, 0.0f, 1.0f));
            switch (k)
            {
                case 0: lp.levelDb = x; break;
                case 1: lp.pan = x * 0.01f; break;
                case 2: lp.fineCents = x; break;
                case 3: lp.cutoffHz = x; break;
                case 4: lp.resonance = x * 0.01f; break;
                case 5: lp.drive = x * 0.01f; break;
                case 6: lp.va.pulseWidth[0] = x * 0.01f; break;
                case 7: lp.va.pulseWidth[1] = x * 0.01f; break;
                case 8: lp.va.mix = x * 0.01f; break;
                case 9: lp.fm.feedback = x * 0.01f; break;
                case 10: case 11: case 12: case 13: lp.fm.ops[(size_t) (k - 10)].index = x; break;
                case 14: case 15: case 16: case 17: lp.fm.ops[(size_t) (k - 14)].level = x * 0.01f; break;
                case 18: lp.wt.position = x * 0.01f; break;
                case 19: lp.noise.color = x * 0.01f; break;
                default: break;
            }
        }
    }
}

void Engine::evaluateModulation() noexcept
{
    for (size_t i = 0; i < baseValues.size(); ++i) // glide (continuous) or follow (discrete) the host's values
    {
        const float c = baseCoef[i];
        if (c >= 1.0f) { baseValues[i] = targetValues[i]; continue; }
        const float d = targetValues[i] - baseValues[i];
        baseValues[i] = std::abs (d) < baseEpsilon[i] ? targetValues[i] : baseValues[i] + d * c;
    }
    std::copy (baseValues.begin(), baseValues.end(), modValues.begin());
    // Global Note Trigger / One Shot modulators restart on the first key after silence; every LFO's
    // delay / fade-in counts from there (SPEC §9)
    if (! motionSpeedReady) { motionSpeedNow = baseValues[(size_t) speedIdx]; motionSpeedReady = true; } // first tick after a reset: the base value
    if (globalTrigger)
    {
        globalTrigger = false;
        for (int i = 0; i < mod::numLfos; ++i)
        {
            const int mode = (int) baseValues[(size_t) lfoIdx[(size_t) i].mode];
            globalStates.lfo[(size_t) i].trigger (mode == modn::noteTrigger || mode == modn::oneShot);
        }
        for (int i = 0; i < mod::numMsegs; ++i) // Free runs on from the reset (D-043), as the LFOs do
            if ((int) baseValues[(size_t) msegIdx[(size_t) i].mode] != modn::freeRun) globalStates.mseg[(size_t) i].trigger();
        for (int i = 0; i < mod::numRandoms; ++i)
            if ((int) baseValues[(size_t) randomIdx[(size_t) i].mode] == modn::noteTrigger) globalStates.random[(size_t) i].trigger();
        for (int i = 0; i < mod::numSeqs; ++i)
            if ((int) baseValues[(size_t) seqIdx[(size_t) i].mode] != modn::freeRun) globalStates.seq[(size_t) i].trigger (modBeats);
    }
    const auto descriptors = params::all();
    auto contribution = [this] (const mod::CompiledRoute& r) {
        float x = sourceValue[r.source];
        const bool native = srcBipolar[r.source];
        if (r.bipolar && ! native) x = x * 2.0f - 1.0f;
        else if (! r.bipolar && native) x = (x + 1.0f) * 0.5f;
        if (r.curve != mod::linear) x = mod::applyCurve (r.curve, x);
        float via = 1.0f;
        if (r.via != 0xff) via = srcBipolar[r.via] ? (sourceValue[r.via] + 1.0f) * 0.5f : sourceValue[r.via];
        return r.amount * x * via;
    };
    if (graph.numSteps == 0)
    {
        for (int node = 0; node < mod::numSources; ++node) updateNode (node, globalStates, sourceValue, srcBipolar, numHeld > 0, 0.0, 0, 0.0);
    }
    for (int k = 0; k < graph.numSteps; ++k)
    {
        const auto& step = graph.steps[(size_t) k];
        for (int i = step.begin; i < step.end; ++i)
        {
            const auto& r = graph.routes[(size_t) i];
            if (r.poly) continue; // per voice (Phase 4B-3)
            const auto& d = descriptors[r.destination];
            if (! touched[r.destination])
            {
                normScratch[r.destination] = toNormalised (d, baseValues[r.destination]);
                touched[r.destination] = 1;
            }
            float add = contribution (r);
            if (r.smoothing > 0.0f)
            {
                auto& sm = routeSmooth[(size_t) i];
                if (routeSmoothPrime) sm = add;
                else sm += (add - sm) * r.smoothing;
                add = sm;
            }
            normScratch[r.destination] += add;
        }
        for (int i = step.begin; i < step.end; ++i)
        {
            const auto dest = graph.routes[(size_t) i].destination;
            if (touched[dest]) modValues[dest] = fromNormalised (descriptors[dest], std::clamp (normScratch[dest], 0.0f, 1.0f));
        }
        // a Poly node is also evaluated once globally (its Global value is what the UI shows)
        if (step.node >= 0) updateNode (step.node, globalStates, sourceValue, srcBipolar, numHeld > 0, 0.0, 0, 0.0);
    }
    for (int i = 0; i < graph.numRoutes; ++i) touched[graph.routes[(size_t) i].destination] = 0;
    routeSmoothPrime = false;
    // Motion Speed belongs to no node, so its routes are applied in the last step, after the modulators
    // ran: they read the modulated value of the previous tick (16 samples late)
    motionSpeedNow = modValues[(size_t) speedIdx];
    modSeconds += (double) controlInterval / sampleRate;
    modBeats += (double) controlInterval / sampleRate * bpm / 60.0; // accumulated: a tempo change does not move the position
}

void Engine::prepare (double newSampleRate, int maxBlockSize)
{
    sampleRate = newSampleRate > 0.0 ? newSampleRate : 48000.0;
    osFactor = sampleRate <= 50000.0 ? 2 : 1; // SPEC §4: alias suppression; >= 88.2 kHz runs 1x
    osRate = sampleRate * osFactor;
    {
        // VA drift was tuned at 48 kHz (3000 control ticks a second): the same speed at every rate
        const double ratio = 48000.0 / sampleRate;
        const bool reference = std::abs (ratio - 1.0) < 1.0e-9;
        driftChance = reference ? 0.02f : (float) std::min (1.0, 0.02 * ratio);
        driftCoef = reference ? 0.01f : (float) (1.0 - std::pow (0.99, ratio));
    }
    maxBlock = std::max (1, maxBlockSize);
    {
        // glide of the continuous parameters: time constant = a quarter of the registry's smoothing time
        // (20 ms -> 5 ms, settled in about 20 ms), per control tick
        const auto descriptors = params::all();
        for (size_t i = 0; i < descriptors.size(); ++i)
        {
            const auto& d = descriptors[i];
            const bool glide = d.kind == ParamKind::continuous && d.smoothingMs > 0.0f;
            const double tau = 0.25 * (double) d.smoothingMs * 0.001;
            baseCoef[i] = glide ? (float) (1.0 - std::exp (-(double) controlInterval / (sampleRate * tau))) : 1.0f;
            baseEpsilon[i] = (d.maxValue - d.minValue) * 1.0e-5f;
        }
    }
    (void) sineTable();
    (void) WavetableBank::get(); // generated once here, never on the audio thread
    for (int l = 0; l < numLayers; ++l)
    {
        layerL[l].assign ((size_t) maxBlock, 0.0f);
        layerR[l].assign ((size_t) maxBlock, 0.0f);
    }
    for (auto* b : { &sendL, &sendR, &sendBL, &sendBR, &layerSendL, &layerSendR }) b->assign ((size_t) maxBlock, 0.0f);
    fxRack.prepare (sampleRate, maxBlock);
    // envelope followers read one fixed delay back (>= the largest block): block-size independent
    followerDelay = std::max (1024, maxBlock);
    int ringSize = 1;
    while (ringSize < followerDelay + maxBlock + 32) ringSize <<= 1;
    followerMask = ringSize - 1;
    for (auto& r : followerRing) r.assign ((size_t) ringSize, 0.0f);
    // latency compensation of parallel paths. Since D-076 no effect has a latency, so every compensation
    // delay is 0 samples (the structure stays: it costs nothing at 0, and Tests/ZeroLatencyTests.cpp checks
    // that no effect reports one)
    const int compCapacity = (int) (0.25 * sampleRate) + 1;
    for (auto& c : layerComp) c.prepare (compCapacity);
    dryComp.prepare (compCapacity);
    for (auto& c : returnComp) c.prepare (compCapacity);
    for (auto& ls : layerSpace) ls.prepare (sampleRate);
    globalSpace.prepare (sampleRate);
    reset();
}

void Engine::reset() noexcept
{
    for (auto& v : voices)
    {
        v.active = false;
        for (auto& lv : v.layers)
        {
            lv.active = false;
            lv.amp.reset();
            lv.fenv.reset();
            for (auto& e : lv.opEnv) e.reset();
            lv.filter.reset();
        }
    }
    for (auto& lc : control) lc = LayerControl {};
    for (auto& layer : decimators)
        for (auto& d : layer) d.reset();
    fxRack.reset();
    for (auto& c : layerComp) c.reset();
    dryComp.reset();
    for (auto& c : returnComp) c.reset();
    for (auto& row : sendNow) for (auto& x : row) x = -1.0f;
    returnNow[0] = returnNow[1] = -1.0f;
    for (auto& ls : layerSpace) ls.reset();
    globalSpace.reset();
    hallScaleNow = -1.0f;
    sampleCounter = 0;
    ageCounter = 0;
    bend = bendTarget = 0.0f;
    sustainPedal = false;
    rng.seed (defaultSeed);
    globalStates = ModStates {};
    motionSpeedReady = false;
    baseSnap = true;
    std::copy (targetValues.begin(), targetValues.end(), baseValues.begin());
    voiceSerial = 0;
    for (auto& r : followerRing) std::fill (r.begin(), r.end(), 0.0f);
    followerEnv = {};
    for (int sIdx = 0; sIdx < mod::numSources; ++sIdx) srcBipolar[sIdx] = mod::isBipolarSource (sIdx);
    for (auto& x : routeSmooth) x = 0.0f;
    globalTrigger = false;
    modSeconds = 0.0;
    numHeld = 0;
    heldOrder = 0;
    chordOpen = false;
    for (auto& a : arps) a = ArpState {};
    for (auto& g : gates) g = GateState {};
    freeAnchorSample = 0;
    freeBeatOffset = 0.0;
    modBeats = 0.0;
    for (auto& v : sourceValue) v = 0.0f;
}

int Engine::activeVoiceCount() const noexcept
{
    int n = 0;
    for (const auto& v : voices) n += v.active && ! v.stealing ? 1 : 0;
    return n;
}

void Engine::publishModMeters (std::atomic<float>* effective, std::atomic<int>& voiceNote) const noexcept
{
    const Voice* shown = nullptr; // the newest sounding voice (R6's representative), only when a route runs per voice
    if (graph.numPolyRoutes > 0)
        for (const auto& v : voices)
            if (v.active && ! v.stealing && (shown == nullptr || v.poly.serial > shown->poly.serial)) shown = &v;
    voiceNote.store (shown != nullptr ? shown->note : -1, std::memory_order_relaxed);
    if (effective == nullptr) return;
    const auto descriptors = params::all();
    const auto& values = useValues ? modValues : baseValues;
    for (int i = 0; i < graph.numRoutes; ++i)
    {
        const auto& r = graph.routes[(size_t) i];
        const auto d = (size_t) r.destination;
        if (d >= values.size()) continue;
        float norm = toNormalised (descriptors[d], values[d]);
        if (shown != nullptr && r.voiceSlot >= 0 && polySlotUsed[(size_t) r.voiceSlot] != 0)
            norm = std::clamp (polyBaseNorm[(size_t) r.voiceSlot] + shown->poly.offset[(size_t) r.voiceSlot], 0.0f, 1.0f);
        effective[d].store (norm, std::memory_order_relaxed);
    }
}

double Engine::noteToHz (double semitones) const noexcept { return 440.0 * std::exp2 ((semitones - 69.0) / 12.0); }

// ============================================================================ events
void Engine::handleEvent (const MidiEvent& e) noexcept
{
    switch (e.type)
    {
        case MidiEvent::Type::noteOn:
            if (e.value > 0.0f) { addHeld (e.note, e.value); chordNote (e.note); noteOn (e.note, e.value); }
            else { releaseHeld (e.note); noteOff (e.note); }
            break;
        case MidiEvent::Type::noteOff: releaseHeld (e.note); noteOff (e.note); break;
        case MidiEvent::Type::sustain:
            sustainPedal = e.value >= 0.5f;
            if (! sustainPedal)
                for (int i = numHeld - 1; i >= 0; --i)
                    if (held[(size_t) i].sustained) held[(size_t) i] = held[(size_t) --numHeld];
            if (! sustainPedal)
                for (auto& v : voices)
                    if (v.active && v.sustained && ! v.held) { v.sustained = false; releaseVoice (v); }
            break;
        case MidiEvent::Type::pitchBend: bendTarget = std::clamp (e.value, -1.0f, 1.0f); break;
        case MidiEvent::Type::modWheel: sourceValue[mod::modWheel] = std::clamp (e.value, 0.0f, 1.0f); break;
        case MidiEvent::Type::aftertouch: sourceValue[mod::aftertouch] = std::clamp (e.value, 0.0f, 1.0f); break;
        case MidiEvent::Type::allNotesOff:
            numHeld = 0;
            for (auto& v : voices)
                if (v.active) { v.held = false; v.sustained = false; releaseVoice (v); }
            break;
        case MidiEvent::Type::allSoundOff:
            numHeld = 0;
            for (auto& v : voices)
                if (v.active && ! v.stealing)
                {
                    v.stealing = true; // fade out over a few ms instead of a click
                    v.stealGain = 1.0f;
                    v.stealStep = (float) (1.0 / (0.005 * osRate));
                }
            break;
    }
}

void Engine::releaseVoice (Voice& v) noexcept
{
    for (auto& lv : v.layers)
    {
        lv.amp.noteOff();
        lv.fenv.noteOff();
        for (auto& e : lv.opEnv) e.noteOff();
    }
}

void Engine::noteOff (int note) noexcept
{
    for (auto& v : voices)
        if (v.active && v.held && v.note == note && ! v.stealing && v.arpLayer < 0)
        {
            v.held = false;
            if (sustainPedal) v.sustained = true;
            else releaseVoice (v);
        }
}

Engine::Voice* Engine::allocateVoice() noexcept
{
    // Respect the polyphony setting: steal when the number of sounding voices reaches it.
    int sounding = 0;
    for (const auto& v : voices) sounding += v.active && ! v.stealing ? 1 : 0;
    // (a loop: after Voices was lowered more than one voice has to go)
    for (const int limit = std::clamp (params.polyphony, 1, maxPolyphony); sounding >= limit; --sounding)
    {
        // SPEC §4: prefer releasing, quiet voices; otherwise the oldest.
        Voice* victim = nullptr;
        double best = 1.0e9;
        for (auto& v : voices)
        {
            if (! v.active || v.stealing) continue;
            float level = 0.0f;
            for (const auto& lv : v.layers) level = std::max (level, lv.active ? lv.amp.getLevel() : 0.0f);
            const bool releasing = ! v.held && ! v.sustained;
            // among voices about as loud the oldest goes: the newer the note, the higher its score (0..0.01);
            // in double, and from the age difference, so the term neither vanishes nor wraps
            const double recency = 1.0 / (1.0 + (double) (ageCounter - v.age));
            const double score = (releasing ? 0.0 : 10.0) + (double) level + 0.01 * recency;
            if (score < best) { best = score; victim = &v; }
        }
        if (victim != nullptr)
        {
            victim->stealing = true;
            victim->stealGain = 1.0f;
            victim->stealStep = (float) (1.0 / (0.005 * osRate)); // 5 ms fade (click suppression)
        }
        else break;
    }
    for (auto& v : voices)
        if (! v.active) return &v;
    // All physical slots busy (only fading voices left): take the quietest fading one.
    Voice* quietest = nullptr;
    for (auto& v : voices)
        if (v.stealing && (quietest == nullptr || v.stealGain < quietest->stealGain)) quietest = &v;
    return quietest;
}

void Engine::chordNote (int note) noexcept
{
    if (! params.chordSmooth) return;
    if (! chordOpen)
    {
        chordOpen = true;
        chordEnd = sampleCounter + (std::uint64_t) std::lround (0.03 * sampleRate);
        chordPitch.fill (false);
    }
    chordPitch[(size_t) (((note % 12) + 12) % 12)] = true;
}

void Engine::closeChord() noexcept
{
    chordOpen = false;
    const double seconds = std::clamp ((double) params.chordSmoothMs, 30.0, 2000.0) * 0.001;
    const float coef = (float) std::exp (std::log (1.0e-3) / (seconds * osRate)); // -60 dB over the time
    for (auto& v : voices)
    {
        // only released notes: held keys, the sustain pedal and arpeggiator notes are left alone
        if (! v.active || v.held || v.sustained || v.stealing || v.arpLayer >= 0) continue;
        if (chordPitch[(size_t) (((v.note % 12) + 12) % 12)]) continue; // a common tone keeps its release
        if (v.chordFading) { v.chordCoef = std::min (v.chordCoef, coef); continue; }
        v.chordFading = true;
        v.chordGain = 1.0f;
        v.chordCoef = coef;
    }
}

void Engine::noteOn (int note, float velocity) noexcept
{
    // Same-note retrigger: the previous voice of this note releases naturally (no hard cut).
    for (auto& v : voices)
        if (v.active && ! v.stealing && v.note == note && (v.held || v.sustained) && v.arpLayer < 0)
        {
            v.held = false;
            v.sustained = false;
            releaseVoice (v);
        }

    // a note no layer plays (outside every key / velocity range, or all layers arpeggiated) takes no
    // voice: it must not steal a sounding one
    bool sounds = false;
    for (int l = 0; l < numLayers; ++l) sounds = sounds || layerSounds (l, note, std::clamp (velocity, 0.0f, 1.0f), -1);
    if (! sounds) return;
    Voice* v = allocateVoice();
    if (v == nullptr) return;
    v->active = true;
    v->note = note;
    v->velocity = std::clamp (velocity, 0.0f, 1.0f);
    v->held = true;
    v->sustained = false;
    v->stealing = false;
    v->stealGain = 1.0f;
    v->chordFading = false;
    v->chordGain = 1.0f;
    v->age = ++ageCounter;
    v->arpLayer = -1;
    initPoly (*v);
    bool any = false;
    for (int l = 0; l < numLayers; ++l)
    {
        startLayer (*v, l);
        any = any || v->layers[(size_t) l].active;
    }
    if (! any) v->active = false; // no layer covers this key / velocity (or all layers are arpeggiated)
}

bool Engine::layerSounds (int l, int note, float velocity, int arpLayer) const noexcept
{
    const auto& lp = params.layers[(size_t) l];
    const int vel127 = std::max (1, (int) std::lround (velocity * 127.0f));
    if (! (lp.enabled && note >= lp.keyLow && note <= lp.keyHigh && vel127 >= lp.velLow && vel127 <= lp.velHigh)) return false;
    // arpeggiated layers sound only through their arpeggiator voices (D-028)
    return arpLayer >= 0 ? arpLayer == l : ! lp.arp.enabled;
}

void Engine::startLayer (Voice& v, int l) noexcept
{
    auto& lv = v.layers[(size_t) l];
    const auto& lp = params.layers[(size_t) l];
    lv.active = layerSounds (l, v.note, v.velocity, v.arpLayer);
    if (! lv.active) return;

    lv.engine = lp.engine;
    switch (lp.engine)
    {
        case EngineType::va: lv.unison = lp.va.unison; break;
        case EngineType::fm: lv.unison = lp.fm.unison; break;
        case EngineType::wavetable: lv.unison = lp.wt.unison; break;
        case EngineType::additive: lv.unison = std::min (lp.add.unison, maxAdditiveUnison); break;
        case EngineType::noise: lv.unison = 1; break;
    }
    lv.velGain = std::pow (std::max (v.velocity, 1.0e-3f), lp.velocitySens * 2.0f);
    lv.amp.reset();
    lv.fenv.reset();
    lv.amp.noteOn();
    lv.fenv.noteOn();
    for (auto& e : lv.opEnv) { e.reset(); e.noteOn(); }
    lv.filter.reset();
    for (int u = 0; u < maxUnison; ++u)
    {
        auto& s = lv.uni[(size_t) u];
        // Single voices start at phase 0 (consistent attack); unison voices at seeded random phases.
        for (auto& ph : s.phase) ph = lv.unison > 1 ? (double) rng.uniform() : 0.0;
        s.fb1 = s.fb2 = 0.0f;
        s.drift = rng.bipolar() * 0.5f;
        s.driftTarget = rng.bipolar();
    }
    if (lv.engine == EngineType::noise)
    {
        auto& nz = lv.noise;
        nz = NoiseState {};
        nz.rng.seed (((std::uint64_t) rng.next() << 32) | rng.next());
        nz.variation = nz.variationTarget = 1.0f;
    }
    if (lv.engine == EngineType::additive)
        for (int u = 0; u < maxAdditiveUnison; ++u)
            for (int h = 0; h < maxPartials; ++h)
                lv.add.phase[u][h] = lv.unison > 1 ? (double) rng.uniform() : 0.0;
    if (! control[(size_t) l].initialised)
    {
        suppressArp = true; // controlTick() here only initialises the layer controls
        controlTick();
        suppressArp = false;
    }
    updateVoiceLayer (v, l, true);
}

// ============================================================================ control rate
void Engine::controlTick() noexcept
{
    snapRefill = false; // from here on `params` are this tick's values
    if (useValues)
    {
        ppqTick = ppqBlockStart + (double) samplesIntoBlock / sampleRate * bpm / 60.0;
        evaluateModulation();
        mapper.fill (modValues, params);
        if (graph.numPolyRoutes > 0) { refreshPolyBase(); polyBaseReady = true; }
        if (graph.numPolyRoutes > 0)
            for (auto& v : voices)
                if (v.active) evaluatePoly (v);
                else v.layerPoly.fill (false);
        else
            for (auto& v : voices) v.layerPoly.fill (false);
    }
    else
        ppqTick = ppqBlockStart + (double) samplesIntoBlock / sampleRate * bpm / 60.0;
    if (! suppressArp) runArpeggiators();
    bend += (bendTarget - bend) * 0.35f; // ~1 ms smoothing at 16-sample ticks
    const int lenOs = controlInterval * osFactor;
    for (int l = 0; l < numLayers; ++l)
    {
        auto& lc = control[(size_t) l];
        const auto& lp = params.layers[(size_t) l];
        lc.amp = AdsrCoefficients::make (toAdsr (lp.amp), osRate);
        lc.fenv = AdsrCoefficients::make (toAdsr (lp.filterEnv), osRate);
        for (int k = 0; k < numFmOps; ++k)
        {
            lc.op[(size_t) k] = AdsrCoefficients::make (toAdsr (lp.fm.ops[(size_t) k].env), osRate);
            const float idxTarget = std::clamp (lp.fm.ops[(size_t) k].index, 0.0f, 8.0f);
            const float lvlTarget = std::clamp (lp.fm.ops[(size_t) k].level, 0.0f, 1.0f);
            if (! lc.initialised) { lc.index[k] = idxTarget; lc.level[k] = lvlTarget; }
            lc.indexStep[k] = (idxTarget - lc.index[k]) / (float) lenOs;
            lc.levelStep[k] = (lvlTarget - lc.level[k]) / (float) lenOs;
        }
        // additive spectrum (SPEC §4: tilt, odd/even, inharmonicity, octave mix)
        {
            const auto& ad = lp.add;
            const double b = (double) ad.inharmonicity * 0.0004; // stiff-string stretch
            float sumSq = 0.0f;
            for (int h = 1; h <= maxPartials; ++h)
            {
                float a = 0.0f;
                if (h <= ad.partials)
                {
                    a = std::pow (10.0f, ad.tiltDbPerOct * std::log2 ((float) h) / 20.0f);
                    const bool even = h % 2 == 0;
                    if (even) a *= 1.0f + std::min (0.0f, ad.oddEven);
                    else if (h > 1) a *= 1.0f - std::max (0.0f, ad.oddEven) * 0.6f;
                    const bool octave = (h & (h - 1)) == 0;
                    a *= octave ? 1.0f + 2.0f * ad.octaveMix : 1.0f - 0.7f * ad.octaveMix;
                }
                lc.partialAmp[h - 1] = a;
                lc.partialRatio[h - 1] = (double) h * std::sqrt (1.0 + b * (double) h * (double) h);
                sumSq += a * a;
            }
            const float norm = sumSq > 0.0f ? 0.8f / std::sqrt (sumSq) : 0.0f;
            for (auto& a : lc.partialAmp) a *= norm;
        }
        {
            const float posTarget = std::clamp (lp.wt.position, 0.0f, 1.0f);
            if (! lc.initialised) lc.wtPos = posTarget;
            lc.wtPosStep = (posTarget - lc.wtPos) / (float) lenOs;
        }
        const auto mode = (FilterMode) std::clamp (lp.filterType, 0, 6);
        lc.filter = FilterSettings::make (FilterCharacter::clean, mode, lp.resonance, lp.drive);
        lc.initialised = true;
    }
    for (auto& v : voices)
        if (v.active)
            for (int l = 0; l < numLayers; ++l)
                if (v.layers[(size_t) l].active) updateVoiceLayer (v, l, false);
}

namespace
{
// Stereo position of unison voice u of n, -1..1: the golden-angle positions the sounds were tuned with,
// shifted so that their mean is the centre. (Unshifted, 2 voices sat at +0.64 / +0.04: the layer leaned
// about 2 dB to the right; 4 and 7 voices leaned too.) The spacing between the voices is unchanged.
inline float unisonPan (int u, int n) noexcept
{
    if (n <= 1) return 0.0f;
    float mean = 0.0f;
    for (int k = 0; k < n; ++k) mean += std::sin ((float) k * 2.39996f + 0.7f);
    mean /= (float) n;
    return std::clamp (std::sin ((float) u * 2.39996f + 0.7f) - mean, -1.0f, 1.0f);
}
} // namespace

void Engine::updateVoiceLayer (Voice& v, int l, bool firstUpdate) noexcept
{
    auto& lv = v.layers[(size_t) l];
    const auto& lp = layerValuesFor (v, l);   // with this voice's Poly offsets (Phase 4B-3)
    const auto& lc = control[(size_t) l];
    const int lenOs = controlInterval * osFactor;
    const double baseSemis = (double) v.note + (double) lp.transpose + (double) lp.fineCents * 0.01 + (double) (bend * params.bendRange);
    const double nyquistInc = 0.45; // cycles per OS sample

    const int n = std::max (1, lv.unison);
    if (lv.engine == EngineType::va)
    {
        const auto& va = lp.va;
        for (int u = 0; u < n; ++u)
        {
            auto& s = lv.uni[(size_t) u];
            // drift: smooth random walk, up to +-10 cents (SPEC §4 VA drift)
            if (rng.uniform() < driftChance) s.driftTarget = rng.bipolar();
            s.drift += (s.driftTarget - s.drift) * driftCoef;
            const double spreadPos = n > 1 ? (double) u / (double) (n - 1) - 0.5 : 0.0; // -0.5..0.5
            const double cents = spreadPos * (double) va.detuneCents + (double) (s.drift * va.drift * 10.0f);
            const double semis1 = baseSemis + cents * 0.01;
            const double semis2 = semis1 + (double) va.osc2Semitones + (double) va.osc2Cents * 0.01;
            s.inc[0] = std::min (noteToHz (semis1) / osRate, nyquistInc);
            s.inc[1] = std::min (noteToHz (semis2) / osRate, nyquistInc);
            const float pan = va.spread * unisonPan (u, n);
            const float angle = (pan + 1.0f) * 0.78539816f;
            const float norm = sqrt2 / std::sqrt ((float) n);
            s.gainL = std::cos (angle) * norm;
            s.gainR = std::sin (angle) * norm;
        }
    }
    else if (lv.engine == EngineType::fm)
    {
        const auto& fm = lp.fm;
        for (int u = 0; u < n; ++u)
        {
            auto& s = lv.uni[(size_t) u];
            const double spreadPos = n > 1 ? (double) u / (double) (n - 1) - 0.5 : 0.0;
            const double semis = baseSemis + spreadPos * (double) fm.detuneCents * 0.01;
            const double hz = noteToHz (semis);
            for (int k = 0; k < numFmOps; ++k)
            {
                const auto& op = fm.ops[(size_t) k];
                s.inc[k] = std::min (hz * (double) op.ratio * std::exp2 ((double) op.detuneCents / 1200.0) / osRate, nyquistInc);
            }
            const float pan = fm.spread * unisonPan (u, n);
            const float angle = (pan + 1.0f) * 0.78539816f;
            const float norm = sqrt2 / std::sqrt ((float) n);
            s.gainL = std::cos (angle) * norm;
            s.gainR = std::sin (angle) * norm;
        }
    }
    else if (lv.engine == EngineType::wavetable)
    {
        const auto& wt = lp.wt;
        double maxHz = 1.0;
        for (int u = 0; u < n; ++u)
        {
            auto& s = lv.uni[(size_t) u];
            const double spreadPos = n > 1 ? (double) u / (double) (n - 1) - 0.5 : 0.0;
            const double hz = noteToHz (baseSemis + spreadPos * (double) wt.detuneCents * 0.01);
            maxHz = std::max (maxHz, hz);
            s.inc[0] = std::min (hz / osRate, nyquistInc);
            const float pan = wt.spread * unisonPan (u, n);
            const float angle = (pan + 1.0f) * 0.78539816f;
            const float norm = sqrt2 / std::sqrt ((float) n);
            s.gainL = std::cos (angle) * norm;
            s.gainR = std::sin (angle) * norm;
        }
        // Warping raises the highest harmonic by up to ~2x: choose a lower mip level to keep it in band.
        const double warpFactor = wt.warp == 0 ? 1.0 : 1.0 + (double) wt.warpAmount * (wt.warp == 1 ? 0.4 : 1.0);
        lv.wtLevel = WavetableBank::levelFor (0.45 * sampleRate / (maxHz * warpFactor));
    }
    else if (lv.engine == EngineType::additive)
    {
        const auto& ad = lp.add;
        for (int u = 0; u < n; ++u)
        {
            auto& s = lv.uni[(size_t) u];
            const double spreadPos = n > 1 ? (double) u / (double) (n - 1) - 0.5 : 0.0;
            const double hz = noteToHz (baseSemis + spreadPos * (double) ad.detuneCents * 0.01);
            int count = 0;
            for (int h = 0; h < maxPartials; ++h)
            {
                const double f = hz * lc.partialRatio[h];
                if (f >= 0.45 * sampleRate || lc.partialAmp[h] <= 0.0f) { lv.add.inc[u][h] = 0.0; continue; } // SPEC §4: drop partials above Nyquist
                lv.add.inc[u][h] = f / osRate;
                count = h + 1;
            }
            lv.add.count[u] = count;
            const float pan = ad.spread * unisonPan (u, n);
            const float angle = (pan + 1.0f) * 0.78539816f;
            const float norm = sqrt2 / std::sqrt ((float) n);
            s.gainL = std::cos (angle) * norm;
            s.gainR = std::sin (angle) * norm;
        }
    }
    else // noise
    {
        auto& nz = lv.noise;
        const double hz = noteToHz (baseSemis);
        nz.bpG = filter::cutoffToG (hz, osRate);
        // slow random amplitude movement (SPEC §4 Noise)
        const float ticksPerSecond = (float) (sampleRate / controlInterval);
        if (rng.uniform() < lp.noise.variationRate / ticksPerSecond)
            nz.variationTarget = 1.0f - lp.noise.variation * 0.8f * rng.uniform();
        const float k = 1.0f - std::exp (-lp.noise.variationRate * 2.0f / ticksPerSecond);
        nz.variation += (nz.variationTarget - nz.variation) * k;
    }

    // Filter: cutoff with key tracking (C4 reference) and envelope; coefficient ramp over the tick.
    float envNow = lv.fenv.getLevel();
    if (! firstUpdate)
    {
        // advance the filter envelope across the coming interval (its value at the end drives the ramp)
        for (int i = 0; i < lenOs; ++i) envNow = lv.fenv.next (lc.fenv);
    }
    const double octaves = (double) lp.envOct * (double) envNow + (double) lp.keytrack * ((double) v.note - 60.0) / 12.0;
    const double cutoff = (double) lp.cutoffHz * std::exp2 (octaves);
    const float gTarget = filter::cutoffToG (cutoff, osRate);
    if (firstUpdate)
    {
        lv.g = gTarget;
        lv.gStep = 0.0f;
    }
    else
        lv.gStep = (gTarget - lv.g) / (float) lenOs;

    // Poly: this voice's FM index / level, wavetable position, filter, level and pan (ramped per tick)
    const bool poly = v.layerPoly[(size_t) l];
    if (poly)
    {
        const auto& glp = params.layers[(size_t) l];
        const bool snap = ! lv.polyInit || firstUpdate;
        for (int k = 0; k < numFmOps; ++k)
        {
            const float idx = std::clamp (lp.fm.ops[(size_t) k].index, 0.0f, 8.0f), lvl = std::clamp (lp.fm.ops[(size_t) k].level, 0.0f, 1.0f);
            if (snap) { lv.pIndex[k] = lv.poly ? lv.pIndex[k] : lc.index[k]; lv.pLevel[k] = lv.poly ? lv.pLevel[k] : lc.level[k]; }
            lv.pIndexStep[k] = (idx - lv.pIndex[k]) / (float) lenOs;
            lv.pLevelStep[k] = (lvl - lv.pLevel[k]) / (float) lenOs;
        }
        const float pos = std::clamp (lp.wt.position, 0.0f, 1.0f);
        if (snap) lv.pWtPos = lv.poly ? lv.pWtPos : lc.wtPos;
        lv.pWtPosStep = (pos - lv.pWtPos) / (float) lenOs;
        lv.polyFilter = std::abs (lp.resonance - glp.resonance) > 1.0e-6f || std::abs (lp.drive - glp.drive) > 1.0e-6f;
        if (lv.polyFilter) lv.pFilter = FilterSettings::make (FilterCharacter::clean, (FilterMode) std::clamp (lp.filterType, 0, 6), lp.resonance, lp.drive);
        const float gainT = dbToGain (lp.levelDb - glp.levelDb), panT = std::clamp (lp.pan - glp.pan, -1.0f, 1.0f);
        if (snap) { lv.pGain = lv.poly ? lv.pGain : (firstUpdate ? gainT : 1.0f); lv.pPan = lv.poly ? lv.pPan : (firstUpdate ? panT : 0.0f); }
        lv.pGainStep = (gainT - lv.pGain) / (float) lenOs;
        lv.pPanStep = (panT - lv.pPan) / (float) lenOs;
        lv.polyInit = true;
    }
    else if (lv.poly)
    {
        // back to the layer's shared values: glide the per-voice gain / pan home over one tick
        lv.pGainStep = (1.0f - lv.pGain) / (float) lenOs;
        lv.pPanStep = (0.0f - lv.pPan) / (float) lenOs;
    }
    lv.poly = poly || std::abs (lv.pGain - 1.0f) > 1.0e-6f || std::abs (lv.pPan) > 1.0e-6f;
    lv.polyParams = poly;
}

// ============================================================================ audio
void Engine::process (float* outL, float* outR, int numSamples, std::span<const MidiEvent> events) noexcept
{
    numSamples = std::min (numSamples, maxBlock);
    samplesIntoBlock = 0;
    std::size_t ev = 0;
    int pos = 0;
    while (pos < numSamples)
    {
        while (ev < events.size() && events[ev].sampleOffset <= pos)
        {
            if (snapRefill && events[ev].type == MidiEvent::Type::noteOn)
            {
                // a preset / state was taken at once and a note comes before the first control tick with it: the note
                // must start the new sound's layers (enable, engine, unison, ranges), not the old one's (D-110)
                snapRefill = false;
                if (useValues) mapper.fill (baseValues, params);
            }
            handleEvent (events[ev++]);
        }
        if (chordOpen && sampleCounter >= chordEnd) closeChord();
        const int toTick = controlInterval - (int) (sampleCounter % (std::uint64_t) controlInterval);
        if (toTick == controlInterval) controlTick();
        int len = std::min (numSamples - pos, toTick);
        if (chordOpen) len = std::min (len, (int) std::max<std::uint64_t> (1, chordEnd - sampleCounter));
        if (ev < events.size()) len = std::min (len, std::max (1, events[ev].sampleOffset - pos));
        renderSegment (pos, len);
        pos += len;
        samplesIntoBlock = pos;
        sampleCounter += (std::uint64_t) len;
    }
    while (ev < events.size()) handleEvent (events[ev++]); // events beyond the block end
    mixLayersAndFx (outL, outR, numSamples);
}

void Engine::renderSegment (int offset, int length) noexcept
{
    const int n = length * osFactor;
    bool layerUsed[numLayers] {};
    for (int l = 0; l < numLayers; ++l)
    {
        std::fill_n (busOsL[l], n, 0.0f);
        std::fill_n (busOsR[l], n, 0.0f);
    }

    for (auto& v : voices)
    {
        if (! v.active) continue;
        bool anyActive = false;
        for (int l = 0; l < numLayers; ++l)
        {
            auto& lv = v.layers[(size_t) l];
            if (! lv.active) continue;
            const auto& lp = layerValuesFor (v, l);
            auto& lc = control[(size_t) l];
            const bool polyLayer = v.layerPoly[(size_t) l];
            std::fill_n (voiceL, n, 0.0f);
            std::fill_n (voiceR, n, 0.0f);
            switch (lv.engine)
            {
                case EngineType::va: renderVa (lv, lp, voiceL, voiceR, n); break;
                case EngineType::fm: renderFm (lv, lp, lc, voiceL, voiceR, n); break;
                case EngineType::wavetable: renderWavetable (lv, lp, lc, voiceL, voiceR, n); break;
                case EngineType::noise: renderNoise (lv, lp, voiceL, voiceR, n); break;
                case EngineType::additive: renderAdditive (lv, lc, voiceL, voiceR, n); break;
            }

            lv.filter.process (voiceL, voiceR, n, polyLayer && lv.polyFilter ? lv.pFilter : lc.filter, lv.g, lv.gStep);
            lv.g += lv.gStep * (float) n;
            if (lv.poly)
            {
                // Poly level / pan relative to the layer (balance law, unity at the centre). The gains are
                // computed at both ends of the segment and ramped linearly (no per-sample trig).
                const bool mixMoves = std::abs (lv.pGain - 1.0f) > 1.0e-6f || std::abs (lv.pPan) > 1.0e-6f
                                      || std::abs (lv.pGainStep) > 1.0e-9f || std::abs (lv.pPanStep) > 1.0e-9f;
                if (mixMoves)
                {
                    auto gains = [] (float gain, float pan, float& gl, float& gr) {
                        const float angle = (std::clamp (pan, -1.0f, 1.0f) + 1.0f) * 0.78539816f;
                        gl = gain * std::cos (angle) * sqrt2;
                        gr = gain * std::sin (angle) * sqrt2;
                    };
                    float l0, r0, l1, r1;
                    gains (lv.pGain, lv.pPan, l0, r0);
                    lv.pGain += lv.pGainStep * (float) n;
                    lv.pPan += lv.pPanStep * (float) n;
                    gains (lv.pGain, lv.pPan, l1, r1);
                    const float dl = (l1 - l0) / (float) n, dr = (r1 - r0) / (float) n;
                    for (int i = 0; i < n; ++i)
                    {
                        l0 += dl;
                        r0 += dr;
                        voiceL[i] *= l0;
                        voiceR[i] *= r0;
                    }
                }
                if (polyLayer)
                    for (int k = 0; k < numFmOps; ++k) { lv.pIndex[k] += lv.pIndexStep[k] * (float) n; lv.pLevel[k] += lv.pLevelStep[k] * (float) n; }
                if (polyLayer) lv.pWtPos = std::clamp (lv.pWtPos + lv.pWtPosStep * (float) n, 0.0f, 1.0f);
            }

            // amp envelope, velocity, steal fade
            float* bl = busOsL[l];
            float* br = busOsR[l];
            float steal = v.stealGain, chord = v.chordGain;
            for (int i = 0; i < n; ++i)
            {
                float a = lv.amp.next (lc.amp) * lv.velGain;
                if (v.stealing) { steal = std::max (0.0f, steal - v.stealStep); a *= steal; }
                if (v.chordFading) { chord *= v.chordCoef; a *= chord; }
                bl[i] += voiceL[i] * a;
                br[i] += voiceR[i] * a;
            }
            layerUsed[l] = true;
            if (! lv.amp.isActive() || (v.stealing && steal <= 0.0f) || (v.chordFading && chord < 1.0e-4f)) lv.active = false;
            anyActive = anyActive || lv.active;
        }
        if (v.arpLayer >= 0 && v.arpRemaining > 0)
        {
            v.arpRemaining -= length;
            if (v.arpRemaining <= 0) { v.arpRemaining = 0; v.held = false; releaseVoice (v); }
        }
        if (v.stealing)
        {
            v.stealGain = std::max (0.0f, v.stealGain - v.stealStep * (float) n);
            if (v.stealGain <= 0.0f) anyActive = false;
        }
        if (v.chordFading)
        {
            v.chordGain *= std::pow (v.chordCoef, (float) n);
            if (v.chordGain < 1.0e-4f) anyActive = false;
        }
        if (! anyActive)
        {
            v.active = false;
            v.arpLayer = -1;
            for (auto& lv : v.layers) lv.active = false;
        }
    }

    // Advance FM index / level ramps of layers (shared by voices; per-sample ramps are applied in renderFm).
    for (auto& lc : control)
        for (int k = 0; k < numFmOps; ++k)
        {
            lc.index[k] += lc.indexStep[k] * (float) n;
            lc.level[k] += lc.levelStep[k] * (float) n;
        }
    for (auto& lc : control) lc.wtPos = std::clamp (lc.wtPos + lc.wtPosStep * (float) n, 0.0f, 1.0f);

    // Decimate each layer bus to the output rate.
    for (int l = 0; l < numLayers; ++l)
    {
        float* dl = layerL[l].data() + offset;
        float* dr = layerR[l].data() + offset;
        if (osFactor == 2)
        {
            for (int i = 0; i < length; ++i)
            {
                dl[i] = decimators[(size_t) l][0].process (busOsL[l][2 * i], busOsL[l][2 * i + 1]);
                dr[i] = decimators[(size_t) l][1].process (busOsR[l][2 * i], busOsR[l][2 * i + 1]);
            }
            // a non-finite sample would stay in the filters for good (their state is recursive): start clean
            if (length > 0 && ! (std::isfinite (dl[length - 1]) && std::isfinite (dr[length - 1])))
            {
                for (auto& d : decimators[(size_t) l]) d.reset();
                std::fill_n (dl, length, 0.0f);
                std::fill_n (dr, length, 0.0f);
            }
        }
        else
        {
            std::copy_n (busOsL[l], length, dl);
            std::copy_n (busOsR[l], length, dr);
        }
        (void) layerUsed;
    }
}

void Engine::renderVa (LayerVoice& lv, const LayerValues& lp, float* bufL, float* bufR, int n) noexcept
{
    const auto& va = lp.va;
    const float mix = std::clamp (va.mix, 0.0f, 1.0f);
    const float g1 = 1.0f - mix, g2 = mix;
    const int count = std::max (1, lv.unison);
    auto wave = [] (VaWave w, double ph, double inc, double pw) noexcept {
        switch (w)
        {
            case VaWave::sine: return osc::sine (ph);
            case VaWave::triangle: return osc::triangle (ph, inc);
            case VaWave::pulse: return osc::pulse (ph, inc, pw);
            case VaWave::saw:
            default: return osc::saw (ph, inc);
        }
    };
    const double pw1 = std::clamp ((double) va.pulseWidth[0], 0.05, 0.95);
    const double pw2 = std::clamp ((double) va.pulseWidth[1], 0.05, 0.95);
    for (int u = 0; u < count; ++u)
    {
        auto& s = lv.uni[(size_t) u];
        double ph1 = s.phase[0], ph2 = s.phase[1];
        const double i1 = s.inc[0], i2 = s.inc[1];
        for (int i = 0; i < n; ++i)
        {
            double x = 0.0;
            if (g1 > 0.0f) x += (double) g1 * wave (va.wave[0], ph1, i1, pw1);
            if (g2 > 0.0f) x += (double) g2 * wave (va.wave[1], ph2, i2, pw2);
            ph1 += i1; if (ph1 >= 1.0) ph1 -= 1.0;
            ph2 += i2; if (ph2 >= 1.0) ph2 -= 1.0;
            bufL[i] += (float) x * s.gainL;
            bufR[i] += (float) x * s.gainR;
        }
        s.phase[0] = ph1;
        s.phase[1] = ph2;
    }
}

// Phase modulation (as in FMLUME: index in radians, self-feedback from the mean of the last two
// outputs). Fixed algorithms only (SPEC §4.1). The per-sample loop is specialised per algorithm and
// keeps the operator state in locals (no aliasing with the output buffers).
namespace
{
// Fast sine lookup for phases in cycles; `x` may be negative (modulation), |x| < 1e6.
inline float fastSine (const SineTable& t, double x) noexcept
{
    const double shifted = x + 1048576.0;                          // keep positive
    const double scaled = shifted * (double) SineTable::size;
    const auto whole = (std::int64_t) scaled;
    const float frac = (float) (scaled - (double) whole);
    const int idx = (int) (whole & (SineTable::size - 1));
    return t.v[idx] + frac * (t.v[idx + 1] - t.v[idx]);
}

template <int Algo>
void fmUnison (const SineTable& sine, double* phase, const double* inc, float& fb1, float& fb2, float fbAmount,
               const float (*env)[64], const float* idx0, const float* idxStep, const float* lvl0, const float* lvlStep,
               float gainL, float gainR, float* bufL, float* bufR, int n) noexcept
{
    constexpr double radToCycles = 1.0 / twoPi;
    double p0 = phase[0], p1 = phase[1], p2 = phase[2], p3 = phase[3];
    const double i0 = inc[0], i1 = inc[1], i2 = inc[2], i3 = inc[3];
    float f1 = fb1, f2 = fb2;
    float x0 = idx0[0], x1 = idx0[1], x2 = idx0[2], x3 = idx0[3];
    float l0 = lvl0[0], l2 = lvl0[2];
    const float fbHalf = fbAmount * 0.5f;
    auto op = [&] (double ph, double mod, int k, int i) noexcept { return fastSine (sine, ph + mod * radToCycles) * env[k][i]; };
    auto wrap = [] (double& ph, double d) noexcept { ph += d; if (ph >= 1.0) ph -= 1.0; };
    for (int i = 0; i < n; ++i)
    {
        float carrier = 0.0f;
        if constexpr (Algo == 0) // 2>1, feedback on 2
        {
            const float o2 = op (p1, (double) (fbHalf * (f1 + f2)), 1, i);
            f2 = f1; f1 = o2;
            carrier = l0 * op (p0, (double) (x1 * o2), 0, i);
        }
        else if constexpr (Algo == 1) // 3>2>1, feedback on 3
        {
            const float o3 = op (p2, (double) (fbHalf * (f1 + f2)), 2, i);
            f2 = f1; f1 = o3;
            const float o2 = op (p1, (double) (x2 * o3), 1, i);
            carrier = l0 * op (p0, (double) (x1 * o2), 0, i);
        }
        else if constexpr (Algo == 2) // 4>3>2>1, feedback on 4
        {
            const float o4 = op (p3, (double) (fbHalf * (f1 + f2)), 3, i);
            f2 = f1; f1 = o4;
            const float o3 = op (p2, (double) (x3 * o4), 2, i);
            const float o2 = op (p1, (double) (x2 * o3), 1, i);
            carrier = l0 * op (p0, (double) (x1 * o2), 0, i);
        }
        else if constexpr (Algo == 3) // 2>1 + 4>3, feedback on 2 and 4 (shared history, as before)
        {
            const float fb = fbHalf * (f1 + f2);
            const float o4 = op (p3, (double) fb, 3, i);
            const float o2 = op (p1, (double) fb, 1, i);
            f2 = f1; f1 = o2;
            carrier = l0 * op (p0, (double) (x1 * o2), 0, i) + l2 * op (p2, (double) (x3 * o4), 2, i);
        }
        else // 2+3>1, feedback on 2 and 3
        {
            const float fb = fbHalf * (f1 + f2);
            const float o3 = op (p2, (double) fb, 2, i);
            const float o2 = op (p1, (double) fb, 1, i);
            f2 = f1; f1 = o2;
            carrier = l0 * op (p0, (double) (x1 * o2 + x2 * o3), 0, i);
        }
        wrap (p0, i0); wrap (p1, i1);
        if constexpr (Algo != 0) wrap (p2, i2);
        if constexpr (Algo == 2 || Algo == 3) wrap (p3, i3);
        x1 += idxStep[1]; x2 += idxStep[2]; x3 += idxStep[3];
        l0 += lvlStep[0]; l2 += lvlStep[2];
        bufL[i] += carrier * gainL;
        bufR[i] += carrier * gainR;
    }
    (void) x0;
    phase[0] = p0; phase[1] = p1; phase[2] = p2; phase[3] = p3;
    fb1 = f1; fb2 = f2;
}
} // namespace

void Engine::renderFm (LayerVoice& lv, const LayerValues& lp, const LayerControl& lc, float* bufL, float* bufR, int n) noexcept
{
    const int algo = std::clamp ((int) lp.fm.algorithm, 0, 4);
    const auto& topo = topologies[algo];
    const auto& sine = sineTable();
    const float fbAmount = std::clamp (lp.fm.feedback, 0.0f, 1.0f) * 1.2f; // radians at 100 %
    const int count = std::max (1, lv.unison);
    static_assert (maxSegmentOs <= 64);

    // Poly: this voice's index / level ramps instead of the layer's shared ones (Phase 4B-3)
    const float* idx = lv.polyParams ? lv.pIndex : lc.index;
    const float* idxStep = lv.polyParams ? lv.pIndexStep : lc.indexStep;
    const float* lvl = lv.polyParams ? lv.pLevel : lc.level;
    const float* lvlStep = lv.polyParams ? lv.pLevelStep : lc.levelStep;

    // Per-sample operator envelopes are shared by all unison voices: compute them once.
    float env[numFmOps][64];
    for (int k = 0; k < topo.count; ++k)
        for (int i = 0; i < n; ++i) env[k][i] = lv.opEnv[(size_t) k].next (lc.op[(size_t) k]);

    for (int u = 0; u < count; ++u)
    {
        auto& s = lv.uni[(size_t) u];
        switch (algo)
        {
            case 0: fmUnison<0> (sine, s.phase, s.inc, s.fb1, s.fb2, fbAmount, env, idx, idxStep, lvl, lvlStep, s.gainL, s.gainR, bufL, bufR, n); break;
            case 1: fmUnison<1> (sine, s.phase, s.inc, s.fb1, s.fb2, fbAmount, env, idx, idxStep, lvl, lvlStep, s.gainL, s.gainR, bufL, bufR, n); break;
            case 2: fmUnison<2> (sine, s.phase, s.inc, s.fb1, s.fb2, fbAmount, env, idx, idxStep, lvl, lvlStep, s.gainL, s.gainR, bufL, bufR, n); break;
            case 3: fmUnison<3> (sine, s.phase, s.inc, s.fb1, s.fb2, fbAmount, env, idx, idxStep, lvl, lvlStep, s.gainL, s.gainR, bufL, bufR, n); break;
            default: fmUnison<4> (sine, s.phase, s.inc, s.fb1, s.fb2, fbAmount, env, idx, idxStep, lvl, lvlStep, s.gainL, s.gainR, bufL, bufR, n); break;
        }
        s.fb1 = sanitise (s.fb1);
        s.fb2 = sanitise (s.fb2);
    }
}

void Engine::renderWavetable (LayerVoice& lv, const LayerValues& lp, const LayerControl& lc, float* bufL, float* bufR, int n) noexcept
{
    const auto& bank = WavetableBank::get();
    const auto& wt = lp.wt;
    const int table = std::clamp (wt.table, 0, WavetableBank::numTables - 1);
    constexpr int size = WavetableBank::size;
    const float amount = std::clamp (wt.warpAmount, 0.0f, 1.0f);
    const int count = std::max (1, lv.unison);
    auto warp = [&] (double p) noexcept {
        switch (wt.warp)
        {
            case 1: return p - (double) amount * 0.15 / 3.14159265 * std::sin (6.283185307 * p);           // bend (monotonic)
            default: return p;
        }
    };
    for (int u = 0; u < count; ++u)
    {
        auto& s = lv.uni[(size_t) u];
        double ph = s.phase[0];
        const double inc = s.inc[0];
        float pos = lv.polyParams ? lv.pWtPos : lc.wtPos;
        for (int i = 0; i < n; ++i)
        {
            // frame position -> two frames and a blend (stepped = nearest frame)
            const float fp = pos * (float) (WavetableBank::frames - 1);
            int f0 = std::min ((int) fp, WavetableBank::frames - 2);
            float fr = fp - (float) f0;
            if (wt.stepped) { f0 = (int) std::lround (fp); fr = 0.0f; f0 = std::min (f0, WavetableBank::frames - 1); }
            const float* a = bank.frame (table, f0, lv.wtLevel);
            const float* b = fr > 0.0f ? bank.frame (table, f0 + 1, lv.wtLevel) : nullptr;
            auto read = [&] (double p) noexcept {
                const double t = (p - std::floor (p)) * (double) size;
                const int idx = (int) t & (size - 1);
                const float frac = (float) (t - std::floor (t));
                float y = a[idx] + frac * (a[idx + 1] - a[idx]);
                if (b != nullptr) y += fr * (b[idx] + frac * (b[idx + 1] - b[idx]) - y);
                return y;
            };
            float x;
            if (wt.warp == 2)
            {
                // Mirror: a blend of the wave and the wave read forwards then backwards. Both are continuous
                // across the cycle, so every amount is (a phase blend would jump once per cycle)
                x = read (ph);
                if (amount > 0.0f) x += amount * (read (ph < 0.5 ? 2.0 * ph : 2.0 - 2.0 * ph) - x);
            }
            else
                x = read (warp (ph));
            bufL[i] += x * s.gainL;
            bufR[i] += x * s.gainR;
            ph += inc;
            if (ph >= 1.0) ph -= 1.0;
            pos += lv.polyParams ? lv.pWtPosStep : lc.wtPosStep;
        }
        s.phase[0] = ph;
    }
}

void Engine::renderNoise (LayerVoice& lv, const LayerValues& lp, float* bufL, float* bufR, int n) noexcept
{
    auto& nz = lv.noise;
    const auto& np = lp.noise;
    const float decor = std::clamp (np.decorrelation, 0.0f, 1.0f);
    const float color = std::clamp (np.color, -1.0f, 1.0f);
    const float reso = std::clamp (np.resonance, 0.0f, 1.0f);
    const float lpCoef = (float) (1.0 - std::exp (-twoPi * 1200.0 / osRate)); // tilt pivot ~1.2 kHz
    // TPT band-pass at the note pitch (Q 12); band output scaled to unity peak gain
    const float k = 1.0f / 12.0f;
    const float g = nz.bpG;
    const float a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1;
    // level normalisation per type (rough equal loudness: white uniform rms 0.58)
    float typeGain = np.type == 0 ? 0.6f : (np.type == 1 ? 1.6f : 3.5f);
    // The colours were tuned at 96 kHz (48 kHz x 2). At another rate the same audible level and corner:
    // white spreads over a wider band (-3 dB in band per doubling), the brown integrator gains 3 dB
    // (pink keeps its in-band level by itself).
    float brownIn = 0.02f, brownLeak = 0.998f;
    if (const double ratio = osRate / 96000.0; std::abs (ratio - 1.0) > 1.0e-9)
    {
        if (np.type == 0) typeGain *= (float) std::sqrt (ratio);
        brownIn = (float) (0.02 / std::sqrt (ratio));
        brownLeak = (float) std::pow (0.998, 1.0 / ratio);
    }
    for (int i = 0; i < n; ++i)
    {
        const float shared = nz.rng.bipolar();
        // L keeps the shared source; R blends towards an independent source (stereo decorrelation)
        const float in[2] = { shared, decor > 0.0f ? shared + decor * (nz.rng.bipolar() - shared) : shared };
        float out[2];
        for (int ch = 0; ch < 2; ++ch)
        {
            float x = in[ch];
            if (np.type == 1)
            {
                auto* b = nz.pink[ch]; // Paul Kellet's refined pink filter
                b[0] = 0.99886f * b[0] + x * 0.0555179f;
                b[1] = 0.99332f * b[1] + x * 0.0750759f;
                b[2] = 0.96900f * b[2] + x * 0.1538520f;
                b[3] = 0.86650f * b[3] + x * 0.3104856f;
                b[4] = 0.55000f * b[4] + x * 0.5329522f;
                b[5] = -0.7616f * b[5] - x * 0.0168980f;
                const float pink = b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + x * 0.5362f;
                b[6] = x * 0.115926f;
                x = pink * 0.11f;
            }
            else if (np.type == 2)
            {
                nz.brown[ch] = (nz.brown[ch] + brownIn * x) * brownLeak; // leaky integrator
                x = nz.brown[ch];
            }
            x *= typeGain;
            // colour tilt
            nz.tiltLp[ch] += lpCoef * (x - nz.tiltLp[ch]);
            x = color < 0.0f ? x + (-color) * (nz.tiltLp[ch] - x) : x + color * (x - nz.tiltLp[ch]);
            // pitched resonance
            if (reso > 0.0f)
            {
                const float v3 = x - nz.bpIc2[ch];
                const float v1 = a1 * nz.bpIc1[ch] + a2 * v3;
                const float v2 = nz.bpIc2[ch] + a2 * nz.bpIc1[ch] + g * a2 * v3;
                nz.bpIc1[ch] = 2.0f * v1 - nz.bpIc1[ch];
                nz.bpIc2[ch] = 2.0f * v2 - nz.bpIc2[ch];
                const float band = k * v1 * 3.5f; // unity peak, then make up for the narrow band
                x += reso * (band - x);
            }
            out[ch] = x * nz.variation;
        }
        bufL[i] += out[0];
        bufR[i] += out[1];
    }
    for (int ch = 0; ch < 2; ++ch)
        if (! std::isfinite (nz.bpIc1[ch]) || ! std::isfinite (nz.bpIc2[ch])) nz.bpIc1[ch] = nz.bpIc2[ch] = 0.0f;
}

void Engine::renderAdditive (LayerVoice& lv, const LayerControl& lc, float* bufL, float* bufR, int n) noexcept
{
    const auto& sine = sineTable();
    const int count = std::max (1, std::min (lv.unison, maxAdditiveUnison));
    for (int u = 0; u < count; ++u)
    {
        auto& s = lv.uni[(size_t) u];
        double* ph = lv.add.phase[u];
        const double* inc = lv.add.inc[u];
        const int partials = lv.add.count[u];
        for (int i = 0; i < n; ++i)
        {
            float x = 0.0f;
            for (int h = 0; h < partials; ++h)
            {
                if (inc[h] <= 0.0) continue;
                x += lc.partialAmp[h] * sine (ph[h]);
                ph[h] += inc[h];
                if (ph[h] >= 1.0) ph[h] -= 1.0;
            }
            bufL[i] += x * s.gainL;
            bufR[i] += x * s.gainR;
        }
    }
}

void Engine::mixLayersAndFx (float* outL, float* outR, int numSamples) noexcept
{
    std::fill_n (outL, numSamples, 0.0f);
    std::fill_n (outR, numSamples, 0.0f);
    std::fill_n (sendL.data(), numSamples, 0.0f);
    std::fill_n (sendR.data(), numSamples, 0.0f);
    std::fill_n (sendBL.data(), numSamples, 0.0f);
    std::fill_n (sendBR.data(), numSamples, 0.0f);
    const auto& f = params.fx;
    {
        fxunits::Context c;
        c.sampleRate = sampleRate;
        c.bpm = bpm;
        c.playing = playing;
        c.beat0 = playing ? ppqBlockStart
                          : freeBeatsAt ((std::int64_t) sampleCounter - (std::int64_t) numSamples);
        c.sideL = sidechainL;
        c.sideR = sidechainR;
        c.patterns = &fxData;
        fxRack.beginBlock (f, c);
    }
    int maxLayerLatency = 0;
    for (int l = 0; l < numLayers; ++l) maxLayerLatency = std::max (maxLayerLatency, fxRack.busLatency (l));
    const std::uint64_t blockStart = sampleCounter - (std::uint64_t) numSamples; // absolute position of sample 0
    // One-pole smoothing per sample (~10 ms): independent of the host block size.
    const float smooth = 1.0f - std::exp (-1.0f / (0.01f * (float) sampleRate));
    const float dcR = (float) (1.0 - twoPi * dcBlockHz / sampleRate);
    for (int l = 0; l < numLayers; ++l)
    {
        auto& lc = control[(size_t) l];
        const auto& lp = params.layers[(size_t) l];
        const float gT = lp.enabled ? dbToGain (lp.levelDb) : 0.0f;
        const float pT = std::clamp (lp.pan, -1.0f, 1.0f);
        const float wT = std::clamp (lp.width, 0.0f, 2.0f);
        float* sl = layerL[l].data();
        float* sr = layerR[l].data();
        // DC blocker (one-pole high-pass at 5 Hz) on the layer bus
        for (int i = 0; i < numSamples; ++i)
        {
            const float xl = sl[i], xr = sr[i];
            lc.dcY[0] = xl - lc.dcX[0] + dcR * lc.dcY[0];
            lc.dcY[1] = xr - lc.dcX[1] + dcR * lc.dcY[1];
            lc.dcX[0] = xl;
            lc.dcX[1] = xr;
            sl[i] = lc.dcY[0] * voiceGain;
            sr[i] = lc.dcY[1] * voiceGain;
        }
        if (! std::isfinite (lc.dcY[0]) || ! std::isfinite (lc.dcY[1])) { lc.dcX[0] = lc.dcX[1] = lc.dcY[0] = lc.dcY[1] = 0.0f; }
        // rhythm gate (D-028): 16-step pattern on the layer level, synced to the beat clock
        auto& gs = gates[(size_t) l];
        if (lp.enabled && lp.gate.enabled)
        {
            static constexpr double gateBeats[] = { 0.5, 0.25, 0.125 };
            const double stepBeats = gateBeats[std::clamp (lp.gate.rate, 0, 2)];
            const double beat0 = playing ? ppqBlockStart
                                         : freeBeatsAt ((std::int64_t) sampleCounter - (std::int64_t) numSamples);
            const double dBeat = bpm / 60.0 / sampleRate;
            const double tau = 0.001 + (double) lp.gate.smooth * 0.5 * stepBeats * 60.0 / bpm;
            const float coef = (float) (1.0 - std::exp (-1.0 / (tau * sampleRate)));
            const int length = std::clamp (lp.gate.length, 1, 16);
            const float closed = 1.0f - std::clamp (lp.gate.depth, 0.0f, 1.0f);
            for (int i = 0; i < numSamples; ++i)
            {
                const double beat = beat0 + (double) i * dBeat; // may be negative (count-in, pre-roll)
                const auto step = (std::int64_t) std::floor (beat / stepBeats);
                const auto k = (int) (((step % length) + length) % length);
                const float target = ((lp.gate.pattern >> k) & 1) != 0 ? 1.0f : closed;
                gs.gain += (target - gs.gain) * coef;
                sl[i] *= gs.gain;
                sr[i] *= gs.gain;
            }
        }
        else
            gs.gain = 1.0f;
        feedFollowers (l, sl, sr, numSamples, blockStart); // envelope followers observe the dry layer bus
        // insert FX (Phase 4A), then align the layers' latencies (parallel compensation, SPEC §8)
        fxRack.processBus (l, sl, sr, numSamples);
        layerComp[(size_t) l].process (sl, sr, numSamples, maxLayerLatency - fxRack.busLatency (l));
        // Space per layer (SPEC §7): elevation / depth / diffusion; depth also feeds Send A (D-031)
        std::fill_n (layerSendL.data(), numSamples, 0.0f);
        std::fill_n (layerSendR.data(), numSamples, 0.0f);
        if (lp.enabled) layerSpace[(size_t) l].process (sl, sr, layerSendL.data(), layerSendR.data(), numSamples, blockStart, lp);
        float& sA = sendNow[0][l];
        float& sB = sendNow[1][l];
        const float sAT = std::clamp (f.send[0][l], 0.0f, 1.0f), sBT = std::clamp (f.send[1][l], 0.0f, 1.0f);
        if (sA < 0.0f) sA = sAT;
        if (sB < 0.0f) sB = sBT;
        // first block after prepare / reset / panic: the targets at once (as the sends above), so the first
        // note is not faded in and a panned layer does not start in the centre
        if (! lc.mixReady) { lc.gain = gT; lc.pan = pT; lc.width = wT; lc.mixReady = true; }
        for (int i = 0; i < numSamples; ++i)
        {
            lc.gain += (gT - lc.gain) * smooth;
            lc.pan += (pT - lc.pan) * smooth;
            lc.width += (wT - lc.width) * smooth;
            sA += (sAT - sA) * smooth;
            sB += (sBT - sB) * smooth;
            // width: M/S (SPEC §7). pan: balance with constant-power law at the centre = unity.
            const float m = 0.5f * (sl[i] + sr[i]);
            const float sd = 0.5f * (sl[i] - sr[i]) * lc.width;
            const float angle = (lc.pan + 1.0f) * 0.78539816f;
            const float pl = std::cos (angle) * sqrt2, pr = std::sin (angle) * sqrt2;
            const float yl = (m + sd) * pl * lc.gain, yr = (m - sd) * pr * lc.gain;
            outL[i] += yl;
            outR[i] += yr;
            // post-fader sends A / B (SPEC §3); the Depth send goes to Send A, post-fader (D-031)
            sendL[(size_t) i] += yl * sA + layerSendL[(size_t) i] * lc.gain;
            sendR[(size_t) i] += yr * sA + layerSendR[(size_t) i] * lc.gain;
            sendBL[(size_t) i] += yl * sB;
            sendBR[(size_t) i] += yr * sB;
        }
        if (std::abs (gT - lc.gain) < 1.0e-6f) lc.gain = gT;
    }

    // Send buses: 100 % wet returns, no feedback between them (SPEC §3). The returns and the dry mix
    // are aligned to the slower send chain.
    fxRack.processBus (fx::busSendA, sendL.data(), sendR.data(), numSamples);
    fxRack.processBus (fx::busSendB, sendBL.data(), sendBR.data(), numSamples);
    const int latA = fxRack.busLatency (fx::busSendA), latB = fxRack.busLatency (fx::busSendB);
    const int latS = std::max (latA, latB);
    dryComp.process (outL, outR, numSamples, latS);
    returnComp[0].process (sendL.data(), sendR.data(), numSamples, latS - latA);
    returnComp[1].process (sendBL.data(), sendBR.data(), numSamples, latS - latB);
    // global Space Depth scales the Send A return (near: less, far: more, D-031), smoothed per sample
    auto returnGain = [] (float db) { return db <= -59.9f ? 0.0f : dbToGain (db); };
    const float hallScaleTarget = space::GlobalSpace::hallScale (params.space.depth);
    const float rAT = returnGain (f.returnDb[0]), rBT = returnGain (f.returnDb[1]);
    if (hallScaleNow < 0.0f) hallScaleNow = hallScaleTarget;
    if (returnNow[0] < 0.0f) returnNow[0] = rAT;
    if (returnNow[1] < 0.0f) returnNow[1] = rBT;
    for (int i = 0; i < numSamples; ++i)
    {
        hallScaleNow += (hallScaleTarget - hallScaleNow) * smooth;
        returnNow[0] += (rAT - returnNow[0]) * smooth;
        returnNow[1] += (rBT - returnNow[1]) * smooth;
        const float a = returnNow[0] * hallScaleNow, b = returnNow[1];
        outL[i] += sendL[(size_t) i] * a + sendBL[(size_t) i] * b;
        outR[i] += sendR[(size_t) i] * a + sendBR[(size_t) i] * b;
    }

    feedFollowers (4, outL, outR, numSamples, blockStart); // master, pre-FX
    feedFollowers (5, sidechainL, sidechainR, numSamples, blockStart);
    // Master FX, then the Global Space Designer: the last stage before the output gain (SPEC §3, §7)
    fxRack.processBus (fx::busMaster, outL, outR, numSamples);
    globalSpace.process (outL, outR, numSamples, blockStart, params.space);
}

void Engine::feedFollowers (int input, const float* l, const float* r, int n, std::uint64_t blockStart) noexcept
{
    for (int f = 0; f < mod::numFollowers; ++f)
    {
        const auto& x = followerIdx[(size_t) f];
        if ((int) modValues[(size_t) x.input] != input || followerRing[(size_t) f].empty()) continue;
        const float att = (float) (1.0 - std::exp (-1.0 / (std::max (0.001, (double) modValues[(size_t) x.attack] * 0.001) * sampleRate)));
        const float rel = (float) (1.0 - std::exp (-1.0 / (std::max (0.001, (double) modValues[(size_t) x.release] * 0.001) * sampleRate)));
        auto& ring = followerRing[(size_t) f];
        float env = followerEnv[(size_t) f];
        for (int i = 0; i < n; ++i)
        {
            const float a = l != nullptr ? std::max (std::abs (l[i]), r != nullptr ? std::abs (r[i]) : 0.0f) : 0.0f;
            env += (a > env ? att : rel) * (a - env);
            ring[(size_t) ((blockStart + (std::uint64_t) i) & (std::uint64_t) followerMask)] = env;
        }
        followerEnv[(size_t) f] = std::isfinite (env) ? env : 0.0f;
    }
}

void Engine::CompDelay::process (float* l, float* r, int n, int delay) noexcept
{
    const int size = (int) buf[0].size();
    delay = std::clamp (delay, 0, size - 1);
    if (delay == 0)
    {
        // keep the line filled so a later delay change starts from real history
        for (int i = 0; i < n; ++i)
        {
            buf[0][(size_t) pos] = l[i];
            buf[1][(size_t) pos] = r[i];
            pos = pos + 1 == size ? 0 : pos + 1;
        }
        return;
    }
    for (int i = 0; i < n; ++i)
    {
        buf[0][(size_t) pos] = l[i];
        buf[1][(size_t) pos] = r[i];
        int rd = pos - delay;
        if (rd < 0) rd += size;
        l[i] = buf[0][(size_t) rd];
        r[i] = buf[1][(size_t) rd];
        pos = pos + 1 == size ? 0 : pos + 1;
    }
}

FxTypes Engine::fxTypesFrom (std::span<const float> values)
{
    static const std::vector<int> idx = [] {
        std::vector<int> v;
        for (int slot = 0; slot < fx::numSlots; ++slot) v.push_back ((int) params::indexOf (fx::slotParamId (slot, "type")).value());
        return v;
    }();
    FxTypes t {};
    for (int slot = 0; slot < fx::numSlots; ++slot)
    {
        const auto i = (size_t) idx[(size_t) slot];
        t[(size_t) slot] = i < values.size() ? std::clamp ((int) std::lround (values[i]), 0, fx::numTypes - 1) : 0;
    }
    return t;
}

int Engine::fxLatencyFor (std::span<const float> values, double sr)
{
    const auto t = fxTypesFrom (values);
    int maxLayer = 0;
    for (int l = 0; l < numLayers; ++l) maxLayer = std::max (maxLayer, FxRack::latencyFor (t, l, sr));
    return maxLayer + std::max (FxRack::latencyFor (t, fx::busSendA, sr), FxRack::latencyFor (t, fx::busSendB, sr))
         + FxRack::latencyFor (t, fx::busMaster, sr);
}
} // namespace sonoveil::dsp
