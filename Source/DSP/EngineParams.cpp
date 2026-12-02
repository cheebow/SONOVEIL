#include "DSP/EngineParams.h"

#include "Core/ParameterRegistry.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <stdexcept>
#include <string>

namespace sonoveil::dsp
{
namespace
{
// The visiting order below is shared by the constructor (resolving ids) and fill() (reading values):
// one function template walks the structure with a visitor so both stay in lock-step.
template <typename Visit>
void walk (Visit&& v)
{
    v ("voice.polyphony");
    v ("voice.bendRange");
    for (char slot : { 'a', 'b', 'c', 'd' })
    {
        const std::string p = std::string ("layer.") + slot + ".";
        for (const char* s : { "enabled", "engine", "level", "pan", "width", "transpose", "fine", "keyLow", "keyHigh", "velLow", "velHigh",
                               "amp.attack", "amp.attackCurve", "amp.decay", "amp.sustain", "amp.release", "amp.velocity",
                               "filter.type", "filter.cutoff", "filter.resonance", "filter.drive", "filter.keytrack", "filter.envAmount",
                               "fenv.attack", "fenv.attackCurve", "fenv.decay", "fenv.sustain", "fenv.release",
                               "va.osc1.wave", "va.osc1.pw", "va.osc2.wave", "va.osc2.pw", "va.osc2.semi", "va.osc2.fine", "va.mix",
                               "va.unison", "va.detune", "va.spread", "va.drift",
                               "fm.algorithm", "fm.feedback", "fm.unison", "fm.detune", "fm.spread" })
            v (p + s);
        for (int op = 1; op <= numFmOps; ++op)
            for (const char* s : { "ratio", "detune", "level", "index", "attack", "decay", "sustain", "release" })
                v (p + "fm.op" + std::to_string (op) + "." + s);
        for (const char* s : { "wt.table", "wt.position", "wt.interpolation", "wt.warp", "wt.warpAmount", "wt.unison", "wt.detune", "wt.spread",
                               "noise.type", "noise.color", "noise.resonance", "noise.decorrelation", "noise.variation", "noise.variationRate",
                               "add.partials", "add.tilt", "add.oddEven", "add.inharmonicity", "add.octaveMix", "add.unison", "add.detune", "add.spread",
                               "arp.enabled", "arp.mode", "arp.rate", "arp.octaves", "arp.gate", "arp.swing",
                               "gate.enabled", "gate.pattern", "gate.length", "gate.rate", "gate.depth", "gate.smooth" })
            v (p + s);
    }
    v (std::string (params::masterOutputGain));
    for (char slot : { 'a', 'b', 'c', 'd' })
        for (const char* s : { "depth", "elevation", "diffusion" })
            v (std::string ("layer.") + slot + "." + s);
    for (const char* s : { "space.pan", "space.width", "space.depth", "space.elevation", "space.diffusion", "space.size", "space.motion",
                           "space.lowMono", "space.xover1", "space.xover2", "space.xover3" })
        v (std::string (s));
    for (int band = 1; band <= numSpaceBands; ++band)
        for (const char* s : { "width", "gain", "mono", "solo" })
            v ("space.band" + std::to_string (band) + "." + s);
    // FX (Phase 4A)
    v (std::string ("fx.bypassAll"));
    v (std::string ("fx.spillover"));
    for (int send = 0; send < 2; ++send)
    {
        for (int layer = 0; layer < numLayers; ++layer) v (fx::sendParamId (send, layer));
        v (fx::busParamId (fx::busSendA + send, "return"));
    }
    for (int bus = 0; bus < fx::numBuses; ++bus)
    {
        v (fx::busParamId (bus, "bypass"));
        v (fx::busParamId (bus, "order"));
    }
    for (int slot = 0; slot < fx::numSlots; ++slot)
    {
        for (const char* s : { "type", "on", "mix", "in", "out" }) v (fx::slotParamId (slot, s));
        for (int k = 1; k <= fx::numSlotParams; ++k) v (fx::slotParamId (slot, "p" + std::to_string (k)));
    }
    v (std::string ("voice.chordSmooth"));      // Phase 6-1
    v (std::string ("voice.chordSmoothTime"));
}
} // namespace

EngineParamsMapper::EngineParamsMapper()
{
    walk ([this] (const std::string& id) {
        const auto i = params::indexOf (id);
        if (! i) throw std::logic_error ("EngineParamsMapper: unknown parameter id " + id);
        idx.push_back ((int) *i);
    });
}

void EngineParamsMapper::fill (std::span<const float> values, EngineParams& out) const noexcept
{
    std::size_t k = 0;
    auto next = [&] { return values[(std::size_t) idx[k++]]; };
    auto pct = [&] { return next() * 0.01f; };
    auto adsr = [&] (AdsrValues& a) { a.attack = next(); a.decay = next(); a.sustain = pct(); a.release = next(); };
    auto adsrCurve = [&] (AdsrValues& a) { a.attack = next(); a.attackCurve = pct(); a.decay = next(); a.sustain = pct(); a.release = next(); };

    static constexpr int polyphonyChoices[] = { 16, 32, 64 };
    out.polyphony = polyphonyChoices[std::clamp ((int) next(), 0, 2)];
    out.bendRange = next();
    for (auto& l : out.layers)
    {
        l.enabled = next() >= 0.5f;
        l.engine = (EngineType) std::clamp ((int) next(), 0, 4);
        l.levelDb = next();
        l.pan = pct();
        l.width = pct();
        l.transpose = next();
        l.fineCents = next();
        l.keyLow = (int) next();
        l.keyHigh = (int) next();
        l.velLow = (int) next();
        l.velHigh = (int) next();
        adsrCurve (l.amp);
        l.velocitySens = pct();
        l.filterType = (int) next();
        l.cutoffHz = next();
        l.resonance = pct();
        l.drive = pct();
        l.keytrack = pct();
        l.envOct = next();
        adsrCurve (l.filterEnv);
        l.va.wave[0] = (VaWave) std::clamp ((int) next(), 0, 3);
        l.va.pulseWidth[0] = pct();
        l.va.wave[1] = (VaWave) std::clamp ((int) next(), 0, 3);
        l.va.pulseWidth[1] = pct();
        l.va.osc2Semitones = next();
        l.va.osc2Cents = next();
        l.va.mix = pct();
        l.va.unison = std::clamp ((int) next(), 1, maxUnison);
        l.va.detuneCents = next();
        l.va.spread = pct();
        l.va.drift = pct();
        l.fm.algorithm = (FmAlgorithm) std::clamp ((int) next(), 0, 4);
        l.fm.feedback = pct();
        l.fm.unison = std::clamp ((int) next(), 1, maxUnison);
        l.fm.detuneCents = next();
        l.fm.spread = pct();
        for (auto& op : l.fm.ops)
        {
            op.ratio = next();
            op.detuneCents = next();
            op.level = pct();
            op.index = next();
            adsr (op.env);
        }
        l.wt.table = std::clamp ((int) next(), 0, 4);
        l.wt.position = pct();
        l.wt.stepped = (int) next() == 1;
        l.wt.warp = std::clamp ((int) next(), 0, 2);
        l.wt.warpAmount = pct();
        l.wt.unison = std::clamp ((int) next(), 1, maxUnison);
        l.wt.detuneCents = next();
        l.wt.spread = pct();
        l.noise.type = std::clamp ((int) next(), 0, 2);
        l.noise.color = pct();
        l.noise.resonance = pct();
        l.noise.decorrelation = pct();
        l.noise.variation = pct();
        l.noise.variationRate = next();
        l.add.partials = std::clamp ((int) next(), 16, maxPartials);
        l.add.tiltDbPerOct = next();
        l.add.oddEven = pct();
        l.add.inharmonicity = pct();
        l.add.octaveMix = pct();
        l.add.unison = std::clamp ((int) next(), 1, maxAdditiveUnison);
        l.add.detuneCents = next();
        l.add.spread = pct();
        l.arp.enabled = next() >= 0.5f;
        l.arp.mode = std::clamp ((int) next(), 0, 5);
        l.arp.rate = std::clamp ((int) next(), 0, 5);
        l.arp.octaves = std::clamp ((int) next(), 1, 4);
        l.arp.gate = pct();
        l.arp.swing = pct();
        l.gate.enabled = next() >= 0.5f;
        l.gate.pattern = std::clamp ((int) next(), 0, 65535);
        l.gate.length = std::clamp ((int) next(), 1, 16);
        l.gate.rate = std::clamp ((int) next(), 0, 2);
        l.gate.depth = pct();
        l.gate.smooth = pct();
    }
    out.outputGainDb = next();
    for (auto& l : out.layers)
    {
        l.depth = pct();
        l.elevation = pct();
        l.diffusion = pct();
    }
    auto& sp = out.space;
    sp.pan = pct();
    sp.width = pct();
    sp.depth = pct();
    sp.elevation = pct();
    sp.diffusion = pct();
    sp.size = pct();
    sp.motion = pct();
    sp.lowMono = pct();
    for (auto& hz : sp.crossoverHz) hz = next();
    for (int b = 0; b < numSpaceBands; ++b)
    {
        sp.bandWidth[b] = pct();
        sp.bandGainDb[b] = next();
        sp.bandMono[b] = next() >= 0.5f;
        sp.bandSolo[b] = next() >= 0.5f;
    }
    auto& f = out.fx;
    f.bypassAll = next() >= 0.5f;
    f.spillover = next() >= 0.5f;
    for (int send = 0; send < 2; ++send)
    {
        for (int layer = 0; layer < numLayers; ++layer) f.send[send][layer] = pct();
        f.returnDb[send] = next();
    }
    for (int bus = 0; bus < fx::numBuses; ++bus)
    {
        f.bypass[(std::size_t) bus] = next() >= 0.5f;
        f.order[(std::size_t) bus] = (int) std::lround (next());
    }
    for (auto& sl : f.slots)
    {
        sl.type = std::clamp ((int) std::lround (next()), 0, fx::numTypes - 1);
        sl.on = next() >= 0.5f;
        sl.mix = pct();
        sl.inDb = next();
        sl.outDb = next();
        for (auto& pv : sl.p) pv = next();
    }
    out.chordSmooth = next() >= 0.5f;
    out.chordSmoothMs = next();
    assert (k == idx.size());
}
} // namespace sonoveil::dsp
