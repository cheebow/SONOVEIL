#include "Core/ParameterRegistry.h"
#include "Plugin/StateIO.h"
#include "Presets/PresetLibrary.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

namespace
{
juce::String str (std::string_view s) { return juce::String (juce::CharPointer_UTF8 (s.data()), s.size()); }

std::vector<float> valuesOf (SonoveilAudioProcessor& p)
{
    std::vector<float> v;
    for (const auto& d : sonoveil::params::all()) v.push_back (p.apvts.getRawParameterValue (str (d.id))->load());
    return v;
}

void randomise (SonoveilAudioProcessor& p, juce::Random& rng)
{
    for (auto* param : p.getParameters()) param->setValueNotifyingHost (rng.nextFloat());
}

juce::MemoryBlock blobFromXml (const juce::String& xmlText)
{
    juce::MemoryBlock b;
    juce::AudioProcessor::copyXmlToBinary (*juce::parseXML (xmlText), b);
    return b;
}

class StateTests final : public juce::UnitTest
{
public:
    StateTests() : juce::UnitTest ("State", "state") {}

    void expectSameValues (const std::vector<float>& a, const std::vector<float>& b)
    {
        expectEquals ((int) a.size(), (int) b.size());
        const auto ds = sonoveil::params::all();
        for (size_t i = 0; i < a.size() && i < b.size(); ++i)
            expectWithinAbsoluteError (a[i], b[i], 1.0e-5f * (ds[i].maxValue - ds[i].minValue), str (ds[i].id));
    }

