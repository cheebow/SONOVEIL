// The user preset folder with names and paths that differ between systems, and what is special about files on Windows (D-107).
// Everything happens in a temporary folder; of the real folder only the path is looked at.
#include "PluginProcessor.h"
#include "Presets/PresetLibrary.h"
#include "TestOs.h"

#include <juce_core/juce_core.h>

#include <cheebow/audio/SafeFile.h>

namespace
{
using namespace sonoveil;
using presets::Kind;

juce::String utf8 (const char* text) { return juce::String::fromUTF8 (text); }

float value (SonoveilAudioProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }
void setValue (SonoveilAudioProcessor& p, const char* id, float v)
{
    auto* parameter = p.apvts.getParameter (id);
    parameter->setValueNotifyingHost (parameter->convertTo0to1 (v));
}

presets::Preset fullSound (const juce::String& name)
{
    presets::Preset p;
    p.uuid = juce::Uuid().toDashedString();
    p.name = name;
    p.parameters = { { "layer.a.level", -3.0 } };
    return p;
}

class PresetWindowsTests final : public juce::UnitTest
{
public:
    PresetWindowsTests() : juce::UnitTest ("Preset files: names, paths, Windows", "presetsafety") {}

    void runTest() override
    {
        const auto base = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (utf8 ("sonoveil プリセット 置き場 é ") + juce::Uuid().toDashedString());

        beginTest ("Japanese and spaces in the folder and the names: every kind is saved, listed, loaded again, replaced, exported, imported and deleted");
        {
            const auto root = base.getChildFile (utf8 ("保存 先"));
            const juce::ScopedValueSetter<juce::File> redirect (SonoveilAudioProcessor::userLibraryRootOverride, root);
            const auto name = utf8 ("明るい パッド ♪ Ünï");
            {
                SonoveilAudioProcessor p;
                p.loadFactoryPreset (5);
                setValue (p, "layer.a.level", -7.5f);
                setValue (p, "preset.level", -4.0f);
                for (const auto kind : { Kind::fullSound, Kind::soundOnly, Kind::motion, Kind::space, Kind::fx })
                    expectEquals (p.saveUserPreset (name, kind), juce::String(), presets::kindId (kind));
                expectEquals ((int) p.userLibrary().presets().size(), 5);
                expect (root.getChildFile ("Presets/User").getChildFile (name + ".json").existsAsFile());
                expect (root.getChildFile ("Presets/User").getChildFile (name + " (motion).json").existsAsFile());
                setValue (p, "layer.a.level", -8.5f);
                const auto target = p.userSaveTarget (name, Kind::fullSound);
                expectEquals (p.saveUserPreset (name, Kind::fullSound, &target.revision), juce::String());
                expectEquals ((int) p.userLibrary().presets().size(), 5, "replaced, not added");
            }
            SonoveilAudioProcessor other; // the plug-in opened again
            expectEquals ((int) other.userLibrary().presets().size(), 5);
            for (const auto kind : { Kind::fullSound, Kind::soundOnly, Kind::motion, Kind::space, Kind::fx })
            {
                const auto* found = other.userLibrary().findByName (name, kind);
                expect (found != nullptr, presets::kindId (kind));
                if (found != nullptr) { const auto copy = *found; expect (other.loadPreset (copy), presets::kindId (kind)); }
            }
            if (const auto* found = other.userLibrary().findByName (name))
            {
                const auto copy = *found;
                other.loadFactoryPreset (1);
                expect (other.loadPreset (copy));
                expectWithinAbsoluteError (value (other, "layer.a.level"), -8.5f, 1.0e-4f);
                expectWithinAbsoluteError (value (other, "preset.level"), -4.0f, 1.0e-4f);
                const auto exported = base.getChildFile (utf8 ("書き出し 先 ✓.json"));
                expectEquals (presets::writeAtomically (exported, presets::toJson (copy)), juce::String());
                presets::Preset imported;
                expectEquals (other.userLibrary().importFile (exported, &imported), juce::String());
                expectEquals (imported.name, name + " (2)");
                expectEquals (other.userLibrary().setFavourite (imported.uuid, true), juce::String());
                expect (presets::UserLibrary (root).isFavourite (imported.uuid));
                expectEquals (other.userLibrary().remove (imported.uuid), juce::String());
                expect (! imported.file.exists());
            }
            expectEquals (root.findChildFiles (juce::File::findFiles, true, ".sv-*").size(), 0);
        }

        beginTest ("the default folder is where this system keeps such data (only the path is looked at)");
        {
            const auto appData = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
           #if JUCE_WINDOWS
            const auto variable = juce::SystemStats::getEnvironmentVariable ("APPDATA", {});
            expect (variable.isNotEmpty());
            expectEquals (presets::UserLibrary::defaultRoot().getFullPathName(), appData.getFullPathName() + "\\CHEEBOW\\SONOVEIL");
            expectEquals (appData.getFullPathName(), juce::File (variable).getFullPathName());
           #else
            expectEquals (presets::UserLibrary::defaultRoot().getFullPathName(), appData.getFullPathName() + "/Application Support/SONOVEIL");
           #endif
        }

       #if JUCE_WINDOWS
        beginTest ("Windows: a preset name that cannot be a file name is kept, only the file is named differently");
        {
            const auto root = base.getChildFile ("names");
            presets::UserLibrary lib (root);
            int count = 0;
            for (const auto* reserved : { "CON", "nul", "COM1", "LPT9", "Aux", "PRN", "NUL.old", "Tab\there", "A<B>:C\"D|E?F*G", "???", "Ends with a dot." })
            {
                const auto p = fullSound (reserved);
                expectEquals (lib.save (p), juce::String(), reserved);
                ++count;
                const auto* found = lib.findByName (juce::String (reserved).trim());
                expect (found != nullptr && found->uuid == p.uuid, reserved);
                if (found != nullptr) expect (cheebow::audio::files::fileNameIsUsableOnWindows (found->file.getFileName().toStdString()), found->file.getFileName());
            }
            expect (lib.presetDirectory().getChildFile ("_CON.json").existsAsFile());
            expectEquals ((int) presets::UserLibrary (root).presets().size(), count);
            // saved again: the same file
            auto again = *lib.findByName ("CON");
            again.description = "version 2";
            expectEquals (lib.save (again), juce::String());
            expectEquals ((int) lib.presets().size(), count);
            expectEquals (lib.findByName ("CON")->file.getFileName(), juce::String ("_CON.json"));
        }

        beginTest ("Windows: two presets whose names differ only in case never share a file");
        {
            const auto root = base.getChildFile ("case");
            presets::UserLibrary lib (root);
            const auto lower = fullSound ("lead"), upper = fullSound ("LEAD");
            expectEquals (lib.save (lower), juce::String());
            const auto before = lib.presetDirectory().getChildFile ("lead.json").loadFileAsString();
            expectEquals (lib.save (upper), juce::String());
            expectEquals ((int) lib.presets().size(), 2);
            expectEquals (lib.presetDirectory().getChildFile ("lead.json").loadFileAsString(), before);
        }

        beginTest ("Windows: a read-only preset, and one another program has open, stay as they are; the save and the delete say so");
        {
            const auto root = base.getChildFile ("in use");
            presets::UserLibrary lib (root);
            auto p = fullSound ("Busy");
            expectEquals (lib.save (p), juce::String());
            const auto file = lib.presets().front().file;
            const auto before = file.loadFileAsString();
            p.description = "version 2";
            expect (file.setReadOnly (true));
            expect (lib.save (p).contains ("cannot replace"));
            expect (lib.remove (p.uuid).contains ("cannot delete"));
            expectEquals (file.loadFileAsString(), before);
            expect (file.setReadOnly (false));
            {
                const testos::UnchangeableFile open (file);
                expect (open.active());
                expect (lib.save (p).contains ("cannot replace"));
                expect (lib.remove (p.uuid).contains ("cannot delete"));
                expectEquals (file.loadFileAsString(), before);
            }
            expectEquals (root.findChildFiles (juce::File::findFiles, true, ".sv-*").size(), 0);
            expectEquals (lib.save (p), juce::String(), "and once it is free, the save goes through");
            expectEquals (lib.presets().front().description, juce::String ("version 2"));
        }

        beginTest ("Windows: a folder deeper than 260 characters");
        {
            auto root = base;
            while (root.getFullPathName().length() < 300) root = root.getChildFile (utf8 ("とても長い名前のフォルダー 0123456789"));
            presets::UserLibrary lib (root);
            const auto p = fullSound ("Deep");
            const auto error = lib.save (p);
            // JUCE lists and makes folders without the long-path form: where the system refuses them, the save says so and nothing is lost
            if (error.isEmpty()) expectEquals ((int) presets::UserLibrary (root).presets().size(), 1);
            else
            {
                logMessage ("a path this long is refused here: " + error.upToFirstOccurrenceOf (base.getFullPathName(), false, false).trim());
                expectEquals ((int) lib.presets().size(), 0);
            }
        }
       #endif

        base.deleteRecursively(); // only what this test created
    }
};

PresetWindowsTests presetWindowsTests;
} // namespace
