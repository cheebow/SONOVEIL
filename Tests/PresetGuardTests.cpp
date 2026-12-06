// The user preset folder: a change either happens completely or leaves everything as it was
// (docs/PRE_RELEASE_QUALITY_FIX_REPORT.md R-04 .. R-06) - when a write stops short, when the folder
// cannot be locked, and when two instances or two programs decide about the same preset.
// Everything here happens in a temporary folder of its own; the real user folder is never touched.
#include "Presets/PresetLibrary.h"
#include "PluginProcessor.h"
#include "UI/SavePrompt.h"

#include <juce_core/juce_core.h>

#include <cheebow/testing/FileFaults.h>

#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

namespace
{
using namespace sonoveil;
using presets::Kind;

presets::Preset preset (const juce::String& name, const juce::String& description, Kind kind = Kind::fullSound)
{
    presets::Preset p;
    p.kind = kind;
    p.uuid = juce::Uuid().toDashedString();
    p.name = name;
    p.description = description;
    if (kind == Kind::fullSound) p.parameters = { { "layer.a.level", -3.0 } };
    return p;
}

const presets::Preset* find (const presets::UserLibrary& lib, const juce::String& uuid, Kind kind = Kind::fullSound)
{
    for (const auto& p : lib.presets())
        if (p.uuid == uuid && p.kind == kind) return &p;
    return nullptr;
}

// Every file under the root with its bytes: "nothing was changed" means this is equal before and after.
std::map<juce::String, juce::MemoryBlock> folderBytes (const juce::File& root)
{
    std::map<juce::String, juce::MemoryBlock> all;
    for (const auto& f : root.findChildFiles (juce::File::findFiles, true))
    {
        juce::MemoryBlock b;
        f.loadFileAsData (b);
        all[f.getRelativePathFrom (root)] = b;
    }
    return all;
}

juce::int64 fileSizeOf (const presets::Preset& p) { return (juce::int64) presets::toJson (p).replace ("\r\n", "\n").getNumBytesAsUTF8(); }

ino_t inodeOf (const juce::File& f)
{
    struct stat info {};
    return ::stat (f.getFullPathName().toRawUTF8(), &info) == 0 ? info.st_ino : 0;
}

// The folder is written with CheebowAudioKit's SafeFile; the test program compiles it with its test hooks
// (CMakeLists.txt). The plug-in has none (CTest sonoveil_no_test_hooks).
cheebow::audio::files::testing::FileFaults& kitFaults() { return cheebow::audio::files::testing::fileFaults(); }

struct FaultReset
{
    ~FaultReset()
    {
        kitFaults().reset();
    }
};

juce::File thisProgram() { return juce::File::getSpecialLocation (juce::File::currentExecutableFile); }

class PresetGuardTests final : public juce::UnitTest
{
public:
    PresetGuardTests() : juce::UnitTest ("Preset guard", "presetsafety") {}

