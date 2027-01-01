// SONOVEIL — preset files (SPEC §12, docs/PRESET_SCHEMA.md). Phase 1: factory Full Sound presets
// embedded in the binary, read-only. Parsing is strict (unknown ids, wrong kinds, non-numeric values
// are errors) so a typo in a factory preset is caught by the tests instead of silently ignored.
// Message thread only.
#pragma once

#include <cheebow/audio/SafeFile.h>

#include <map>

#include "Core/FxData.h"
#include "Core/ModData.h"
#include "Core/ModRouting.h"
#include "Core/StateValidation.h"

#include <juce_core/juce_core.h>

#include <array>
#include <atomic>

namespace sonoveil::presets
{
inline constexpr int currentSchemaVersion = 1;

inline constexpr int numMacros = 16;  // sound 1-8, fx 1-8 (SPEC §6)
inline constexpr int numXyAxes = 4;   // xy1 x/y, xy2 x/y

// Independent preset kinds (SPEC §12). Each kind owns a set of parameters / routes; loading it changes
// only those (docs/DECISIONS.md D-030).
// fxChain / fxSlot (D-054): one bus's chain / one slot, written at a canonical place — the chain's
// effects in processing order as Master slots 1..n, a slot as Master slot 1 — and moved to the bus /
// slot chosen when loading (remapToTarget).
enum class Kind { fullSound, soundOnly, motion, space, fx, fxChain, fxSlot };
inline constexpr int numKinds = 7;
juce::String kindId (Kind k);                       // "fullSound", "soundOnly", "motion", "space", "fx", "fxChain", "fxSlot"
inline bool isFxKind (Kind k) noexcept { return k == Kind::fx || k == Kind::fxChain || k == Kind::fxSlot; }
bool kindOwnsParameter (Kind k, const juce::String& id);
// OUT (master.outputGainDb) is the level in the mix: no preset kind owns it, a load never changes it (D-089).
// Full Sound presets saved up to 0.1.2 carry it: its value moves into the preset's Preset Level (added to the one
// the file has, kept inside -24 .. +24 dB with a warning when it does not fit) and the entry is removed, so the
// level the preset was saved with is kept and is never applied twice. Returns true when there was such an entry.
struct Preset;
bool moveOutputGainToPresetLevel (Preset& p);
bool kindOwnsRoute (Kind k, const mod::Route& r);   // routes replaced when loading this kind
bool kindOwnsModData (Kind k);                      // MSEG points / step values (Full Sound, Motion)
bool kindOwnsFxData (Kind k);                       // FX slot patterns (Full Sound, FX kinds), D-051
// FX kinds also carry the settings of the modulators their routes use (an LFO of a template, D-054)
bool isModulatorParameterOf (const std::vector<mod::Route>& routes, const juce::String& id);
// The modulators (LFO, MSEG, Random, ...) the routes use as source or via (mod::Source values).
std::vector<int> modulatorsOf (const std::vector<mod::Route>& routes);
// True when every route that uses modulator `source` drives a parameter inside `region` (id prefixes).
bool modulatorOnlyIn (const std::vector<mod::Route>& routes, int source, const juce::StringArray& region);

struct Preset
{
    Kind kind = Kind::fullSound;
    juce::String uuid, name, author, status, description;
    juce::String category;                          // main category id (Search.h soundCategories; empty = none), root "category"
    std::vector<std::pair<juce::String, int>> tags; // weight 0..100 (SPEC §5)
    // Sound Family (PRESET_DESIGN §3): optional; empty = not in a family
    juce::String familyId, familyName, variantRole;
    // display names (empty = default name); stored in payload.macroNames / payload.xyNames
    std::array<juce::String, numMacros> macroNames;
    std::array<juce::String, numXyAxes> xyNames;
    std::vector<state::Entry> parameters;            // sparse: missing ids take their defaults
    std::vector<mod::Route> routes;                  // payload.routes (SPEC §9.1)
    mod::ModData modData = mod::defaultModData();    // payload.modData (D-042)
    bool hasModData = false;                         // the file carried modData (or migrated step values)
    fx::FxData fxData {};                            // payload.fxData (D-051); absent = type defaults
    juce::StringArray warnings;                      // e.g. routes kept unapplied (unknown source / destination)
    // not serialised
    bool isFactory = false;
    juce::File file;                                 // user presets: their file
    juce::String revision;                           // user presets: a fingerprint of the file as it was scanned (to notice a change made elsewhere)

