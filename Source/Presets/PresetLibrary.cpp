#include "Presets/PresetLibrary.h"

#include "Core/ValueText.h"

#include "Core/FxMigration.h"
#include "Presets/FxDataJson.h"
#include "Presets/ModDataJson.h"

#include "Core/ParameterRegistry.h"

#include <SonoveilFactoryPresets.h>

#include <cheebow/audio/FolderLock.h>
#include <cheebow/audio/JsonSafety.h>
#include <cheebow/audio/SafeFile.h>

#include <optional>

namespace sonoveil::presets
{
juce::String kindId (Kind k)
{
    switch (k)
    {
        case Kind::soundOnly: return "soundOnly";
        case Kind::motion: return "motion";
        case Kind::space: return "space";
        case Kind::fx: return "fx";
        case Kind::fxChain: return "fxChain";
        case Kind::fxSlot: return "fxSlot";
        case Kind::fullSound:
        default: return "fullSound";
    }
}

bool kindOwnsParameter (Kind k, const juce::String& id)
{
    if (id == juce::String (std::string (params::masterOutputGain))) return false; // the mix level, never a preset's (D-089)
    const bool rhythm = id.startsWith ("layer.") && (id.contains (".arp.") || id.contains (".gate."));
    switch (k)
    {
        case Kind::soundOnly: return (id.startsWith ("layer.") && ! rhythm) || id.startsWith ("voice.");
        case Kind::motion: return id.startsWith ("mod.") || rhythm;
        // global Space Designer only: the layer Depth / Elevation / Diffusion belong to the sound (D-031)
        case Kind::space: return id.startsWith ("space.");
        // FX system: slots, buses, sends and returns (D-039)
        case Kind::fx: return id.startsWith ("fx.");
        // canonical place: Master slots 1..8 / slot 1 (the slot settings only, not the bus bypass / order)
        case Kind::fxChain: return id.startsWith ("fx.master.") && id.substring (10, 11).containsOnly ("12345678") && id.substring (11, 12) == ".";
        case Kind::fxSlot: return id.startsWith ("fx.master.1.");
        case Kind::fullSound:
        default: return true;
    }
}

bool moveOutputGainToPresetLevel (Preset& p)
{
    const auto isOut = [] (const state::Entry& e) { return e.id == params::masterOutputGain; };
    const auto first = std::find_if (p.parameters.begin(), p.parameters.end(), isOut);
    if (first == p.parameters.end()) return false;
    const double outDb = first->value;
    const auto* out = params::find (params::masterOutputGain);
    const auto* level = params::find (params::presetLevel);
    const auto entry = std::find_if (p.parameters.begin(), p.parameters.end(), [] (const state::Entry& e) { return e.id == params::presetLevel; });
    const auto inRange = [] (double v, const ParameterDescriptor& d) { return std::isfinite (v) && v >= (double) d.minValue && v <= (double) d.maxValue; };
    // A value no preset may hold (out of range, not finite, an id twice) is left as it is: the checks that
    // follow refuse the preset, as they always did (D-018).
    if (out == nullptr || level == nullptr || ! inRange (outDb, *out) || std::count_if (p.parameters.begin(), p.parameters.end(), isOut) != 1
        || (entry != p.parameters.end() && ! inRange (entry->value, *level)))
        return false;
    const double own = entry != p.parameters.end() ? entry->value : 0.0;
    const bool hadLevel = entry != p.parameters.end();
    if (std::abs (outDb) < 0.005) // saved at 0 dB: nothing to keep
    {
        p.parameters.erase (std::remove_if (p.parameters.begin(), p.parameters.end(), isOut), p.parameters.end());
        return true;
    }
    const double wanted = own + outDb;
    const double moved = juce::jlimit ((double) level->minValue, (double) level->maxValue, wanted);
    if (std::abs (moved - wanted) > 0.005)
        p.warnings.add ("this preset was saved with OUT at " + (outDb <= (double) out->minValue ? juce::String ("-inf") : juce::String (outDb, 1))
                        + " dB: its Preset Level is " + juce::String (moved, 1) + " dB, the nearest the range allows");
    if (hadLevel) entry->value = moved;
    else p.parameters.push_back ({ std::string (params::presetLevel), moved });
    p.parameters.erase (std::remove_if (p.parameters.begin(), p.parameters.end(), isOut), p.parameters.end());
    return true;
}

bool kindOwnsRoute (Kind k, const mod::Route& r)
{
    const int s = mod::sourceFromId (r.source);
    const bool assignment = (s >= mod::macroSound1 && s <= mod::macroFx8) || (s >= mod::xy1x && s <= mod::xy2y);
    switch (k)
    {
        case Kind::soundOnly: return false;
        case Kind::motion: return ! assignment;
        case Kind::space: return false;
        // every route that drives the FX travels with it (FX macro / XY assignments, a template's LFO), D-054;
        // the Sound macros' routes (Presence / Air to a send, ...) belong to the sound
        case Kind::fx:
        case Kind::fxChain:
        case Kind::fxSlot: return ! (s >= mod::macroSound1 && s <= mod::macroSound8) && kindOwnsParameter (k, juce::String (r.destination));
        case Kind::fullSound:
        default: return true;
    }
}

bool kindOwnsModData (Kind k) { return k == Kind::fullSound || k == Kind::motion; }
bool kindOwnsFxData (Kind k) { return k == Kind::fullSound || isFxKind (k); }

bool isModulatorParameterOf (const std::vector<mod::Route>& routes, const juce::String& id)
{
    if (! id.startsWith ("mod.")) return false;
    for (const auto& r : routes)
        for (const auto& source : { r.source, r.via })
            if (const auto prefix = mod::modulatorPrefix (mod::sourceFromId (source)); ! prefix.empty() && id.startsWith (juce::String (prefix)))
                return true;
    return false;
}

juce::String parse (const juce::String& jsonText, Preset& out, bool metadataOnly)
{
    juce::var root;
    if (cheebow::audio::jsonHasUnsafeNumber (jsonText.toStdString())) return "a number is out of range"; // (before the JSON parser meets it: Core/ValueText.h)
    const auto result = juce::JSON::parse (jsonText, root);
    if (result.failed()) return "invalid JSON: " + result.getErrorMessage();
    auto* obj = root.getDynamicObject();
    if (obj == nullptr) return "root is not an object";

    const auto version = root["schemaVersion"];
    if (! version.isInt() && ! version.isInt64()) return "missing schemaVersion";
    if ((int) version < 1 || (int) version > currentSchemaVersion) return "unsupported schemaVersion " + version.toString();
    const auto kindText = root["kind"].toString();
    Kind kind = Kind::fullSound;
    if (kindText == "soundOnly") kind = Kind::soundOnly;
    else if (kindText == "motion") kind = Kind::motion;
    else if (kindText == "space") kind = Kind::space;
    else if (kindText == "fx") kind = Kind::fx;
    else if (kindText == "fxChain") kind = Kind::fxChain;
    else if (kindText == "fxSlot") kind = Kind::fxSlot;
    else if (kindText != "fullSound") return "unknown kind \"" + kindText + "\"";

    out = {};
    out.kind = kind;
    out.familyId = root["familyId"].isVoid() ? juce::String() : root["familyId"].toString();
    out.familyName = root["familyName"].isVoid() ? juce::String() : root["familyName"].toString();
    out.variantRole = root["variantRole"].isVoid() ? juce::String() : root["variantRole"].toString();
    out.uuid = root["uuid"].toString();
    out.name = root["name"].toString();
    out.author = root["author"].toString();
    out.status = root["status"].toString();
    out.description = root["description"].toString();
    out.category = root["category"].isVoid() ? juce::String() : root["category"].toString(); // optional (older files have none)
    if (! metadataOnly && (out.name.isEmpty() || out.uuid.isEmpty())) return "name and uuid are required";

    if (auto* tags = root["tags"].getDynamicObject())
        for (const auto& t : tags->getProperties())
        {
            if (! t.value.isInt() && ! t.value.isDouble() && ! t.value.isInt64()) return "tag weight must be a number: " + t.name.toString();
            out.tags.push_back ({ t.name.toString(), juce::jlimit (0, 100, (int) t.value) });
        }

    auto* payload = root["payload"].getDynamicObject();
    if (payload == nullptr) return "missing payload";
    if (auto* parameters = payload->getProperty ("parameters").getDynamicObject())
    {
        for (const auto& p : parameters->getProperties())
        {
            const auto id = p.name.toString();
            if (! p.value.isInt() && ! p.value.isDouble() && ! p.value.isInt64() && ! p.value.isBool()) return "value must be a number: " + id;
            out.parameters.push_back ({ id.toStdString(), (double) p.value });
        }
    }
    auto readNames = [] (const juce::var& v, auto& target) -> juce::String {
        if (v.isVoid()) return {};
        if (! v.isArray() || v.getArray()->size() > (int) target.size()) return "name list too long or not an array";
        for (int i = 0; i < v.getArray()->size(); ++i) target[(size_t) i] = (*v.getArray())[i].toString();
        return {};
    };
    if (auto e = readNames (payload->getProperty ("macroNames"), out.macroNames); e.isNotEmpty()) return "macroNames: " + e;
    if (auto e = readNames (payload->getProperty ("xyNames"), out.xyNames); e.isNotEmpty()) return "xyNames: " + e;
    const auto routes = payload->getProperty ("routes");
    if (! routes.isVoid())
    {
        if (! routes.isArray()) return "payload.routes must be an array";
        for (const auto& r : *routes.getArray())
        {
            mod::Route route;
            route.source = r["source"].toString().toStdString();
            route.destination = r["destination"].toString().toStdString();
            route.via = r["via"].isVoid() ? std::string() : r["via"].toString().toStdString();
            if (! r["amount"].isDouble() && ! r["amount"].isInt() && ! r["amount"].isInt64()) return "route amount must be a number";
            route.amount = (float) (double) r["amount"];
            route.bipolar = r["polarity"].isVoid() || r["polarity"].toString() != "unipolar";
            route.enabled = r["enabled"].isVoid() || (bool) r["enabled"];
            if (! r["smoothing"].isVoid()) route.smoothing = (float) juce::jlimit (0.0, 1.0, (double) r["smoothing"]);
            if (! r["curve"].isVoid())
            {
                const int c = mod::curveFromId (r["curve"].toString().toStdString());
                if (c < 0) return "unknown route curve: " + r["curve"].toString();
                route.curve = c;
            }
            out.routes.push_back (route);
        }
    }
    // Presets written before Phase 4A use the prototype FX ids (proto.*): convert them (D-038)
    fx::migrateProtoFx (out.parameters, out.routes);
    // an FX type removed before the first release (Spectral Blur, 55) is Off, not clamped into another type (D-076)
    fx::migrateRemovedTypes (out.parameters, out.routes);
    // a Full Sound saved up to 0.1.2 carries OUT: that level becomes the preset's Preset Level (D-089)
    if (kind == Kind::fullSound) moveOutputGainToPresetLevel (out);
    // modulation shapes (Phase 4B); older files kept Step Seq 1's steps as parameters (D-042)
    if (const auto md = payload->getProperty ("modData"); ! md.isVoid())
    {
        if (auto e = modDataFromVar (md, out.modData); e.isNotEmpty()) return "modData: " + e;
        out.hasModData = true;
    }
    if (mod::migrateSeqSteps (out.parameters, out.modData)) out.hasModData = true;
    if (out.hasModData && ! kindOwnsModData (kind)) return "modData is not part of a " + kindText + " preset";
    if (const auto fd = payload->getProperty ("fxData"); ! fd.isVoid())
    {
        if (! kindOwnsFxData (kind)) return "fxData is not part of a " + kindText + " preset";
        if (auto e = fxDataFromVar (fd, out.fxData); e.isNotEmpty()) return "fxData: " + e;
        if (kind == Kind::fxChain || kind == Kind::fxSlot)
            for (int s = 0; s < fx::numSlots; ++s)
                if (out.fxData.slots[(size_t) s].custom && ! kindOwnsParameter (kind, juce::String (fx::slotParamId (s, "type"))))
                    return "fxData: slot " + slotKey (s) + " is not part of a " + kindText + " preset";
    }
    for (const auto& e : out.parameters)
    {
        const juce::String id (e.id);
        if (params::find (e.id) == nullptr) return "unknown parameter id: " + id;
        if (! kindOwnsParameter (kind, id) && ! (isFxKind (kind) && isModulatorParameterOf (out.routes, id)))
            return "parameter " + id + " is not part of a " + kindText + " preset";
    }
    // SPEC 9.2: a route whose source or destination does not exist (a newer file, a removed id) stays in
    // the preset, disabled and reported; it is never reconnected to another target
    for (auto& r : out.routes)
        if (mod::sourceFromId (r.source) < 0 || params::find (r.destination) == nullptr || (! r.via.empty() && mod::sourceFromId (r.via) < 0))
        {
            if (r.enabled) out.warnings.add ("route " + juce::String (r.source) + " -> " + juce::String (r.destination) + " kept unapplied (unknown target)");
            r.enabled = false;
        }
    if (! out.routes.empty())
    {
        for (const auto& r : out.routes)
            if (! kindOwnsRoute (kind, r)) return "route from " + juce::String (r.source) + " is not part of a " + kindText + " preset";
        mod::CompiledGraph unused;
        if (const auto error = mod::compile (out.routes, unused); ! error.empty()) return "routes: " + juce::String (error);
    }
    // Full validation (ranges, finiteness, duplicates) is shared with the host state path.
    const auto check = state::validate (state::currentStateVersion, out.parameters);
    if (! check.ok) return juce::String (check.error);
    for (const auto& w : check.warnings)
        if (juce::String (w).startsWith ("value adjusted")) return juce::String (w);
    return {};
}

namespace
{
struct Factory
{
    std::vector<Preset> presets;
    std::array<std::vector<Preset>, numKinds> partial; // by Kind
    juce::StringArray errors;
    Factory()
    {
        std::vector<std::pair<juce::String, int>> files; // (original file name, resource index)
        for (int i = 0; i < SonoveilFactoryPresets::namedResourceListSize; ++i)
            files.push_back ({ SonoveilFactoryPresets::originalFilenames[i], i });
        // natural order, so "100 ..." comes after "99 ..." (not between "10" and "11")
        std::sort (files.begin(), files.end(), [] (const auto& x, const auto& y) { return x.first.compareNatural (y.first) < 0; });
        for (const auto& [file, i] : files)
        {
            int size = 0;
            const char* data = SonoveilFactoryPresets::getNamedResource (SonoveilFactoryPresets::namedResourceList[i], size);
            Preset p;
            const auto error = parse (juce::String::fromUTF8 (data, size), p);
            p.isFactory = true;
            if (error.isNotEmpty()) errors.add (file + ": " + error);
            else if (p.kind == Kind::fullSound) presets.push_back (std::move (p));
            else partial[(size_t) p.kind].push_back (std::move (p));
        }
    }
};
const Factory& instance()
{
    static const Factory f;
    return f;
}
} // namespace

const std::vector<Preset>& factory() { return instance().presets; }
const std::vector<Preset>& factoryOf (Kind kind) { return kind == Kind::fullSound ? instance().presets : instance().partial[(size_t) kind]; }
const juce::StringArray& factoryErrors() { return instance().errors; }

std::vector<int> modulatorsOf (const std::vector<mod::Route>& routes)
{
    std::vector<int> used;
    for (const auto& r : routes)
        for (const auto& id : { r.source, r.via })
            if (const int s = mod::sourceFromId (id); s >= 0 && mod::isModulator (s) && std::find (used.begin(), used.end(), s) == used.end()) used.push_back (s);
    return used;
}

bool modulatorOnlyIn (const std::vector<mod::Route>& routes, int source, const juce::StringArray& region)
{
    for (const auto& r : routes)
        if (mod::sourceFromId (r.source) == source || (! r.via.empty() && mod::sourceFromId (r.via) == source))
        {
            bool inside = false;
            for (const auto& prefix : region) inside = inside || juce::String (r.destination).startsWith (prefix);
            if (! inside) return false;
        }
    return true;
}

juce::String modulationSummary (const Preset& p)
{
    juce::StringArray macros, modulators;
    for (const auto& r : p.routes)
    {
        const int s = mod::sourceFromId (r.source);
        if (s >= mod::macroFx1 && s <= mod::macroFx8)
            macros.addIfNotAlreadyThere (juce::String (std::string (params::defaultFxMacroNames[(size_t) (s - mod::macroFx1)])));
        else if (s >= mod::xy1x && s <= mod::xy2y)
            macros.addIfNotAlreadyThere (juce::String (std::string (mod::sourceName (s))));
    }
    for (const int m : modulatorsOf (p.routes)) modulators.add (juce::String (std::string (mod::sourceName (m))));
    juce::String text;
    if (! macros.isEmpty()) text << macros.joinIntoString (", ") << (macros.size() == 1 ? " macro" : " macros");
    if (! modulators.isEmpty()) text << (text.isEmpty() ? "" : " · ") << modulators.joinIntoString (", ");
    return text;
}

juce::StringArray fxRegion (Kind kind, int bus, int slot)
{
    juce::StringArray region;
    if (kind == Kind::fx) region.add ("fx.");
    else if (kind == Kind::fxChain && juce::isPositiveAndBelow (bus, fx::numBuses))
    {
        for (int i = 0; i < fx::slotsPerBus[(size_t) bus]; ++i) region.add (juce::String (fx::slotParamId (fx::firstSlot[(size_t) bus] + i, "")));
        region.add (juce::String (fx::busParamId (bus, "order")));
    }
    else if (kind == Kind::fxSlot && juce::isPositiveAndBelow (slot, fx::numSlots))
        region.add (juce::String (fx::slotParamId (slot, "")));
    return region;
}

juce::String remapToTarget (const Preset& in, int bus, int slot, Preset& out)
{
    out = in;
    if (in.kind != Kind::fxChain && in.kind != Kind::fxSlot) return {};
    const bool chain = in.kind == Kind::fxChain;
    if (chain && ! juce::isPositiveAndBelow (bus, fx::numBuses)) return "no bus chosen";
    if (! chain && ! juce::isPositiveAndBelow (slot, fx::numSlots)) return "no slot chosen";
    const int room = chain ? fx::slotsPerBus[(size_t) bus] : 1;
    auto position = [&] (const juce::String& id) { return kindOwnsParameter (in.kind, id) ? id.substring (10, 11).getIntValue() : 0; }; // 1-based, 0 = not a slot id
    int used = 0;
    for (const auto& e : in.parameters)
        if (juce::String (e.id).endsWith (".type") && e.value >= 0.5) used = std::max (used, position (juce::String (e.id)));
    if (used > room)
        return "the chain has " + juce::String (used) + " effects; " + juce::String (std::string (fx::busName (bus))) + " has " + juce::String (room) + " slots";
    auto target = [&] (int pos) { return chain ? fx::firstSlot[(size_t) bus] + pos - 1 : slot; };
    auto mapId = [&] (const std::string& id) -> std::string {
        const int pos = position (juce::String (id));
        if (pos == 0) return id;                 // a modulator setting stays as it is
        if (pos > room) return {};               // an empty position beyond the bus: dropped
        return fx::slotParamId (target (pos), id.substr (12));
    };
    out.parameters.clear();
    for (const auto& e : in.parameters)
        if (auto id = mapId (e.id); ! id.empty()) out.parameters.push_back ({ id, e.value });
    if (chain) out.parameters.push_back ({ fx::busParamId (bus, "order"), 0.0 }); // the chain runs in its own order
    out.routes.clear();
    for (const auto& r : in.routes)
        if (auto id = mapId (r.destination); ! id.empty())
        {
            auto moved = r;
            moved.destination = id;
            out.routes.push_back (moved);
        }
    out.fxData = {};
    for (int pos = 1; pos <= std::min (room, chain ? fx::maxSlotsPerBus : 1); ++pos)
        out.fxData.slots[(size_t) target (pos)] = in.fxData.slots[(size_t) (fx::firstSlot[fx::busMaster] + pos - 1)];
    return {};
}

int Preset::tagWeight (const juce::String& tag) const
{
    for (const auto& t : tags)
        if (t.first.equalsIgnoreCase (tag)) return t.second;
    return -1;
}

juce::String toJson (const Preset& p)
{
    auto* root = new juce::DynamicObject();
    root->setProperty ("schemaVersion", currentSchemaVersion);
    root->setProperty ("uuid", p.uuid);
    root->setProperty ("kind", kindId (p.kind));
    root->setProperty ("name", p.name);
    root->setProperty ("author", p.author);
    root->setProperty ("status", p.status);
    root->setProperty ("description", p.description);
    if (p.category.isNotEmpty()) root->setProperty ("category", p.category);
    auto* tags = new juce::DynamicObject();
    for (const auto& t : p.tags) tags->setProperty (t.first, t.second);
    root->setProperty ("tags", juce::var (tags));
    root->setProperty ("familyId", p.familyId.isEmpty() ? juce::var() : juce::var (p.familyId));
    root->setProperty ("familyName", p.familyName.isEmpty() ? juce::var() : juce::var (p.familyName));
    root->setProperty ("variantRole", p.variantRole.isEmpty() ? juce::var() : juce::var (p.variantRole));
    auto* payload = new juce::DynamicObject();
    auto* parameters = new juce::DynamicObject();
    for (const auto& e : p.parameters) parameters->setProperty (juce::String (e.id), e.value);
    payload->setProperty ("parameters", juce::var (parameters));
    juce::Array<juce::var> routes;
    for (const auto& r : p.routes)
    {
        auto* o = new juce::DynamicObject();
        o->setProperty ("source", juce::String (r.source));
        o->setProperty ("destination", juce::String (r.destination));
        if (! r.via.empty()) o->setProperty ("via", juce::String (r.via));
        o->setProperty ("amount", (double) r.amount);
        o->setProperty ("polarity", r.bipolar ? "bipolar" : "unipolar");
        o->setProperty ("curve", juce::String (std::string (mod::curveId (r.curve))));
        o->setProperty ("enabled", r.enabled);
        if (r.smoothing > 0.0f) o->setProperty ("smoothing", (double) r.smoothing);
        routes.add (juce::var (o));
    }
    if (! routes.isEmpty()) payload->setProperty ("routes", routes);
    auto names = [] (const auto& list) {
        juce::Array<juce::var> a;
        bool any = false;
        for (const auto& n : list) { a.add (n); any = any || n.isNotEmpty(); }
        return any ? juce::var (a) : juce::var();
    };
    if (p.hasModData && kindOwnsModData (p.kind))
        if (auto md = modDataToVar (p.modData); ! md.isVoid()) payload->setProperty ("modData", md);
    if (kindOwnsFxData (p.kind))
        if (auto fd = fxDataToVar (p.fxData); ! fd.isVoid()) payload->setProperty ("fxData", fd);
    if (auto v = names (p.macroNames); ! v.isVoid()) payload->setProperty ("macroNames", v);
    if (auto v = names (p.xyNames); ! v.isVoid()) payload->setProperty ("xyNames", v);
    root->setProperty ("payload", juce::var (payload));
    return juce::JSON::toString (juce::var (root), juce::JSON::FormatOptions{}.withSpacing (juce::JSON::Spacing::multiLine));
}

// The bytes a text file gets: UTF-8, "\n" line ends (JUCE's JSON writer uses "\r\n").
static std::string fileBytes (const juce::String& text) { return text.replace ("\r\n", "\n").toStdString(); }

namespace
{
namespace files = cheebow::audio::files;

// How the finished temporary file gets its name (cheebow/audio/SafeFile.h has the guarantees of each).
enum class Publish
{
    asNew,     // only if nothing has the name. The caller holds the folder lock (exFAT and the like need it)
    replacing, // only if the file is still `agreed`
    over       // whatever is there. The caller holds the folder lock and has just read the file again,
               // or the user confirmed this very name in the system's save dialog
};

// One write, start to finish. status (when given): what the Kit said, for the callers that decide by it
// (targetExists, targetChanged); it is ioError for everything that failed before the Kit was asked.
juce::String writeFile (const juce::File& file, const juce::String& text, juce::int64 maxBytes, Publish how,
                        const files::FileStamp* agreed = nullptr, files::Status* status = nullptr)
{
    if (status != nullptr) *status = files::Status::ioError;
    const auto bytes = fileBytes (text);
    if (maxBytes > 0 && (juce::int64) bytes.size() > maxBytes)
        return "too large to save (" + juce::String ((juce::int64) bytes.size()) + " bytes; the limit is " + juce::String (maxBytes) + ")";
    const auto folder = file.getParentDirectory();
    if (! folder.createDirectory() && ! folder.isDirectory()) return "cannot create " + folder.getFullPathName();
   #if JUCE_WINDOWS
    // The Kit's SafeFile is for POSIX. Windows keeps the writer it had (one way for all three).
    juce::ignoreUnused (how, agreed);
    const auto temp = folder.getChildFile (".sv-" + juce::Uuid().toString().substring (0, 16) + ".tmp");
    if (temp.exists()) return "cannot create a temporary file in " + folder.getFullPathName();
    {
        juce::FileOutputStream out (temp);
        if (! out.openedOk() || ! out.write (bytes.data(), bytes.size())) { temp.deleteFile(); return "cannot write " + temp.getFullPathName(); }
        out.flush();
        if (out.getStatus().failed()) { temp.deleteFile(); return "cannot write " + temp.getFullPathName(); }
    }
    if (! temp.moveFileTo (file)) { temp.deleteFile(); return "cannot replace " + file.getFullPathName(); }
    if (status != nullptr) *status = files::Status::ok;
    return {};
   #else
    // The temporary file is this call's own (O_EXCL, O_NOFOLLOW; the short name leaves room for long preset
    // names); the write, the fsync and the close are all checked; no fallback to copying. On any failure
    // only that temporary file is removed.
    const files::WriterOptions options { ".sv-" };
    const auto path = file.getFullPathName().toStdString();
    const auto result = how == Publish::asNew       ? files::writeNewFile (path, bytes, files::NewFileGuarantee::cooperative, options)
                      : how == Publish::replacing   ? files::replaceFile (path, bytes, agreed != nullptr ? *agreed : files::FileStamp {}, 2000, options)
                                                    : files::writeOver (path, bytes, options);
    if (status != nullptr) *status = result.status;
    if (result.ok()) return {};
    // SONOVEIL's messages, by the step that failed
    switch (result.stage)
    {
        case files::Stage::createTemporary: return "cannot create a temporary file in " + folder.getFullPathName();
        case files::Stage::write:           return "cannot write " + file.getFileName() + " (the disk may be full)";
        case files::Stage::sync:
        case files::Stage::close:           return "cannot write " + file.getFileName();
        case files::Stage::none:
        case files::Stage::publish:
        case files::Stage::check:
        case files::Stage::lock:
        case files::Stage::remove:
        case files::Stage::lockFolder:
        case files::Stage::lockFile:        break;
    }
    return "cannot replace " + file.getFullPathName();
   #endif
}
} // namespace

juce::String writeAtomically (const juce::File& file, const juce::String& text, juce::int64 maxBytes)
{
    return writeFile (file, text, maxBytes, Publish::over);
}

// ============================================================================ UserLibrary
juce::File UserLibrary::defaultRoot()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Application Support").getChildFile ("SONOVEIL");
}