    void runTest() override
    {
        juce::Random rng (42);

        beginTest ("round trip: random values -> save -> load into a new instance");
        for (int trial = 0; trial < 20; ++trial)
        {
            SonoveilAudioProcessor a, b;
            randomise (a, rng);
            juce::MemoryBlock blob;
            a.getStateInformation (blob);
            b.setStateInformation (blob.getData(), (int) blob.getSize());
            expect (! b.lastStateWasRejected(), b.getLastStateMessage());
            expectSameValues (valuesOf (a), valuesOf (b));
            // Saving the same instance twice is byte-identical (deterministic serialisation).
            // A reload may differ in the last float bit (skewed normalise round trip in
            // juce::NormalisableRange), so cross-instance equality is checked by value above.
            juce::MemoryBlock again;
            a.getStateInformation (again);
            expect (blob == again, "saving twice is not deterministic");
        }

        beginTest ("defaults survive a round trip");
        {
            SonoveilAudioProcessor a, b;
            randomise (b, rng);
            juce::MemoryBlock blob;
            a.getStateInformation (blob);
            b.setStateInformation (blob.getData(), (int) blob.getSize());
            for (size_t i = 0; i < sonoveil::params::all().size(); ++i)
                expectWithinAbsoluteError (valuesOf (b)[i], sonoveil::params::all()[i].defaultValue, 1.0e-4f);
        }

        beginTest ("rejected states leave the current state untouched");
        {
            const juce::String newer = "<SONOVEIL_STATE stateVersion=\"99\"><PARAMS/></SONOVEIL_STATE>";
            const juce::String zero = "<SONOVEIL_STATE stateVersion=\"0\"><PARAMS/></SONOVEIL_STATE>";
            const juce::String noVersion = "<SONOVEIL_STATE><PARAMS/></SONOVEIL_STATE>";
            const juce::String wrongRoot = "<FMLUME_STATE stateVersion=\"1\"/>";
            const juce::String nan = "<SONOVEIL_STATE stateVersion=\"1\"><PARAMS><PARAM id=\"macro.sound.1\" value=\"nan\"/></PARAMS></SONOVEIL_STATE>";
            const juce::String text = "<SONOVEIL_STATE stateVersion=\"1\"><PARAMS><PARAM id=\"macro.sound.1\" value=\"abc\"/></PARAMS></SONOVEIL_STATE>";
            const juce::String dup = "<SONOVEIL_STATE stateVersion=\"1\"><PARAMS><PARAM id=\"macro.fx.2\" value=\"1\"/><PARAM id=\"macro.fx.2\" value=\"2\"/></PARAMS></SONOVEIL_STATE>";
            for (const auto& xml : { newer, zero, noVersion, wrongRoot, nan, text, dup })
            {
                SonoveilAudioProcessor p;
                randomise (p, rng);
                const auto before = valuesOf (p);
                const auto blob = blobFromXml (xml);
                p.setStateInformation (blob.getData(), (int) blob.getSize());
                expect (p.lastStateWasRejected(), "should reject: " + xml);
                expectSameValues (before, valuesOf (p));
            }
            // garbage / empty bytes
            SonoveilAudioProcessor p;
            randomise (p, rng);
            const auto before = valuesOf (p);
            const char garbage[] = "definitely not a state";
            p.setStateInformation (garbage, (int) sizeof (garbage));
            expect (p.lastStateWasRejected());
            p.setStateInformation (nullptr, 0);
            expect (p.lastStateWasRejected());
            expectSameValues (before, valuesOf (p));
        }

        beginTest ("tolerated: unknown ids ignored, missing -> default, out of range clamped");
        {
            const juce::String xml = "<SONOVEIL_STATE stateVersion=\"1\"><PARAMS>"
                                     "<PARAM id=\"future.param\" value=\"3\"/>"
                                     "<PARAM id=\"macro.sound.3\" value=\"500\"/>"
                                     "<PARAM id=\"master.outputGainDb\" value=\"-6\"/>"
                                     "</PARAMS></SONOVEIL_STATE>";
            SonoveilAudioProcessor p;
            randomise (p, rng);
            const auto blob = blobFromXml (xml);
            p.setStateInformation (blob.getData(), (int) blob.getSize());
            expect (! p.lastStateWasRejected(), p.getLastStateMessage());
            expectWithinAbsoluteError (p.apvts.getRawParameterValue ("macro.sound.3")->load(), 100.0f, 1.0e-4f);
            expectWithinAbsoluteError (p.apvts.getRawParameterValue ("master.outputGainDb")->load(), -6.0f, 1.0e-3f);
            expectWithinAbsoluteError (p.apvts.getRawParameterValue ("macro.fx.8")->load(), 50.0f, 1.0e-4f);
            // reported: the unknown id and the clamped value; not reported: the missing parameters, which
            // silently take their defaults (a state saved before a parameter existed, user 2026-11-29)
            const auto message = p.getLastStateMessage();
            expect (message.contains ("future.param") && message.contains ("macro.sound.3"), message);
            expect (! message.contains ("missing parameter"), message);
        }

        beginTest ("a state from before Chord Smoothing loads without a message");
        {
            SonoveilAudioProcessor a, b;
            juce::MemoryBlock blob;
            a.getStateInformation (blob);
            auto xml = juce::AudioProcessor::getXmlFromBinary (blob.getData(), (int) blob.getSize());
            expect (xml != nullptr);
            if (auto* params = xml->getChildByName ("PARAMS"))
                for (auto* e = params->getFirstChildElement(); e != nullptr;)
                {
                    auto* next = e->getNextElement();
                    if (e->getStringAttribute ("id").startsWith ("voice.chordSmooth")) params->removeChildElement (e, true);
                    e = next;
                }
            juce::MemoryBlock old;
            juce::AudioProcessor::copyXmlToBinary (*xml, old);
            b.apvts.getParameter ("voice.chordSmooth")->setValueNotifyingHost (1.0f);
            b.setStateInformation (old.getData(), (int) old.getSize());
            expect (! b.lastStateWasRejected());
            expect (b.getLastStateMessage().isEmpty(), b.getLastStateMessage());
            expectWithinAbsoluteError (b.apvts.getRawParameterValue ("voice.chordSmooth")->load(), 0.0f, 1.0e-6f);
        }

        beginTest ("factory presets: all parse strictly, load, and survive a state round trip");
        {
            expectEquals (sonoveil::presets::factoryErrors().joinIntoString ("\n"), juce::String());
            const auto& f = sonoveil::presets::factory();
            expect (f.size() >= 7, "factory preset count " + juce::String ((int) f.size()));
            for (int i = 0; i < (int) f.size(); ++i)
            {
                SonoveilAudioProcessor a, b;
                expect (a.loadFactoryPreset (i), f[(size_t) i].name);
                expectEquals (a.getCurrentPresetName(), f[(size_t) i].name);
                juce::MemoryBlock blob;
                a.getStateInformation (blob);
                b.setStateInformation (blob.getData(), (int) blob.getSize());
                expectEquals (b.getCurrentPresetName(), f[(size_t) i].name);
                expectEquals (b.getCurrentPresetIndex(), i);
                expectSameValues (valuesOf (a), valuesOf (b));
            }
            sonoveil::presets::Preset p;
            expect (sonoveil::presets::parse (R"({"schemaVersion":1,"uuid":"x","kind":"fullSound","name":"Typo","payload":{"parameters":{"layer.a.levle":0}}})", p).isNotEmpty(),
                    "unknown ids must be rejected");
            expect (sonoveil::presets::parse (R"({"schemaVersion":2,"uuid":"x","kind":"fullSound","name":"Future","payload":{}})", p).isNotEmpty(),
                    "future schema must be rejected");
        }

        beginTest ("Core validation directly");
        {
            using namespace sonoveil::state;
            expect (! validate (2, {}).ok);
            expect (validate (1, {}).ok);
            expectEquals ((int) validate (1, {}).warnings.size(), (int) sonoveil::params::all().size());
        }
    }
};

static StateTests stateTests;
} // namespace
