// The user preset folder is shared by every instance and by the standalone app
// (docs/PRE_RELEASE_QUALITY_REPORT.md §3.3): an instance that has not looked at the folder for a while
// must not overwrite or delete what another one put there, and nothing unreadable is written.
// Everything here happens in a temporary folder of its own; the real user folder is never touched.
#include "Presets/PresetLibrary.h"
#include "PluginProcessor.h"
#include "UI/SavePrompt.h"

#include <juce_core/juce_core.h>

#include "TestOs.h"

#include <thread>

namespace
{
using namespace sonoveil;

presets::Preset makePreset (const juce::String& name, const juce::String& description, presets::Kind kind = presets::Kind::fullSound)
{
    presets::Preset p;
    p.kind = kind;
    p.uuid = juce::Uuid().toDashedString();
    p.name = name;
    p.description = description;
    if (kind == presets::Kind::fullSound) p.parameters = { { "layer.a.level", -3.0 } };
    return p;
}

juce::StringArray jsonFiles (const presets::UserLibrary& lib)
{
    juce::StringArray names;
    for (const auto& f : lib.presetDirectory().findChildFiles (juce::File::findFiles, false, "*.json")) names.add (f.getFileName());
    names.sort (true);
    return names;
}

int leftovers (const presets::UserLibrary& lib)
{
    int n = 0;
    for (const auto& f : lib.presetDirectory().findChildFiles (juce::File::findFiles, false)) // hidden files included
        if (! f.hasFileExtension ("json")) ++n;
    return n;
}

// A save by somebody who tries again when the folder is busy (the lock gives up after a few seconds
// and says so; under a sanitizer eight writers easily take longer than that).
juce::String saveRetrying (presets::UserLibrary& lib, const presets::Preset& p)
{
    for (int attempt = 0; attempt < 200; ++attempt)
    {
        const auto error = lib.save (p);
        if (! error.contains ("in use")) return error;
    }
    return "the folder stayed busy";
}

const presets::Preset* byUuid (const presets::UserLibrary& lib, const juce::String& uuid)
{
    for (const auto& p : lib.presets())
        if (p.uuid == uuid) return &p;
    return nullptr;
}

class PresetSafetyTests final : public juce::UnitTest
{
public:
    PresetSafetyTests() : juce::UnitTest ("Preset safety", "presetsafety") {}

