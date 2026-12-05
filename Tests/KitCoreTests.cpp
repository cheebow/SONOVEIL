// CheebowAudioKit SDK の Core に載せ替えたあとの SONOVEIL の約束 (docs/DECISIONS.md D-078):
// 状態の検証の文面と規則、JUCE の JSON パーサーへ渡す前の数値の検査 (状態・プリセット・settings.json)。
// 値の変換が以前と同じことは ValueTextTests の「every parameter of the registry agrees with its host parameter」と
// ParameterRegistryTests が、状態の互換は StateTests・StateSafetyTests・ZeroLatencyTests が確かめる。
#include "Core/ParameterRegistry.h"
#include "Core/StateValidation.h"
#include "Presets/PresetLibrary.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

namespace
{
using namespace sonoveil;

bool sameBits (float a, float b) { return std::memcmp (&a, &b, sizeof a) == 0; }

juce::MemoryBlock blobFromXml (const juce::String& xmlText)
{
    juce::MemoryBlock b;
    juce::AudioProcessor::copyXmlToBinary (*juce::parseXML (xmlText), b);
    return b;
}

class KitCoreTests final : public juce::UnitTest
{
public:
    KitCoreTests() : juce::UnitTest ("SONOVEIL on CheebowAudioKit Core", "kitcore") {}

    void runTest() override
    {
        beginTest ("state validation: the same policy and messages as before (stateVersion, duplicates, non-finite, unknown, missing, range)");
        {
            const std::vector<state::Entry> none;
            expectEquals (juce::String (state::validate (0, none).error), juce::String ("invalid stateVersion 0"));
            expectEquals (juce::String (state::validate (2, none).error),
                          juce::String ("state was saved by a newer SONOVEIL (stateVersion 2, this build reads up to 1)"));
            const std::vector<state::Entry> twice { { "macro.sound.1", 10.0 }, { "macro.sound.1", 20.0 } };
            expectEquals (juce::String (state::validate (1, twice).error), juce::String ("duplicate parameter id: macro.sound.1"));
            const std::vector<state::Entry> nan { { "macro.sound.1", std::numeric_limits<double>::quiet_NaN() } };
            expectEquals (juce::String (state::validate (1, nan).error), juce::String ("non-finite value for macro.sound.1"));
            std::vector<state::Entry> tooMany (state::maxEntries + 1);
            expectEquals (juce::String (state::validate (1, tooMany).error), juce::String ("too many parameter entries (65537)"));

            const std::vector<state::Entry> mixed { { "macro.sound.1", 250.0 }, { "no.such.parameter", 1.0 } };
            const auto r = state::validate (1, mixed);
            expect (r.ok);
            expectEquals ((int) r.values.size(), (int) params::all().size());
            const auto index = *params::indexOf ("macro.sound.1");
            expectEquals (r.values[index], 100.0f, "clamped into the range");
            expect (std::find (r.warnings.begin(), r.warnings.end(), "value adjusted into range: macro.sound.1") != r.warnings.end());
            expect (std::find (r.warnings.begin(), r.warnings.end(), "unknown parameter ignored: no.such.parameter") != r.warnings.end());
            expectEquals ((int) r.warnings.size(), 2 + (int) params::all().size() - 1, "every other parameter is missing and takes its default");
            for (std::size_t i = 0; i < params::all().size(); ++i)
                if (i != index) expectEquals (r.values[i], params::all()[i].defaultValue);
        }

        beginTest ("the Kit's table is the registry: same order, same common fields");
        {
            const auto all = params::all();
            const auto kit = params::kitTable();
            expectEquals ((int) kit.size(), (int) all.size());
            for (std::size_t i = 0; i < all.size(); ++i)
                expect (kit[i].id == all[i].id && kit[i].kind == all[i].kind && sameBits (kit[i].minValue, all[i].minValue)
                        && sameBits (kit[i].maxValue, all[i].maxValue) && sameBits (kit[i].defaultValue, all[i].defaultValue)
                        && sameBits (kit[i].interval, all[i].interval) && sameBits (kit[i].skewCentre, all[i].skewCentre)
                        && kit[i].unit == all[i].unit && kit[i].choices.size() == all[i].choices.size() && ! kit[i].silentAtMinimum,
                        juce::String (std::string (all[i].id)));
            expect (cheebow::audio::validateTable (kit).empty(), "the Kit's table check finds nothing");
        }

        beginTest ("JSON (Q02): a '-' without a digit and an integer of 19 digits are refused before the JSON parser, in a state");
        {
            const juce::String open = "<SONOVEIL_STATE stateVersion=\"1\">", close = "</SONOVEIL_STATE>";
            const juce::String okParams = "<PARAMS><PARAM id=\"macro.sound.1\" value=\"10\"/></PARAMS>";
            SonoveilAudioProcessor p;
            const auto ok = blobFromXml (open + "<MODDATA>{}</MODDATA>" + okParams + close);
            p.setStateInformation (ok.getData(), (int) ok.getSize());
            expect (! p.lastStateWasRejected(), "the control is accepted");
            const std::vector<std::pair<juce::String, juce::String>> refused {
                { "MODDATA: '-' then a letter", open + "<MODDATA>{\"x\":-a123456789012345678}</MODDATA>" + okParams + close },
                { "FXDATA: 19 integer digits", open + "<FXDATA>{\"x\":1234567890123456789}</FXDATA>" + okParams + close } };
            for (const auto& [what, xml] : refused)
            {
                const auto blob = blobFromXml (xml);
                p.setStateInformation (blob.getData(), (int) blob.getSize());
                expect (p.lastStateWasRejected(), what + ": accepted");
                expect (p.getLastStateMessage().contains ("holds a number out of range"), what + ": " + p.getLastStateMessage());
            }

            // SOUND (the sound's name and tags) is optional: the state is taken, the name and tags are not (as before 6-3,
            // and as for any SOUND that cannot be read)
            const auto sound = blobFromXml (open + "<SOUND>{\"x\":-.12345678901234567890}</SOUND>" + okParams + close);
            p.setStateInformation (sound.getData(), (int) sound.getSize());
            expect (! p.lastStateWasRejected());
            expect (p.getLastStateMessage().contains ("not readable (a number is out of range)"), p.getLastStateMessage());
        }

        beginTest ("JSON (Q02): in a preset file, and in settings.json (read as no settings, as invalid JSON is)");
        {
            presets::Preset parsed;
            expectEquals (presets::parse ("{\"kind\":\"sound\",\"x\":-a1}", parsed), juce::String ("a number is out of range"));
            expectEquals (presets::parse ("{\"kind\":\"sound\",\"x\":1234567890123456789}", parsed), juce::String ("a number is out of range"));

            const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sonoveil-kitcore-" + juce::Uuid().toDashedString());
            expect (root.createDirectory().wasOk());
            root.getChildFile ("settings.json").replaceWithText ("{\"favorites\":[\"abc\"]}");
            expect (presets::UserLibrary (root).isFavourite ("abc"), "the control: a valid settings file is read");
            root.getChildFile ("settings.json").replaceWithText ("{\"favorites\":[\"abc\"],\"n\":-x99999999999999999999}");
            expect (! presets::UserLibrary (root).isFavourite ("abc"), "a settings file with such a number is not read");
            root.deleteRecursively();
        }
    }
};

static KitCoreTests kitCoreTests;
} // namespace
