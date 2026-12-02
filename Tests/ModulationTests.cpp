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
    }
};

static ModulationTests modulationTests;
} // namespace