UserLibrary::UserLibrary (juce::File rootDirectory) : root (std::move (rootDirectory))
{
    loadSettings();
    rescan();
}

namespace
{
// Every plug-in instance and the standalone app share one user folder. The list an instance holds is a
// copy from its last scan, so a change of the folder is made like this: take the lock of that folder
// (other instances and other programs wait), read the folder again, decide from what is there now,
// write, release. The lock is an advisory lock (flock) on the file ".lock" in the folder, held only
// for the change itself: the system releases it if the program dies, and nothing watches the folder
// in between. flock belongs to the open file, so two instances inside one host exclude each other
// just as two programs do.
// Without the lock nothing is changed: no lock on this volume, no lock to be had, or another SONOVEIL
// that keeps it too long all end in an error that says which, and the folder stays as it is (reading
// needs no lock). The file ".lock" stays in the folder for good: were it deleted or replaced while in
// use, two writers could each hold "the" lock on a different file.
struct FolderLock
{
    explicit FolderLock (const juce::File& folderRoot)
    {
       #if JUCE_WINDOWS
        fallback = std::make_unique<juce::InterProcessLock> ("SONOVEIL-library-" + juce::String::toHexString (folderRoot.getFullPathName().hashCode64()));
        held = fallback->enter (waitMs);
        if (! held) reason = busy;
       #else
        // (two instances creating it at the same moment: one of them is told it failed, and the folder is there)
        if (! folderRoot.createDirectory() && ! folderRoot.isDirectory()) { reason = "the preset folder cannot be created; nothing was changed"; return; }
        // The same file and the same wait as before the Kit's lock was used: older versions exclude with it too.
        lock.emplace (folderRoot.getFullPathName().toStdString(), ".lock", waitMs);
        held = lock->held();
        if (held) return;
        const auto& outcome = lock->outcome();
        switch (outcome.status)
        {
            case files::Status::lockTimeout:     reason = busy; return;
            case files::Status::lockUnsupported: reason = "the disk the preset folder is on does not support file locks, so presets cannot be changed there safely; nothing was changed"; return;
            case files::Status::lockUnavailable: reason = "the system has no file lock to spare at the moment; nothing was changed. Try again"; return;
            case files::Status::ok:
            case files::Status::targetExists:
            case files::Status::targetChanged:
            case files::Status::lockRecursive:
            case files::Status::unsupported:
            case files::Status::ioError:         break;
        }
        reason = outcome.stage == files::Stage::lockFolder ? juce::String ("the preset folder cannot be created; nothing was changed")
               : outcome.stage == files::Stage::lockFile   ? juce::String ("the preset folder cannot be written; nothing was changed")
                                                           : "the preset folder could not be locked (error " + juce::String (outcome.systemError) + "); nothing was changed";
       #endif
    }
    ~FolderLock()
    {
       #if JUCE_WINDOWS
        if (held) fallback->exit();
       #else
        lock.reset(); // releases the lock; the file ".lock" itself stays
       #endif
    }
    FolderLock (const FolderLock&) = delete;
    FolderLock& operator= (const FolderLock&) = delete;

