// Phase 2 preset foundation: user library (atomic save, rescan, favourites), self-contained
// captures, undo / redo of loads, metadata and route curves through the host state.
#include "Core/ModRouting.h"
#include "PluginProcessor.h"
#include "Presets/PresetLibrary.h"

#include <juce_core/juce_core.h>

namespace
{
using namespace sonoveil;

float value (SonoveilAudioProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }
void set (SonoveilAudioProcessor& p, const char* id, float v)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (v));
}

class PresetTests final : public juce::UnitTest
{
public:
    PresetTests() : juce::UnitTest ("Presets", "presets") {}

    void runTest() override
    {
        const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sonoveil-tests-" + juce::Uuid().toDashedString());
        SonoveilAudioProcessor::userLibraryRootOverride = root;

        beginTest ("user library: save, rescan, overwrite by name, delete; nothing left behind");
        {
            presets::UserLibrary lib (root);
            presets::Preset p;
            p.uuid = juce::Uuid().toDashedString();
            p.name = "My Pad";
            p.tags = { { "Warm", 80 } };
            p.familyId = "fam-1";
            p.familyName = "Test Family";
            p.variantRole = "soft";
            p.macroNames[0] = "Glow";
            p.parameters = { { "layer.a.level", -3.0 } };
            expectEquals (lib.save (p), juce::String());
            expectEquals ((int) lib.presets().size(), 1);
            const auto& loaded = lib.presets().front();
            expectEquals (loaded.familyName, juce::String ("Test Family"));
            expectEquals (loaded.macroNames[0], juce::String ("Glow"));
            expectEquals (loaded.tagWeight ("warm"), 80);
            expectEquals (loaded.tagWeight ("Cold"), -1, "missing tag is distinct from 0");
            p.description = "second version";
            expectEquals (lib.save (p), juce::String());
            expectEquals ((int) lib.presets().size(), 1, "same name overwrites");
            expectEquals (lib.presets().front().description, juce::String ("second version"));
            expect (lib.presetDirectory().findChildFiles (juce::File::findFiles, false, "*.tmp").isEmpty(), "no temporary files left");
            expectEquals (lib.remove (p.uuid), juce::String());
            expectEquals ((int) lib.presets().size(), 0);
        }

        beginTest ("favourites persist in settings.json");
        {
            {
                presets::UserLibrary lib (root);
                lib.setFavourite ("abc", true);
                lib.setFavourite ("def", true);
                lib.setFavourite ("abc", false);
            }
            presets::UserLibrary again (root);
            expect (again.isFavourite ("def") && ! again.isFavourite ("abc"));
        }

        beginTest ("V-1: a settings file that cannot be read is never replaced; a missing or empty one is");
        {
            const auto settings = root.getChildFile ("settings.json");
            const auto keep = settings.loadFileAsString();
            const juce::StringArray unreadable { "{\"favorites\":[\"old-1\",\"old-2\"]", "not json at all", "[1,2,3]", "{\"favorites\":\"old-1\"}",
                                                 "{\"favorites\":[\"old-1\"],\"n\":-x99999999999999999999}" };
            for (const auto& text : unreadable)
            {
                expect (settings.replaceWithText (text));
                presets::UserLibrary lib (root);
                expect (! lib.isFavourite ("old-1"), "nothing is shown from a file that is not read");
                const auto error = lib.setFavourite ("new", true);
                expect (error.contains ("could not be read") && error.contains ("settings.json"), error);
                expectEquals (settings.loadFileAsString(), text, "the file is as it was");
                expect (lib.setFavourite ("old-1", false).isNotEmpty() && settings.loadFileAsString() == text, "removing does not write either");
                expect (! lib.isFavourite ("new"));
            }
            expect (settings.deleteFile() && settings.createDirectory().wasOk()); // something that is not a file at all
            {
                presets::UserLibrary lib (root);
                expect (lib.setFavourite ("new", true).contains ("could not be read") && settings.isDirectory());
            }
            expect (settings.deleteRecursively());
            for (const auto& text : { juce::String(), juce::String ("  \n"), juce::String ("{}"), juce::String ("{\"other\":1}") })
            {
                expect (settings.replaceWithText (text));
                presets::UserLibrary lib (root);
                expectEquals (lib.setFavourite ("new", true), juce::String(), "a file that holds no favourites is written");
                expect (presets::UserLibrary (root).isFavourite ("new"));
            }
            expect (settings.deleteFile());
            {
                presets::UserLibrary lib (root);
                expectEquals (lib.setFavourite ("new", true), juce::String(), "no file: the first favourite makes it");
            }
            expect (settings.replaceWithText (keep));
        }

        beginTest ("user presets never overwrite each other by file name; a part does not take the sound's uuid");
        {
            SonoveilAudioProcessor a;
            a.loadFactoryPreset (1);
            const auto before = a.userLibrary().presets().size();
            expect (a.saveUserPreset ("Clash #1").isEmpty());
            a.loadFactoryPreset (2);
            expect (a.saveUserPreset ("Clash 1").isEmpty());   // the same file name once "#" is dropped
            a.loadFactoryPreset (3);
            expect (a.saveUserPreset ("???").isEmpty());       // nothing left for a file name
            expectEquals ((int) a.userLibrary().presets().size(), (int) before + 3, "three presets, three files");
            const auto* one = a.userLibrary().findByName ("Clash #1");
            const auto* two = a.userLibrary().findByName ("Clash 1");
            expect (one != nullptr && two != nullptr && one->uuid != two->uuid && one->file != two->file);
            // saving again under the same name overwrites that preset only (same uuid, same file)
            const auto uuid = two->uuid;
            const auto file = two->file;
            expect (a.saveUserPreset ("Clash 1").isEmpty());
            expectEquals ((int) a.userLibrary().presets().size(), (int) before + 3);
            two = a.userLibrary().findByName ("Clash 1");
            expect (two != nullptr && two->uuid == uuid && two->file == file);
            // a Motion part named like the current user sound is its own preset
            expect (a.saveUserPreset ("Clash 1", presets::Kind::motion).isEmpty());
            const auto* part = a.userLibrary().findByName ("Clash 1", presets::Kind::motion);
            expect (part != nullptr && part->uuid != uuid, "the part has its own uuid");
            expect (a.userLibrary().remove (part->uuid).isEmpty());
            expect (a.userLibrary().findByName ("Clash 1") != nullptr, "deleting the part leaves the sound");
        }

        // Independent review 1, M-3. The user copies a preset file in the Finder: two files with the same uuid,
        // kind and name. Before the fix the prompt asked about the first of them and the save compared with the
        // last, so once the two differed every save ended in "changed in another SONOVEIL ... nothing was saved".
        beginTest ("M-3: a preset file copied by hand: the sound is still saved, to the file it came from; the copy is not written");
        {
            SonoveilAudioProcessor a;
            a.loadFactoryPreset (1);
            set (a, "layer.a.filter.cutoff", 1111.0f);
            expect (a.saveUserPreset ("Twin").isEmpty());
            const auto* first = a.userLibrary().findByName ("Twin");
            expect (first != nullptr);
            if (first == nullptr) return;
            const auto original = first->file;
            const auto copy = original.getSiblingFile ("Twin copy.json"), copyAfter = original.getSiblingFile ("A Twin copy.json");
            expect (original.copyFileTo (copy) && original.copyFileTo (copyAfter)); // one sorts before, one after: no order saves the day
            const auto copyText = copy.loadFileAsString();

            // the way the editor saves: ask what is there (SavePrompt), then save with the version it saw
            auto saveAsTheEditorDoes = [&]
            {
                const auto target = a.userSaveTarget ("Twin", presets::Kind::fullSound);
                expect (target.exists);
                expect (! target.needsConfirmation, "the current sound saved again: no question");
                return a.saveUserPreset ("Twin", presets::Kind::fullSound, &target.revision);
            };
            for (const float cutoff : { 2222.0f, 3333.0f, 4444.0f }) // the first save made the files differ; the later ones used to be refused
            {
                set (a, "layer.a.filter.cutoff", cutoff);
                expectEquals (saveAsTheEditorDoes(), juce::String());
                expect (copy.loadFileAsString() == copyText && copyAfter.loadFileAsString() == copyText, "the copies are not written");
                SonoveilAudioProcessor b;
                presets::Preset onDisk;
                expect (presets::parse (original.loadFileAsString(), onDisk).isEmpty() && b.loadPreset (onDisk));
                expectWithinAbsoluteError (value (b, "layer.a.filter.cutoff"), cutoff, 0.5f);
            }
            expectEquals (a.userLibrary().presetDirectory().getNumberOfChildFiles (juce::File::findFiles, "*Twin*.json"), 3);

            // a version none of the files has (or no version at all): nothing is written, and the message names the files
            const juce::String unknown ("not-a-version");
            const auto before = original.loadFileAsString();
            auto preset = *a.userLibrary().findByName ("Twin");
            for (const juce::String* expected : { &unknown, (const juce::String*) nullptr })
            {
                const auto error = a.userLibrary().save (preset, { true, expected });
                expect (error.contains ("more than one file") && error.contains ("Twin copy.json") && error.contains ("nothing was saved"), error);
            }
            expect (original.loadFileAsString() == before && copy.loadFileAsString() == copyText);

            // with the copies gone it is one preset again
            expect (copy.deleteFile() && copyAfter.deleteFile());
            set (a, "layer.a.filter.cutoff", 5555.0f);
            expectEquals (saveAsTheEditorDoes(), juce::String());
            expect (a.userLibrary().remove (a.userLibrary().findByName ("Twin")->uuid).isEmpty());
        }

        beginTest ("saved user preset is self-contained and restores the exact sound");
        {
            SonoveilAudioProcessor a;
            a.loadFactoryPreset (1);
            set (a, "layer.a.filter.cutoff", 1234.0f);
            set (a, "layer.b.fm.op2.ratio", 3.0f);
            expectEquals (a.saveUserPreset ("Saved Sound"), juce::String());
            const auto* saved = a.userLibrary().findByName ("Saved Sound");
            expect (saved != nullptr);
            if (saved == nullptr) return;
            // every parameter of the sound: all but OUT, the level in the mix, which no preset carries (D-089)
            expectEquals ((int) saved->parameters.size(), (int) params::all().size() - 1, "every parameter stored");
            expectEquals (a.getCurrentPresetName(), juce::String ("Saved Sound"));

            SonoveilAudioProcessor b;
            expect (b.loadPreset (*saved));
            expectWithinAbsoluteError (value (b, "layer.a.filter.cutoff"), 1234.0f, 0.5f);
            expectWithinAbsoluteError (value (b, "layer.b.fm.op2.ratio"), 3.0f, 1.0e-3f);
            expectEquals (b.getCurrentSound().tagWeight ("Cold"), a.getCurrentSound().tagWeight ("Cold"), "tags carried over");
        }

        beginTest ("routes that cannot run with the saved modulator settings are switched off on load, not lost");
        {
            SonoveilAudioProcessor a;
            a.loadFactoryPreset (1);
            auto routes = a.getModRoutes();
            mod::Route r;
            r.source = "lfo1";
            r.destination = "space.width"; // a Global target
            r.amount = 0.2f;
            routes.push_back (r);
            expect (a.setModRoutes (routes).isEmpty(), "route added");
            const auto count = a.getModRoutes().size();
            set (a, "mod.lfo1.scope", 1.0f); // Poly: the route no longer compiles (Poly -> Global)
            juce::MemoryBlock state;
            a.getStateInformation (state);
            SonoveilAudioProcessor b;
            b.loadFactoryPreset (5); // other routes are in place before the state arrives
            b.setStateInformation (state.getData(), (int) state.getSize());
            expectEquals ((int) b.getModRoutes().size(), (int) count, "all routes of the saved sound are there");
            int off = 0;
            for (const auto& x : b.getModRoutes()) if (! x.enabled) { ++off; expect (juce::String (x.destination) == "space.width"); }
            expectEquals (off, 1, "only the route that cannot run is switched off");
        }

        beginTest ("factory Full Sounds: every XY axis has named, bipolar targets that run once loaded (D-073)");
        {
            SonoveilAudioProcessor p;
            const auto& f = presets::factory();
            for (int i = 0; i < (int) f.size(); ++i)
            {
                const auto& sound = f[(size_t) i];
                expect (p.loadFactoryPreset (i), sound.name);
                for (int axis = 0; axis < 4; ++axis)
                {
                    const auto id = mod::sourceId (mod::xy1x + axis);
                    expect (mod::sourceInUse (sound.routes, id), sound.name + ": no target in the file for " + juce::String (std::string (id)));
                    expect (mod::sourceInUse (p.getModRoutes(), id), sound.name + ": switched off on load, " + juce::String (std::string (id)));
                    expect (sound.xyNames[(size_t) axis].isNotEmpty(), sound.name + ": axis name");
                }
                for (const auto& r : sound.routes)
                    if (r.source.starts_with ("xy.")) expect (r.bipolar, sound.name + ": the centre of the pad must leave the sound as it is");
            }
        }

        beginTest ("undo / redo of preset loads");
        {
            SonoveilAudioProcessor p;
            p.loadFactoryPreset (0);
            set (p, "layer.a.level", -20.0f);
            const auto& f = presets::factory();
            expect (p.loadPreset (f[2]));
            expectEquals (p.getCurrentPresetName(), f[2].name);
            expect (p.canUndo());
            p.undo();
            expectWithinAbsoluteError (value (p, "layer.a.level"), -20.0f, 0.05f);
            expectEquals (p.getCurrentPresetName(), juce::String ("Init"));
            expect (p.canRedo());
            p.redo();
            expectEquals (p.getCurrentPresetName(), f[2].name);
        }

        beginTest ("sound metadata (tags, family, macro names) survives the host state");
        {
            SonoveilAudioProcessor a, b;
            a.loadFactoryPreset (1);
            auto meta = a.getCurrentSound();
            meta.familyName = "Winter";
            meta.macroNames[4] = "Presence";
            a.setCurrentSoundMetadata (meta);
            juce::MemoryBlock blob;
            a.getStateInformation (blob);
            b.setStateInformation (blob.getData(), (int) blob.getSize());
            expectEquals (b.getCurrentSound().familyName, juce::String ("Winter"));
            expectEquals (b.getCurrentSound().macroNames[4], juce::String ("Presence"));
            expectEquals (b.getCurrentSound().tagWeight ("Cold"), a.getCurrentSound().tagWeight ("Cold"));
        }

        beginTest ("route curves: shapes, state round trip, preset JSON round trip");
        {
            expectWithinAbsoluteError (mod::applyCurve (mod::exponential, 0.5f), 0.25f, 1.0e-6f);
            expectWithinAbsoluteError (mod::applyCurve (mod::logarithmic, 0.25f), 0.5f, 1.0e-6f);
            expectWithinAbsoluteError (mod::applyCurve (mod::exponential, -0.5f), -0.25f, 1.0e-6f);
            expectWithinAbsoluteError (mod::applyCurve (mod::sCurve, 0.5f), 0.5f, 1.0e-6f);
            SonoveilAudioProcessor a, b;
            mod::Route r;
            r.source = "macro.sound.5";
            r.destination = "layer.a.level";
            r.amount = 0.3f;
            r.curve = mod::sCurve;
            expectEquals (a.setModRoutes ({ r }), juce::String());
            juce::MemoryBlock blob;
            a.getStateInformation (blob);
            b.setStateInformation (blob.getData(), (int) blob.getSize());
            expectEquals ((int) b.getModRoutes().size(), 1);
            expectEquals (b.getModRoutes()[0].curve, (int) mod::sCurve);
            presets::Preset parsed;
            expectEquals (presets::parse (presets::toJson (a.captureSound ("Curve")), parsed), juce::String());
            expectEquals (parsed.routes.size() == 1 ? parsed.routes[0].curve : -1, (int) mod::sCurve);
        }

        beginTest ("independent presets: Motion and Sound-only change only their part");
        {
            SonoveilAudioProcessor a;
            a.loadFactoryPreset (17); // a sound with a step-sequencer route
            set (a, "mod.lfo1.rate", 3.0f);
            set (a, "layer.b.arp.enabled", 1.0f);
            const auto motion = a.captureSound ("Motion Part", presets::Kind::motion);
            for (const auto& e : motion.parameters)
                expect (presets::kindOwnsParameter (presets::Kind::motion, juce::String (e.id)), juce::String (e.id));
            expect (! motion.routes.empty(), "seq route belongs to motion");

            SonoveilAudioProcessor b;
            b.loadFactoryPreset (1);
            mod::Route macro;
            macro.source = "macro.sound.5";
            macro.destination = "layer.a.level";
            macro.amount = 0.2f;
            b.setModRoutes ({ macro });
            const float levelBefore = value (b, "layer.a.level");
            const auto nameBefore = b.getCurrentPresetName();
            presets::Preset parsed;
            expectEquals (presets::parse (presets::toJson (motion), parsed), juce::String());
            expect (b.loadPreset (parsed));
            expectWithinAbsoluteError (value (b, "mod.lfo1.rate"), 3.0f, 1.0e-3f);
            expect (value (b, "layer.b.arp.enabled") >= 0.5f);
            expectWithinAbsoluteError (value (b, "layer.a.level"), levelBefore, 1.0e-4f, "sound parameter untouched");
            expectEquals (b.getCurrentPresetName(), nameBefore, "the sound keeps its name");
            bool hasMacro = false, hasSeq = false;
            for (const auto& r : b.getModRoutes()) { hasMacro = hasMacro || r.source == "macro.sound.5"; hasSeq = hasSeq || r.source == "seq1"; }
            expect (hasMacro && hasSeq, "macro assignment kept, motion route added");

            const auto soundOnly = b.captureSound ("Sound Part", presets::Kind::soundOnly);
            expect (soundOnly.routes.empty());
            SonoveilAudioProcessor c;
            c.loadFactoryPreset (17);
            const float rate = value (c, "mod.seq1.rate");
            expect (c.loadPreset (soundOnly));
            expectWithinAbsoluteError (value (c, "layer.a.level"), levelBefore, 1.0e-3f);
            expectWithinAbsoluteError (value (c, "mod.seq1.rate"), rate, 1.0e-4f, "motion untouched by Sound-only");

            presets::Preset bad;
            expect (presets::parse (R"({"schemaVersion":1,"uuid":"x","kind":"motion","name":"Bad","payload":{"parameters":{"layer.a.level":0}}})", bad).isNotEmpty(),
                    "a Motion preset may not contain sound parameters");
            expectEquals (a.saveUserPreset ("Part Save", presets::Kind::motion), juce::String());
            expect (a.getCurrentPresetName() != "Part Save", "saving a part does not rename the sound");
        }

        beginTest ("Space presets (SPEC §7): the 10 factory names, space.* only, sound / motion / FX untouched, undo, state");
        {
            const auto& spaces = presets::factoryOf (presets::Kind::space);
            const juce::StringArray expected { "Intimate", "Wide", "Horizon", "Floating", "Grounded", "Cloud", "Deep", "Surrounding", "Dreamscape", "Mix Ready" };
            expectEquals ((int) spaces.size(), expected.size());
            for (size_t i = 0; i < spaces.size(); ++i)
            {
                expectEquals (spaces[i].name, expected[(int) i]);
                expect (spaces[i].kind == presets::Kind::space && spaces[i].routes.empty());
                for (const auto& e : spaces[i].parameters) expect (juce::String (e.id).startsWith ("space."), juce::String (e.id));
            }
            for (const auto& f : presets::factory()) expect (f.kind == presets::Kind::fullSound, "factory() lists Full Sounds only");

            SonoveilAudioProcessor a;
            a.loadFactoryPreset (1);
            set (a, "layer.a.depth", 40.0f);     // the sound's own layer space stays (D-031)
            set (a, "space.motion", 80.0f);      // owned by Space: reset to neutral when not in the preset
            const auto routesBefore = a.getModRoutes().size();
            const float level = value (a, "layer.a.level"), hall = value (a, "fx.sendA.fromA"), lfo = value (a, "mod.lfo1.rate");
            const auto name = a.getCurrentPresetName();
            expect (a.loadFactorySpace (1)); // Wide
            expectWithinAbsoluteError (value (a, "space.width"), 130.0f, 1.0e-3f);
            expectWithinAbsoluteError (value (a, "space.motion"), 0.0f, 1.0e-4f);
            expectWithinAbsoluteError (value (a, "layer.a.depth"), 40.0f, 1.0e-3f);
            expectWithinAbsoluteError (value (a, "layer.a.level"), level, 1.0e-4f);
            expectWithinAbsoluteError (value (a, "fx.sendA.fromA"), hall, 1.0e-4f);
            expectWithinAbsoluteError (value (a, "mod.lfo1.rate"), lfo, 1.0e-4f);
            expectEquals ((int) a.getModRoutes().size(), (int) routesBefore);
            expectEquals (a.getCurrentPresetName(), name);
            expectEquals (a.getCurrentSpaceName(), juce::String ("Wide"));

            juce::MemoryBlock blob;
            a.getStateInformation (blob);
            SonoveilAudioProcessor b;
            b.setStateInformation (blob.getData(), (int) blob.getSize());
            expectEquals (b.getCurrentSpaceName(), juce::String ("Wide"));
            expectWithinAbsoluteError (value (b, "space.width"), 130.0f, 1.0e-3f);

            a.undo();
            expectWithinAbsoluteError (value (a, "space.width"), 100.0f, 1.0e-3f);
            expectWithinAbsoluteError (value (a, "space.motion"), 80.0f, 1.0e-3f);

            a.loadFactoryPreset (2);
            expectEquals (a.getCurrentSpaceName(), juce::String(), "a Full Sound brings its own space");
            presets::Preset bad;
            expect (presets::parse (R"({"schemaVersion":1,"uuid":"x","kind":"space","name":"Bad","payload":{"parameters":{"layer.a.depth":10}}})", bad).isNotEmpty(),
                    "a Space preset may not contain layer parameters");
        }

        beginTest ("the sound's own Space / Motion / FX come back after other presets; undo");
        {
            SonoveilAudioProcessor a;
            expect (a.loadFactoryPreset (3));
            expect (a.hasSoundsOwn());
            auto snapshot = [&a] {
                std::vector<float> v;
                for (const auto& d : sonoveil::params::all()) v.push_back (a.apvts.getRawParameterValue (juce::String (std::string (d.id)))->load());
                return v;
            };
            const auto original = snapshot();
            const auto routes = a.getModRoutes();
            for (auto kind : { presets::Kind::space, presets::Kind::motion, presets::Kind::fx })
            {
                const auto& list = presets::factoryOf (kind);
                expect (! list.empty());
                expect (a.loadPreset (list.back()), "load another part");
                expect (a.getCurrentPartName (kind).isNotEmpty());
            }
            expect (snapshot() != original, "the other presets changed something");
            for (auto kind : { presets::Kind::space, presets::Kind::motion, presets::Kind::fx })
            {
                expect (a.restoreSoundsOwn (kind));
                expect (a.getCurrentPartName (kind).isEmpty(), "shown as the sound's own");
            }
            const auto back = snapshot();
            const auto& all = sonoveil::params::all();
            for (size_t i = 0; i < all.size(); ++i)
                expectWithinAbsoluteError (back[i], original[i], 1.0e-4f, juce::String (std::string (all[i].id)));
            expectEquals ((int) a.getModRoutes().size(), (int) routes.size());
            // undo takes the last restore back (the other FX's values return)
            a.undo();
            expect (snapshot() != back, "undo of the restore");
            // Init has no preset to return to
            SonoveilAudioProcessor b;
            expect (! b.hasSoundsOwn());
            expect (! b.restoreSoundsOwn (presets::Kind::space));
        }
        beginTest ("Motion / FX ownership (D-061): FX-owned modulation stays through a Motion load and is not saved with a Motion");
        {
            SonoveilAudioProcessor a;
            expect (a.loadFactoryPreset (3));
            auto routes = a.getModRoutes();
            // free modulators (the sound may use any): one for the FX alone, one for the sound
            std::vector<int> spare;
            for (int m = mod::lfo8; m >= mod::lfo1 && spare.size() < 2; --m)
                if (presets::modulatorOnlyIn (routes, m, juce::StringArray { "no.such." })) spare.push_back (m);
            expectEquals ((int) spare.size(), 2);
            if (spare.size() < 2) return;
            mod::Route fxRoute, soundRoute;
            fxRoute.source = std::string (mod::sourceId (spare[0]));
            fxRoute.destination = "fx.master.1.mix";
            fxRoute.amount = 0.2f;
            soundRoute.source = std::string (mod::sourceId (spare[1]));
            soundRoute.destination = "layer.a.filter.cutoff";
            soundRoute.amount = 0.1f;
            routes.push_back (fxRoute);
            routes.push_back (soundRoute);
            expectEquals (a.setModRoutes (routes), juce::String());
            auto has = [&a] (const mod::Route& r) {
                for (const auto& x : a.getModRoutes())
                    if (x.source == r.source && x.destination == r.destination) return true;
                return false;
            };
            // a Motion saved now carries the sound's LFO route, not the FX's
            const auto motion = a.captureSound ("m", presets::Kind::motion);
            bool tookFx = false, tookSound = false;
            for (const auto& r : motion.routes)
            {
                tookFx = tookFx || (r.source == fxRoute.source && r.destination == fxRoute.destination);
                tookSound = tookSound || (r.source == soundRoute.source && r.destination == soundRoute.destination);
            }
            expect (tookSound && ! tookFx);
            // a Motion preset that does not use that modulator leaves the FX's modulation in place
            presets::Preset other;
            other.kind = presets::Kind::motion;
            other.name = "Other motion";
            other.uuid = "test-motion";
            expect (a.loadPreset (other));
            expect (has (fxRoute), "the FX's own LFO route stays");
            expect (! has (soundRoute), "the Motion's routes were replaced");
        }

        beginTest ("an FX load switches a sound macro off only where the effect it drove means something else; Sound's own brings it back");
        {
            SonoveilAudioProcessor a;
            expect (a.loadFactoryPreset (3));
            auto type = [&a] { return juce::roundToInt (a.apvts.getRawParameterValue ("fx.sendA.1.type")->load()); };
            expectEquals (type(), (int) fx::Type::hall);
            // without the sound's own macro routes there (they would be counted too)
            std::vector<mod::Route> routes;
            for (const auto& r : a.getModRoutes())
                if (r.destination != "fx.sendA.1.p2") routes.push_back (r);
            mod::Route macro;
            macro.source = std::string (mod::sourceId (mod::macroSound1));
            macro.destination = "fx.sendA.1.p2"; // Hall: Decay
            macro.amount = 0.3f;
            macro.bipolar = false;
            routes.push_back (macro);
            expectEquals (a.setModRoutes (routes), juce::String());
            auto enabled = [&a] {
                for (const auto& r : a.getModRoutes())
                    if (r.destination == "fx.sendA.1.p2" && r.source == std::string (mod::sourceId (mod::macroSound1))) return r.enabled;
                return false;
            };
            auto fxWith = [] (fx::Type t) {
                presets::Preset p;
                p.kind = presets::Kind::fx;
                p.name = "Test FX";
                p.uuid = "test-fx";
                p.parameters.push_back ({ "fx.sendA.1.type", (double) (int) t });
                return p;
            };
            expect (a.loadPreset (fxWith (fx::Type::plate)));     // P2 is "Decay" there too
            expect (enabled(), "Hall -> Plate: the macro still drives Decay");
            expect (a.loadPreset (fxWith (fx::Type::chorus)));    // P2 means something else
            expect (! enabled(), "Plate -> Chorus: switched off");
            expect (a.getLastLoadWarning().contains ("sound macro"), a.getLastLoadWarning());
            expectEquals (type(), (int) fx::Type::chorus);
        }

        beginTest ("Sound's own after edits by hand; favourites of two instances; the name of a state without one");
        {
            SonoveilAudioProcessor a;
            expect (a.loadFactoryPreset (3));
            auto* width = a.apvts.getParameter ("space.width");
            const float own = width->getValue();
            width->setValueNotifyingHost (own > 0.5f ? 0.1f : 0.9f);
            expect (a.restoreSoundsOwn (presets::Kind::space));
            expectWithinAbsoluteError (width->getValue(), own, 1.0e-4f);

            // two instances share settings.json: neither loses the other's change
            presets::UserLibrary one (root), two (root);
            one.setFavourite ("fav-one", true);
            two.setFavourite ("fav-two", true);
            one.rescan();
            expect (one.isFavourite ("fav-one") && one.isFavourite ("fav-two"));
            presets::UserLibrary fresh (root);
            expect (fresh.isFavourite ("fav-one") && fresh.isFavourite ("fav-two"));
            one.setFavourite ("fav-one", false);
            two.setFavourite ("fav-two", false);

            // no preset name in the state: "Init" only for the initial values
            auto load = [] (SonoveilAudioProcessor& proc, const juce::String& xml) {
                juce::MemoryBlock blob;
                juce::AudioProcessor::copyXmlToBinary (*juce::parseXML (xml), blob);
                proc.setStateInformation (blob.getData(), (int) blob.getSize());
            };
            SonoveilAudioProcessor b;
            load (b, "<SONOVEIL_STATE stateVersion=\"1\"><PARAMS/></SONOVEIL_STATE>");
            expectEquals (b.getCurrentPresetName(), juce::String ("Init"));
            load (b, "<SONOVEIL_STATE stateVersion=\"1\"><PARAMS><PARAM id=\"layer.a.level\" value=\"-20\"/></PARAMS></SONOVEIL_STATE>");
            expectEquals (b.getCurrentPresetName(), juce::String ("Untitled"));
            // the state's <SOUND> carries metadata only (no shapes / patterns twice)
            juce::MemoryBlock blob;
            a.getStateInformation (blob);
            const auto xml = juce::AudioProcessor::getXmlFromBinary (blob.getData(), (int) blob.getSize());
            expect (xml != nullptr && xml->getChildByName ("SOUND") != nullptr);
            if (xml != nullptr && xml->getChildByName ("SOUND") != nullptr)
            {
                const auto text = xml->getChildByName ("SOUND")->getAllSubText();
                expect (! text.contains ("\"modData\"") && ! text.contains ("\"fxData\""));
            }
        }

        beginTest ("factory macro assignments: neutral at the 50 % default, audible when moved");
        {
            auto render = [] (SonoveilAudioProcessor& p) {
                p.setPlayConfigDetails (0, 2, 48000.0, 256);
                p.prepareToPlay (48000.0, 256);
                std::vector<float> out;
                juce::AudioBuffer<float> b (2, 256);
                for (int k = 0; k < 150; ++k)
                {
                    juce::MidiBuffer midi;
                    if (k == 0) for (int n : { 60, 64, 67 }) midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 90), 0);
                    b.clear();
                    p.processBlock (b, midi);
                    for (int i = 0; i < 256; ++i) out.push_back (b.getSample (0, i));
                }
                return out;
            };
            auto rms = [] (const std::vector<float>& x) { double s = 0; for (size_t i = x.size() / 2; i < x.size(); ++i) s += x[i] * x[i]; return std::sqrt (s / (double) (x.size() / 2)); };
            for (int index : { 1, 7, 13 })
            {
                const auto& f = presets::factory()[(size_t) index];
                auto withoutMacros = f;
                withoutMacros.routes.clear();
                for (const auto& r : f.routes)
                    if (r.source.rfind ("macro.", 0) != 0)
                    {
                        auto copy = r;
                        if (copy.via == "macro.sound.7") { copy.via.clear(); copy.amount *= 0.5f; } // Motion at 50 % = original depth
                        withoutMacros.routes.push_back (copy);
                    }
                SonoveilAudioProcessor a, b;
                a.loadPreset (f, false);
                b.loadPreset (withoutMacros, false);
                const auto ra = render (a), rb = render (b);
                float maxDiff = 0.0f;
                for (size_t i = 0; i < ra.size(); ++i) maxDiff = std::max (maxDiff, std::abs (ra[i] - rb[i]));
                expect (maxDiff < 2.0e-3f, f.name + ": macros at default change the sound by " + juce::String (maxDiff));

                SonoveilAudioProcessor lo, hi;
                lo.loadPreset (f, false);
                hi.loadPreset (f, false);
                set (lo, "macro.sound.5", 0.0f);
                set (hi, "macro.sound.5", 100.0f);
                const double rLo = rms (render (lo)), rHi = rms (render (hi));
                expect (rHi > rLo * 1.2, f.name + ": Presence 100 % should be more present than 0 % (" + juce::String (rLo) + " / " + juce::String (rHi) + ")");
            }
        }

        beginTest ("edited marker: clean after every factory load, set by a macro, cleared when put back, kept across a state");
        {
            const auto& f = sonoveil::presets::factory();
            SonoveilAudioProcessor p;
            for (size_t i = 0; i < f.size(); ++i)
            {
                p.loadFactoryPreset ((int) i);
                expect (! p.isPresetDirty(), f[i].name + ": edited right after loading");
            }
            p.loadFactoryPreset (11);
            const auto name = p.getCurrentPresetName();
            auto* macro = p.apvts.getParameter ("macro.sound.1");
            const float before = macro->getValue();
            macro->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, before + 0.2f));
            expect (p.isPresetDirty(), "a macro moved: not marked as edited");
            auto* out = p.apvts.getParameter ("master.outputGainDb");
            macro->setValueNotifyingHost (before);
            out->setValueNotifyingHost (0.3f);
            expect (! p.isPresetDirty(), "the output gain alone marked the sound as edited");

            // reopened project: the edited sound stays edited and keeps its name; an unedited one is clean
            macro->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, before + 0.2f));
            juce::MemoryBlock edited;
            p.getStateInformation (edited);
            SonoveilAudioProcessor q;
            q.setStateInformation (edited.getData(), (int) edited.getSize());
            expectEquals (q.getCurrentPresetName(), name);
            expect (q.isPresetDirty(), "edited sound reopened: not marked as edited");
            p.loadFactoryPreset (11);
            juce::MemoryBlock clean;
            p.getStateInformation (clean);
            SonoveilAudioProcessor r;
            r.setStateInformation (clean.getData(), (int) clean.getSize());
            expectEquals (r.getCurrentPresetName(), name);
            expect (! r.isPresetDirty(), "unedited sound reopened: marked as edited");
        }

        beginTest ("host programs: one program; a host program change after the state does not replace the sound (Cubase, C6)");
        {
            SonoveilAudioProcessor p;
            p.loadFactoryPreset (11);
            const auto name = p.getCurrentPresetName();
            juce::MemoryBlock state;
            p.getStateInformation (state);
            SonoveilAudioProcessor q;
            q.setStateInformation (state.getData(), (int) state.getSize());
            expectEquals (q.getNumPrograms(), 1);
            q.setCurrentProgram (0); // what Cubase did after restoring the state
            expectEquals (q.getCurrentPresetName(), name);
            expectEquals (q.getProgramName (0), name);
        }

        root.deleteRecursively();
        SonoveilAudioProcessor::userLibraryRootOverride = juce::File();
    }
};

static PresetTests presetTests;
} // namespace