    void runTest() override
    {
        const auto base = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sonoveil-guard-" + juce::Uuid().toDashedString());
        int folder = 0;
        auto freshRoot = [&] { return base.getChildFile (juce::String (++folder)); };

        beginTest ("R-04: a write that stops short, or a rename that fails, leaves the old preset byte for byte; only the writer's own temporary file goes");
        {
            const FaultReset reset;
            const auto root = freshRoot();
            presets::UserLibrary lib (root);
            auto p = preset ("Keep Me", "version 1");
            expectEquals (lib.save (p), juce::String());
            expectEquals (lib.setFavourite (p.uuid, true), juce::String());
            // somebody else's temporary files (another writer's, an older version's): not ours to remove
            const auto foreign = lib.presetDirectory().getChildFile (".sv-0123456789abcdef.tmp"), foreignOld = lib.presetDirectory().getChildFile (".Keep Me.json.1a2b3c4d5e6f.tmp");
            foreign.replaceWithText ("another writer's");
            foreignOld.replaceWithText ("an older writer's");
            const auto before = folderBytes (root);
            p.description = "version 2 " + juce::String::repeatedString ("x", 4000);
            for (const juce::int64 stopAfter : { (juce::int64) 0, (juce::int64) 1, (juce::int64) 100, (juce::int64) 3000 })
            {
                kitFaults().failWriteAfterBytes = stopAfter;
                const auto error = lib.save (p);
                expect (error.contains ("cannot write"), "a write that stopped after " + juce::String (stopAfter) + " bytes was reported as: " + error);
                expect (folderBytes (root) == before, "the folder changed (write stopped after " + juce::String (stopAfter) + " bytes)");
                if (stopAfter > 1) continue; // (the settings file is shorter than that: its write would be complete)
                expect (lib.setFavourite ("another", true).isNotEmpty(), "the settings file too");
                expect (folderBytes (root) == before, "settings.json changed");
            }
            kitFaults().failWriteAfterBytes = -1;
            kitFaults().failPublish = true;
            expect (lib.save (p).contains ("cannot replace"));
            expect (lib.setFavourite ("another", true).contains ("cannot replace"));
            expect (folderBytes (root) == before, "the folder changed (rename failed)");
            // Export goes through the same writer
            const auto exported = root.getChildFile ("exported.json");
            kitFaults().failPublish = false;
            expectEquals (presets::writeAtomically (exported, "first export"), juce::String());
            kitFaults().failWriteAfterBytes = 3;
            expect (presets::writeAtomically (exported, "second export, longer").isNotEmpty());
            kitFaults().failWriteAfterBytes = -1;
            kitFaults().failPublish = true;
            expect (presets::writeAtomically (exported, "third export").isNotEmpty());
            expectEquals (exported.loadFileAsString(), juce::String ("first export"));
            expectEquals (root.findChildFiles (juce::File::findFiles, false, ".sv-*").size(), 0, "a temporary file was left beside the export");
            // without the faults the same save goes through, and the list shows what is on disk
            kitFaults().failPublish = false;
            expectEquals (lib.save (p), juce::String());
            expect (find (lib, p.uuid) != nullptr && find (lib, p.uuid)->description.startsWith ("version 2"));
            expect (lib.isFavourite (p.uuid) && ! lib.isFavourite ("another"));
            expect (foreign.loadFileAsString() == "another writer's" && foreignOld.loadFileAsString() == "an older writer's");
        }

        beginTest ("6F-7: a new preset is created only where nothing is; a file that changed since the scan is neither replaced nor deleted");
        {
            const FaultReset reset;
            const auto root = freshRoot();
            presets::UserLibrary lib (root);
            // a name that is taken by something the scan does not see as a file (a link that leads nowhere): not replaced
            lib.presetDirectory().createDirectory();
            const auto taken = lib.presetDirectory().getChildFile ("Pad.json");
            expect (::symlink ("/nonexistent/sonoveil-6f7", taken.getFullPathName().toRawUTF8()) == 0);
            auto p = preset ("Pad", "version 1");
            expectEquals (lib.save (p), juce::String());
            expectEquals (find (lib, p.uuid)->file.getFileName(), juce::String ("Pad 2.json"), "the next free name");
            struct stat link {};
            expect (::lstat (taken.getFullPathName().toRawUTF8(), &link) == 0 && S_ISLNK (link.st_mode), "the link was replaced");
            expect (::unlink (taken.getFullPathName().toRawUTF8()) == 0);

            // another program (one that takes no lock) rewrites the preset's file after the scan, before the rename
            const auto file = find (lib, p.uuid)->file;
            kitFaults().beforeReplace = [file] { file.replaceWithText ("somebody else's, written in between"); };
            p.description = "version 2";
            const auto error = lib.save (p);
            kitFaults().beforeReplace = nullptr;
            expectEquals (error, presets::UserLibrary::changedElsewhere ("Pad"));
            expectEquals (file.loadFileAsString(), juce::String ("somebody else's, written in between"), "the other program's file was replaced");
            expectEquals (lib.presetDirectory().findChildFiles (juce::File::findFiles, false, ".sv-*").size(), 0, "a temporary file was left");

            // the same save again, with the folder as it is now: the file is not a preset any more, so this is a new one beside it
            expectEquals (lib.save (p), juce::String());
            expectEquals (file.loadFileAsString(), juce::String ("somebody else's, written in between"));
            expect (find (lib, p.uuid) != nullptr && find (lib, p.uuid)->file != file && find (lib, p.uuid)->description == "version 2");

            // a failing write of a new preset leaves no file and no reserved name
            const auto before = folderBytes (root);
            for (const juce::int64 stopAfter : { (juce::int64) 0, (juce::int64) 10 })
            {
                kitFaults().failWriteAfterBytes = stopAfter;
                expect (lib.save (preset ("Brand New", "x")).contains ("cannot write"));
                expect (folderBytes (root) == before, "a failed new preset changed the folder");
            }
            kitFaults().failWriteAfterBytes = -1;
            kitFaults().failPublish = true;
            expect (lib.save (preset ("Brand New", "x")).contains ("cannot replace"));
            expect (folderBytes (root) == before, "a failed new preset changed the folder (publish)");
        }

        beginTest ("R-04: the temporary file is created exclusively: a file with that name is never opened or removed");
        {
            const FaultReset reset;
            const auto root = freshRoot();
            presets::UserLibrary lib (root);
            auto p = preset ("Pad", "version 1");
            expectEquals (lib.save (p), juce::String());
            const auto taken = lib.presetDirectory().getChildFile (cheebow::audio::files::testing::FileFaults::collisionName);
            taken.replaceWithText ("somebody is writing here");
            kitFaults().temporaryNameCollisions = 3; // three attempts meet the existing name, the fourth is free
            p.description = "version 2";
            expectEquals (lib.save (p), juce::String());
            expectEquals (taken.loadFileAsString(), juce::String ("somebody is writing here"));
            expectEquals (find (lib, p.uuid)->description, juce::String ("version 2"));
            kitFaults().temporaryNameCollisions = 1000; // never a free name
            const auto before = folderBytes (root);
            p.description = "version 3";
            expect (lib.save (p).contains ("temporary file"));
            expect (folderBytes (root) == before);
        }

        beginTest ("R-04: 8 MiB is the limit for the bytes written (UTF-8), the same as for what is read; a larger import is not read");
        {
            const auto root = freshRoot();
            presets::UserLibrary lib (root);
            auto p = preset ("Large", "");
            expectEquals (lib.save (p), juce::String());
            const auto small = folderBytes (root);
            // three-byte characters: the limit counts bytes, not characters
            const auto room = presets::maxPresetFileBytes - fileSizeOf (p);
            p.description = juce::String::repeatedString (juce::String::fromUTF8 ("\xe3\x81\x82"), (int) (room / 3)) + juce::String::repeatedString ("x", (int) (room % 3));
            expectEquals (fileSizeOf (p), presets::maxPresetFileBytes);
            expectEquals (lib.save (p), juce::String(), "exactly at the limit");
            expect (find (lib, p.uuid) != nullptr && find (lib, p.uuid)->description.length() == p.description.length(), "and it is listed again");
            expectEquals (find (lib, p.uuid)->file.getSize(), presets::maxPresetFileBytes);
            const auto atLimit = folderBytes (root);
            auto over = p;
            over.description += "x";
            expectEquals (fileSizeOf (over), presets::maxPresetFileBytes + 1);
            expect (lib.save (over).contains ("too large"), "one byte over the limit");
            expect (folderBytes (root) == atLimit, "the refused save changed the folder");
            lib.rescan();
            expectEquals (lib.errors().size(), 0);

            // Import: a file over the limit is refused before it is read; one at the limit comes in
            const auto outside = base.getChildFile ("outside");
            outside.createDirectory();
            const auto bigFile = outside.getChildFile ("big.json"), okFile = outside.getChildFile ("ok.json");
            expectEquals (presets::writeAtomically (bigFile, presets::toJson (over)), juce::String());
            expectEquals (presets::writeAtomically (okFile, presets::toJson (preset ("From Outside", "small"))), juce::String());
            expect (lib.importFile (bigFile).contains ("too large"));
            expect (folderBytes (root) == atLimit);
            expectEquals (lib.importFile (okFile), juce::String());
            expectEquals ((int) lib.presets().size(), 2);
            expect (lib.importFile (outside.getChildFile ("missing.json")).isNotEmpty());
        }

        beginTest ("R-05: without the folder lock nothing is changed - Save, Delete, Import, Favorite - and the reason is said; reading still works");
        {
            const FaultReset reset;
            const auto root = freshRoot();
            presets::UserLibrary lib (root);
            auto p = preset ("Pad", "version 1");
            expectEquals (lib.save (p), juce::String());
            expectEquals (lib.setFavourite (p.uuid, true), juce::String());
            const auto importable = base.getChildFile ("import-me.json");
            expectEquals (presets::writeAtomically (importable, presets::toJson (preset ("Imported", "x"))), juce::String());
            const auto before = folderBytes (root);
            const auto lockInode = inodeOf (root.getChildFile (".lock"));
            const std::pair<int, const char*> failures[] = { { ENOTSUP, "does not support file locks" }, { EOPNOTSUPP, "does not support file locks" },
                                                             { ENOLCK, "no file lock to spare" }, { EIO, "could not be locked" }, { EWOULDBLOCK, "in use by another SONOVEIL" } };
            for (const auto& [code, reason] : failures)
            {
                kitFaults().lockError = code;
                auto changed = p;
                changed.description = "version 2";
                for (const auto& error : { lib.save (changed), lib.save (preset ("New", "x")), lib.remove (p.uuid), lib.importFile (importable), lib.setFavourite (p.uuid, false),
                                           lib.setFavourite ("other", true) })
                    expect (error.contains (reason) && error.contains ("nothing was changed"), "errno " + juce::String (code) + ": " + error);
                expect (folderBytes (root) == before, "errno " + juce::String (code) + ": the folder changed");
                lib.rescan(); // reading needs no lock
                expect (find (lib, p.uuid) != nullptr && find (lib, p.uuid)->description == "version 1" && lib.isFavourite (p.uuid));
            }
            kitFaults().lockError = 0;
            expectEquals (lib.remove (p.uuid), juce::String());
            expectEquals (inodeOf (root.getChildFile (".lock")), lockInode, "the lock file was replaced");
        }

        beginTest ("R-05: another process holds the lock: nothing is changed while it does; when it ends - or is killed - the same lock file works again");
        {
            const auto root = freshRoot();
            presets::UserLibrary lib (root);
            auto p = preset ("Pad", "version 1");
            expectEquals (lib.save (p), juce::String());
            const auto lockFile = root.getChildFile (".lock");
            const auto lockInode = inodeOf (lockFile);
            for (const bool killed : { false, true })
            {
                const auto ready = base.getChildFile ("ready-" + juce::String (killed ? 1 : 0));
                juce::ChildProcess holder;
                expect (holder.start (juce::StringArray { thisProgram().getFullPathName(), "--preset-op", "hold-lock", root.getFullPathName(), ready.getFullPathName(), killed ? "60000" : "4500" }));
                for (int i = 0; i < 2000 && ! ready.existsAsFile(); ++i) juce::Thread::sleep (5);
                expect (ready.existsAsFile(), "the other process took the lock");
                const auto before = folderBytes (root);
                auto changed = p;
                changed.description = juce::String ("changed while locked ") + (killed ? "2" : "1");
                const auto error = lib.save (changed); // waits its three seconds, then gives up
                expect (error.contains ("in use by another SONOVEIL"), error);
                expect (folderBytes (root) == before);
                if (killed) expect (holder.kill()); // no unlock, no cleanup: the system releases the lock
                expect (holder.waitForProcessToFinish (20000));
                expectEquals (lib.save (changed), juce::String(), killed ? "after the holder was killed" : "after the holder ended");
                expectEquals (inodeOf (lockFile), lockInode, "the lock file is the same file");
            }
        }

        beginTest ("R-06: a confirmed overwrite does not bring back a preset that was deleted meanwhile, and a delete does not remove a newer version");
        {
            const auto root = freshRoot();
            presets::UserLibrary a (root), b (root);
            auto p = preset ("Pad", "version 1");
            expectEquals (a.save (p), juce::String());
            // A asks "replace Pad?" about this version ...
            a.rescan();
            const auto seenByA = find (a, p.uuid)->revision;
            // ... B deletes exactly that version meanwhile ...
            b.rescan();
            const auto seenByB = find (b, p.uuid)->revision;
            expectEquals (seenByA, seenByB);
            expectEquals (b.remove (p.uuid, &seenByB), juce::String());
            // ... and A's user says "Replace"
            auto mine = p;
            mine.description = "A's version";
            const auto error = a.save (mine, { true, &seenByA });
            expect (error.contains ("was deleted in another SONOVEIL") && error.contains ("nothing was saved"), error);
            expectEquals ((int) presets::UserLibrary (root).presets().size(), 0, "the deleted preset is back");
            // saving again is a new decision: nothing is there now, and that is what the caller says it saw
            const juce::String nothing;
            expectEquals (a.save (mine, { true, &nothing }), juce::String());
            // "nothing there" does not replace a preset that appeared meanwhile
            auto late = preset ("Pad", "B was first");
            expect (b.save (late, { true, &nothing }).contains ("changed in another SONOVEIL"));
            expectEquals (presets::UserLibrary (root).presets().front().description, juce::String ("A's version"));

            // the other order: A overwrites first, B's delete of the old version is refused
            b.rescan();
            const auto oldRevision = find (b, mine.uuid)->revision;
            a.rescan();
            mine.description = "A's newer version";
            expectEquals (a.save (mine, { true, &oldRevision }), juce::String());
            expect (b.remove (mine.uuid, &oldRevision).contains ("was changed in another SONOVEIL"));
            expectEquals (presets::UserLibrary (root).presets().front().description, juce::String ("A's newer version"));

            // two confirmed overwrites of the same version: the first is the preset, the second is told
            a.rescan();
            const auto both = find (a, mine.uuid)->revision;
            auto first = mine, second = mine;
            first.description = "first";
            second.description = "second";
            expectEquals (a.save (first, { true, &both }), juce::String());
            expect (b.save (second, { true, &both }).contains ("changed in another SONOVEIL"));
            expectEquals (presets::UserLibrary (root).presets().front().description, juce::String ("first"));
            // the revision names the preset too: the same bytes under another uuid or kind are another revision
            auto other = first;
            other.uuid = juce::Uuid().toDashedString();
            other.name = "Other";
            expectEquals (a.save (other), juce::String());
            expect (find (a, other.uuid)->revision != find (a, first.uuid)->revision);
            expect (find (a, first.uuid)->revision.startsWith (first.uuid + ":fullSound:"));
        }

        beginTest ("R-06: two processes decide about the same version at the same moment: exactly one wins, and the folder is what the winner did");
        {
            for (const juce::String contest : { "overwrite-overwrite", "overwrite-delete" })
                for (int round = 0; round < 6; ++round)
                {
                    const auto root = freshRoot();
                    presets::UserLibrary lib (root);
                    auto p = preset ("Pad", "start");
                    expectEquals (lib.save (p), juce::String());
                    const auto revision = find (lib, p.uuid)->revision;
                    const auto go = root.getChildFile ("go");
                    juce::ChildProcess one, two;
                    const auto command = [&] (const juce::String& op, const juce::String& tag) {
                        return juce::StringArray { thisProgram().getFullPathName(), "--preset-op", op, root.getFullPathName(), go.getFullPathName(), p.uuid, revision, tag };
                    };
                    expect (one.start (command ("overwrite", "one")));
                    expect (two.start (command (contest == "overwrite-delete" ? "delete" : "overwrite", "two")));
                    juce::Thread::sleep (300); // both are waiting for the start file
                    go.create();
                    expect (one.waitForProcessToFinish (60000) && two.waitForProcessToFinish (60000));
                    const int codeOne = (int) one.getExitCode(), codeTwo = (int) two.getExitCode();
                    // 0 = done, 3 = refused because the version had changed or gone
                    expect ((codeOne == 0 && codeTwo == 3) || (codeOne == 3 && codeTwo == 0),
                            contest + " round " + juce::String (round) + ": exit codes " + juce::String (codeOne) + " and " + juce::String (codeTwo));
                    presets::UserLibrary fresh (root);
                    expectEquals (fresh.errors().size(), 0);
                    if (contest == "overwrite-delete" && codeTwo == 0) expectEquals ((int) fresh.presets().size(), 0, "the delete won, but the preset is there");
                    else
                    {
                        expectEquals ((int) fresh.presets().size(), 1);
                        if (fresh.presets().size() == 1) expectEquals (fresh.presets().front().description, juce::String (codeOne == 0 ? "by one" : "by two"));
                    }
                    expectEquals (fresh.presetDirectory().findChildFiles (juce::File::findFiles, false, ".sv-*").size(), 0);
                }
        }

        beginTest ("R-06: Import adds a preset and replaces none: a uuid or a name that is taken gets a new one");
        {
            const auto root = freshRoot();
            presets::UserLibrary lib (root);
            auto mine = preset ("Pad", "my newest version");
            expectEquals (lib.save (mine), juce::String());
            const auto before = find (lib, mine.uuid)->file.loadFileAsString();
            const auto outside = base.getChildFile ("imports");
            outside.createDirectory();
            auto write = [&] (const presets::Preset& p, const char* fileName) {
                const auto f = outside.getChildFile (fileName);
                expectEquals (presets::writeAtomically (f, presets::toJson (p)), juce::String());
                return f;
            };
            // the same preset in an older version (a backup, a friend's copy): same uuid, same kind, same name
            auto old = mine;
            old.description = "an old backup";
            presets::Preset imported;
            expectEquals (lib.importFile (write (old, "old.json"), &imported), juce::String());
            expect (imported.uuid != mine.uuid && imported.name == "Pad (2)" && imported.description == "an old backup", imported.name + " " + imported.uuid);
            expectEquals (find (lib, mine.uuid)->file.loadFileAsString(), before, "the preset that was here changed");
            expect (find (lib, imported.uuid)->file != find (lib, mine.uuid)->file);
            // again: another new preset
            presets::Preset again;
            expectEquals (lib.importFile (write (old, "old.json"), &again), juce::String());
            expect (again.name == "Pad (3)" && again.uuid != imported.uuid && again.uuid != mine.uuid);
            // the uuid of a preset of another kind
            auto motion = preset ("Slow Waves", "", Kind::motion);
            motion.uuid = mine.uuid;
            presets::Preset importedMotion;
            expectEquals (lib.importFile (write (motion, "motion.json"), &importedMotion), juce::String());
            expect (importedMotion.kind == Kind::motion && importedMotion.uuid != mine.uuid && importedMotion.name == "Slow Waves");
            // the uuid of a factory preset: the import is a user preset of its own, the factory sound stays what it is
            auto asFactory = preset ("My Init", "");
            asFactory.uuid = presets::factory().front().uuid;
            presets::Preset importedFactory;
            expectEquals (lib.importFile (write (asFactory, "factory.json"), &importedFactory), juce::String());
            expect (importedFactory.uuid != presets::factory().front().uuid && ! importedFactory.isFactory);
            // a free uuid and name are kept
            auto fresh = preset ("Brand New", "");
            presets::Preset importedFresh;
            expectEquals (lib.importFile (write (fresh, "fresh.json"), &importedFresh), juce::String());
            expect (importedFresh.uuid == fresh.uuid && importedFresh.name == "Brand New");
            // no two presets share a uuid, whatever was imported
            juce::StringArray uuids;
            for (const auto& p : lib.presets()) uuids.add (p.uuid);
            const int total = uuids.size();
            uuids.removeDuplicates (false);
            expectEquals (uuids.size(), total);
            expectEquals (total, 6);
            // a file that is not a preset
            const auto junk = outside.getChildFile ("junk.json");
            junk.replaceWithText ("{ not a preset");
            expect (lib.importFile (junk).isNotEmpty());
            expectEquals ((int) lib.presets().size(), 6);
            // save itself refuses a new preset with a uuid that is taken (the processor never sends one)
            auto clash = preset ("Clash", "", Kind::space);
            clash.uuid = mine.uuid;
            expect (lib.save (clash).contains ("same uuid"));
            clash.uuid = presets::factory().front().uuid;
            expect (lib.save (clash).contains ("factory"));
        }

        beginTest ("R-06: a delete needs to know which preset: two files that share a uuid (made by hand) are not deleted by uuid alone");
        {
            const auto root = freshRoot();
            presets::UserLibrary lib (root);
            auto sound = preset ("Twin", "sound");
            auto motion = preset ("Twin", "motion", Kind::motion);
            motion.uuid = sound.uuid;
            lib.presetDirectory().createDirectory();
            lib.presetDirectory().getChildFile ("a.json").replaceWithText (presets::toJson (sound));
            lib.presetDirectory().getChildFile ("b.json").replaceWithText (presets::toJson (motion));
            lib.rescan();
            expectEquals ((int) lib.presets().size(), 2);
            expect (lib.remove (sound.uuid).contains ("more than one"));
            expectEquals ((int) presets::UserLibrary (root).presets().size(), 2);
            const auto motionRevision = find (lib, sound.uuid, Kind::motion)->revision;
            expectEquals (lib.remove (sound.uuid, &motionRevision), juce::String());
            expectEquals ((int) lib.presets().size(), 1);
            expect (lib.presets().front().kind == Kind::fullSound);
        }

        beginTest ("R-06: a sound that came with a project asks before it replaces the preset in the folder; an undo step does not");
        {
            const auto root = freshRoot();
            const juce::ScopedValueSetter<juce::File> redirect (SonoveilAudioProcessor::userLibraryRootOverride, root);
            juce::MemoryBlock project;
            {
                SonoveilAudioProcessor a;
                a.loadFactoryPreset (5);
                expectEquals (a.saveUserPreset ("Pad"), juce::String());
                a.getStateInformation (project); // the project is saved with "Pad" as it is now
                auto target = a.userSaveTarget ("Pad", Kind::fullSound);
                expect (target.exists && ! target.needsConfirmation, "the sound saved again under its own name needs no question");
                // later, in another project, the preset is developed further
                a.loadFactoryPreset (9);
                target = a.userSaveTarget ("Pad", Kind::fullSound);
                expect (target.needsConfirmation && ! target.fromProject, "another sound over Pad asks");
                expectEquals (a.saveUserPreset ("Pad", Kind::fullSound, &target.revision), juce::String());
            }
            presets::UserLibrary look (root);
            const auto newest = look.presets().front().file.loadFileAsString();
            SonoveilAudioProcessor old; // the old project is opened
            old.setStateInformation (project.getData(), (int) project.getSize());
            expectEquals (old.getCurrentPresetName(), juce::String ("Pad"));
            auto target = old.userSaveTarget ("Pad", Kind::fullSound);
            expect (target.exists && target.needsConfirmation && target.fromProject, "a restored sound must not replace the newer preset without a question");
            expect (ui::overwriteQuestion (target).contains ("came with the project"), ui::overwriteQuestion (target));
            expectEquals (look.presets().front().file.loadFileAsString(), newest);
            // the user says Replace: saved, and from then on it is this instance's own preset again
            expectEquals (old.saveUserPreset ("Pad", Kind::fullSound, &target.revision), juce::String());
            target = old.userSaveTarget ("Pad", Kind::fullSound);
            expect (target.exists && ! target.needsConfirmation && ! target.fromProject);
            // undo / redo are this instance's own states: no question afterwards
            SonoveilAudioProcessor own;
            const auto* pad = own.userLibrary().findByName ("Pad");
            expect (pad != nullptr);
            if (pad != nullptr)
            {
                const auto copy = *pad;
                expect (own.loadPreset (copy));          // loaded from the folder by this instance
                own.pushUndoPoint();
                expect (own.loadFactoryPreset (4));
                own.undo();                              // back to Pad, through setStateInformation
                own.redo();
                own.undo();
                expectEquals (own.getCurrentPresetName(), juce::String ("Pad"));
                target = own.userSaveTarget ("Pad", Kind::fullSound);
                expect (target.exists && ! target.fromProject && ! target.needsConfirmation, "an undo step was taken for a project");
            }
        }

        beginTest ("N-2: a sound that came with a project still asks after another sound was loaded and undo / redo brought it back");
        {
            const auto root = freshRoot();
            const juce::ScopedValueSetter<juce::File> redirect (SonoveilAudioProcessor::userLibraryRootOverride, root);
            juce::MemoryBlock project;
            {
                SonoveilAudioProcessor a;
                a.loadFactoryPreset (5);
                expectEquals (a.saveUserPreset ("Pad"), juce::String());
                a.getStateInformation (project); // the project is saved with "Pad" as it is now
                a.loadFactoryPreset (9);         // later the preset is developed further and saved again
                const auto target = a.userSaveTarget ("Pad", Kind::fullSound);
                expectEquals (a.saveUserPreset ("Pad", Kind::fullSound, &target.revision), juce::String());
            }
            const auto newest = folderBytes (root);
            SonoveilAudioProcessor old; // the old project is opened
            old.setStateInformation (project.getData(), (int) project.getSize());
            auto asks = [&] (const juce::String& when) {
                expectEquals (old.getCurrentPresetName(), juce::String ("Pad"), when);
                const auto target = old.userSaveTarget ("Pad", Kind::fullSound);
                expect (target.exists && target.needsConfirmation && target.fromProject, when + ": the project's sound replaces the newer preset without a question");
                expect (ui::overwriteQuestion (target).contains ("came with the project"), when);
            };
            asks ("after the restore");
            // another sound is auditioned (an undo point, as the header's < > and the browser make one) ...
            old.stepPreset (1);
            expect (old.getCurrentPresetName() != "Pad");
            old.undo(); // ... and undo brings the project's sound back
            asks ("after undo");
            old.redo();
            expect (old.getCurrentPresetName() != "Pad");
            old.undo();
            asks ("after redo and undo");
            // a user preset of this instance's own in between does not change that either
            {
                const auto* pad = old.userLibrary().findByName ("Pad");
                expect (pad != nullptr);
                if (pad != nullptr)
                {
                    auto other = *pad;
                    other.name = "Other";
                    other.uuid = juce::Uuid().toDashedString();
                    expectEquals (old.userLibrary().save (other), juce::String());
                    const auto* saved = old.userLibrary().findByName ("Other");
                    expect (saved != nullptr);
                    if (saved != nullptr) { const auto copy = *saved; expect (old.loadPreset (copy)); }
                    old.undo();
                    asks ("after a user preset and undo");
                }
            }
            {
                // nothing was written by all this (the folder: the newest Pad, plus the Other saved above)
                auto now = folderBytes (root);
                for (const auto& [name, bytes] : newest) expect (now[name] == bytes, name + " changed");
            }
            // the user says Replace: from then on the preset is this instance's own, also through undo / redo
            auto target = old.userSaveTarget ("Pad", Kind::fullSound);
            expectEquals (old.saveUserPreset ("Pad", Kind::fullSound, &target.revision), juce::String());
            old.stepPreset (1);
            old.undo();
            target = old.userSaveTarget ("Pad", Kind::fullSound);
            expect (target.exists && ! target.needsConfirmation && ! target.fromProject, "a preset this instance saved itself asks after undo");
            expectEquals (old.saveUserPreset ("Pad", Kind::fullSound, &target.revision), juce::String(), "the ordinary save still works");

            // A preset this instance loaded, changed in another instance while this one was elsewhere: the undo
            // step does not take the file as it is now for the version it loaded.
            SonoveilAudioProcessor own;
            const auto* pad = own.userLibrary().findByName ("Pad");
            expect (pad != nullptr);
            if (pad != nullptr)
            {
                const auto copy = *pad;
                expect (own.loadPreset (copy));
                own.stepPreset (1);
                {
                    SonoveilAudioProcessor elsewhere;
                    elsewhere.loadFactoryPreset (12);
                    const auto t = elsewhere.userSaveTarget ("Pad", Kind::fullSound);
                    expectEquals (elsewhere.saveUserPreset ("Pad", Kind::fullSound, &t.revision), juce::String());
                }
                own.userLibrary().rescan(); // this instance has looked at the folder since (its browser was opened)
                own.undo();
                target = own.userSaveTarget ("Pad", Kind::fullSound);
                expect (target.exists && target.needsConfirmation && target.changedElsewhere && ! target.fromProject,
                        "a preset changed elsewhere was taken for the version this instance loaded");
                // a host state for the same sound afterwards is a project's sound again
                own.setStateInformation (project.getData(), (int) project.getSize());
                own.stepPreset (1);
                own.undo();
                target = own.userSaveTarget ("Pad", Kind::fullSound);
                expect (target.needsConfirmation && target.fromProject, "a project's sound after a preset this instance had loaded");
            }
        }

        beginTest ("R-06: favorites changed in two instances at the same moment: both changes are there");
        {
            const auto root = freshRoot();
            std::vector<std::thread> threads;
            std::atomic<int> failures { 0 };
            for (int t = 0; t < 4; ++t)
                threads.emplace_back ([&, t] {
                    presets::UserLibrary lib (root);
                    for (int i = 0; i < 12; ++i)
                        for (int attempt = 0; attempt < 100; ++attempt)
                        {
                            const auto error = lib.setFavourite ("fav-" + juce::String (t) + "-" + juce::String (i), true);
                            if (error.isEmpty()) break;
                            if (! error.contains ("in use") || attempt == 99) { ++failures; break; }
                        }
                });
            for (auto& t : threads) t.join();
            expectEquals (failures.load(), 0);
            presets::UserLibrary fresh (root);
            int present = 0;
            for (int t = 0; t < 4; ++t)
                for (int i = 0; i < 12; ++i)
                    if (fresh.isFavourite ("fav-" + juce::String (t) + "-" + juce::String (i))) ++present;
            expectEquals (present, 48);
        }

        base.deleteRecursively(); // only what this test created (a folder with a random name in the temporary directory)
    }
};

PresetGuardTests presetGuardTests;
} // namespace