    bool held = false;
    juce::String reason; // when not held

private:
    static constexpr int waitMs = 3000;
    static constexpr const char* busy = "the preset folder is in use by another SONOVEIL; nothing was changed. Try again";
   #if JUCE_WINDOWS
    std::unique_ptr<juce::InterProcessLock> fallback;
   #else
    std::optional<files::FolderLock> lock;
   #endif
};

// The version of a user preset: which preset (uuid, kind) and which content. Two revisions are equal
// only for the same preset with the same bytes.
juce::String revisionOf (const Preset& p, const juce::String& text)
{
    return p.uuid + ":" + kindId (p.kind) + ":" + juce::String::toHexString (text.hashCode64()) + "-" + juce::String (text.length());
}

bool uuidIsFactory (const juce::String& uuid)
{
    for (int k = 0; k < numKinds; ++k)
        for (const auto& p : (Kind) k == Kind::fullSound ? factory() : factoryOf ((Kind) k))
            if (p.uuid == uuid) return true;
    return false;
}
} // namespace

void UserLibrary::rescan()
{
    loadSettings(); // favourites set in another instance
    userPresets.clear();
    scanErrors.clear();
    scannedFiles.clear();
    for (const auto& f : presetDirectory().findChildFiles (juce::File::findFiles, false, "*.json"))
    {
        if (f.getSize() > maxPresetFileBytes) { scanErrors.add (f.getFileName() + ": too large to be a preset"); continue; }
        Preset p;
        // (taken before the file is read: a change after this point is one the stamp does not have)
        const auto stamp = files::FileStamp::of (f.getFullPathName().toStdString());
        const auto text = f.loadFileAsString();
        const auto error = parse (text, p);
        if (error.isNotEmpty()) { scanErrors.add (f.getFileName() + ": " + error); continue; }
        scannedFiles[f.getFullPathName()] = stamp;
        p.isFactory = false;
        p.file = f;
        p.revision = revisionOf (p, text);
        userPresets.push_back (std::move (p));
    }
    std::sort (userPresets.begin(), userPresets.end(), [] (const Preset& a, const Preset& b) { return a.name.compareNatural (b.name) < 0; });
}