    int tagWeight (const juce::String& tag) const;  // -1 = tag not set (distinct from 0, SPEC §5)
};

// Serialises a preset as a schemaVersion 1 document (pretty JSON, stable key order).
juce::String toJson (const Preset& p);

// Parses one preset document. Returns an error message, or empty on success; `out` is only meaningful
// then. metadataOnly: the document describes the current sound inside a host state (tags, family,
// names) and is not a preset of its own, so it needs no name or uuid (a sound that was never saved has none).
juce::String parse (const juce::String& jsonText, Preset& out, bool metadataOnly = false);

// The embedded factory Full Sound presets in file-name order ("00 Init", "01 ...").
const std::vector<Preset>& factory();
// Embedded factory presets of a partial kind (Phase 3: Space), in file-name order.
const std::vector<Preset>& factoryOf (Kind kind);
// Errors met while loading the factory set (empty when all parsed).
const juce::StringArray& factoryErrors();

// fxChain / fxSlot: the preset moved to its target (D-054): a chain to `bus` (its effects in slots 1..n,
// the bus order reset to natural), a slot to `slot`. Parameter ids, route destinations and patterns are
// rewritten. Returns an error (e.g. more effects than the bus has slots) or empty. Other kinds: no change.
juce::String remapToTarget (const Preset& in, int bus, int slot, Preset& out);
// Where an FX-kind preset goes and what it brings (D-054). A chain goes to `bus`, a slot preset to `slot`
// (-1: Master slot 1). applyModulation: the preset's macro / LFO routes to its effects and the settings
// of the modulators they use replace the current ones there; off: the current routes and modulators stay.
struct PartTarget
{
    int bus = fx::busMaster;
    int slot = -1;
    bool applyModulation = true;
    bool soundsOwn = false; // the preset is the current sound's own FX coming back (restoreSoundsOwn)
};
// The parameter-id prefixes an FX-kind preset replaces once remapped ("fx." for the whole FX).
juce::StringArray fxRegion (Kind kind, int bus, int slot);
// Built-in chain templates and slot presets are fxChain / fxSlot factory presets (factoryOf).

// What an FX-kind preset brings besides its effects: "Space, Width macros · LFO 8" (empty = nothing),
// for the "apply macros & modulation" choice (SPEC §8).
juce::String modulationSummary (const Preset& p);

// "Cold / Airy / Glassy" — the highest-weighted tags, for the info line.
juce::String tagSummary (const Preset& p, int maxTags = 4);

// User presets and browser settings under <root> (default: ~/Library/Application Support/SONOVEIL;
// on Windows %APPDATA%\CHEEBOW\SONOVEIL).
//   Presets/User/*.json   user Full Sound presets (written with an atomic rename, SPEC §12)
//   settings.json         favourites (preset uuids)
// Message thread only.
class UserLibrary
{
public:
    explicit UserLibrary (juce::File rootDirectory = defaultRoot());
    static juce::File defaultRoot();

    void rescan();
    const std::vector<Preset>& presets() const { return userPresets; }
    const juce::StringArray& errors() const { return scanErrors; }