// sonoveil_tests --preset-op <op> ...: another program at the same user folder (started by the tests above).
//   hold-lock <root> <ready file> <ms>          takes the folder lock, creates the ready file, keeps the lock for <ms>, ends without unlocking
//   overwrite | delete <root> <go file> <uuid> <revision> <tag>
//                                              waits for the go file, then replaces / deletes that version. Exit 0 = done, 3 = refused (changed or gone)
int sonoveilPresetOp (const juce::StringArray& a); // called from Tests/TestMain.cpp
int sonoveilPresetOp (const juce::StringArray& a)
{
    using namespace sonoveil;
    if (a.size() >= 4 && a[0] == "hold-lock")
    {
        const juce::File root (a[1]);
        const int handle = ::open (root.getChildFile (".lock").getFullPathName().toRawUTF8(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
        if (handle < 0 || ::flock (handle, LOCK_EX) != 0) return 10;
        juce::File (a[2]).create();
        juce::Thread::sleep (a[3].getIntValue());
        std::_Exit (0); // no close, no unlock, no destructors: as a program that simply ends
    }
    if (a.size() >= 6 && (a[0] == "overwrite" || a[0] == "delete"))
    {
        presets::UserLibrary lib { juce::File (a[1]) };
        const juce::File go (a[2]);
        const auto uuid = a[3], revision = a[4];
        const presets::Preset* found = nullptr;
        for (const auto& p : lib.presets())
            if (p.uuid == uuid) found = &p;
        if (found == nullptr) return 11;
        auto mine = *found;
        mine.description = "by " + a[5];
        for (int i = 0; i < 20000 && ! go.exists(); ++i) juce::Thread::sleep (1);
        juce::String error;
        for (int attempt = 0; attempt < 50; ++attempt)
        {
            error = a[0] == "delete" ? lib.remove (uuid, &revision) : lib.save (mine, { true, &revision });
            if (! error.contains ("in use")) break;
        }
        if (error.isEmpty()) return 0;
        return error.contains ("another SONOVEIL") ? 3 : 12;
    }
    return 13;
}