const Preset* UserLibrary::findByName (const juce::String& name, Kind kind, const juce::String& preferRevision, const juce::String& preferFile) const
{
    if (preferRevision.isNotEmpty() && preferFile.isNotEmpty())
        for (const auto& p : userPresets)
            if (p.name.equalsIgnoreCase (name) && p.kind == kind && p.revision == preferRevision && p.file.getFileName() == preferFile) return &p;
    if (preferRevision.isNotEmpty())
        for (const auto& p : userPresets)
            if (p.name.equalsIgnoreCase (name) && p.kind == kind && p.revision == preferRevision) return &p;
    for (const auto& p : userPresets)
        if (p.name.equalsIgnoreCase (name) && p.kind == kind) return &p;
    return nullptr;
}

juce::String UserLibrary::changedElsewhere (const juce::String& name)
{
    return "\"" + name + "\" was changed in another SONOVEIL a moment ago; nothing was saved. Save again to decide";
}

juce::String UserLibrary::save (Preset preset, SaveRequest request, Preset* saved)
{
    preset.name = preset.name.trim();
    if (preset.name.isEmpty()) return "the name is empty";
    if (preset.uuid.isEmpty()) return "the preset has no uuid";
    const FolderLock lock (root);
    if (! lock.held) return lock.reason;
    rescan(); // what the folder holds now, not what it held when this instance last looked
    if (request.replaceSameName)
        if (const auto* sameName = findByName (preset.name, preset.kind, request.expectedRevision != nullptr ? *request.expectedRevision : juce::String(), request.preferFile))
            preset.uuid = sameName->uuid;
    // The same preset (uuid and kind) keeps its file.
    juce::File file;
    juce::String revisionNow;
    {
        // Usually one file. A preset file copied by hand gives two with the same uuid and kind: then the file
        // to write is the one in the version the caller saw - never "the last one found", which made every
        // save fail with "changed in another SONOVEIL" once the two differed (independent review 1, M-3).
        // If none of them is that version, nothing is written and the message names the files.
        std::vector<const Preset*> same;
        for (const auto& p : userPresets)
            if (p.uuid == preset.uuid && p.kind == preset.kind) same.push_back (&p);
        const Preset* target = same.size() == 1 ? same.front() : nullptr;
        if (same.size() > 1)
        {
            if (request.expectedRevision != nullptr)
            {
                for (const auto* p : same) // copies that are still byte for byte the same: the file the sound came from
                    if (target == nullptr && p->revision == *request.expectedRevision && request.preferFile.isNotEmpty() && p->file.getFileName() == request.preferFile) target = p;
                for (const auto* p : same)
                    if (target == nullptr && p->revision == *request.expectedRevision) target = p;
            }
            if (target == nullptr)
            {
                juce::StringArray names;
                for (const auto* p : same) names.add (p->file.getFileName());
                return "\"" + preset.name + "\" is in more than one file (" + names.joinIntoString (", ") + "); nothing was saved. "
                       "Remove the copy from the preset folder, or save under another name";
            }
        }
        if (target != nullptr) { file = target->file; revisionNow = target->revision; }
    }
    // The caller decided with one version in view (or with none): only that is replaced. A preset that
    // changed, appeared or was deleted since is not this decision's - one that is gone is not written again.
    if (request.expectedRevision != nullptr && revisionNow != *request.expectedRevision)
        return file == juce::File() ? "\"" + preset.name + "\" was deleted in another SONOVEIL a moment ago; nothing was saved. Save again to keep it as a new preset"
                                    : changedElsewhere (preset.name);
    return writePreset (preset, file, saved);
}