    // save / remove / setFavourite work on the folder as it is at that moment (it is shared with the other
    // instances), under a lock of the folder: they scan again first, so presets() is new afterwards and
    // pointers into the old list are gone. They return an error message or empty.
    // save: a preset with the same uuid and kind keeps its file (overwrite); any other gets a file of its
    // own. Nothing is written when the preset would not load again.
    struct SaveRequest
    {
        // "the same name is the same preset": a preset of this name and kind in the folder (as it is now) is
        // replaced, whatever uuid the caller gave. Off: only the preset with the same uuid is replaced.
        bool replaceSameName = false;
        // What the caller saw of the preset it is about to replace: its revision (which names the preset -
        // uuid and kind - and its content), or an empty string when it saw none. If the folder holds
        // something else by now - another version, a preset where there was none, or none where there was
        // one (deleted) - nothing is written and save says so: the user decides again with the folder as it
        // is in view. nullptr: no check (replace whatever is there).
        const juce::String* expectedRevision = nullptr;
        // Only when several files hold the preset in that very version (a file copied by hand, not yet
        // changed): the name of the file the sound was loaded from or saved to, which is then the one written.
        juce::String preferFile;
    };
    juce::String save (Preset preset, SaveRequest request, Preset* saved = nullptr); // saved: the preset as it is in the folder now
    // A preset file from elsewhere, added as a new preset: it never replaces one that is here. A uuid that
    // a user or factory preset (of any kind) already has is replaced by a new one, a name that a user
    // preset of that kind has gets a number ("Pad (2)"). imported: the preset as it is in the folder now.
    juce::String importFile (const juce::File& source, Preset* imported = nullptr);
    juce::String save (Preset preset) { return save (std::move (preset), SaveRequest {}); }
    static juce::String changedElsewhere (const juce::String& name);
    // expectedRevision: the version the user chose to delete; another version by now is not deleted. Without
    // it the uuid alone must name one preset.
    juce::String remove (const juce::String& uuid, const juce::String* expectedRevision = nullptr);
    // The same name and kind (case-insensitive). When several files hold that name - the user copied a preset
    // file in the Finder - the one in the version preferRevision names (the version this instance loaded or
    // saved) comes first, and among those the file named preferFile (two copies can be byte for byte the same),
    // so that what is asked about and what is written is the file the sound came from.
    const Preset* findByName (const juce::String& name, Kind kind = Kind::fullSound, const juce::String& preferRevision = {},
                              const juce::String& preferFile = {}) const;

    bool isFavourite (const juce::String& uuid) const { return favourites.contains (uuid); }
    juce::String setFavourite (const juce::String& uuid, bool favourite); // an error message or empty

    juce::File presetDirectory() const { return root.getChildFile ("Presets").getChildFile ("User"); }

private:
    bool loadSettings(); // false: settings.json is there but could not be read as settings (it is then never replaced)
    juce::String saveSettings();
    juce::String writePreset (const Preset& preset, juce::File file, Preset* saved);
    juce::File root;
    std::vector<Preset> userPresets;
    juce::StringArray scanErrors, favourites;
    std::map<juce::String, cheebow::audio::files::FileStamp> scannedFiles; // path -> the file the last scan read (before it read it)
};

inline constexpr juce::int64 maxPresetFileBytes = 8 * 1024 * 1024; // a real preset is far below 1 MB; larger files are neither read nor written

// Export, and files a test sets up: writes `text` (UTF-8, "\n" line ends) to `file`, replacing what has that
// name - all of it into a temporary file of this call's own in the same folder, then one rename. The caller
// has the user's word for this very name (the system's save dialog asked before replacing). Returns an
// error or empty. On any error - the size limit (maxBytes, 0 = none), a write that stops short, the flush,
// the close, the rename - `file` is exactly what it was and only this call's temporary file is removed.
// The user preset folder itself is written by UserLibrary only, which never replaces without a check:
//   a new preset, an import   created only if nothing has the name (never replaces)
//   a preset that is there    replaced only if the file is still the one the scan under the lock read
//   settings.json             replaced under the lock, after reading it again
//   delete                    removed only if the file is still the one the scan under the lock read
// All of these are CheebowAudioKit's SafeFile (cheebow/audio/SafeFile.h); the messages are SONOVEIL's.
juce::String writeAtomically (const juce::File& file, const juce::String& text, juce::int64 maxBytes = 0);
} // namespace sonoveil::presets
