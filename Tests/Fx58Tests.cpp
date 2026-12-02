// Phase 5-8 tests: FX chain / slot presets (D-054). A chain is written at a canonical place (Master
// slots 1..n in processing order, empty slots skipped) and moved to the bus chosen when loading; a slot
// preset likewise to the chosen slot. Routes into the effects and the patterns move with them.
#include "Core/FxTypes.h"
#include "PluginProcessor.h"
#include "Presets/PresetLibrary.h"

#include <juce_core/juce_core.h>

#include <algorithm>

namespace
{
using namespace sonoveil;
using fx::Type;

void setP (SonoveilAudioProcessor& p, const std::string& id, float physical)
{
    auto* prm = p.apvts.getParameter (juce::String (id));
    prm->setValueNotifyingHost (prm->convertTo0to1 (physical));
}
float get (SonoveilAudioProcessor& p, const std::string& id) { return p.apvts.getRawParameterValue (juce::String (id))->load(); }

class Fx58Tests final : public juce::UnitTest
{
public:
    Fx58Tests() : juce::UnitTest ("FX Phase 5-8", "SONOVEIL") {}

    void runTest() override
    {
        beginTest ("chain: captured in processing order without empty slots; moved to Send A; routes and patterns follow; JSON round trip");
        {
            SonoveilAudioProcessor a;
            // Master: slot 2 Chorus, slot 5 Trance Gate, slot 7 Hall; run order 7, 2, 5 (others empty)
            setP (a, "fx.master.2.type", (float) Type::chorus);
            setP (a, "fx.master.5.type", (float) Type::tranceGate);
            setP (a, "fx.master.7.type", (float) Type::hall);
            setP (a, "fx.master.7.mix", 35.0f);
            int order[8] = { 6, 1, 4, 0, 2, 3, 5, 7 };
            setP (a, "fx.master.order", (float) fx::encodeOrder (order, 8));
            auto d = a.getFxData();
            d.slots[(size_t) fx::firstSlot[fx::busMaster] + 4].custom = true;
            d.slots[(size_t) fx::firstSlot[fx::busMaster] + 4].steps.fill (0.25f);
            a.setFxData (d);
            expect (a.setModRoutes ({ { "macro.fx.1", "fx.master.7.mix", "", 0.5f, true, true, 0 }, { "macro.fx.3", "layer.a.pan", "", 0.2f, true, true, 0 } }).isEmpty());

            const auto chain = a.captureFxChain (fx::busMaster, "Test Chain");
            presets::Preset parsed;
            expect (presets::parse (presets::toJson (chain), parsed).isEmpty(), presets::parse (presets::toJson (chain), parsed));
            expect (parsed.kind == presets::Kind::fxChain);
            auto value = [&parsed] (const char* id) {
                for (const auto& e : parsed.parameters) if (e.id == id) return e.value;
                return -1.0;
            };
            expectEquals ((int) std::lround (value ("fx.master.1.type")), (int) Type::hall);
            expectEquals ((int) std::lround (value ("fx.master.2.type")), (int) Type::chorus);
            expectEquals ((int) std::lround (value ("fx.master.3.type")), (int) Type::tranceGate);
            expectEquals ((int) std::lround (value ("fx.master.4.type")), -1); // empty slots are not part of the chain
            expectEquals ((int) parsed.routes.size(), 1);
            expectEquals (juce::String (parsed.routes[0].destination), juce::String ("fx.master.1.mix"));
            expect (parsed.fxData.slots[(size_t) fx::firstSlot[fx::busMaster] + 2].custom);

            SonoveilAudioProcessor b;
            setP (b, "fx.sendA.4.type", (float) Type::plate);  // replaced (the chain owns the whole bus)
            setP (b, "fx.master.1.type", (float) Type::limiter); // another bus: untouched
            presets::PartTarget toSendA;
            toSendA.bus = fx::busSendA;
            expect (b.loadPreset (parsed, true, toSendA), b.getLastLoadWarning());
            expectEquals (juce::roundToInt (get (b, "fx.sendA.1.type")), (int) Type::hall);
            expectWithinAbsoluteError (get (b, "fx.sendA.1.mix"), 35.0f, 1.0e-3f);
            expectEquals (juce::roundToInt (get (b, "fx.sendA.2.type")), (int) Type::chorus);
            expectEquals (juce::roundToInt (get (b, "fx.sendA.3.type")), (int) Type::tranceGate);
            expectEquals (juce::roundToInt (get (b, "fx.sendA.4.type")), (int) Type::off);
            expectEquals (juce::roundToInt (get (b, "fx.sendA.order")), 0);
            expectEquals (juce::roundToInt (get (b, "fx.master.1.type")), (int) Type::limiter);
            expect (std::any_of (b.getModRoutes().begin(), b.getModRoutes().end(), [] (auto& r) { return r.destination == "fx.sendA.1.mix"; }));
            const auto& moved = b.getFxData().slots[(size_t) fx::firstSlot[fx::busSendA] + 2];
            expect (moved.custom);
            expectWithinAbsoluteError (moved.steps[10], 0.25f, 1.0e-6f);
            b.undo();
            expectEquals (juce::roundToInt (get (b, "fx.sendA.4.type")), (int) Type::plate);
        }

        beginTest ("chain: more effects than the bus has slots is refused (state unchanged); empty positions beyond it are fine");
        {
            SonoveilAudioProcessor a;
            for (int k = 1; k <= 5; ++k) setP (a, "fx.master." + std::to_string (k) + ".type", (float) Type::chorus);
            const auto five = a.captureFxChain (fx::busMaster, "Five");
            SonoveilAudioProcessor b;
            setP (b, "fx.b.1.type", (float) Type::phaser);
            presets::PartTarget toB;
            toB.bus = fx::busB;
            expect (! b.loadPreset (five, true, toB));
            expect (b.getLastLoadWarning().contains ("5 effects"), b.getLastLoadWarning());
            expectEquals (juce::roundToInt (get (b, "fx.b.1.type")), (int) Type::phaser);
            setP (a, "fx.master.5.type", 0.0f);
            expect (b.loadPreset (a.captureFxChain (fx::busMaster, "Four"), true, toB));
            expectEquals (juce::roundToInt (get (b, "fx.b.4.type")), (int) Type::chorus);
        }

        beginTest ("slot: one slot with its pattern and route moved to another slot; the rest of that bus untouched");
        {
            SonoveilAudioProcessor a;
            setP (a, "fx.master.3.type", (float) Type::volumeShaper);
            setP (a, "fx.master.3.p3", 0.8f);
            auto d = a.getFxData();
            d.slots[(size_t) fx::firstSlot[fx::busMaster] + 2].custom = true;
            d.slots[(size_t) fx::firstSlot[fx::busMaster] + 2].steps.fill (0.6f);
            a.setFxData (d);
            expect (a.setModRoutes ({ { "macro.fx.5", "fx.master.3.p3", "", 0.3f, true, true, 0 } }).isEmpty());
            const auto slot = a.captureFxSlot (fx::firstSlot[fx::busMaster] + 2, "Shaper");
            presets::Preset parsed;
            expect (presets::parse (presets::toJson (slot), parsed).isEmpty());
            expect (parsed.kind == presets::Kind::fxSlot);

            SonoveilAudioProcessor b;
            setP (b, "fx.b.1.type", (float) Type::phaser);
            presets::PartTarget toB2;
            toB2.slot = fx::firstSlot[fx::busB] + 1;
            expect (b.loadPreset (parsed, true, toB2));
            expectEquals (juce::roundToInt (get (b, "fx.b.2.type")), (int) Type::volumeShaper);
            expectWithinAbsoluteError (get (b, "fx.b.2.p3"), 0.8f, 1.0e-5f);
            expectEquals (juce::roundToInt (get (b, "fx.b.1.type")), (int) Type::phaser);
            expect (b.getFxData().slots[(size_t) fx::firstSlot[fx::busB] + 1].custom);
            expectEquals (juce::String (b.getModRoutes().at (0).destination), juce::String ("fx.b.2.p3"));
        }

        beginTest ("parse: a chain / slot file holds only its canonical place");
        {
            auto doc = [] (const char* kind, const char* id) {
                return juce::String ("{\"schemaVersion\":1,\"uuid\":\"x\",\"kind\":\"") + kind + "\",\"name\":\"n\",\"payload\":{\"parameters\":{\"" + id + "\":1}}}";
            };
            presets::Preset p;
            expect (presets::parse (doc ("fxChain", "fx.master.8.type"), p).isEmpty());
            expect (presets::parse (doc ("fxChain", "fx.sendA.1.type"), p).isNotEmpty());
            expect (presets::parse (doc ("fxChain", "fx.master.order"), p).isNotEmpty());
            expect (presets::parse (doc ("fxSlot", "fx.master.1.type"), p).isEmpty());
            expect (presets::parse (doc ("fxSlot", "fx.master.2.type"), p).isNotEmpty());
            expect (presets::parse (doc ("fxSlot", "mod.lfo8.rate"), p).isNotEmpty()); // only with a route from LFO 8
        }

        beginTest ("factory templates (Bloom, Dissolve, Halo, Drift, Freeze): parse; load onto Master and a 4-slot bus");
        {
            expect (presets::factoryErrors().isEmpty(), presets::factoryErrors().joinIntoString ("; "));
            const auto& chains = presets::factoryOf (presets::Kind::fxChain);
            expectEquals ((int) chains.size(), 5);
            for (const auto& c : chains)
                for (const int bus : { (int) fx::busMaster, (int) fx::busA })
                {
                    SonoveilAudioProcessor p;
                    presets::PartTarget t;
                    t.bus = bus;
                    expect (p.loadPreset (c, false, t), c.name + ": " + p.getLastLoadWarning());
                    expect (get (p, fx::slotParamId (fx::firstSlot[(size_t) bus], "type")) > 0.5f, c.name);
                }
        }

        beginTest ("factory FX presets (Frozen Air ... Cinematic Air): twenty (SPEC §12, Phase 7-4), each loads and sets every bus");
        {
            const auto& all = presets::factoryOf (presets::Kind::fx);
            expectEquals ((int) all.size(), 20);
            for (const auto& f : all)
            {
                SonoveilAudioProcessor p;
                p.loadFactoryPreset (6);
                expect (p.loadPreset (f, false), f.name + ": " + p.getLastLoadWarning());
                expect (get (p, "fx.sendA.1.type") > 0.5f, f.name);
                expect (get (p, "fx.master.1.type") > 0.5f, f.name);
                expectEquals (p.getCurrentPartName (presets::Kind::fx), f.name);
            }
        }

        beginTest ("user library: chain and slot presets saved, rescanned, overwritten by name");
        {
            const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sonoveil_fx58_" + juce::String (juce::Random::getSystemRandom().nextInt()));
            SonoveilAudioProcessor::userLibraryRootOverride = root;
            {
                SonoveilAudioProcessor a;
                setP (a, "fx.master.1.type", (float) Type::hall);
                expect (a.saveUserPart (a.captureFxChain (fx::busMaster, "My Chain")).isEmpty());
                expect (a.saveUserPart (a.captureFxSlot (fx::firstSlot[fx::busMaster], "My Slot")).isEmpty());
                expect (a.saveUserPart (a.captureFxChain (fx::busMaster, "My Chain")).isEmpty()); // overwrite
                a.userLibrary().rescan();
                int chains = 0, slots = 0;
                for (const auto& p : a.userLibrary().presets())
                {
                    chains += p.kind == presets::Kind::fxChain;
                    slots += p.kind == presets::Kind::fxSlot;
                }
                expectEquals (chains, 1);
                expectEquals (slots, 1);
            }
            SonoveilAudioProcessor::userLibraryRootOverride = juce::File();
            root.deleteRecursively();
        }
    }
};

static Fx58Tests fx58Tests;
} // namespace