// Lock held, folder scanned. file: the preset's own file, or none for a new preset.
juce::String UserLibrary::writePreset (const Preset& preset, juce::File file, Preset* saved)
{
    // Nothing is written that could not be read back: a file the next scan would leave out is a preset lost.
    const auto text = toJson (preset);
    {
        Preset check;
        if (const auto error = parse (text, check); error.isNotEmpty()) return "the preset is not valid (" + error + ")";
    }
    if (file == juce::File())
    {
        // A new preset never takes the identity or the file of another: not the uuid of a factory preset or
        // of a user preset of another kind (the browser and a restored project find presets by uuid) ...
        if (uuidIsFactory (preset.uuid)) return "the preset has the uuid of a factory preset";
        for (const auto& p : userPresets)
            if (p.uuid == preset.uuid) return "another preset (\"" + p.name + "\") has the same uuid";
        // ... and names that differ only in characters a file name cannot hold ("Pad #1" / "Pad 1", "A/B" / "AB") get a number.
        const auto suffix = preset.kind == Kind::fullSound ? juce::String() : " (" + kindId (preset.kind) + ")";
        auto base = juce::File::createLegalFileName (preset.name).substring (0, 96).trim(); // room for the suffix and a number
        if (base.isEmpty() || base.containsOnly (".")) base = "Preset";
        // A new file is created only where nothing is: a name that is taken - also by a file the scan could not
        // read, or one that appeared this moment - is somebody's, never overwritten; the next number is tried.
        for (int n = 1; n < 1000; ++n)
        {
            const auto candidate = presetDirectory().getChildFile (base + suffix + (n > 1 ? " " + juce::String (n) : juce::String()) + ".json");
            if (candidate.exists()) continue;
            files::Status status;
            const auto error = writeFile (candidate, text, maxPresetFileBytes, Publish::asNew, nullptr, &status);
            if (status == files::Status::targetExists) continue;
            if (error.isNotEmpty()) return error;
            file = candidate;
            break;
        }
        if (file == juce::File()) return "no free file name for \"" + preset.name + "\"";
    }
    else
    {
        // The preset's own file: replaced only while it is still the file this scan (under the lock) read.
        const auto scanned = scannedFiles.find (file.getFullPathName());
        const auto agreed = scanned != scannedFiles.end() ? scanned->second : files::FileStamp {};
        files::Status status;
        const auto error = writeFile (file, text, maxPresetFileBytes, Publish::replacing, &agreed, &status);
        if (status == files::Status::targetChanged) return changedElsewhere (preset.name);
        if (error.isNotEmpty()) return error;
    }
    rescan();
    for (const auto& p : userPresets)
        if (p.uuid == preset.uuid && p.kind == preset.kind && p.file == file)
        {
            if (saved != nullptr) *saved = p;
            return {};
        }
    return "the preset was written but is not in the folder any more: " + file.getFullPathName();
}

