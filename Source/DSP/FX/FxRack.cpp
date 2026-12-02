#include "DSP/FX/FxRack.h"

#include <algorithm>
#include <cmath>

namespace sonoveil::dsp
{
namespace
{
inline float approach (float x, float target, float step) noexcept
{
    return x < target ? std::min (target, x + step) : std::max (target, x - step);
}
float peakOf (const float* l, const float* r, int n) noexcept
{
    float p = 0.0f;
    for (int i = 0; i < n; ++i) p = std::max (p, std::max (std::abs (l[i]), std::abs (r[i])));
    return p;
}
} // namespace

namespace fxunits
{
std::unique_ptr<Unit> makeUnit (fx::Type t)
{
    switch (t)
    {
        case fx::Type::hall:
        case fx::Type::room:
        case fx::Type::plate:
        case fx::Type::chamber:
        case fx::Type::cathedral:
        case fx::Type::darkReverb:
        case fx::Type::freezeReverb:   return std::make_unique<ReverbUnit> (t);
        case fx::Type::shimmer:        return std::make_unique<ShimmerUnit>();
        case fx::Type::cloud:          return std::make_unique<CloudUnit>();
        case fx::Type::reverseReverb:  return std::make_unique<ReverseReverbUnit>();
        case fx::Type::stereoDelay:
        case fx::Type::pingPongDelay:
        case fx::Type::tapeDelay:
        case fx::Type::diffusionDelay:
        case fx::Type::modulatedDelay: return std::make_unique<DelayUnit> (t);
        case fx::Type::reverseDelay:   return std::make_unique<ReverseDelayUnit>();
        case fx::Type::multiTapDelay:  return std::make_unique<MultiTapDelayUnit>();
        case fx::Type::dimension:      return std::make_unique<DimensionUnit>();
        case fx::Type::flanger:        return std::make_unique<FlangerUnit>();
        case fx::Type::phaser:         return std::make_unique<PhaserUnit>();
        case fx::Type::tremolo:
        case fx::Type::autoPan:        return std::make_unique<TremoloUnit> (t);
        case fx::Type::vibrato:        return std::make_unique<VibratoUnit>();
        case fx::Type::rotary:         return std::make_unique<RotaryUnit>();
        case fx::Type::microPitch:     return std::make_unique<MicroPitchUnit>();
        case fx::Type::freqShifter:    return std::make_unique<FreqShifterUnit>();
        case fx::Type::tubeSaturation:
        case fx::Type::tapeSaturation:
        case fx::Type::softClip:
        case fx::Type::waveShaper:     return std::make_unique<SaturationUnit> (t);
        case fx::Type::exciter:        return std::make_unique<ExciterUnit>();
        case fx::Type::bitCrusher:     return std::make_unique<BitCrusherUnit>();
        case fx::Type::lofi:           return std::make_unique<LofiUnit>();
        case fx::Type::resonator:      return std::make_unique<ResonatorUnit>();
        case fx::Type::combFilter:     return std::make_unique<CombFilterUnit>();
        case fx::Type::formantFilter:  return std::make_unique<FormantFilterUnit>();
        case fx::Type::transientShaper: return std::make_unique<TransientShaperUnit>();
        case fx::Type::tranceGate:
        case fx::Type::volumeShaper:   return std::make_unique<PatternUnit> (t);
        case fx::Type::sidechainDucker: return std::make_unique<DuckerUnit>();
        case fx::Type::envelopeFilter: return std::make_unique<EnvelopeFilterUnit>();
        case fx::Type::midSideEq:      return std::make_unique<MidSideEqUnit>();
        case fx::Type::vocalSpace:     return std::make_unique<VocalSpaceUnit>();
        case fx::Type::bassMono:       return std::make_unique<BassMonoUnit>();
        case fx::Type::stereoDecorrelator: return std::make_unique<DecorrelatorUnit>();
        case fx::Type::depthDesigner:  return std::make_unique<DepthDesignerUnit>();
        case fx::Type::multibandImager: return std::make_unique<MultibandImagerUnit>();
        case fx::Type::spectralBlur:   return std::make_unique<SpectralBlurUnit>();
        case fx::Type::chorus:
        case fx::Type::ensemble:       return std::make_unique<ChorusUnit> (t);
        case fx::Type::parametricEq:   return std::make_unique<ParametricEqUnit>();
        case fx::Type::tiltEq:         return std::make_unique<TiltEqUnit>();
        case fx::Type::compressor:     return std::make_unique<CompressorUnit>();
        case fx::Type::limiter:        return std::make_unique<LimiterUnit>();
        case fx::Type::stereoImager:   return std::make_unique<ImagerUnit>();
        case fx::Type::off:
        case fx::Type::count:          break;
    }
    return nullptr;
}
} // namespace fxunits

FxRack::FxRack() { for (auto& b : buses) b.code = -1; }

FxRack::~FxRack()
{
    for (auto& s : slots)
    {
        delete s.pending.exchange (nullptr);
        delete s.retired.exchange (nullptr);
    }
}

void FxRack::prepare (double newSampleRate, int newMaxBlock)
{
    const std::lock_guard<std::mutex> guard (structureLock);
    sampleRate = newSampleRate;
    maxBlock = std::max (1, newMaxBlock);
    for (auto* b : { &dryL, &dryR, &wetL, &wetR, &busDryL, &busDryR }) b->assign ((size_t) maxBlock, 0.0f);
    smoothCoef = fxunits::onePole (0.01, sampleRate);
    mixCoef = fxunits::onePole (0.02, sampleRate);   // the prototype Ensemble's Mix smoothing
    fadeStep = (float) (1.0 / (0.01 * sampleRate));  // 10 ms engage / type-change fade
    busFadeStep = (float) (1.0 / (0.005 * sampleRate)); // 5 ms reorder fade (each way)
    quietLimit = (int) (0.25 * sampleRate);
    ctx.sampleRate = sampleRate;
    for (auto& s : slots)
    {
        if (s.unit) s.unit->prepare (sampleRate, maxBlock);
        delete s.pending.exchange (nullptr);
        s.requested = s.unit ? (int) s.unit->type : 0;
    }
    reset();
}

void FxRack::buildNow (const FxTypes& types)
{
    const std::lock_guard<std::mutex> guard (structureLock);
    for (int i = 0; i < fx::numSlots; ++i)
    {
        auto& s = slots[(size_t) i];
        const int t = std::clamp (types[(size_t) i], 0, fx::numTypes - 1);
        delete s.pending.exchange (nullptr);
        delete s.retired.exchange (nullptr);
        if (! s.unit || (int) s.unit->type != t)
        {
            s.unit = fxunits::makeUnit ((fx::Type) t);
            if (s.unit) s.unit->prepare (sampleRate, maxBlock);
        }
        s.requested = t;
        s.init = false;
        s.engaged = s.inGate = s.wetW = 0.0f;
        s.tail = s.processing = false;
        s.quiet = 0;
    }
}

void FxRack::request (const FxTypes& types)
{
    const std::lock_guard<std::mutex> guard (structureLock);
    requestLocked (types);
}

void FxRack::requestSnap (const FxTypes& types)
{
    const std::lock_guard<std::mutex> guard (structureLock);
    requestLocked (types);
    snapRequested.store (true, std::memory_order_release); // after the units are in place
}

void FxRack::requestLocked (const FxTypes& types)
{
    for (auto& s : slots) delete s.retired.exchange (nullptr, std::memory_order_acq_rel);
    for (int i = 0; i < fx::numSlots; ++i)
    {
        auto& s = slots[(size_t) i];
        const int t = std::clamp (types[(size_t) i], 0, fx::numTypes - 1);
        if (t == s.requested && ! s.stale.exchange (false, std::memory_order_acq_rel)) continue;
        s.requested = t;
        std::unique_ptr<fxunits::Unit> u = fxunits::makeUnit ((fx::Type) t);
        if (u) u->prepare (sampleRate, maxBlock);
        // Off needs no unit: the audio thread retires the old one once the slot has faded out
        delete s.pending.exchange (u.release(), std::memory_order_acq_rel);
    }
}

void FxRack::collect()
{
    const std::lock_guard<std::mutex> guard (structureLock);
    for (auto& s : slots) delete s.retired.exchange (nullptr, std::memory_order_acq_rel);
}

int FxRack::latencyFor (const FxTypes& types, int bus, double sr)
{
    int total = 0;
    for (int i = 0; i < fx::slotsPerBus[(size_t) bus]; ++i)
        total += fx::latencySamples ((fx::Type) std::clamp (types[(size_t) (fx::firstSlot[(size_t) bus] + i)], 0, fx::numTypes - 1), sr);
    return total;
}

void FxRack::reset() noexcept
{
    for (auto& s : slots)
    {
        if (s.unit) s.unit->reset();
        s.init = false;
        s.engaged = s.inGate = s.wetW = 0.0f;
        s.tail = s.processing = false;
        s.quiet = s.tailQuiet = 0;
    }
    for (auto& b : buses) { b.code = -1; b.fade = 1.0f; b.fadeDir = 0; }
}

void FxRack::beginBlock (const FxValues& v, const fxunits::Context& c) noexcept
{
    values = &v;
    ctx = c;
    ctx.sampleRate = sampleRate;
    ctx.pattern = nullptr;
    snapBlock = snapRequested.exchange (false, std::memory_order_acq_rel);
    // a restored state: the silent slots take their units before anything of this block is computed, so
    // the bus latencies (the engine's compensation delays) are those of the new sound from its first sample
    if (snapBlock)
        for (int i = 0; i < fx::numSlots; ++i)
            adoptIfDue (slots[(size_t) i], std::clamp (v.slots[(size_t) i].type, 0, fx::numTypes - 1), true);
}

int FxRack::busLatency (int bus) const noexcept
{
    int total = 0;
    for (int i = 0; i < fx::slotsPerBus[(size_t) bus]; ++i)
        if (const auto& u = slots[(size_t) (fx::firstSlot[(size_t) bus] + i)].unit) total += u->latency();
    return total;
}

void FxRack::adopt (Slot& s, fxunits::Unit* u)
{
    // RT: the caller has checked that `retired` is empty
    fxunits::Unit* old = s.unit.release();
    s.unit.reset (u);
    if (old != nullptr) s.retired.store (old, std::memory_order_release);
    s.init = false;
    s.snapEngage = false; // the new unit fades in (10 ms)
    s.engaged = s.inGate = s.wetW = 0.0f;
    s.tail = s.processing = false;
    s.quiet = s.tailQuiet = 0;
}

// Structure: adopt a pending unit of the wanted type once the slot is dry - or (snap: the block after a
// restored state, requestSnap) at once when the slot is silent; then the unit starts engaged, as built.
void FxRack::adoptIfDue (Slot& s, int want, bool snap) noexcept
{
    const bool snapNow = snap && slotSilent (s);
    const bool idleNow = snapNow || (s.engaged <= 0.0f && s.wetW <= 0.0f && ! s.tail);
    if (! idleNow || s.retired.load (std::memory_order_acquire) != nullptr) return;
    if (want == 0 && s.unit)
    {
        adopt (s, nullptr);
        if (snapNow) s.snapEngage = true;
    }
    else if (s.pending.load (std::memory_order_acquire) != nullptr && ! (s.unit && (int) s.unit->type == want))
    {
        fxunits::Unit* u = s.pending.exchange (nullptr, std::memory_order_acq_rel);
        if (u != nullptr && (int) u->type == want)
        {
            adopt (s, u);
            if (snapNow) s.snapEngage = true;
        }
        else if (u != nullptr)
        {
            s.retired.store (u, std::memory_order_release); // stale request: hand it back
            s.stale.store (true, std::memory_order_release); // and have request() build the wanted type again
        }
    }
}

void FxRack::processBus (int bus, float* l, float* r, int n) noexcept
{
    if (values == nullptr || n <= 0) return;
    auto& b = buses[(size_t) bus];
    const int count = fx::slotsPerBus[(size_t) bus];
    const int want = std::clamp (values->order[(size_t) bus], 0, fx::maxOrderCode (count));
    if (b.code < 0)
    {
        b.code = want;
        fx::decodeOrder (want, count, b.order);
    }
    if (snapBlock && want != b.code && b.fadeDir == 0)
    {
        // a restored state on a silent bus: the new order at once, no dip
        bool silent = true;
        for (int i = 0; i < count && silent; ++i) silent = slotSilent (slots[(size_t) (fx::firstSlot[(size_t) bus] + i)]);
        if (silent)
        {
            b.code = want;
            fx::decodeOrder (want, count, b.order);
        }
    }
    if (want != b.code && b.fadeDir == 0) b.fadeDir = -1;
    const bool busOff = values->bypass[(size_t) bus] || values->bypassAll;
    const bool insert = bus != fx::busSendA && bus != fx::busSendB;
    const bool fading = b.fadeDir != 0;
    // A reorder fades an insert chain to its untreated input - unless the chain delays the signal (a
    // Limiter's look-ahead, Spectral Blur): that input would come early and unlimited, so such a chain
    // dips to silence for the few milliseconds instead, as the sends do.
    const bool toDry = insert && busLatency (bus) == 0;
    if (fading && toDry)
    {
        std::copy_n (l, n, busDryL.data());
        std::copy_n (r, n, busDryR.data());
    }
    bool wet = insert; // inserts always pass their input; a send only what an engaged slot has produced
    for (int pos = 0; pos < count; ++pos)
    {
        const int slot = fx::firstSlot[(size_t) bus] + b.order[pos];
        processSlot (slot, l, r, n, busOff, wet);
        const auto& s = slots[(size_t) slot];
        if (s.engaged > 0.0f || s.wetW > 0.0f) wet = true;
    }
    if (! fading) return;
    // reorder: chain -> dry (inserts) or silence (sends), switch at the block end, then back
    for (int i = 0; i < n; ++i)
    {
        b.fade = std::clamp (b.fade + (float) b.fadeDir * busFadeStep, 0.0f, 1.0f);
        if (toDry)
        {
            l[i] = busDryL[(size_t) i] + (l[i] - busDryL[(size_t) i]) * b.fade;
            r[i] = busDryR[(size_t) i] + (r[i] - busDryR[(size_t) i]) * b.fade;
        }
        else
        {
            l[i] *= b.fade;
            r[i] *= b.fade;
        }
    }
    if (b.fadeDir < 0 && b.fade <= 0.0f)
    {
        b.code = want;
        fx::decodeOrder (want, count, b.order);
        b.fadeDir = 1;
    }
    else if (b.fadeDir > 0 && b.fade >= 1.0f)
        b.fadeDir = 0;
}

// passDry = false (send buses, until a slot before this one has made the signal wet): what the slot does
// not process is silence, not a copy of its input. A send returns effect only (SPEC §3), also when its
// slots are off, the bus is bypassed or the chain is empty.
void FxRack::processSlot (int index, float* l, float* r, int n, bool busOff, bool passDry) noexcept
{
    auto& s = slots[(size_t) index];
    const auto& v = values->slots[(size_t) index];
    const int want = std::clamp (v.type, 0, fx::numTypes - 1);

    adoptIfDue (s, want, false); // structure: a pending unit of the wanted type, once the slot is dry

    fxunits::Unit* unit = s.unit.get();
    if (unit == nullptr)
    {
        if (! passDry) { std::fill_n (l, n, 0.0f); std::fill_n (r, n, 0.0f); }
        return;
    }
    const bool match = (int) unit->type == want;
    const bool target = match && v.on && ! busOff;
    const auto& ti = fx::info (unit->type);
    if (match)
        for (int k = 0; k < ti.numParams; ++k) s.phys[k] = fx::physical (unit->type, k, v.p[(size_t) k]);

    // tail spillover: turning the slot off closes the input but lets the reverb / delay ring out
    if (target || ! match)
        s.tail = false; // (a slot whose type was changed drops its tail, so the new unit can take over; a frozen reverb would never end)
    else if (match && ti.hasTail && values->spillover && s.engaged > 0.0f && ! s.tail)
    {
        s.tail = true;
        s.tailQuiet = 0;
    }
    const float eT = target ? 1.0f : 0.0f;
    const float wT = (target || s.tail) ? 1.0f : 0.0f;
    const float mixT = std::clamp (v.mix, 0.0f, 1.0f), inT = fxunits::dbToGain (v.inDb), outT = fxunits::dbToGain (v.outDb);
    if (! s.init)
    {
        s.engaged = s.inGate = s.snapEngage ? eT : 0.0f;
        s.wetW = s.snapEngage ? wT : 0.0f;
        s.snapEngage = true;
        s.mixNow = mixT; s.inNow = inT; s.outNow = outT;
        s.init = true;
    }

    if (s.engaged <= 0.0f && s.wetW <= 0.0f && eT <= 0.0f && wT <= 0.0f)
    {
        unit->delayDry (l, r, n);                 // keep the latency constant while bypassed
        if (s.processing) { unit->resetWet(); s.processing = false; } // (not reset(): the dry delay line stays)
        s.quiet = 0;
        if (! passDry) { std::fill_n (l, n, 0.0f); std::fill_n (r, n, 0.0f); }
        return;
    }

    const float inPeak = peakOf (l, r, n);
    const int idleAfter = quietLimit + (int) (unit->silentGapSeconds() * sampleRate);
    if (inPeak < 1.0e-7f && s.quiet >= idleAfter && std::abs (s.engaged - eT) <= 0.0f && std::abs (s.wetW - wT) <= 0.0f)
    {
        unit->delayDry (l, r, n);                 // silent in, silent out: skip the effect
        s.processing = false;
        return;
    }

    float* dl = dryL.data();
    float* dr = dryR.data();
    float* wl = wetL.data();
    float* wr = wetR.data();
    std::copy_n (l, n, dl);
    std::copy_n (r, n, dr);
    for (int i = 0; i < n; ++i)
    {
        s.inGate = approach (s.inGate, eT, fadeStep);
        s.inNow += (inT - s.inNow) * smoothCoef;
        const float g = s.inNow * s.inGate;
        wl[i] = l[i] * g;
        wr[i] = r[i] * g;
    }
    unit->delayDry (dl, dr, n);
    ctx.pattern = ctx.patterns != nullptr ? &ctx.patterns->slots[(size_t) index] : nullptr;
    unit->process (wl, wr, n, s.phys, ctx);
    s.processing = true;
    // A non-finite value (e.g. from the external side-chain) would stay in a unit's envelopes and
    // filters until Panic: clear the unit and drop this block of it instead.
    {
        float sum = 0.0f;
        for (int i = 0; i < n; ++i) sum += std::abs (wl[i]) + std::abs (wr[i]);
        if (! std::isfinite (sum))
        {
            unit->reset();
            std::fill_n (wl, n, 0.0f);
            std::fill_n (wr, n, 0.0f);
            for (int i = 0; i < n; ++i) // (the dry path too, should the fault have come in with the input)
            {
                if (! std::isfinite (dl[i])) dl[i] = 0.0f;
                if (! std::isfinite (dr[i])) dr[i] = 0.0f;
            }
        }
    }

    float wetPeak = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        s.engaged = approach (s.engaged, eT, fadeStep);
        s.wetW = approach (s.wetW, wT, fadeStep);
        s.mixNow += (mixT - s.mixNow) * mixCoef;
        s.outNow += (outT - s.outNow) * smoothCoef;
        const float dg = std::cos (1.5707963f * s.mixNow), wg = std::sin (1.5707963f * s.mixNow);
        const float yl = wl[i], yr = wr[i];
        wetPeak = std::max (wetPeak, std::max (std::abs (yl), std::abs (yr)));
        const float dryW = (passDry ? 1.0f - s.engaged : 0.0f) + s.engaged * dg * s.outNow;
        const float wetW = wg * s.outNow * s.wetW;
        l[i] = dl[i] * dryW + yl * wetW;
        r[i] = dr[i] * dryW + yr * wetW;
    }

    if (s.tail && ! target)
    {
        s.tailQuiet = wetPeak < 1.0e-5f ? s.tailQuiet + n : 0;
        if (s.tailQuiet >= (int) ((0.1 + unit->silentGapSeconds()) * sampleRate)) s.tail = false; // the tail has died away: fade the rest out
    }
    s.quiet = (inPeak < 1.0e-7f && wetPeak < 1.0e-6f) ? std::min (s.quiet + n, idleAfter) : 0;
}
} // namespace sonoveil::dsp
