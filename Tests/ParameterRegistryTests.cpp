#include "Core/ParameterRegistry.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

#include <set>

namespace
{
juce::String str (std::string_view s) { return juce::String (juce::CharPointer_UTF8 (s.data()), s.size()); }

class ParameterRegistryTests final : public juce::UnitTest
{
public:
    ParameterRegistryTests() : juce::UnitTest ("Parameter registry", "core") {}

    void runTest() override
    {
        using namespace sonoveil;

        beginTest ("registry is valid");
        expectEquals (juce::String (params::validateRegistry()), juce::String());

        beginTest ("16 macro ids + master gain (SPEC 6)");
        for (int i = 1; i <= 8; ++i)
        {
            expect (params::find (params::soundMacroId (i)) != nullptr, "sound macro " + juce::String (i));
            expect (params::find (params::fxMacroId (i)) != nullptr, "fx macro " + juce::String (i));
        }
        expect (params::find ("macro.sound.9") == nullptr);
        expect (params::find (params::masterOutputGain) != nullptr);

        beginTest ("normalise round trip / clamp / non-finite");
        juce::Random rng (1234);
        for (const auto& d : params::all())
        {
            for (int n = 0; n < 200; ++n)
            {
                const float norm = rng.nextFloat();
                const float v = fromNormalised (d, norm);
                expect (v >= d.minValue && v <= d.maxValue);
                expectWithinAbsoluteError (fromNormalised (d, toNormalised (d, v)), v, 1.0e-3f * (d.maxValue - d.minValue));
            }
            expectEquals (sanitise (d, d.maxValue + 1000.0f), d.maxValue);
            expectEquals (sanitise (d, d.minValue - 1000.0f), d.minValue);
            expectEquals (sanitise (d, std::numeric_limits<float>::quiet_NaN()), d.defaultValue);
            expectEquals (sanitise (d, std::numeric_limits<float>::infinity()), d.defaultValue);
            expectWithinAbsoluteError (fromNormalised (d, toNormalised (d, d.defaultValue)), d.defaultValue, 1.0e-4f);
        }

        beginTest ("Core mapping matches juce::NormalisableRange (host text = preset value)");
        SonoveilAudioProcessor proc;
        for (const auto& d : params::all())
        {
            auto* p = proc.apvts.getParameter (str (d.id));
            expect (p != nullptr, str (d.id));
            if (p == nullptr) continue;
            for (float norm : { 0.0f, 0.1f, 0.25f, 0.5f, 0.77f, 1.0f })
                expectWithinAbsoluteError (p->convertFrom0to1 (norm), fromNormalised (d, norm), 1.0e-3f * (d.maxValue - d.minValue));
            expectWithinAbsoluteError (p->convertFrom0to1 (p->getDefaultValue()), d.defaultValue, 1.0e-4f);
            expect (p->isAutomatable() == d.automatable);
        }
        expectEquals (proc.getParameters().size(), (int) params::all().size());

        beginTest ("docs/PARAMETER_IDS.md lists exactly the registry ids, in order");
        const auto doc = juce::File (SONOVEIL_SOURCE_DIR).getChildFile ("docs/PARAMETER_IDS.md");
        expect (doc.existsAsFile(), "docs/PARAMETER_IDS.md missing");
        juce::StringArray docIds;
        for (const auto& line : juce::StringArray::fromLines (doc.loadFileAsString()))
            if (line.startsWith ("| `"))
                docIds.add (line.fromFirstOccurrenceOf ("`", false, false).upToFirstOccurrenceOf ("`", false, false));
        juce::StringArray codeIds;
        for (const auto& d : params::all()) codeIds.add (str (d.id));
        expectEquals (docIds.size(), codeIds.size(), "row count (run scripts/update_param_doc.py)");
        for (int i = 0; i < juce::jmin (docIds.size(), codeIds.size()); ++i)
            if (docIds[i] != codeIds[i])
            {
                expect (false, "first difference at row " + juce::String (i) + ": doc " + docIds[i] + " / code " + codeIds[i] + " (run scripts/update_param_doc.py)");
                break;
            }
    }
};

static ParameterRegistryTests parameterRegistryTests;
} // namespace