juce::String UserLibrary::importFile (const juce::File& source, Preset* imported)
{
    if (! source.existsAsFile()) return "cannot read " + source.getFileName();
    if (source.getSize() > maxPresetFileBytes) return "too large to be a preset";
    Preset p;
    if (const auto error = parse (source.loadFileAsString(), p); error.isNotEmpty()) return error;
    p.isFactory = false;
    p.status = "user";
    p.name = p.name.trim();
    if (p.name.isEmpty()) return "the name is empty";
    const FolderLock lock (root);
    if (! lock.held) return lock.reason;
    rescan();
    // An import never replaces anything. The file's uuid is kept when it is free; one that a preset here
    // (of any kind, user or factory) already has is replaced by a new one: the import is another preset,
    // whatever the file says. The same for the name: "Pad" beside an existing "Pad" becomes "Pad (2)".
    bool uuidTaken = p.uuid.isEmpty() || uuidIsFactory (p.uuid);
    for (const auto& u : userPresets) uuidTaken = uuidTaken || u.uuid == p.uuid;
    if (uuidTaken) p.uuid = juce::Uuid().toDashedString();
    const auto base = p.name;
    for (int n = 2; n < 1000 && findByName (p.name, p.kind) != nullptr; ++n) p.name = base + " (" + juce::String (n) + ")";
    if (findByName (p.name, p.kind) != nullptr) return "no free name for \"" + base + "\"";
    return writePreset (p, {}, imported);
}

