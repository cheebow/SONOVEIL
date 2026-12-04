// FX system tests (SPEC §8, §15 Phase 4A "順序変更、tail、並列補償、バイパスとstate復元", §16 FX切替):
// type registry and slot ids, chain order codes, every type finite / bounded / block-size invariant,
// reorder and type change without clicks, bypass = dry, tail spillover, idle, Limiter ceiling (no
// look-ahead since D-076), parallel paths without latency, sends, migration of the prototype FX, state round trip.
#include "Core/FxMigration.h"
#include "Core/FxTypes.h"
#include "Core/ParameterRegistry.h"
#include "DSP/Engine.h"
#include "DSP/FX/FxRack.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

#include <cmath>
#include <random>

namespace
{
using namespace sonoveil;
using namespace sonoveil::dsp;
using fx::Type;

constexpr double sr = 48000.0;

struct Stereo
{
    std::vector<float> l, r;
};

Stereo noise (int n, std::uint32_t seed, float amp = 0.3f)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> u (-amp, amp);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i) { s.l[(size_t) i] = u (rng); s.r[(size_t) i] = u (rng); }
    return s;
}

Stereo sine (int n, double hz, float amp)
{
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i) s.l[(size_t) i] = s.r[(size_t) i] = amp * (float) std::sin (2.0 * 3.141592653589793 * hz * i / sr);
    return s;
}

void setType (FxSlotValues& s, Type t, float mix = 1.0f)
{
    s.type = (int) t;
    s.on = true;
    s.mix = mix;
    const auto& ti = fx::info (t);
    for (int k = 0; k < fx::numSlotParams; ++k)
        s.p[(size_t) k] = k < ti.numParams ? fx::normalised (t, k, ti.params[(size_t) k].defaultValue) : 0.5f;
}

FxTypes typesOf (const FxValues& v)
{
    FxTypes t {};
    for (int i = 0; i < fx::numSlots; ++i) t[(size_t) i] = v.slots[(size_t) i].type;
    return t;
}

// Runs one bus over the whole signal in blocks of `block` (0 = random sizes 1..512).
Stereo runBus (FxRack& rack, const FxValues& v, int bus, Stereo in, int block, std::uint32_t seed = 1,
               const std::function<void (FxValues&, size_t)>& change = nullptr)
{
    FxValues values = v;
    std::mt19937 rng (seed);
    std::uniform_int_distribution<int> size (1, 512);
    size_t pos = 0;
    while (pos < in.l.size())
    {
        const int len = (int) std::min<size_t> ((size_t) (block > 0 ? block : size (rng)), in.l.size() - pos);
        if (change) change (values, pos);
        fxunits::Context c { sr, 120.0 };
        c.beat0 = (double) pos / sr * 2.0; // the free beat clock at 120 BPM
        rack.beginBlock (values, c);
        rack.processBus (bus, in.l.data() + pos, in.r.data() + pos, len);
        pos += (size_t) len;
    }
    return in;
}

float maxAbs (const std::vector<float>& v, size_t from = 0, size_t to = SIZE_MAX)
{
    float m = 0.0f;
    for (size_t i = from; i < std::min (to, v.size()); ++i) m = std::max (m, std::abs (v[i]));
    return m;
}

float maxStep (const std::vector<float>& v, size_t from, size_t to)
{
    float m = 0.0f;
    for (size_t i = std::max<size_t> (from, 1); i < std::min (to, v.size()); ++i) m = std::max (m, std::abs (v[i] - v[i - 1]));
    return m;
}

class FxTests final : public juce::UnitTest
{
public:
    FxTests() : juce::UnitTest ("FX", "SONOVEIL") {}