    void runTest() override
    {
        const auto base = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sonoveil-safety-" + juce::Uuid().toDashedString());
        int folder = 0;
        auto freshRoot = [&] { return base.getChildFile (juce::String (++folder)); };

        beginTest ("two instances, the same new name: both presets exist, neither took the other's file");
        {
            const auto root = freshRoot();
            presets::UserLibrary a (root), b (root); // both looked at the empty folder
            const auto pa = makePreset ("Pad", "from A"), pb = makePreset ("Pad", "from B");
            expectEquals (a.save (pa), juce::String());
            expectEquals (b.save (pb), juce::String()); // B's list never saw A's preset
            presets::UserLibrary fresh (root);
            expectEquals ((int) fresh.presets().size(), 2);
            expect (byUuid (fresh, pa.uuid) != nullptr && byUuid (fresh, pa.uuid)->description == "from A", "A's preset is intact");
            expect (byUuid (fresh, pb.uuid) != nullptr && byUuid (fresh, pb.uuid)->description == "from B", "B's preset is intact");
            expect (byUuid (fresh, pa.uuid)->file != byUuid (fresh, pb.uuid)->file);
            expectEquals (leftovers (fresh), 0, "no temporary files");
        }

        beginTest ("a stale list does not delete another preset that now has the file");
        {
            const auto root = freshRoot();
            presets::UserLibrary a (root), b (root);
            const auto old = makePreset ("Pad", "the old one");
            expectEquals (a.save (old), juce::String());
            b.rescan(); // both know "Pad" in Pad.json
            const auto fileOfOld = byUuid (b, old.uuid)->file;
            expectEquals (b.remove (old.uuid), juce::String());
            const auto replacement = makePreset ("Pad", "the new one");
            expectEquals (b.save (replacement), juce::String());
            expect (byUuid (b, replacement.uuid)->file == fileOfOld, "the new preset took the free file name");
            // A still lists the old preset in that file
            expect (byUuid (a, old.uuid) != nullptr && byUuid (a, old.uuid)->file == fileOfOld);
            expect (a.remove (old.uuid).isNotEmpty(), "deleting what is gone says so");
            presets::UserLibrary fresh (root);
            expectEquals ((int) fresh.presets().size(), 1);
            expect (byUuid (fresh, replacement.uuid) != nullptr && byUuid (fresh, replacement.uuid)->description == "the new one", "the other instance's preset is still there");
            expect (byUuid (a, replacement.uuid) != nullptr, "after the attempt A's list is the folder as it is");
        }

        beginTest ("a stale list does not overwrite another preset that now has the file");
        {
            const auto root = freshRoot();
            presets::UserLibrary a (root), b (root);
            auto mine = makePreset ("Pad", "version 1");
            expectEquals (a.save (mine), juce::String());
            b.rescan();
            const auto file = byUuid (a, mine.uuid)->file;
            expectEquals (b.remove (mine.uuid), juce::String());
            const auto theirs = makePreset ("Pad", "theirs");
            expectEquals (b.save (theirs), juce::String()); // now in the file A remembers for `mine`
            mine.description = "version 2";
            expectEquals (a.save (mine), juce::String()); // "overwrite my preset": its file is another preset's now
            presets::UserLibrary fresh (root);
            expectEquals ((int) fresh.presets().size(), 2);
            expect (byUuid (fresh, theirs.uuid) != nullptr && byUuid (fresh, theirs.uuid)->description == "theirs", "their preset was not overwritten");
            expect (byUuid (fresh, theirs.uuid)->file == file);
            expect (byUuid (fresh, mine.uuid) != nullptr && byUuid (fresh, mine.uuid)->description == "version 2", "mine was saved, in a file of its own");
        }

        beginTest ("an overwrite updates the newest version of the file, also when another instance changed it since");
        {
            const auto root = freshRoot();
            presets::UserLibrary a (root), b (root);
            auto p = makePreset ("Pad", "version 1");
            expectEquals (a.save (p), juce::String());
            b.rescan();
            p.description = "version 2 from B";
            expectEquals (b.save (p), juce::String());
            p.description = "version 3 from A";
            expectEquals (a.save (p), juce::String());
            presets::UserLibrary fresh (root);
            expectEquals ((int) fresh.presets().size(), 1, "one preset, one file");
            expectEquals (fresh.presets().front().description, juce::String ("version 3 from A"));
            expectEquals (jsonFiles (fresh).size(), 1);
        }

        beginTest ("the processor: saving under a name another instance used meanwhile overwrites that preset (one preset per name)");
        {
            const auto root = freshRoot();
            SonoveilAudioProcessor::userLibraryRootOverride = root;
            {
                SonoveilAudioProcessor a, b;
                expectEquals ((int) a.userLibrary().presets().size(), 0);
                expectEquals ((int) b.userLibrary().presets().size(), 0); // both libraries exist and are empty
                expectEquals (a.saveUserPreset ("Same Name"), juce::String());
                b.apvts.getParameter ("macro.sound.1")->setValueNotifyingHost (0.9f);
                expectEquals (b.saveUserPreset ("Same Name"), juce::String());
                presets::UserLibrary fresh (root);
                expectEquals ((int) fresh.presets().size(), 1, "not two presets with one name");
                expectEquals (jsonFiles (fresh).size(), 1);
                bool found = false;
                for (const auto& e : fresh.presets().front().parameters)
                    if (e.id == "macro.sound.1") { found = true; expectWithinAbsoluteError (e.value, 90.0, 0.01); }
                expect (found, "the later save is what the file holds");
                // parts too
                expectEquals (a.saveUserPart (a.captureFxSlot (fx::firstSlot[fx::busMaster], "Same Slot")), juce::String());
                expectEquals (b.saveUserPart (b.captureFxSlot (fx::firstSlot[fx::busMaster], "Same Slot")), juce::String());
                fresh.rescan();
                expectEquals ((int) fresh.presets().size(), 2);
            }
            SonoveilAudioProcessor::userLibraryRootOverride = juce::File();
        }

        beginTest ("replacing needs the version the user saw: a preset changed or created elsewhere in between is not replaced or deleted");
        {
            const auto root = freshRoot();
            SonoveilAudioProcessor::userLibraryRootOverride = root;
            {
                using Kind = presets::Kind;
                SonoveilAudioProcessor a, b;
                (void) a.userLibrary();
                (void) b.userLibrary();
                // a new name: nothing to confirm
                auto target = a.userSaveTarget ("Pad", Kind::fullSound);
                expect (! target.exists && ! target.needsConfirmation && target.revision.isEmpty());
                // ... but B saves that name first: A's save (which saw nothing there) does not replace B's preset
                b.apvts.getParameter ("macro.sound.1")->setValueNotifyingHost (0.9f);
                expectEquals (b.saveUserPreset ("Pad"), juce::String());
                auto error = a.saveUserPreset ("Pad", Kind::fullSound, &target.revision);
                expect (error.contains ("changed in another SONOVEIL"), error);
                expect (a.getCurrentPresetName() != "Pad", "the failed save did not rename the current sound");
                presets::UserLibrary fresh (root);
                expectEquals ((int) fresh.presets().size(), 1);
                auto macroOf = [] (const presets::Preset& p) {
                    for (const auto& e : p.parameters)
                        if (e.id == "macro.sound.1") return e.value;
                    return -1.0;
                };
                expectWithinAbsoluteError (macroOf (fresh.presets().front()), 90.0, 0.01, "B's preset is intact");
                // A asks again: now there is a preset of that name, and it is not A's sound -> a question
                target = a.userSaveTarget ("pad", Kind::fullSound); // names compare without case
                expect (target.exists && target.needsConfirmation && ! target.changedElsewhere);
                expectEquals (target.name, juce::String ("Pad"));
                expect (ui::overwriteQuestion (target).contains ("already exists"));
                // while the question is open, B saves again: the answer "Replace" was about the older version
                b.apvts.getParameter ("macro.sound.1")->setValueNotifyingHost (0.8f);
                expectEquals (b.saveUserPreset ("Pad"), juce::String());
                error = a.saveUserPreset ("Pad", Kind::fullSound, &target.revision);
                expect (error.contains ("changed in another SONOVEIL"), error);
                fresh.rescan();
                expectWithinAbsoluteError (macroOf (fresh.presets().front()), 80.0, 0.01, "B's newer version is intact");
                // asked again and answered with nothing in between: replaced
                target = a.userSaveTarget ("Pad", Kind::fullSound);
                a.apvts.getParameter ("macro.sound.1")->setValueNotifyingHost (0.1f);
                expectEquals (a.saveUserPreset ("Pad", Kind::fullSound, &target.revision), juce::String());
                fresh.rescan();
                expectEquals ((int) fresh.presets().size(), 1);
                expectWithinAbsoluteError (macroOf (fresh.presets().front()), 10.0, 0.01);
                // A's own sound saved again: no question ...
                target = a.userSaveTarget ("Pad", Kind::fullSound);
                expect (target.exists && ! target.needsConfirmation);
                expectEquals (a.saveUserPreset ("Pad", Kind::fullSound, &target.revision), juce::String());
                // ... unless another instance changed that preset since A saved it
                expectEquals (b.saveUserPreset ("Pad"), juce::String());
                target = a.userSaveTarget ("Pad", Kind::fullSound);
                expect (target.needsConfirmation && target.changedElsewhere);
                expect (ui::overwriteQuestion (target).contains ("changed in another SONOVEIL"));
                // a part of the same name is another preset: no clash with the sound
                target = a.userSaveTarget ("Pad", Kind::motion);
                expect (! target.exists);
                expectEquals (a.saveUserPreset ("Pad", Kind::motion, &target.revision), juce::String());
                target = a.userSaveTarget ("Pad", Kind::motion);
                expect (target.exists && target.needsConfirmation, "a part is never 'the current sound saved again'");
                // parts saved from the FX page
                auto slotTarget = a.userSaveTarget ("My Slot", Kind::fxSlot);
                expectEquals (b.saveUserPart (b.captureFxSlot (fx::firstSlot[fx::busMaster], "My Slot")), juce::String());
                error = a.saveUserPart (a.captureFxSlot (fx::firstSlot[fx::busMaster], "My Slot"), &slotTarget.revision);
                expect (error.contains ("changed in another SONOVEIL"), error);

                // delete: the version shown in the list, not one saved since
                presets::UserLibrary listA (root), listB (root);
                const auto* shown = listA.findByName ("Pad");
                expect (shown != nullptr);
                const auto uuid = shown->uuid, revision = shown->revision;
                auto updated = *listB.findByName ("Pad");
                updated.description = "updated in B";
                expectEquals (listB.save (updated), juce::String());
                expect (listA.remove (uuid, &revision).contains ("changed in another SONOVEIL"), "a newer version is not deleted");
                expect (listA.findByName ("Pad") != nullptr && listA.findByName ("Pad")->description == "updated in B", "and the list now shows it");
                const auto newer = listA.findByName ("Pad")->revision;
                expectEquals (listA.remove (uuid, &newer), juce::String());
                expect (listB.remove (uuid, &newer).isNotEmpty(), "already gone");
            }
            SonoveilAudioProcessor::userLibraryRootOverride = juce::File();
        }

        beginTest ("what would not load again is not written, and the folder stays as it was");
        {
            const auto root = freshRoot();
            presets::UserLibrary lib (root);
            const auto good = makePreset ("Good", "stays");
            expectEquals (lib.save (good), juce::String());
            const auto filesBefore = jsonFiles (lib);
            const auto textBefore = byUuid (lib, good.uuid)->file.loadFileAsString();

            auto unknownId = makePreset ("Bad 1", {});
            unknownId.parameters.push_back ({ "no.such.parameter", 1.0 });
            auto outOfRange = makePreset ("Bad 2", {});
            outOfRange.parameters = { { "layer.a.level", 500.0 } };
            auto notFinite = makePreset ("Bad 3", {});
            notFinite.parameters = { { "layer.a.level", std::numeric_limits<double>::quiet_NaN() } };
            auto noUuid = makePreset ("Bad 5", {});
            noUuid.uuid = {};
            auto noName = makePreset ("   ", {});
            auto wrongKind = makePreset ("Bad 6", {}, presets::Kind::space);
            wrongKind.parameters = { { "layer.a.level", -3.0 } }; // not a Space parameter
            auto cycle = makePreset ("Bad 7", {});
            cycle.routes.push_back ({ "lfo1", "mod.lfo1.rate", "", 0.5f });
            auto sameAsGood = good; // the same uuid: an overwrite - with content that does not load
            sameAsGood.parameters = { { "layer.a.level", 500.0 } };
            int n = 0;
            for (const auto* bad : { &unknownId, &outOfRange, &notFinite, &noUuid, &noName, &wrongKind, &cycle, &sameAsGood })
            {
                ++n;
                expect (lib.save (*bad).isNotEmpty(), "case " + juce::String (n) + " was saved");
                expect (jsonFiles (lib) == filesBefore, "case " + juce::String (n) + " changed the folder");
            }
            expectEquals (byUuid (lib, good.uuid)->file.loadFileAsString(), textBefore, "the existing preset is untouched");
            expectEquals (leftovers (lib), 0);
        }

        beginTest ("a save that fails on the way leaves the existing preset as it was, and says so");
        {
            const auto root = freshRoot();
            presets::UserLibrary lib (root);
            auto p = makePreset ("Keep Me", "version 1");
            expectEquals (lib.save (p), juce::String());
            const auto file = byUuid (lib, p.uuid)->file;
            const auto before = file.loadFileAsString();
            p.description = "version 2";
            juce::String error, removeError;
            {
                // macOS: the folder cannot be written (no temporary file, no rename). Windows: another program has the file open
                // and lets nobody replace or delete it
                const testos::UnchangeableFile blocked (file);
                expect (blocked.active());
                error = lib.save (p);
                removeError = lib.remove (p.uuid);
            }
            expect (error.isNotEmpty(), "the failed save is reported");
            expect (removeError.isNotEmpty(), "the failed delete is reported");
            expectEquals (file.loadFileAsString(), before, "the old version is intact");
            expectEquals (leftovers (lib), 0);
            lib.rescan();
            expect (byUuid (lib, p.uuid) != nullptr && byUuid (lib, p.uuid)->description == "version 1");

            // favourites: a settings file that cannot be written is reported, and the list shows what is on disk
            const auto settings = root.getChildFile ("settings.json");
            expectEquals (lib.setFavourite ("fav-1", true), juce::String());
            juce::String favError;
            {
                const testos::UnchangeableFile blocked (settings);
                expect (blocked.active());
                favError = lib.setFavourite ("fav-2", true);
            }
            expect (favError.isNotEmpty());
            expect (lib.isFavourite ("fav-1") && ! lib.isFavourite ("fav-2"));
            expect (settings.existsAsFile());
        }

        beginTest ("a file that is not a preset is never taken as a free name, and a huge file is not read");
        {
            const auto root = freshRoot();
            presets::UserLibrary lib (root);
            lib.presetDirectory().createDirectory();
            const auto foreign = lib.presetDirectory().getChildFile ("Pad.json");
            foreign.replaceWithText ("somebody's notes, not a preset");
            const auto p = makePreset ("Pad", "mine");
            expectEquals (lib.save (p), juce::String());
            expectEquals (foreign.loadFileAsString(), juce::String ("somebody's notes, not a preset"));
            expect (byUuid (lib, p.uuid) != nullptr && byUuid (lib, p.uuid)->file != foreign);
            expectEquals (lib.errors().size(), 1);

            const auto huge = lib.presetDirectory().getChildFile ("Huge.json");
            {
                juce::FileOutputStream out (huge);
                juce::MemoryBlock chunk (1024 * 1024, true);
                for (int i = 0; i < 9; ++i) out.write (chunk.getData(), chunk.getSize());
            }
            lib.rescan();
            bool reported = false;
            for (const auto& e : lib.errors()) reported = reported || (e.startsWith ("Huge.json") && e.contains ("too large"));
            expect (reported, "a 9 MB file is reported, not parsed");
            expect (byUuid (lib, p.uuid) != nullptr);
        }

        beginTest ("many instances saving at the same moment: every preset arrives whole, in a file of its own");
        {
            const auto root = freshRoot();
            constexpr int writers = 8, rounds = 6;
            std::vector<std::vector<presets::Preset>> made ((size_t) writers);
            std::vector<juce::StringArray> errors ((size_t) writers);
            std::vector<std::thread> threads;
            for (int w = 0; w < writers; ++w)
                threads.emplace_back ([&, w] {
                    presets::UserLibrary lib (root);
                    for (int r = 0; r < rounds; ++r)
                    {
                        auto p = makePreset ("Same Name " + juce::String (r), "writer " + juce::String (w) + " round " + juce::String (r));
                        if (const auto e = saveRetrying (lib, p); e.isNotEmpty()) errors[(size_t) w].add (e);
                        made[(size_t) w].push_back (p);
                    }
                });
            for (auto& t : threads) t.join();
            presets::UserLibrary fresh (root);
            for (const auto& e : errors) expect (e.isEmpty(), e.joinIntoString ("; "));
            expectEquals (fresh.errors().size(), 0, fresh.errors().joinIntoString ("; "));
            expectEquals ((int) fresh.presets().size(), writers * rounds);
            int intact = 0;
            for (const auto& list : made)
                for (const auto& p : list)
                    if (const auto* found = byUuid (fresh, p.uuid); found != nullptr && found->description == p.description) ++intact;
            expectEquals (intact, writers * rounds);
            expectEquals (leftovers (fresh), 0);
        }

        beginTest ("many instances overwriting one preset at the same moment: the file is always one whole version");
        {
            const auto root = freshRoot();
            presets::UserLibrary first (root);
            auto shared = makePreset ("Shared", "start");
            expectEquals (first.save (shared), juce::String());
            constexpr int writers = 8, rounds = 10;
            std::atomic<int> failed { 0 }, unreadable { 0 };
            std::atomic<bool> stop { false };
            std::thread reader ([&] {
                const auto file = byUuid (first, shared.uuid)->file;
                while (! stop.load())
                {
                    presets::Preset p;
                    if (presets::parse (file.loadFileAsString(), p).isNotEmpty()) ++unreadable; // a half-written or missing file
                }
            });
            std::vector<std::thread> threads;
            for (int w = 0; w < writers; ++w)
                threads.emplace_back ([&, w] {
                    presets::UserLibrary lib (root);
                    auto mine = shared;
                    for (int r = 0; r < rounds; ++r)
                    {
                        mine.description = "writer " + juce::String (w) + " round " + juce::String (r);
                        if (saveRetrying (lib, mine).isNotEmpty()) ++failed;
                    }
                });
            for (auto& t : threads) t.join();
            stop = true;
            reader.join();
            expectEquals (failed.load(), 0);
            expectEquals (unreadable.load(), 0, "a reader saw the file missing or half-written");
            presets::UserLibrary fresh (root);
            expectEquals ((int) fresh.presets().size(), 1);
            expect (fresh.presets().front().description.startsWith ("writer "));
            expectEquals (leftovers (fresh), 0);
        }

        beginTest ("separate processes saving at the same moment (the standalone app next to a host): nothing is lost or mixed");
        {
            const auto root = freshRoot();
            presets::UserLibrary first (root);
            auto shared = makePreset ("Shared", "start");
            shared.uuid = "00000000-0000-0000-0000-00000000cafe";
            expectEquals (first.save (shared), juce::String());
            constexpr int processes = 4, rounds = 8;
            const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
            std::vector<std::unique_ptr<juce::ChildProcess>> children;
            for (int i = 0; i < processes; ++i)
            {
                auto child = std::make_unique<juce::ChildProcess>();
                expect (child->start (juce::StringArray { exe.getFullPathName(), "--preset-worker", root.getFullPathName(), juce::String (i), juce::String (rounds), shared.uuid }),
                        "the worker process starts");
                children.push_back (std::move (child));
            }
            for (auto& child : children)
            {
                expect (child->waitForProcessToFinish (120000), "the worker process ends");
                expectEquals ((int) child->getExitCode(), 0, "a worker reported failed saves: " + child->readAllProcessOutput());
            }
            presets::UserLibrary fresh (root);
            expectEquals (fresh.errors().size(), 0, fresh.errors().joinIntoString ("; "));
            expectEquals ((int) fresh.presets().size(), processes * rounds + 1);
            juce::StringArray seen;
            for (const auto& p : fresh.presets())
                if (p.uuid != shared.uuid && p.name == "Same Name" && p.description.startsWith ("process ")) seen.addIfNotAlreadyThere (p.description);
            expectEquals (seen.size(), processes * rounds, "every new preset is whole and in a file of its own");
            expect (byUuid (fresh, shared.uuid) != nullptr && byUuid (fresh, shared.uuid)->description.startsWith ("process "), "the shared preset is one whole version");
            expectEquals (leftovers (fresh), 0);
        }

        base.deleteRecursively(); // only what this test created (a folder with a random name in the temporary directory)
    }
};

PresetSafetyTests presetSafetyTests;
} // namespace

// sonoveil_tests --preset-worker <root> <id> <rounds> <shared uuid>: one of several processes that save
// into the same user folder at the same time (started by the test above). Exit code = failed saves.
int sonoveilPresetWorker (const juce::File& root, int id, int rounds, const juce::String& sharedUuid); // called from Tests/TestMain.cpp
int sonoveilPresetWorker (const juce::File& root, int id, int rounds, const juce::String& sharedUuid)
{
    sonoveil::presets::UserLibrary lib (root);
    int failed = 0;
    for (int r = 0; r < rounds; ++r)
    {
        const auto tag = juce::String (id) + "-" + juce::String (r);
        // the same name in every process, so all of them want "Same Name.json", then "Same Name 2.json", ...
        auto fresh = makePreset ("Same Name", "process " + tag);
        if (const auto e = saveRetrying (lib, fresh); e.isNotEmpty()) { ++failed; std::fprintf (stderr, "%s\n", e.toRawUTF8()); }
        auto shared = makePreset ("Shared", "process " + tag);
        shared.uuid = sharedUuid;
        if (const auto e = saveRetrying (lib, shared); e.isNotEmpty()) { ++failed; std::fprintf (stderr, "%s\n", e.toRawUTF8()); }
    }
    return failed;
}