juce::String UserLibrary::remove (const juce::String& uuid, const juce::String* expectedRevision)
{
    const FolderLock lock (root);
    if (! lock.held) return lock.reason;
    rescan(); // the file this instance remembers may hold another preset by now, or be gone
    const Preset* target = nullptr;
    int matches = 0;
    for (const auto& p : userPresets)
        if (p.uuid == uuid)
        {
            ++matches;
            // the revision names the preset (uuid and kind) and its content
            if (expectedRevision == nullptr || p.revision == *expectedRevision) target = &p;
        }
    if (matches == 0) return "not found (it may have been deleted in another instance)";
    if (expectedRevision == nullptr && matches > 1) return "more than one preset has this uuid; nothing was deleted";
    if (target == nullptr) return "the preset was changed in another SONOVEIL a moment ago; it was not deleted";
   #if JUCE_WINDOWS
    if (! target->file.deleteFile()) return "cannot delete " + target->file.getFullPathName();
   #else
    // Only the file this scan (under the lock) read is removed: one that was changed or replaced since stays.
    const auto scanned = scannedFiles.find (target->file.getFullPathName());
    const auto removed = files::removeIfUnchanged (target->file.getFullPathName().toStdString(), scanned != scannedFiles.end() ? scanned->second : files::FileStamp {});
    if (removed.status == files::Status::targetChanged) return "the preset was changed in another SONOVEIL a moment ago; it was not deleted";
    if (! removed.ok()) return "cannot delete " + target->file.getFullPathName();
   #endif
    rescan();
    return {};
}