    void runTest() override
    {
        beginTest ("registry: 32 slots on 7 buses, stable type ids, slot / bus / send ids, order codes");
        {
            int total = 0;
            for (int b = 0; b < fx::numBuses; ++b) total += fx::slotsPerBus[(size_t) b];
            expectEquals (total, fx::numSlots);
            expectEquals ((int) fx::typeNames().size(), fx::numTypes);
            for (int t = 0; t < fx::numTypes; ++t)
            {
                expectEquals (fx::typeFromId (fx::info (t).id), t);
                const auto& ti = fx::info (t);
                for (int k = 0; k < ti.numParams; ++k)
                {
                    const auto& d = ti.params[(size_t) k];
                    const float back = fx::physical ((Type) t, k, fx::normalised ((Type) t, k, d.defaultValue));
                    expectWithinAbsoluteError (back, d.defaultValue, 1.0e-3f * std::max (1.0f, std::abs (d.defaultValue)));
                }
            }
            expect (fx::slotParamId (24, "mix") == "fx.master.1.mix");
            expect (fx::slotParamId (19, "p8") == "fx.sendA.4.p8");
            expect (fx::busParamId (fx::busSendB, "order") == "fx.sendB.order");
            expect (fx::sendParamId (1, 2) == "fx.sendB.fromC");
            for (int s = 0; s < fx::numSlots; ++s)
                for (const char* k : { "type", "on", "mix", "in", "out", "p1", "p8" }) expect (params::indexOf (fx::slotParamId (s, k)).has_value());
            expect (params::all().size() >= 973u); // 973 after Phase 4A; later phases append
            // every permutation of 4 round-trips; random ones of 8
            for (int code = 0; code <= fx::maxOrderCode (4); ++code)
            {
                int o[8];
                fx::decodeOrder (code, 4, o);
                int seen = 0;
                for (int i = 0; i < 4; ++i) seen |= 1 << o[i];
                expectEquals (seen, 15);
                expectEquals (fx::encodeOrder (o, 4), code);
            }
            std::mt19937 rng (5);
            for (int k = 0; k < 200; ++k)
            {
                const int code = std::uniform_int_distribution<int> (0, fx::maxOrderCode (8)) (rng);
                int o[8];
                fx::decodeOrder (code, 8, o);
                expectEquals (fx::encodeOrder (o, 8), code);
            }
            expectEquals (fx::latencySamples (Type::limiter, 48000.0), 0); // no look-ahead since D-076
            expectEquals (fx::latencySamples (Type::hall, 48000.0), 0);
        }

        beginTest ("every type: finite, bounded, block-size invariant at 44.1 / 96 kHz rates and extreme settings");
        {
            for (int t = 1; t < fx::numTypes; ++t)
            {
                for (int extreme = 0; extreme < 3; ++extreme)
                {
                    FxValues v;
                    auto& s = v.slots[(size_t) fx::firstSlot[fx::busMaster]];
                    setType (s, (Type) t, 0.7f);
                    if (extreme == 1) for (auto& p : s.p) p = 1.0f;
                    if (extreme == 2) for (auto& p : s.p) p = 0.0f;
                    auto render = [&] (int block) {
                        FxRack rack;
                        rack.prepare (sr, 512);
                        rack.buildNow (typesOf (v));
                        auto in = noise (24000, 3);
                        for (size_t i = 12000; i < in.l.size(); ++i) { in.l[i] = 0.0f; in.r[i] = 0.0f; } // tail section
                        return runBus (rack, v, fx::busMaster, in, block);
                    };
                    const auto a = render (512), b = render (0), c = render (1);
                    bool finite = true;
                    for (size_t i = 0; i < a.l.size(); ++i) finite = finite && std::isfinite (a.l[i]) && std::isfinite (a.r[i]);
                    const juce::String name = juce::String (fx::info (t).name.data(), fx::info (t).name.size()) + " #" + juce::String (extreme);
                    expect (finite, name + ": non-finite output");
                    expect (maxAbs (a.l) < 16.0f && maxAbs (a.r) < 16.0f, name + ": output " + juce::String (maxAbs (a.l)));
                    float diff = 0.0f;
                    for (size_t i = 0; i < a.l.size(); ++i)
                        diff = std::max ({ diff, std::abs (a.l[i] - b.l[i]), std::abs (a.r[i] - b.r[i]), std::abs (a.l[i] - c.l[i]) });
                    expect (diff < 1.0e-5f, name + ": block-size dependence " + juce::String (diff));
                }
            }
        }

        beginTest ("bypass: an off slot (spillover off), a bypassed bus and Bypass All pass the input unchanged");
        {
            for (int mode = 0; mode < 3; ++mode)
            {
                FxValues v;
                v.spillover = false;
                setType (v.slots[(size_t) fx::firstSlot[fx::busA]], Type::parametricEq);
                v.slots[(size_t) fx::firstSlot[fx::busA]].p[6] = 1.0f; // high gain +18 dB
                setType (v.slots[(size_t) (fx::firstSlot[fx::busA] + 1)], Type::compressor);
                if (mode == 0) for (int i = 0; i < 2; ++i) v.slots[(size_t) (fx::firstSlot[fx::busA] + i)].on = false;
                if (mode == 1) v.bypass[fx::busA] = true;
                if (mode == 2) v.bypassAll = true;
                FxRack rack;
                rack.prepare (sr, 512);
                rack.buildNow (typesOf (v));
                const auto in = noise (9600, 4);
                const auto out = runBus (rack, v, fx::busA, in, 256);
                expect (out.l == in.l && out.r == in.r, "mode " + juce::String (mode));
            }
        }

        beginTest ("reorder: EQ > Compressor vs Compressor > EQ differ; the switch fades without clicks");
        {
            FxValues v;
            const int s0 = fx::firstSlot[fx::busA];
            setType (v.slots[(size_t) s0], Type::parametricEq);
            v.slots[(size_t) s0].p[1] = fx::normalised (Type::parametricEq, 1, 12.0f); // low +12 dB
            setType (v.slots[(size_t) (s0 + 1)], Type::compressor);
            v.slots[(size_t) (s0 + 1)].p[0] = fx::normalised (Type::compressor, 0, -30.0f);
            v.slots[(size_t) (s0 + 1)].p[1] = fx::normalised (Type::compressor, 1, 8.0f);
            const auto in = sine (48000, 110.0, 0.25f);
            int swapped[4] = { 1, 0, 2, 3 };
            const int swapCode = fx::encodeOrder (swapped, 4);
            auto render = [&] (int code, int switchAt) {
                FxRack rack;
                rack.prepare (sr, 512);
                rack.buildNow (typesOf (v));
                FxValues start = v;
                start.order[fx::busA] = code;
                return runBus (rack, start, fx::busA, in, 256, 1, [&] (FxValues& x, size_t pos) {
                    if (switchAt >= 0 && pos >= (size_t) switchAt) x.order[fx::busA] = swapCode;
                });
            };
            const auto a = render (0, -1);
            FxRack rackB;
            rackB.prepare (sr, 512);
            rackB.buildNow (typesOf (v));
            FxValues vb = v;
            vb.order[fx::busA] = swapCode;
            const auto b = runBus (rackB, vb, fx::busA, in, 256);
            double diff = 0.0;
            for (size_t i = 24000; i < a.l.size(); ++i) diff = std::max (diff, (double) std::abs (a.l[i] - b.l[i]));
            expect (diff > 0.01, "order has no effect: " + juce::String (diff));
            // switch at 0.5 s: no step larger than the signal's own largest step (x 1.5)
            const auto sw = render (0, 24000);
            // a crossfade between two levels is a ramp, not a click: allow the largest step of either
            // order or of the input, x 1.5
            const float own = std::max ({ maxStep (a.l, 20000, 48000), maxStep (b.l, 20000, 48000), maxStep (in.l, 0, 48000) });
            expect (maxStep (sw.l, 23000, 30000) < own * 1.5f, "click on reorder: " + juce::String (maxStep (sw.l, 23000, 30000)) + " vs " + juce::String (own));
            expect (std::abs (sw.l[40000] - b.l[40000]) < 1.0e-3f, "new order not applied");
        }

        beginTest ("type change through request(): the slot fades to dry, swaps the unit, fades in; no clicks");
        {
            FxValues v;
            const int s0 = fx::firstSlot[fx::busMaster];
            setType (v.slots[(size_t) s0], Type::chorus, 0.5f);
            FxRack rack;
            rack.prepare (sr, 512);
            rack.buildNow (typesOf (v));
            const auto in = sine (48000, 220.0, 0.3f);
            bool requested = false;
            const auto out = runBus (rack, v, fx::busMaster, in, 256, 1, [&] (FxValues& x, size_t pos) {
                if (pos >= 24000 && ! requested)
                {
                    setType (x.slots[(size_t) s0], Type::tiltEq, 1.0f);
                    x.slots[(size_t) s0].p[0] = fx::normalised (Type::tiltEq, 0, 6.0f);
                    rack.request (typesOf (x)); // message thread in the plug-in; here between blocks
                    requested = true;
                }
            });
            const float own = maxStep (in.l, 0, 48000) * 2.0f;
            expect (maxStep (out.l, 23000, 27000) < own, "click on type change " + juce::String (maxStep (out.l, 23000, 27000)));
            // after the change the tilt EQ is active (+3 dB at the top, 220 Hz is below the pivot: quieter)
            expect (maxAbs (out.l, 40000, 48000) < 0.3f * 0.95f, "tilt EQ not swapped in: " + juce::String (maxAbs (out.l, 40000, 48000)));
            rack.collect();
        }

        beginTest ("tail: with spillover a turned-off Hall rings out; without it the wet stops within 20 ms");
        {
            for (int spill = 0; spill < 2; ++spill)
            {
                FxValues v;
                v.spillover = spill == 1;
                const int s0 = fx::firstSlot[fx::busMaster];
                setType (v.slots[(size_t) s0], Type::hall, 0.5f);
                FxRack rack;
                rack.prepare (sr, 512);
                rack.buildNow (typesOf (v));
                auto in = noise (96000, 6, 0.2f);
                for (size_t i = 24000; i < in.l.size(); ++i) { in.l[i] = 0.0f; in.r[i] = 0.0f; } // input stops at 0.5 s
                const auto out = runBus (rack, v, fx::busMaster, in, 256, 1, [&] (FxValues& x, size_t pos) {
                    if (pos >= 24000) x.slots[(size_t) s0].on = false; // switched off when the input stops
                });
                const float after = maxAbs (out.l, 24000 + 960, 24000 + 24000); // 20 ms .. 0.5 s later
                if (spill == 1) expect (after > 1.0e-3f, "no tail with spillover: " + juce::String (after));
                else expect (after < 1.0e-6f, "tail without spillover: " + juce::String (after));
            }
        }

        beginTest ("idle: a slot whose input and output stay silent stops processing; it resumes on input");
        {
            FxValues v;
            const int s0 = fx::firstSlot[fx::busMaster];
            setType (v.slots[(size_t) s0], Type::compressor);
            FxRack rack;
            rack.prepare (sr, 512);
            rack.buildNow (typesOf (v));
            Stereo silent { std::vector<float> (24000), std::vector<float> (24000) };
            runBus (rack, v, fx::busMaster, silent, 256);
            expect (! rack.slotProcessing (s0), "still processing silence");
            runBus (rack, v, fx::busMaster, noise (2048, 2), 256);
            expect (rack.slotProcessing (s0), "did not resume");
        }

        beginTest ("Limiter: output never exceeds the ceiling; no latency, off = the input in time (D-076)");
        {
            FxValues v;
            const int s0 = fx::firstSlot[fx::busMaster];
            setType (v.slots[(size_t) s0], Type::limiter);
            v.slots[(size_t) s0].p[0] = fx::normalised (Type::limiter, 0, -6.0f);
            FxRack rack;
            rack.prepare (sr, 512);
            rack.buildNow (typesOf (v));
            expectEquals (rack.busLatency (fx::busMaster), 0);
            const auto out = runBus (rack, v, fx::busMaster, noise (48000, 8, 1.5f), 0);
            expect (maxAbs (out.l) <= std::pow (10.0f, -6.0f / 20.0f) + 1.0e-6f, "over the ceiling: " + juce::String (maxAbs (out.l)));
            // off: the impulse comes out at once, unchanged
            v.slots[(size_t) s0].on = false;
            v.spillover = false;
            FxRack off;
            off.prepare (sr, 512);
            off.buildNow (typesOf (v));
            Stereo imp { std::vector<float> (1024), std::vector<float> (1024) };
            imp.l[100] = imp.r[100] = 0.5f;
            const auto d = runBus (off, v, fx::busMaster, imp, 64);
            expectWithinAbsoluteError (d.l[100], 0.5f, 1.0e-6f);
            expectWithinAbsoluteError (maxAbs (d.l, 0, 100), 0.0f, 1.0e-9f);
            expectWithinAbsoluteError (maxAbs (d.l, 101, 1024), 0.0f, 1.0e-9f);
        }

        beginTest ("engine: a Limiter on Layer A only adds no delay (no compensation needed), sends post-fader, returns");
        {
            std::vector<float> values;
            for (const auto& d : params::all()) values.push_back (d.defaultValue);
            auto set = [&] (const std::string& id, float v) { values[*params::indexOf (id)] = v; };
            // two identical layers (VA saw, no envelope smoothing), Layer A through a Limiter that does not limit
            for (const char* l : { "a", "b" })
            {
                set (std::string ("layer.") + l + ".enabled", 1.0f);
                set (std::string ("layer.") + l + ".engine", 0.0f);
                set (std::string ("layer.") + l + ".amp.attack", 0.001f);
                set (std::string ("layer.") + l + ".level", -12.0f);
            }
            set ("fx.a.1.type", (float) Type::limiter);
            set ("fx.a.1.p1", 1.0f);  // ceiling 0 dB
            set ("fx.sendA.1.type", 0.0f);
            auto render = [&] (const std::vector<float>& vals) {
                Engine e;
                e.prepare (sr, 512);
                e.setBaseValues (vals);
                e.buildFx (vals);
                // whole blocks of 256 (the last one used to run 64 samples past the 24000 of the vectors, found by ASan)
                std::vector<float> l (24064), r (24064);
                MidiEvent on { 0, MidiEvent::Type::noteOn, 57, 1.0f };
                for (size_t pos = 0; pos < l.size(); pos += 256)
                {
                    std::vector<MidiEvent> ev;
                    if (pos == 0) ev.push_back (on);
                    e.process (l.data() + pos, r.data() + pos, 256, ev);
                }
                l.resize (24000);
                r.resize (24000);
                return Stereo { l, r };
            };
            expectEquals (Engine::fxLatencyFor (values, sr), 0);
            const auto withLimiter = render (values);
            auto plain = values;
            plain[*params::indexOf ("fx.a.1.type")] = 0.0f;
            const auto noFx = render (plain);
            // a Limiter that does not limit leaves the sum as it is, in time (D-076: no look-ahead, no
            // compensation delay on the other layer). Not bit-exact: at Mix 100 % the slot rounds its wet gain
            // (sin (pi / 2)) and adds dry * cos (pi / 2); a delay of one sample would differ by far more
            float err = 0.0f, peak = 0.0f;
            for (size_t i = 0; i < 24000; ++i) { err = std::max (err, std::abs (withLimiter.l[i] - noFx.l[i])); peak = std::max (peak, std::abs (noFx.l[i])); }
            expect (peak > 0.01f);
            expect (err < 1.0e-6f, "the Limiter changed or delayed the sound: " + juce::String (err));

            // sends: post-fader (layer level -60 dB = silent send), Send B return gain
            auto sends = plain;
            sends[*params::indexOf ("fx.sendB.1.type")] = (float) Type::stereoDelay;
            sends[*params::indexOf ("fx.sendB.fromA")] = 100.0f;
            const auto withSend = render (sends);
            float d1 = 0.0f;
            for (size_t i = 0; i < withSend.l.size(); ++i) d1 = std::max (d1, std::abs (withSend.l[i] - noFx.l[i]));
            expect (d1 > 1.0e-3f, "Send B has no effect");
            sends[*params::indexOf ("fx.sendB.return")] = -60.0f;
            const auto muted = render (sends);
            float d2 = 0.0f;
            for (size_t i = 0; i < muted.l.size(); ++i) d2 = std::max (d2, std::abs (muted.l[i] - noFx.l[i]));
            expect (d2 < 1.0e-6f, "return -60 dB (off) still audible: " + juce::String (d2));
        }

        beginTest ("migration of the prototype FX (D-038): slots, sends, routes");
        {
            std::vector<state::Entry> e { { "layer.a.enabled", 1.0 }, { "layer.b.enabled", 0.0 }, { "layer.c.enabled", 1.0 },
                                          { "proto.ensemble.mix", 30.0 }, { "proto.ensemble.rate", 1.0 }, { "proto.hall.mix", 25.0 },
                                          { "proto.hall.decay", 6.0 }, { "proto.imager.width", 100.0 } };
            std::vector<mod::Route> routes { { "macro.fx.1", "proto.hall.mix", "", 0.3f, true, true, 0 },
                                             { "macro.fx.3", "proto.imager.width", "", 0.25f, true, true, 0 },
                                             { "lfo1", "layer.a.pan", "", 0.1f, true, true, 0 } };
            expect (fx::migrateProtoFx (e, routes));
            auto get = [&] (const std::string& id) { for (auto& x : e) if (x.id == id) return x.value; return -999.0; };
            for (const auto& x : e) expect (x.id.rfind ("proto.", 0) != 0, x.id);
            expectEquals ((int) get ("fx.sendA.1.type"), (int) Type::hall);
            expectWithinAbsoluteError (fx::physical (Type::hall, 1, (float) get ("fx.sendA.1.p2")), 6.0f, 1.0e-3f);
            expectWithinAbsoluteError (get ("fx.sendA.fromA"), 25.0, 1.0e-9);
            expectWithinAbsoluteError (get ("fx.sendA.fromD"), 25.0, 1.0e-9);
            expectEquals ((int) get ("fx.master.1.type"), (int) Type::ensemble);
            expectWithinAbsoluteError (get ("fx.master.1.mix"), 30.0, 1.0e-9);
            expectWithinAbsoluteError (fx::physical (Type::ensemble, 0, (float) get ("fx.master.1.p1")), 1.0f, 1.0e-4f);
            expectEquals ((int) get ("fx.master.2.type"), (int) Type::stereoImager); // routed, so it exists at 100 %
            // Hall Mix route: one per enabled layer (A, C); width route to Master 2 P1; others untouched
            int hallRoutes = 0;
            for (const auto& r : routes) if (r.destination.rfind ("fx.sendA.from", 0) == 0) { ++hallRoutes; expectWithinAbsoluteError (r.amount, 0.3f, 1.0e-6f); }
            expectEquals (hallRoutes, 2);
            expect (std::any_of (routes.begin(), routes.end(), [] (auto& r) { return r.destination == "fx.master.2.p1"; }));
            expect (std::any_of (routes.begin(), routes.end(), [] (auto& r) { return r.destination == "layer.a.pan"; }));
            // nothing to migrate: untouched
            std::vector<state::Entry> clean { { "layer.a.level", -3.0 } };
            std::vector<mod::Route> none;
            expect (! fx::migrateProtoFx (clean, none));
            expectEquals ((int) clean.size(), 1);
            // factory presets carry no prototype ids any more
            for (const auto& p : presets::factory())
            {
                for (const auto& x : p.parameters) expect (juce::String (x.id).startsWith ("proto.") == false, p.name + ": " + juce::String (x.id));
                for (const auto& r : p.routes) expect (juce::String (r.destination).startsWith ("proto.") == false, p.name);
            }
        }

        beginTest ("state: FX types, order, sends and parameters survive the host state; structure rebuilt");
        {
            SonoveilAudioProcessor a;
            a.setPlayConfigDetails (0, 2, sr, 256);
            a.prepareToPlay (sr, 256);
            auto setP = [] (SonoveilAudioProcessor& p, const std::string& id, float physical) {
                auto* prm = p.apvts.getParameter (juce::String (id));
                prm->setValueNotifyingHost (prm->convertTo0to1 (physical));
            };
            setP (a, "fx.master.3.type", (float) Type::pingPongDelay);
            setP (a, "fx.master.3.p4", 0.8f);
            setP (a, "fx.c.2.type", (float) Type::limiter);
            int o[8] = { 2, 0, 1, 3, 4, 5, 6, 7 };
            setP (a, "fx.master.order", (float) fx::encodeOrder (o, 8));
            setP (a, "fx.sendB.fromC", 42.0f);
            setP (a, "fx.spillover", 0.0f);
            a.syncFx();
            expectEquals (a.getLatencySamples(), 0); // a Limiter has no latency (D-076)
            juce::MemoryBlock blob;
            a.getStateInformation (blob);
            SonoveilAudioProcessor b;
            b.setPlayConfigDetails (0, 2, sr, 256);
            b.prepareToPlay (sr, 256);
            b.setStateInformation (blob.getData(), (int) blob.getSize());
            expect (! b.lastStateWasRejected());
            for (const char* id : { "fx.master.3.type", "fx.master.3.p4", "fx.c.2.type", "fx.master.order", "fx.sendB.fromC", "fx.spillover" })
                expectWithinAbsoluteError (b.apvts.getRawParameterValue (id)->load(), a.apvts.getRawParameterValue (id)->load(), 1.0e-5f);
            expectEquals (b.getLatencySamples(), 0);
            // the slot's P text follows its type
            auto* p4 = b.apvts.getParameter ("fx.master.3.p4");
            expect (p4->getText (p4->getValue(), 32).endsWith ("%"), p4->getText (p4->getValue(), 32));
            expect (b.getTailLengthSeconds() > 1.0, "delay tail not reported");
        }

        beginTest ("FX preset (kind fx, D-039 / D-054): only fx.*, routes into the FX and their own LFO change; JSON round trip; undo");
        {
            SonoveilAudioProcessor a, b;
            auto setP = [] (SonoveilAudioProcessor& p, const std::string& id, float physical) {
                auto* prm = p.apvts.getParameter (juce::String (id));
                prm->setValueNotifyingHost (prm->convertTo0to1 (physical));
            };
            auto get = [] (SonoveilAudioProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); };
            auto count = [] (const std::vector<mod::Route>& routes, const char* source) {
                return (int) std::count_if (routes.begin(), routes.end(), [source] (auto& r) { return r.source == source; });
            };
            setP (a, "fx.master.4.type", (float) Type::plate);
            setP (a, "fx.sendB.fromA", 33.0f);
            setP (a, "layer.a.level", -9.0f);
            setP (a, "mod.lfo8.rate", 0.07f);
            // LFO 8 drives only the FX (travels with it); LFO 1 also drives the sound (stays Motion's)
            std::vector<mod::Route> ra { { "macro.fx.2", "fx.master.4.mix", "", 0.4f, true, true, 0 }, { "lfo8", "fx.sendB.fromA", "", 0.2f, true, true, 0 },
                                         { "lfo1", "fx.master.4.p1", "", 0.1f, true, true, 0 }, { "lfo1", "layer.a.filter.cutoff", "", 0.3f, true, true, 0 } };
            expect (a.setModRoutes (ra).isEmpty());
            const auto preset = a.captureSound ("Plate Air", presets::Kind::fx);
            for (const auto& e : preset.parameters) expect (juce::String (e.id).startsWith ("fx.") || juce::String (e.id).startsWith ("mod.lfo8."), juce::String (e.id));
            expectEquals ((int) preset.routes.size(), 2); // the macro assignment and LFO 8
            expectEquals (count (preset.routes, "lfo1"), 0);
            presets::Preset parsed;
            expect (presets::parse (presets::toJson (preset), parsed).isEmpty());
            expect (parsed.kind == presets::Kind::fx);

            b.loadFactoryPreset (1);
            const float level = get (b, "layer.a.level");
            const auto routesBefore = b.getModRoutes();
            expect (count (routesBefore, "lfo8") == 0);
            expect (b.loadPreset (parsed, true));
            expectEquals ((int) get (b, "fx.master.4.type"), (int) Type::plate);
            expectWithinAbsoluteError (get (b, "fx.sendB.fromA"), 33.0f, 1.0e-4f);
            expectWithinAbsoluteError (get (b, "layer.a.level"), level, 1.0e-5f);
            expectWithinAbsoluteError (get (b, "mod.lfo8.rate"), 0.07f, 1.0e-4f);
            expect (std::any_of (b.getModRoutes().begin(), b.getModRoutes().end(), [] (auto& r) { return r.destination == "fx.master.4.mix"; }));
            expectEquals (count (b.getModRoutes(), "lfo8"), 1);
            // the sound's own LFO 1 routes and its Sound macro routes into the FX are kept
            expectEquals (count (b.getModRoutes(), "lfo1"), count (routesBefore, "lfo1"));
            for (const char* m : { "macro.sound.5", "macro.sound.8" })
                expectEquals (count (b.getModRoutes(), m), count (routesBefore, m), m);
            b.undo();
            expect ((int) get (b, "fx.master.4.type") != (int) Type::plate, "undo");

            // the sound already uses LFO 8 for itself: the FX's LFO 8 is not applied (reported), the rest is
            SonoveilAudioProcessor c;
            setP (c, "mod.lfo8.rate", 3.0f);
            expect (c.setModRoutes ({ { "lfo8", "layer.a.pan", "", 0.5f, true, true, 0 } }).isEmpty());
            expect (c.loadPreset (parsed, true));
            expectEquals ((int) get (c, "fx.master.4.type"), (int) Type::plate);
            expectWithinAbsoluteError (get (c, "mod.lfo8.rate"), 3.0f, 1.0e-4f);
            expectEquals (count (c.getModRoutes(), "lfo8"), 1);
            expect (c.getLastLoadWarning().contains ("LFO 8"), c.getLastLoadWarning());

            // applyModulation off: the effects change, routes and modulators stay
            SonoveilAudioProcessor d;
            expect (d.setModRoutes ({ { "macro.fx.1", "fx.master.4.mix", "", 0.6f, true, true, 0 } }).isEmpty());
            presets::PartTarget keep;
            keep.applyModulation = false;
            expect (d.loadPreset (parsed, true, keep));
            expectEquals ((int) get (d, "fx.master.4.type"), (int) Type::plate);
            expectEquals ((int) d.getModRoutes().size(), 1);
            expectEquals (juce::String (d.getModRoutes()[0].source), juce::String ("macro.fx.1"));
            expect (std::abs (get (d, "mod.lfo8.rate") - 0.07f) > 1.0e-3f);
        }
    }
};

static FxTests fxTests;
} // namespace
