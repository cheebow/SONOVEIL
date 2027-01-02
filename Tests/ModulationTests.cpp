// Modulation graph (SPEC §9.1): compile errors and cycle rejection, base values untouched,
// LFO / macro sources, tempo-synced LFO determinism, routes in host state.
#include "Core/ModRouting.h"
#include "Core/ParameterRegistry.h"
#include "DSP/Engine.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

namespace
{
using namespace sonoveil;

mod::Route route (const char* src, const char* dest, float amount, const char* via = "")
{
    mod::Route r;
    r.source = src;
    r.destination = dest;
    r.via = via;
    r.amount = amount;
    return r;
}

float paramValue (SonoveilAudioProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }
void setParam (SonoveilAudioProcessor& p, const char* id, float v)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (v));
}

// M10-RT-3A: renders of 60 blocks x 256 samples compared sample by sample from `from` on (`settled`: the last 20 blocks)
constexpr size_t settled = 40 * 256;
float maxDifference (const std::vector<float>& a, const std::vector<float>& b, size_t from)
{
    float d = 0.0f;
    for (size_t k = from; k < a.size(); ++k) d = std::max (d, std::abs (a[k] - b[k]));
    return d;
}
double rms (const std::vector<float>& x)
{
    double sum = 0.0;
    for (const float v : x) sum += (double) v * (double) v;
    return std::sqrt (sum / (double) x.size());
}