// false: there is a settings file whose content could not be read as settings (too large, not a file, not JSON, an unsafe
// number, not the expected shape). What it holds is then not known, so nothing may replace it (setFavourite). A missing or
// empty file holds no favourites and is fine.
bool UserLibrary::loadSettings()
{
    favourites.clear();
    const auto file = root.getChildFile ("settings.json");
    if (! file.exists()) return true;
    juce::MemoryBlock bytes;
    if (! file.existsAsFile() || file.getSize() > maxPresetFileBytes || ! file.loadFileAsData (bytes)) return false;
    const auto text = bytes.toString();
    if (text.trim().isEmpty()) return true;
    // A settings file with a number the JSON parser would overflow on is not read, as invalid JSON is not (Q02)
    if (cheebow::audio::jsonHasUnsafeNumber (text.toStdString())) return false;
    juce::var v;
    if (juce::JSON::parse (text, v).failed() || v.getDynamicObject() == nullptr) return false;
    const auto& list = v["favorites"];
    if (list.isVoid()) return true;
    if (! list.isArray()) return false;
    for (const auto& f : *list.getArray()) favourites.addIfNotAlreadyThere (f.toString());
    return true;
}

juce::String UserLibrary::saveSettings()
{
    auto* o = new juce::DynamicObject();
    juce::Array<juce::var> list;
    for (const auto& f : favourites) list.add (f);
    o->setProperty ("favorites", list);
    // (setFavourite holds the folder lock and has just read the file again)
    return writeFile (root.getChildFile ("settings.json"), juce::JSON::toString (juce::var (o)), maxPresetFileBytes, Publish::over);
}

juce::String UserLibrary::setFavourite (const juce::String& uuid, bool favourite)
{
    const FolderLock lock (root);
    if (! lock.held) return lock.reason;
    // another instance may have changed the list since: change only this entry. A file that cannot be read is left as it
    // is - writing the one entry over it would throw away every favourite it holds (independent review 1, V-1)
    if (! loadSettings())
        return "The favourites file could not be read, so favourites were not changed (" + root.getChildFile ("settings.json").getFullPathName()
             + "). Move or repair that file to use favourites again";
    if (favourite) favourites.addIfNotAlreadyThere (uuid);
    else favourites.removeString (uuid);
    auto error = saveSettings();
    if (error.isNotEmpty()) loadSettings(); // show what is on disk, not what could not be saved
    return error;
}

juce::String tagSummary (const Preset& p, int maxTags)
{
    auto tags = p.tags;
    std::stable_sort (tags.begin(), tags.end(), [] (const auto& a, const auto& b) { return a.second > b.second; });
    juce::StringArray names;
    for (const auto& t : tags)
        if ((int) names.size() < maxTags) names.add (t.first);
    return names.joinIntoString (" / ");
}
} // namespace sonoveil::presets
