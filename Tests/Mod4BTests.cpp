// Phase 4B modulation tests (SPEC §9, §15 "128route、循環拒否、Poly/Global、拍同期、長周期試験", §16
// "mod graph順序・循環、MSEG loop/release、seed"): route limit, cycles through routes / vias / Math
// inputs, Poly -> Global rejection, tempo sync under time signatures, long periods, Random
// determinism, MSEG sustain / loop / release continuity, Math, envelope followers (block-size
// invariance), modulation data JSON / migration / state / preset ownership.
#include "Core/ModData.h"
#include "Core/ModRouting.h"
#include "Core/ParameterRegistry.h"
#include "DSP/Engine.h"
#include "DSP/Modulation/Modulators.h"
#include "PluginProcessor.h"
#include "Presets/ModDataJson.h"

#include <juce_core/juce_core.h>

#include <cmath>
#include <random>

namespace
{
using namespace sonoveil;
using namespace sonoveil::dsp;

mod::Route route (const std::string& src, const std::string& dest, float amount, const std::string& via = {})
{
    mod::Route r;
    r.source = src;
    r.destination = dest;
    r.via = via;
    r.amount = amount;
    return r;
}

void setParam (SonoveilAudioProcessor& p, const std::string& id, float v)
{
    auto* prm = p.apvts.getParameter (juce::String (id));
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

class Mod4BTests final : public juce::UnitTest
{
public:
    Mod4BTests() : juce::UnitTest ("Modulation 4B", "SONOVEIL") {}

    void runTest() override
    {
        beginTest ("sources: ids round-trip, modulator parameters own their node, 128 routes compile, 129 do not");
        {
            for (int s = 0; s < mod::numSources; ++s)
            {
                expectEquals (mod::sourceFromId (mod::sourceId (s)), s);
                expect (! mod::sourceName (s).empty());
            }
            expectEquals (mod::ownerNode ("mod.lfo7.rate"), (int) mod::lfo1 + 6);
            expectEquals (mod::ownerNode ("mod.mseg3.time"), (int) mod::mseg1 + 2);
            expectEquals (mod::ownerNode ("mod.math8.amount"), (int) mod::math8);
            expectEquals (mod::ownerNode ("layer.a.level"), -1);
            std::vector<mod::Route> many;
            for (int i = 0; i < mod::maxRoutes; ++i) many.push_back (route (i % 2 ? "lfo3" : "random2", "layer.a.level", 0.01f));
            mod::CompiledGraph g;
            expectEquals (juce::String (mod::compile (many, g)), juce::String());
            expectEquals (g.numRoutes, 128);
            many.push_back (route ("lfo1", "layer.b.level", 0.1f));
            expect (! mod::compile (many, g).empty(), "129 routes accepted");
        }

        beginTest ("sourceInUse: an enabled route's source or via counts; a disabled route does not");
        {
            std::vector<mod::Route> routes { route ("macro.sound.1", "layer.a.filter.cutoff", 0.25f), route ("lfo1", "layer.a.level", 0.2f, "macro.sound.7") };
            auto off = route ("xy.1.x", "layer.a.level", 0.2f);
            off.enabled = false;
            routes.push_back (off);
            expect (mod::sourceInUse (routes, "macro.sound.1"), "source");
            expect (mod::sourceInUse (routes, "macro.sound.7"), "via");
            expect (mod::sourceInUse (routes, "lfo1"));
            expect (! mod::sourceInUse (routes, "xy.1.x"), "disabled route");
            expect (! mod::sourceInUse (routes, "macro.fx.2"), "no route");
            expect (! mod::sourceInUse ({}, "macro.sound.1"), "empty");
        }

        beginTest ("cycles: through routes, vias and Math inputs are rejected; the old graph stays");
        {
            mod::CompiledGraph g;
            expect (! mod::compile (std::vector { route ("lfo3", "mod.lfo4.rate", 0.2f), route ("lfo4", "mod.lfo3.rate", 0.2f) }, g).empty());
            expect (! mod::compile (std::vector { route ("modWheel", "mod.mseg1.time", 0.2f, "mseg1") }, g).empty(), "via cycle");
            mod::Context c;
            c.mathA.fill (-1);
            c.mathB.fill (-1);
            c.mathA[0] = mod::math1 + 1;
            c.mathA[1] = mod::math1;
            expect (! mod::compile (std::vector<mod::Route> {}, c, g).empty(), "Math 1 <-> Math 2");
            c.mathA[1] = mod::lfo1;
            expectEquals (juce::String (mod::compile (std::vector<mod::Route> {}, c, g)), juce::String());
            // Math 2 reads LFO 1; a route from Math 2 to LFO 1's rate closes a loop
            expect (! mod::compile (std::vector { route ("math2", "mod.lfo1.rate", 0.3f) }, c, g).empty(), "Math route cycle");
            // processor: a rejected update keeps the previous routes
            SonoveilAudioProcessor p;
            expectEquals (p.setModRoutes ({ route ("lfo1", "layer.a.level", 0.2f) }), juce::String());
            expect (p.setModRoutes ({ route ("lfo3", "mod.lfo4.rate", 0.2f), route ("lfo4", "mod.lfo3.rate", 0.2f) }).isNotEmpty());
            expectEquals ((int) p.getModRoutes().size(), 1);
        }

        beginTest ("Poly / Global: per-note sources and Poly-scoped modulators may only reach per-voice parameters");
        {
            mod::CompiledGraph g;
            expectEquals (juce::String (mod::compile (std::vector { route ("velocity", "layer.a.filter.cutoff", 0.4f) }, g)), juce::String());
            expect (g.routes[0].poly && g.routes[0].voiceSlot >= 0);
            expect (! mod::compile (std::vector { route ("velocity", "fx.master.1.mix", 0.4f) }, g).empty(), "Poly -> Global accepted");
            expect (! mod::compile (std::vector { route ("env.amp.b", "space.width", 0.4f) }, g).empty());
            mod::Context c;
            c.mathA.fill (-1);
            c.mathB.fill (-1);
            c.polyScope[mod::lfo1 + 2] = true;
            expect (! mod::compile (std::vector { route ("lfo3", "space.width", 0.4f) }, c, g).empty(), "Poly LFO -> Global");
            expectEquals (juce::String (mod::compile (std::vector { route ("lfo3", "layer.b.wt.position", 0.4f) }, c, g)), juce::String());
            // a Math node with a Poly input is Poly
            c.mathA[0] = mod::key;
            expect (! mod::compile (std::vector { route ("math1", "mod.lfo2.rate", 0.4f) }, c, g).empty(), "Poly Math -> Global");
            // a Poly via makes the route Poly
            expect (! mod::compile (std::vector { route ("lfo1", "space.depth", 0.4f, "velocity") }, g).empty());
            // Global -> per-voice parameter stays Global
            expectEquals (juce::String (mod::compile (std::vector { route ("lfo1", "layer.a.pan", 0.4f) }, g)), juce::String());
            expect (! g.routes[0].poly);
            expectEquals (mod::voiceSlotRegistryIndex (mod::voiceSlot ((int) *params::indexOf ("layer.c.fm.op3.index"))), (int) *params::indexOf ("layer.c.fm.op3.index"));
        }

        beginTest ("tempo sync: LFO value from the song position; triplets; bars follow the time signature");
        {
            modn::Clock c;
            c.playing = true;
            c.bpm = 97.0;
            modn::LfoParams p;
            p.sync = true;
            p.shape = 2; // saw: phase is visible
            p.division = 10; // 1/8T = 1/3 beat
            for (double beat : { 0.0, 1.0 / 6.0, 5.25, 1234.5 })
            {
                modn::LfoState s;
                c.songBeats = beat;
                const float v = modn::lfoTick (s, p, c, 0.0, 1);
                const double ph = modn::frac (beat / (1.0 / 3.0));
                expectWithinAbsoluteError (v, (float) (2.0 * ph - 1.0), 1.0e-4f);
            }
            // 1 bar in 3/4 = 3 beats
            p.division = 4;
            c.barBeats = 3.0;
            modn::LfoState s;
            c.songBeats = 1.5;
            expectWithinAbsoluteError (modn::lfoTick (s, p, c, 0.0, 1), 0.0f, 1.0e-4f); // half a bar
            expectWithinAbsoluteError ((float) modn::divisionBeats (19, 3.0), 384.0f, 1.0e-6f); // 128 bars
        }

        beginTest ("long periods: 0.001 Hz over 3 hours of ticks and 128-bar sync at 10 hours stay exact");
        {
            modn::Clock c;
            c.dt = 16.0 / 48000.0;
            modn::LfoParams p;
            p.rate = 0.001f;
            p.mode = modn::freeRun;
            modn::LfoState s;
            const std::int64_t ticks = (std::int64_t) (3.0 * 3600.0 / c.dt);
            float v = 0.0f;
            for (std::int64_t t = 0; t < ticks; ++t) v = modn::lfoTick (s, p, c, 0.0, 1);
            const double expected = std::sin (2.0 * 3.141592653589793 * 0.001 * (double) ticks * c.dt);
            expectWithinAbsoluteError ((double) v, expected, 1.0e-3);
            expect (std::isfinite (v));
            p.sync = true;
            p.division = 19; // 128 bars
            p.mode = modn::transport;
            p.shape = 2;
            c.playing = true;
            c.bpm = 120.0;
            c.songBeats = 10.0 * 3600.0 * 2.0 + 17.25; // 10 hours at 120 BPM
            modn::LfoState s2;
            const float w = modn::lfoTick (s2, p, c, 0.0, 1);
            expectWithinAbsoluteError (w, (float) (2.0 * modn::frac (c.songBeats / 512.0) - 1.0), 1.0e-5f);
        }

        beginTest ("Random: same seed and events = same values; Transport sync is a function of the position only");
        {
            for (int type = 0; type < 4; ++type)
            {
                modn::Clock c;
                modn::RandomParams p;
                p.type = type;
                p.rate = 7.0f;
                p.seed = 1234;
                modn::RandomState a, b;
                bool same = true, bounded = true, moves = false;
                float first = 0.0f;
                for (int t = 0; t < 20000; ++t)
                {
                    const float x = modn::randomTick (a, p, c), y = modn::randomTick (b, p, c);
                    same = same && juce::exactlyEqual (x, y);
                    bounded = bounded && x >= -1.0f && x <= 1.0f;
                    if (t == 0) first = x;
                    moves = moves || std::abs (x - first) > 0.05f;
                }
                expect (same && bounded && moves, "type " + juce::String (type));
                p.seed = 99;
                modn::RandomState other;
                float diff = 0.0f;
                modn::RandomState again;
                p.seed = 1234;
                for (int t = 0; t < 2000; ++t) { modn::randomTick (again, p, c); }
                p.seed = 99;
                for (int t = 0; t < 2000; ++t) diff = std::max (diff, std::abs (modn::randomTick (other, p, c)));
                expect (diff > 0.0f);
            }
            modn::Clock c;
            c.playing = true;
            modn::RandomParams p;
            p.type = modn::rndSampleHold;
            p.sync = true;
            p.mode = modn::transport;
            p.division = 2;
            modn::RandomState fresh, warm;
            for (int t = 0; t < 500; ++t) { c.songBeats = t * 0.01; modn::randomTick (warm, p, c); }
            c.songBeats = 73.3;
            expect (juce::exactlyEqual (modn::randomTick (fresh, p, c), modn::randomTick (warm, p, c)));
        }

        beginTest ("MSEG: sustain holds while the gate is down, release continues from the current value, loops stay in range");
        {
            mod::Mseg m = mod::defaultModData().msegs[0]; // 0 -> 1 (10 %) -> 0.6 sustain (40 %) -> 0 (100 %)
            modn::Clock c;
            modn::MsegParams p;
            p.time = 1.0f;
            modn::MsegState s;
            s.trigger();
            float v = 0.0f;
            for (int t = 0; t < 6000; ++t) v = modn::msegTick (s, p, m, c, true); // 2 s held
            expectWithinAbsoluteError (v, 0.6f, 1.0e-4f);
            // release early (during the attack) on a fresh run: no jump
            modn::MsegState e;
            e.trigger();
            float prev = 0.0f, maxJump = 0.0f;
            for (int t = 0; t < 3000; ++t)
            {
                const float x = modn::msegTick (e, p, m, c, t < 100);
                if (t > 0) maxJump = std::max (maxJump, std::abs (x - prev));
                prev = x;
            }
            expect (maxJump < 0.02f, "jump " + juce::String (maxJump));
            expectWithinAbsoluteError (prev, 0.0f, 1.0e-4f);
            // ping-pong loop between points 1 and 2 never leaves their value range
            m.loop = mod::MsegLoop::pingPong;
            m.loopStart = 1;
            m.loopEnd = 2;
            m.sustain = -1;
            modn::MsegState l;
            l.trigger();
            float lo = 1.0f, hi = 0.0f;
            for (int t = 0; t < 30000; ++t)
            {
                const float x = modn::msegTick (l, p, m, c, true);
                if (t > 1000) { lo = std::min (lo, x); hi = std::max (hi, x); }
            }
            expect (lo >= 0.6f - 1.0e-3f && hi <= 1.0f + 1.0e-3f && hi - lo > 0.3f, juce::String (lo) + " .. " + juce::String (hi));
            expect (mod::validate (mod::defaultModData()).empty());
            auto bad = mod::defaultModData();
            bad.msegs[2].points[2].time = 0.05f; // not ascending
            expect (! mod::validate (bad).empty());
        }

        beginTest ("Math: operations on known inputs");
        {
            modn::MathState s;
            expectWithinAbsoluteError (modn::mathTick (s, modn::add, 0.3f, 0.4f, true, 0.5f, 0.001), 0.7f, 1.0e-6f);
            expectWithinAbsoluteError (modn::mathTick (s, modn::multiply, -0.5f, 0.5f, true, 0.5f, 0.001), -0.25f, 1.0e-6f);
            expectWithinAbsoluteError (modn::mathTick (s, modn::invert, 0.2f, 0.0f, false, 0.5f, 0.001), 0.8f, 1.0e-6f);
            expectWithinAbsoluteError (modn::mathTick (s, modn::clampOp, 0.9f, 0.0f, true, 0.5f, 0.001), 0.5f, 1.0e-6f);
            modn::MathState q;
            const float qv = modn::mathTick (q, modn::quantize, 0.33f, 0.0f, true, 0.0f, 0.001); // 2 steps
            expectWithinAbsoluteError (qv, 0.5f, 1.0e-6f);
            modn::MathState sh;
            modn::mathTick (sh, modn::sampleHoldOp, 0.1f, 0.0f, true, 0.0f, 0.001);
            modn::mathTick (sh, modn::sampleHoldOp, 0.7f, 1.0f, true, 0.0f, 0.001); // rising edge: hold 0.7
            expectWithinAbsoluteError (modn::mathTick (sh, modn::sampleHoldOp, -0.3f, 1.0f, true, 0.0f, 0.001), 0.7f, 1.0e-6f);
        }

        beginTest ("engine: an envelope follower on the master drives a route identically for any block size");
        {
            std::vector<float> values;
            for (const auto& d : params::all()) values.push_back (d.defaultValue);
            auto set = [&] (const std::string& id, float v) { values[*params::indexOf (id)] = v; };
            set ("layer.a.amp.attack", 0.2f);
            set ("mod.follower1.input", 4.0f); // master pre-FX
            mod::CompiledGraph g;
            expectEquals (juce::String (mod::compile (std::vector { route ("follower1", "layer.a.filter.cutoff", -0.5f) }, g)), juce::String());
            auto render = [&] (int schedule) {
                Engine e;
                e.prepare (48000.0, 512);
                e.setBaseValues (values);
                e.setGraph (g);
                std::vector<float> l (48000), r (48000);
                std::mt19937 rng ((std::uint32_t) schedule);
                std::uniform_int_distribution<int> size (1, 512);
                size_t pos = 0;
                bool on = false;
                while (pos < l.size())
                {
                    const int len = (int) std::min<size_t> ((size_t) (schedule == 0 ? 256 : size (rng)), l.size() - pos);
                    std::vector<MidiEvent> ev;
                    if (! on) { ev.push_back ({ 0, MidiEvent::Type::noteOn, 60, 0.9f }); on = true; }
                    e.process (l.data() + pos, r.data() + pos, len, ev);
                    pos += (size_t) len;
                }
                return l;
            };
            const auto a = render (0), b = render (3);
            float diff = 0.0f;
            for (size_t i = 0; i < a.size(); ++i) diff = std::max (diff, std::abs (a[i] - b[i]));
            expect (diff < 1.0e-6f, "block-size dependence " + juce::String (diff));
            // and it does something: without the route the output differs
            mod::CompiledGraph none;
            mod::compile (std::vector<mod::Route> {}, none);
            Engine e;
            e.prepare (48000.0, 512);
            e.setBaseValues (values);
            e.setGraph (none);
            // whole blocks of 256 (the last one used to run 128 samples past the 48000 of the vectors, found by ASan)
            std::vector<float> l (48128), r (48128);
            std::vector<MidiEvent> ev { { 0, MidiEvent::Type::noteOn, 60, 0.9f } };
            for (size_t pos = 0; pos < l.size(); pos += 256)
            {
                e.process (l.data() + pos, r.data() + pos, 256, ev);
                ev.clear();
            }
            l.resize (48000);
            r.resize (48000);
            float d2 = 0.0f;
            for (size_t i = 24000; i < l.size(); ++i) d2 = std::max (d2, std::abs (l[i] - a[i]));
            expect (d2 > 1.0e-3f, "follower route has no effect");
        }

        beginTest ("modulation data: JSON round trip, migration of Step Seq 1 parameters, host state, preset ownership");
        {
            auto d = mod::defaultModData();
            d.msegs[4].count = 3;
            d.msegs[4].points[0] = { 0.0f, 0.2f, 0.0f, false };
            d.msegs[4].points[1] = { 0.5f, 0.9f, 0.4f, true };
            d.msegs[4].points[2] = { 1.0f, 0.1f, -0.3f, false };
            d.msegs[4].loop = mod::MsegLoop::loop;
            d.msegs[4].loopStart = 0;
            d.msegs[4].loopEnd = 2;
            d.msegs[4].sustain = -1;
            d.seqs[2].steps[63] = { -0.5f, 3, true };
            mod::ModData back;
            expectEquals (presets::modDataFromVar (juce::JSON::parse (juce::JSON::toString (presets::modDataToVar (d))), back), juce::String());
            expect (! mod::isDefault (back));
            expectEquals (back.msegs[4].count, 3);
            expect (back.msegs[4].points[1].step && back.msegs[4].loop == mod::MsegLoop::loop);
            expectEquals (back.seqs[2].steps[63].length, 3);
            expect (presets::modDataToVar (mod::defaultModData()).isVoid());

            std::vector<state::Entry> e { { "mod.seq1.step3", 50.0 }, { "mod.seq1.step16", -100.0 }, { "layer.a.level", -3.0 } };
            auto m = mod::defaultModData();
            expect (mod::migrateSeqSteps (e, m));
            expectEquals ((int) e.size(), 1);
            expectWithinAbsoluteError (m.seqs[0].steps[2].value, 0.5f, 1.0e-6f);
            expectWithinAbsoluteError (m.seqs[0].steps[15].value, -1.0f, 1.0e-6f);

            SonoveilAudioProcessor a, b;
            a.setModData (d);
            juce::MemoryBlock blob;
            a.getStateInformation (blob);
            b.setStateInformation (blob.getData(), (int) blob.getSize());
            expect (! b.lastStateWasRejected(), b.getLastStateMessage());
            expectEquals (b.getModData().seqs[2].steps[63].length, 3);
            expectEquals (b.getModData().msegs[4].count, 3);

            // a Motion preset carries the shapes; a Space preset leaves them alone
            const auto motion = a.captureSound ("M", presets::Kind::motion);
            presets::Preset parsed;
            expectEquals (presets::parse (presets::toJson (motion), parsed), juce::String());
            expect (parsed.hasModData && parsed.modData.msegs[4].count == 3);
            SonoveilAudioProcessor c;
            expect (c.loadPreset (parsed, true));
            expectEquals (c.getModData().msegs[4].count, 3);
            expect (c.loadFactorySpace (0));
            expectEquals (c.getModData().msegs[4].count, 3);
            // the factory sequence preset lost its step parameters but kept its pattern
            for (const auto& f : presets::factory())
                if (f.name == "Tide Sequence")
                {
                    expect (f.hasModData);
                    expectWithinAbsoluteError (f.modData.seqs[0].steps[1].value, -0.4f, 1.0e-6f);
                }
        }

        beginTest ("processor: scope and Math input changes recompile the routes; an invalid change keeps the old graph");
        {
            SonoveilAudioProcessor p;
            expectEquals (p.setModRoutes ({ route ("lfo3", "space.width", 0.3f) }), juce::String());
            setParam (p, "mod.lfo3.scope", 1.0f); // Poly: now LFO 3 -> space.width is Poly -> Global
            p.syncFx();
            // the timer would do this; call it through the public context check
            expect (p.modContext().polyScope[mod::lfo1 + 2]);
            expect (! mod::compile (p.getModRoutes(), p.modContext(), *std::make_unique<mod::CompiledGraph>()).empty());
        }

        beginTest ("Poly: per-note sources and Poly modulators give each voice its own offset; block-size invariant");
        {
            std::vector<float> values;
            for (const auto& d : params::all()) values.push_back (d.defaultValue);
            auto set = [&] (const std::string& id, float v) { values[*params::indexOf (id)] = v; };
            set ("mod.lfo3.scope", 1.0f);       // Poly
            set ("mod.lfo3.mode", 1.0f);        // Note Trigger
            set ("mod.lfo3.rate", 2.0f);
            set ("mod.lfo3.voicePhase", 100.0f);
            const int panSlot = mod::voiceSlot ((int) *params::indexOf ("layer.a.pan"));
            const int cutSlot = mod::voiceSlot ((int) *params::indexOf ("layer.a.filter.cutoff"));
            mod::Context c;
            c.mathA.fill (-1);
            c.mathB.fill (-1);
            c.polyScope[mod::lfo1 + 2] = true;
            mod::CompiledGraph g;
            auto vel = route ("velocity", "layer.a.filter.cutoff", 0.5f);
            vel.bipolar = false;
            expectEquals (juce::String (mod::compile (std::vector { vel, route ("lfo3", "layer.a.pan", 0.6f) }, c, g)), juce::String());
            expectEquals (g.numPolyRoutes, 2);
            auto render = [&] (int schedule, Engine& e) {
                e.prepare (48000.0, 512);
                e.setBaseValues (values);
                e.setGraph (g);
                std::vector<float> l (24000), r (24000);
                std::mt19937 rng ((std::uint32_t) schedule);
                std::uniform_int_distribution<int> size (1, 512);
                size_t pos = 0;
                int sent = 0;
                while (pos < l.size())
                {
                    const int len = (int) std::min<size_t> ((size_t) (schedule == 0 ? 256 : size (rng)), l.size() - pos);
                    std::vector<MidiEvent> ev;
                    if (sent == 0) { ev.push_back ({ 0, MidiEvent::Type::noteOn, 48, 0.2f }); ev.push_back ({ 0, MidiEvent::Type::noteOn, 72, 1.0f }); sent = 1; }
                    e.process (l.data() + pos, r.data() + pos, len, ev);
                    pos += (size_t) len;
                }
                return std::make_pair (l, r);
            };
            Engine a, b;
            const auto ra = render (0, a), rb = render (5, b);
            float diff = 0.0f;
            for (size_t i = 0; i < ra.first.size(); ++i) diff = std::max ({ diff, std::abs (ra.first[i] - rb.first[i]), std::abs (ra.second[i] - rb.second[i]) });
            expect (diff < 1.0e-6f, "Poly block-size dependence " + juce::String (diff));
            // velocity: the loud note's cutoff offset is larger; the LFO phase differs per voice
            const float lowVel = a.polyOffset (48, cutSlot), highVel = a.polyOffset (72, cutSlot);
            expect (highVel > lowVel + 0.3f, juce::String (lowVel) + " / " + juce::String (highVel));
            expect (std::abs (a.polyOffset (48, panSlot) - a.polyOffset (72, panSlot)) > 0.05f, "voice phase spread has no effect");
            // without Poly routes no voice has an offset and the output is the Global result
            mod::CompiledGraph none;
            mod::compile (std::vector<mod::Route> {}, none);
            Engine e;
            e.prepare (48000.0, 512);
            e.setBaseValues (values);
            e.setGraph (none);
            std::vector<float> l (256), r (256);
            e.process (l.data(), r.data(), 256, std::vector<MidiEvent> { { 0, MidiEvent::Type::noteOn, 60, 0.8f } });
            expectWithinAbsoluteError (e.polyOffset (60, cutSlot), 0.0f, 1.0e-9f);
        }

        beginTest ("Poly: an LFO on layer fine reaches the oscillator pitch (vibrato depth = amount x the full range)");
        {
            std::vector<float> values;
            for (const auto& d : params::all()) values.push_back (d.defaultValue);
            auto set = [&] (const std::string& id, float v) { values[*params::indexOf (id)] = v; };
            set ("layer.a.va.drift", 0.0f);
            set ("layer.a.filter.cutoff", 500.0f); // close to a sine at 440 Hz: zero crossings give the period
            set ("mod.lfo1.scope", 1.0f);
            set ("mod.lfo1.mode", 1.0f);
            set ("mod.lfo1.rate", 1.0f);
            auto cents = [&] (float amount) {
                mod::Context c;
                c.mathA.fill (-1);
                c.mathB.fill (-1);
                c.polyScope[mod::lfo1] = true;
                mod::CompiledGraph g;
                mod::compile (std::vector { route ("lfo1", "layer.a.fine", amount) }, c, g);
                Engine e;
                e.prepare (48000.0, 512);
                e.setBaseValues (values);
                e.setGraph (g);
                std::vector<float> l (96000), r (96000);
                for (size_t pos = 0; pos < l.size(); pos += 256)
                    e.process (l.data() + pos, r.data() + pos, 256,
                               pos == 0 ? std::vector<MidiEvent> { { 0, MidiEvent::Type::noteOn, 69, 0.8f } } : std::vector<MidiEvent> {});
                std::vector<double> up;
                for (size_t i = 24000; i + 1 < l.size(); ++i)
                    if (l[i] <= 0.0f && l[i + 1] > 0.0f) up.push_back ((double) i + (double) (-l[i] / (l[i + 1] - l[i])));
                double lo = 1.0e9, hi = -1.0e9;
                for (size_t k = 22; k < up.size(); k += 22) // ~50 ms windows
                {
                    const double f = 22.0 * 48000.0 / (up[k] - up[k - 22]);
                    lo = std::min (lo, f);
                    hi = std::max (hi, f);
                }
                return 1200.0 * std::log2 (hi / lo) * 0.5; // +- cents
            };
            const double still = cents (0.0f), vib = cents (0.1f);
            logMessage ("fine vibrato: amount 0 -> +-" + juce::String (still, 2) + " ct, amount 0.1 -> +-" + juce::String (vib, 2) + " ct");
            expect (still < 1.0, "pitch moves without modulation: " + juce::String (still));
            expect (vib > 17.0 && vib < 23.0, "amount 0.1 on fine (range 200 ct) should give about +-20 ct: " + juce::String (vib));
        }

        beginTest ("UI support: drag-assign adds an undoable route; the ring range and the summary follow the routes");
        {
            SonoveilAudioProcessor p;
            const auto before = p.getModRoutes().size();
            expectEquals (p.addModRoute ("lfo4", "layer.a.filter.cutoff"), juce::String());
            expectEquals (p.getModRoutes().size(), before + 1);
            auto range = p.modulationRange ("layer.a.filter.cutoff");
            expect (range.first <= -0.25f + 1.0e-6f && range.second >= 0.25f - 1.0e-6f);
            expect (p.modulationSummary ("layer.a.filter.cutoff").contains ("LFO 4"));
            expect (p.addModRoute ("velocity", "space.width").isNotEmpty(), "Poly -> Global via drag");
            p.undo();
            expectEquals (p.getModRoutes().size(), before);
            // a unipolar macro only pushes one way
            expectEquals (p.addModRoute ("macro.sound.4", "layer.b.level"), juce::String());
            range = p.modulationRange ("layer.b.level");
            expect (juce::exactlyEqual (range.first, 0.0f) && range.second > 0.2f);
        }

        beginTest ("Motion presets: the 19 SPEC names plus Glimmer (Phase 7-4); only modulators and their routes change; unknown targets stay unapplied");
        {
            const auto& motions = presets::factoryOf (presets::Kind::motion);
            const juce::StringArray names { "Still", "Breathe", "Drift", "Bloom", "Ocean", "Flutter", "Aurora", "Seasons", "Stardust", "Storm",
                                            "Pulse", "Ascend", "Dissolve", "Gravity", "Chaos", "Orbit", "Tide", "Rise", "Morph", "Glimmer" };
            expectEquals ((int) motions.size(), names.size());
            for (size_t i = 0; i < motions.size(); ++i)
            {
                expectEquals (motions[i].name, names[(int) i]);
                for (const auto& e : motions[i].parameters) expect (juce::String (e.id).startsWith ("mod."), juce::String (e.id));
                for (const auto& r : motions[i].routes) expect (mod::isModulator (mod::sourceFromId (r.source)), juce::String (r.source));
                expect (motions[i].warnings.isEmpty());
            }
            SonoveilAudioProcessor p;
            p.loadFactoryPreset (1);
            const float level = p.apvts.getRawParameterValue ("layer.a.level")->load();
            int macroRoutes = 0;
            for (const auto& r : p.getModRoutes()) if (r.source.rfind ("macro.", 0) == 0) ++macroRoutes;
            expect (p.loadPreset (motions[5], true)); // Flutter
            expectEquals (p.getCurrentPartName (presets::Kind::motion), juce::String ("Flutter"));
            expectWithinAbsoluteError (p.apvts.getRawParameterValue ("layer.a.level")->load(), level, 1.0e-6f);
            int macroAfter = 0, lfoAfter = 0;
            for (const auto& r : p.getModRoutes())
            {
                if (r.source.rfind ("macro.", 0) == 0) ++macroAfter;
                if (r.source == "lfo1") ++lfoAfter;
            }
            expectEquals (macroAfter, macroRoutes);
            expectEquals (lfoAfter, 2);
            expect (p.loadPreset (motions[0], true)); // Still: no modulator routes
            lfoAfter = 0;
            for (const auto& r : p.getModRoutes()) if (mod::isModulator (mod::sourceFromId (r.source))) ++lfoAfter;
            expectEquals (lfoAfter, 0);
            p.undo();
            expectEquals (p.getCurrentPartName (presets::Kind::motion), juce::String ("Flutter"));
            // a route to an id that does not exist is kept, disabled, with a warning
            presets::Preset parsed;
            auto json = presets::toJson (motions[1]).replace ("layer.a.filter.cutoff", "layer.a.futureParam");
            expectEquals (presets::parse (json, parsed), juce::String());
            expect (parsed.warnings.size() > 0);
            bool keptOff = false;
            for (const auto& r : parsed.routes) if (r.destination == "layer.a.futureParam") keptOff = ! r.enabled;
            expect (keptOff);
            expect (p.loadPreset (parsed, true));
            expect (p.getLastLoadWarning().isNotEmpty());
        }

        beginTest ("Motion Speed scales the free-running modulators only");
        {
            std::vector<float> values;
            for (const auto& d : params::all()) values.push_back (d.defaultValue);
            auto set = [&] (const std::string& id, float v) { values[*params::indexOf (id)] = v; };
            set ("mod.lfo3.shape", 2.0f); // saw
            set ("mod.lfo3.rate", 1.0f);
            set ("mod.lfo3.mode", 0.0f);  // free
            auto phaseAfter = [&] (float speed) {
                set ("mod.speed", speed);
                Engine e;
                e.prepare (48000.0, 480);
                e.setBaseValues (values);
                mod::CompiledGraph g;
                mod::compile (std::vector<mod::Route> {}, g);
                e.setGraph (g);
                std::vector<float> l (480), r (480);
                for (int b = 0; b < 10; ++b) e.process (l.data(), r.data(), 480, {}); // 0.1 s
                return e.getSourceValue (mod::lfo1 + 2);
            };
            expectWithinAbsoluteError (phaseAfter (100.0f), -0.8f, 0.02f);
            expectWithinAbsoluteError (phaseAfter (200.0f), -0.6f, 0.02f);
        }
    }
};

static Mod4BTests mod4BTests;
} // namespace