// Renders `blocks` x 256 samples with one held note; returns per-block RMS.
std::vector<double> renderBlocks (SonoveilAudioProcessor& p, int blocks)
{
    p.setPlayConfigDetails (0, 2, 48000.0, 256);
    p.prepareToPlay (48000.0, 256);
    std::vector<double> rms;
    juce::AudioBuffer<float> b (2, 256);
    for (int k = 0; k < blocks; ++k)
    {
        juce::MidiBuffer midi;
        if (k == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
        b.clear();
        p.processBlock (b, midi);
        rms.push_back (b.getRMSLevel (0, 0, 256));
    }
    return rms;
}

class ModulationTests final : public juce::UnitTest
{
public:
    ModulationTests() : juce::UnitTest ("Modulation", "mod") {}

    void runTest() override
    {
        beginTest ("compile: errors are reported, cycles rejected, valid chains ordered");
        {
            mod::CompiledGraph g;
            expect (! mod::compile (std::vector { route ("nope", "layer.a.level", 0.5f) }, g).empty());
            expect (! mod::compile (std::vector { route ("lfo1", "layer.a.nope", 0.5f) }, g).empty());
            expect (! mod::compile (std::vector { route ("lfo1", "layer.a.engine", 0.5f) }, g).empty(), "structural destination");
            expect (! mod::compile (std::vector { route ("lfo1", "mod.lfo1.rate", 0.5f) }, g).empty(), "self cycle");
            expect (! mod::compile (std::vector { route ("lfo1", "mod.lfo2.rate", 0.5f), route ("lfo2", "mod.lfo1.rate", 0.5f) }, g).empty(), "2-cycle");
            expect (! mod::compile (std::vector { route ("macro.sound.1", "macro.sound.2", 0.5f), route ("macro.sound.2", "macro.sound.1", 0.5f) }, g).empty(), "macro cycle");
            expect (! mod::compile (std::vector { route ("lfo1", "layer.a.level", 0.5f, "lfo2"), route ("lfo1", "mod.lfo2.rate", 0.1f), route ("lfo2", "mod.lfo1.rate", 0.1f) }, g).empty(), "cycle through via");

            const auto ok = mod::compile (std::vector { route ("lfo1", "layer.a.filter.cutoff", 0.3f), route ("lfo2", "mod.lfo1.rate", 0.2f) }, g);
            expectEquals (juce::String (ok), juce::String());
            expectEquals (g.numRoutes, 2);
            int posLfo1 = -1, posLfo2 = -1;
            for (int i = 0; i < g.numSteps; ++i)
            {
                if (g.steps[(size_t) i].node == mod::lfo1) posLfo1 = i;
                if (g.steps[(size_t) i].node == mod::lfo2) posLfo2 = i;
            }
            expect (posLfo2 >= 0 && posLfo2 < posLfo1, "lfo2 must be evaluated before lfo1");

            // a failed compile leaves the previous graph untouched
            const int before = g.numRoutes;
            expect (! mod::compile (std::vector { route ("lfo1", "mod.lfo1.rate", 0.5f) }, g).empty());
            expectEquals (g.numRoutes, before);
        }

        beginTest ("LFO -> layer level moves the sound; the base value is never written");
        {
            SonoveilAudioProcessor p;
            setParam (p, "layer.a.va.osc1.wave", 0.0f); // sine
            setParam (p, "mod.lfo1.rate", 2.0f);
            setParam (p, "mod.lfo1.shape", 3.0f);       // square
            const float baseLevel = paramValue (p, "layer.a.level");
            expectEquals (p.setModRoutes ({ route ("lfo1", "layer.a.level", -0.6f) }), juce::String());
            const auto rms = renderBlocks (p, 200); // ~1 s: two LFO cycles
            double lo = 1.0e9, hi = 0.0;
            for (size_t k = 20; k < rms.size(); ++k) { lo = std::min (lo, rms[k]); hi = std::max (hi, rms[k]); }
            expect (hi > lo * 4.0, "level should swing: lo " + juce::String (lo) + " hi " + juce::String (hi));
            expectEquals (paramValue (p, "layer.a.level"), baseLevel);
        }

        beginTest ("macro as a source: macro 1 at 100 % closes the filter through a route");
        {
            auto brightness = [&] (float macro) {
                SonoveilAudioProcessor p;
                setParam (p, "layer.a.filter.type", 1.0f); // LP24
                setParam (p, "macro.sound.1", macro);
                expectEquals (p.setModRoutes ({ route ("macro.sound.1", "layer.a.filter.cutoff", -0.9f, "") }), juce::String());
                const auto rms = renderBlocks (p, 60);
                return rms.back();
            };
            const double open = brightness (0.0f), closed = brightness (100.0f);
            expect (closed < open * 0.5, "open " + juce::String (open) + " closed " + juce::String (closed));
        }

        beginTest ("tempo-synced LFO depends only on the song position");
        {
            auto params = std::vector<float>();
            for (const auto& d : params::all()) params.push_back (d.defaultValue);
            const auto i = [] (const char* id) { return *params::indexOf (id); };
            params[i ("mod.lfo1.sync")] = 1.0f;
            params[i ("mod.lfo1.division")] = 2.0f; // 1/4 = 1 beat per cycle
            params[i ("mod.lfo1.shape")] = 2.0f;    // saw: value = phase
            auto valueAt = [&] (double ppqStart, int blocks) {
                dsp::Engine e;
                e.prepare (48000.0, 256);
                e.setBaseValues (params);
                float out[256], out2[256];
                double ppq = ppqStart;
                for (int k = 0; k < blocks; ++k)
                {
                    e.setTransport (120.0, ppq, true);
                    e.process (out, out2, 256, {});
                    ppq += 256.0 / 48000.0 * 2.0; // 120 BPM = 2 beats / s
                }
                return e.getSourceValue (mod::lfo1);
            };
            // start at ppq 0 and run 30 blocks, or jump straight to the same position
            const double target = 29.0 * 256.0 / 48000.0 * 2.0;
            const float continuous = valueAt (0.0, 30);
            const float jumped = valueAt (target, 1);
            expectWithinAbsoluteError (continuous, jumped, 1.0e-3f);
        }

        beginTest ("step sequencer source: alternating steps move the routed level per step");
        {
            SonoveilAudioProcessor p;
            setParam (p, "layer.a.va.osc1.wave", 0.0f);
            setParam (p, "mod.seq1.rate", 2.0f);    // 1/16 = 125 ms at the default 120 BPM
            setParam (p, "mod.seq1.length", 2.0f);
            auto data = p.getModData();          // step values are modulation data since Phase 4B (D-042)
            data.seqs[0].steps[0].value = 1.0f;
            data.seqs[0].steps[1].value = -1.0f;
            p.setModData (data);
            expectEquals (p.setModRoutes ({ route ("seq1", "layer.a.level", 0.5f) }), juce::String());
            const auto rms = renderBlocks (p, 120); // 640 ms, 256-sample blocks (5.33 ms)
            // step k covers blocks [k * 23.4, (k + 1) * 23.4)
            const double high = rms[(size_t) (2 * 23.4 + 10)], low = rms[(size_t) (3 * 23.4 + 10)];
            expect (high > low * 3.0, "high " + juce::String (high) + " low " + juce::String (low));
            expect (! mod::compile (std::vector { route ("seq1", "mod.seq1.glide", 0.5f) }, *std::make_unique<mod::CompiledGraph>()).empty(), "seq1 self cycle");
        }

        beginTest ("XY axes are sources; an axis routed to itself is a cycle");
        {
            mod::CompiledGraph g;
            expect (! mod::compile (std::vector { route ("xy.1.x", "xy.1.x", 0.5f) }, g).empty());
            auto levelWith = [&] (float x) {
                SonoveilAudioProcessor p;
                setParam (p, "layer.a.va.osc1.wave", 0.0f);
                setParam (p, "xy.1.x", x);
                auto r = route ("xy.1.x", "layer.a.level", -0.8f);
                r.bipolar = false;
                expectEquals (p.setModRoutes ({ r }), juce::String());
                return renderBlocks (p, 60).back();
            };
            expect (levelWith (100.0f) < levelWith (0.0f) * 0.3, "XY X at 100 % lowers the level");
        }

        beginTest ("routes survive a state round trip; a bad route in a state is switched off or left out, the state still loads");
        {
            SonoveilAudioProcessor a, b;
            expectEquals (a.setModRoutes ({ route ("lfo1", "layer.a.filter.cutoff", 0.25f), route ("modWheel", "layer.a.level", -0.5f, "lfo2") }), juce::String());
            juce::MemoryBlock blob;
            a.getStateInformation (blob);
            b.setStateInformation (blob.getData(), (int) blob.getSize());
            expect (! b.lastStateWasRejected(), b.getLastStateMessage());
            expectEquals ((int) b.getModRoutes().size(), 2);
            expectEquals (juce::String (b.getModRoutes()[1].via), juce::String ("lfo2"));
            expectWithinAbsoluteError (b.getModRoutes()[0].amount, 0.25f, 1.0e-6f);

            const juce::String xml = "<SONOVEIL_STATE stateVersion=\"1\"><ROUTES><ROUTE source=\"lfo1\" destination=\"mod.lfo1.rate\" amount=\"0.5\"/></ROUTES><PARAMS/></SONOVEIL_STATE>";
            juce::MemoryBlock bad;
            juce::AudioProcessor::copyXmlToBinary (*juce::parseXML (xml), bad);
            b.setStateInformation (bad.getData(), (int) bad.getSize());
            // one route that cannot run must not cost the project its sound: the state loads, the route is kept but off
            expect (! b.lastStateWasRejected(), b.getLastStateMessage());
            expectEquals ((int) b.getModRoutes().size(), 1);
            expect (! b.getModRoutes()[0].enabled, "the cyclic route is switched off");
            expect (b.getLastStateMessage().contains ("switched off"), b.getLastStateMessage());

            // an id this build does not know (another build's source) is left out; the good route and the values stay
            const juce::String xml2 = "<SONOVEIL_STATE stateVersion=\"1\"><ROUTES>"
                                      "<ROUTE source=\"lfo99\" destination=\"layer.a.level\" amount=\"0.5\"/>"
                                      "<ROUTE source=\"lfo1\" destination=\"no.such.parameter\" amount=\"0.5\"/>"
                                      "<ROUTE source=\"lfo1\" destination=\"layer.a.level\" amount=\"nan\"/>"
                                      "<ROUTE source=\"lfo2\" destination=\"layer.a.filter.cutoff\" amount=\"0.3\"/>"
                                      "</ROUTES><PARAMS><PARAM id=\"layer.a.level\" value=\"-9\"/></PARAMS></SONOVEIL_STATE>";
            juce::MemoryBlock mixed;
            juce::AudioProcessor::copyXmlToBinary (*juce::parseXML (xml2), mixed);
            b.setStateInformation (mixed.getData(), (int) mixed.getSize());
            expect (! b.lastStateWasRejected(), b.getLastStateMessage());
            expectEquals ((int) b.getModRoutes().size(), 2);
            expect (! b.getModRoutes()[0].enabled && juce::exactlyEqual (b.getModRoutes()[0].amount, 0.0f), "the unreadable amount: kept, off");
            expect (b.getModRoutes()[1].enabled && juce::String (b.getModRoutes()[1].source) == "lfo2");
            expectWithinAbsoluteError (b.apvts.getRawParameterValue ("layer.a.level")->load(), -9.0f, 1.0e-4f);
            expect (b.getLastStateMessage().contains ("left out"), b.getLastStateMessage());
        }

        beginTest ("M10-RT-3A: a note in the block that takes a new sound starts the new sound's layers (engine)");
        {
            // Before the fix, events at the start of the first block after snapBaseValues() were handled before the first
            // control tick refreshed the engine's values: that one note started the old sound's layers, engine and unison.
            constexpr int block = 256, before = 20, after = 60;
            const auto i = [] (const char* id) { return *params::indexOf (id); };
            auto oldSound = std::vector<float>();
            for (const auto& d : params::all()) oldSound.push_back (d.defaultValue);
            for (const char* id : { "layer.b.enabled", "layer.c.enabled", "layer.d.enabled" }) oldSound[i (id)] = 0.0f;
            oldSound[i ("layer.a.enabled")] = 1.0f;
            // (0 = the new sound was there from the start, 1 = note in the block that takes it, 2 = note one block later)
            const auto run = [&] (const std::vector<float>& newSound, int mode)
            {
                dsp::Engine e;
                e.prepare (48000.0, block);
                std::vector<float> out ((size_t) (after * block)), right ((size_t) block);
                const auto& first = mode == 0 ? newSound : oldSound;
                for (int k = 0; k < before; ++k) { e.setBaseValues (first); e.process (out.data(), right.data(), block, {}); }
                if (mode != 0) e.snapBaseValues();
                if (mode == 2) { e.setBaseValues (newSound); e.process (out.data(), right.data(), block, {}); }
                const dsp::MidiEvent on { 0, dsp::MidiEvent::Type::noteOn, 60, 0.8f };
                for (int k = 0; k < after; ++k)
                {
                    e.setBaseValues (newSound);
                    e.process (out.data() + (size_t) (k * block), right.data(), block, k == 0 ? std::span<const dsp::MidiEvent> (&on, 1) : std::span<const dsp::MidiEvent>());
                }
                return out;
            };
            struct Case { const char* name; std::vector<float> sound; };
            std::vector<Case> cases;
            {
                auto s = oldSound; // another layer, another engine
                s[i ("layer.a.enabled")] = 0.0f;
                s[i ("layer.b.enabled")] = 1.0f;
                s[i ("layer.b.engine")] = 1.0f; // FM
                cases.push_back ({ "layer A (VA) -> layer B (FM)", s });
                s = oldSound; // the same layer with another engine
                s[i ("layer.a.engine")] = 4.0f; // Additive
                cases.push_back ({ "layer A: VA -> Additive", s });
                s = oldSound; // a second layer on top
                s[i ("layer.c.enabled")] = 1.0f;
                s[i ("layer.c.engine")] = 2.0f; // Wavetable
                s[i ("layer.c.transpose")] = 12.0f;
                cases.push_back ({ "layer A -> layers A + C", s });
                s = oldSound; // the old sound's only layer does not play this key in the new one
                s[i ("layer.a.keyHigh")] = 48.0f;
                s[i ("layer.b.enabled")] = 1.0f;
                s[i ("layer.b.keyLow")] = 49.0f;
                cases.push_back ({ "key split", s });
            }
            for (const auto& c : cases)
            {
                const auto fresh = run (c.sound, 0), same = run (c.sound, 1), next = run (c.sound, 2);
                const auto info = juce::String (c.name) + ": same block - next block " + juce::String (maxDifference (same, next, 0), 6)
                                  + ", settled: same block - from the start " + juce::String (maxDifference (same, fresh, settled), 6);
                expect (rms (fresh) > 0.05, info);
                // the note one block later is the engine's behaviour so far (a layer that was off fades in at the mix)
                expect (maxDifference (next, fresh, settled) < 1.0e-4f, info);
                // the note in the block of the switch: the same layers as one block later, and the new sound once settled
                // (before the fix: 0.18 .. 0.25 for both, with a sound of peak 0.2 .. 0.25)
                expect (maxDifference (same, next, 0) < 0.05f, info);
                expect (maxDifference (same, fresh, settled) < 1.0e-4f, info);
                if (maxDifference (next, fresh, 0) == 0.0f) expect (maxDifference (same, fresh, 0) == 0.0f, info + " (no fade involved: the same samples)");
            }
        }

        beginTest ("M10-RT-3A: a note in the block that takes a loaded state plays the loaded sound (processor)");
        {
            constexpr int block = 256, before = 20, after = 60;
            juce::MemoryBlock state; // layer B (FM) only; the sound before it is layer A (VA) only
            const auto makeOld = [] (SonoveilAudioProcessor& p)
            {
                for (const char* id : { "layer.b.enabled", "layer.c.enabled", "layer.d.enabled" }) setParam (p, id, 0.0f);
                setParam (p, "layer.a.enabled", 1.0f);
                setParam (p, "fx.bypassAll", 1.0f);
            };
            {
                SonoveilAudioProcessor source;
                makeOld (source);
                setParam (source, "layer.a.enabled", 0.0f);
                setParam (source, "layer.b.enabled", 1.0f);
                setParam (source, "layer.b.engine", 1.0f);
                source.getStateInformation (state);
            }
            // (0 = the state was there before prepareToPlay, 1 = note in the block that takes it, 2 = note one block later,
            //  3 = the state, then prepareToPlay again, then the note in the first block)
            const auto run = [&] (int mode)
            {
                SonoveilAudioProcessor p;
                if (mode == 0) p.setStateInformation (state.getData(), (int) state.getSize()); else makeOld (p);
                p.setPlayConfigDetails (0, 2, 48000.0, block);
                p.prepareToPlay (48000.0, block);
                std::vector<float> out;
                juce::AudioBuffer<float> b (2, block);
                juce::MidiBuffer midi;
                for (int k = 0; k < before; ++k) { b.clear(); p.processBlock (b, midi); }
                if (mode != 0) p.setStateInformation (state.getData(), (int) state.getSize());
                if (mode == 2) { b.clear(); p.processBlock (b, midi); }
                if (mode == 3) p.prepareToPlay (48000.0, block);
                for (int k = 0; k < after; ++k)
                {
                    midi.clear();
                    if (k == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
                    b.clear();
                    p.processBlock (b, midi);
                    out.insert (out.end(), b.getReadPointer (0), b.getReadPointer (0) + block);
                }
                return out;
            };
            const auto fresh = run (0), same = run (1), next = run (2);
            const auto info = "same block - next block " + juce::String (maxDifference (same, next, 0), 6)
                              + ", settled: same block - before prepare " + juce::String (maxDifference (same, fresh, settled), 6);
            expect (rms (fresh) > 0.05, info);
            expect (maxDifference (next, fresh, settled) < 1.0e-4f, info);
            expect (maxDifference (same, next, 0) < 0.05f, info);
            expect (maxDifference (same, fresh, settled) < 1.0e-4f, info);
            const auto prepared = run (3);
            expect (maxDifference (prepared, fresh, settled) < 1.0e-4f, "after prepareToPlay: settled difference " + juce::String (maxDifference (prepared, fresh, settled), 6));
        }
    }
};

static ModulationTests modulationTests;
} // namespace
