#include "PluginProcessor.h"

#include "Core/ValueText.h"
#include "Plugin/CheckedParameter.h"
#include "Plugin/StateIO.h"
#include "Presets/PresetLibrary.h"
#include "PluginEditor.h"

namespace
{
juce::String str (std::string_view s) { return juce::String (juce::CharPointer_UTF8 (s.data()), s.size()); }

juce::NormalisableRange<float> rangeFor (const sonoveil::ParameterDescriptor& d)
{
    juce::NormalisableRange<float> r (d.minValue, d.maxValue, d.interval);
    if (d.isSkewed()) r.setSkewForCentre (d.skewCentre);
    return r;
}

juce::String formatValue (const sonoveil::ParameterDescriptor& d, float v)
{
    const auto unit = str (d.unit);
    const bool integral = d.interval >= 1.0f;
    auto num = [] (float x, int decimals) { return juce::String (std::abs (x) < 0.5f * std::pow (10.0f, (float) -decimals) ? 0.0f : x, decimals); }; // never "-0.0"
    if (unit == "%") return num (v, 1) + " %";
    // "-inf" only where the minimum really is silence (levels down to -60 dB); a -24 dB minimum is -24 dB
    if (unit == "dB") return v <= d.minValue && sonoveil::minimumIsSilence (d) ? juce::String ("-inf dB") : num (v, 1) + " dB";
    if (unit == "Hz") return v >= 1000.0f ? num (v / 1000.0f, 2) + " kHz" : num (v, v < 10.0f ? 2 : 1) + " Hz";
    if (unit == "s") return v < 1.0f ? num (v * 1000.0f, v < 0.01f ? 1 : 0) + " ms" : num (v, 2) + " s";
    if (integral) return juce::String (juce::roundToInt (v)) + (unit.isNotEmpty() ? " " + unit : juce::String());
    if (unit == "ct" || unit == "dB/oct" || unit == "ms") return num (v, 1) + " " + unit;
    return num (v, 2) + (unit.isNotEmpty() ? " " + unit : juce::String());
}

// Typed values, with the units formatValue shows ("2.4 kHz", "300 ms", "-6 dB"). Nothing when the text
// is not a value: the parameter then stays where it is (Core/ValueText.h, Plugin/CheckedParameter.h).
std::optional<float> parseValue (const sonoveil::ParameterDescriptor& d, const juce::String& text)
{
    return sonoveil::parseValueText (d, text.toStdString());
}
} // namespace

namespace
{
// "fx.<bus>.<n>.p<k>": the id of that slot's type and k (0-based). False for any other id.
bool slotParamOf (const juce::String& id, std::string& typeId, int& k)
{
    if (! id.matchesWildcard ("fx.*.*.p?", true)) return false;
    k = id.getLastCharacter() - '1';
    if (k < 0 || k >= sonoveil::fx::numSlotParams) return false;
    typeId = (id.upToLastOccurrenceOf (".", true, false) + "type").toStdString();
    return sonoveil::params::indexOf (typeId).has_value();
}

// P(k+1) means the same thing in both slot types (the same type, or the same key: Hall "decay" / Plate "decay")
bool sameMeaning (int typeA, int typeB, int k)
{
    if (typeA == typeB) return true;
    const auto& a = sonoveil::fx::info (typeA);
    const auto& b = sonoveil::fx::info (typeB);
    return k < a.numParams && k < b.numParams && a.params[(size_t) k].id == b.params[(size_t) k].id;
}

bool isAssignmentSource (int s)
{
    namespace m = sonoveil::mod;
    return (s >= m::macroSound1 && s <= m::macroFx8) || (s >= m::xy1x && s <= m::xy2y);
}

// A route that belongs to the FX, not to Motion (D-054 / D-061): it drives the FX from something other
// than a macro / XY, and every modulator it uses drives nothing but the FX (a template's LFO).
bool isFxOwnedModulation (const sonoveil::mod::Route& r, const std::vector<sonoveil::mod::Route>& all)
{
    if (! r.destination.starts_with ("fx.") || isAssignmentSource (sonoveil::mod::sourceFromId (r.source))) return false;
    for (const int m : sonoveil::presets::modulatorsOf ({ r }))
        if (! sonoveil::presets::modulatorOnlyIn (all, m, juce::StringArray { "fx." })) return false;
    return true;
}
} // namespace

juce::String SonoveilAudioProcessor::productName()
{
   #if SONOVEIL_DEV_IDENTITY
    return "SONOVEIL Dev";
   #else
    return "SONOVEIL";
   #endif
}

juce::AudioProcessorValueTreeState::ParameterLayout SonoveilAudioProcessor::createParameterLayout (std::shared_ptr<SlotTypeLookup> slotTypes)
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& d : sonoveil::params::all())
    {
        const juce::ParameterID pid { str (d.id), d.versionHint };
        switch (d.kind)
        {
            case sonoveil::ParamKind::continuous:
            {
                auto attrs = juce::AudioParameterFloatAttributes()
                                 .withLabel (str (d.unit))
                                 .withAutomatable (d.automatable)
                                 .withStringFromValueFunction ([&d] (float v, int) { return formatValue (d, v); });
                sonoveil::TextParser parser = [&d] (const juce::String& t) { return parseValue (d, t); };
                // FX slot P1..P8: the meaning depends on the slot type (Core/FxTypes.h)
                const auto idText = str (d.id);
                if (slotTypes != nullptr && idText.startsWith ("fx.") && idText.matchesWildcard ("fx.*.*.p?", true))
                {
                    const int k = idText.getLastCharacter() - '1';
                    int slot = -1;
                    for (int s = 0; s < sonoveil::fx::numSlots && slot < 0; ++s)
                        if (idText == str (sonoveil::fx::slotParamId (s, "p" + std::to_string (k + 1)))) slot = s;
                    if (slot >= 0)
                    {
                        auto typeOf = [slotTypes, slot] {
                            auto* t = slotTypes->type[(size_t) slot].load();
                            return t != nullptr ? juce::roundToInt (t->load()) : 0;
                        };
                        attrs = attrs.withLabel ({})
                                    .withStringFromValueFunction ([typeOf, k] (float v, int) {
                                        return juce::String (sonoveil::fx::formatParam ((sonoveil::fx::Type) typeOf(), k, v));
                                    });
                        parser = [typeOf, k] (const juce::String& t) -> std::optional<float> {
                            const auto type = (sonoveil::fx::Type) typeOf();
                            const auto& ti = sonoveil::fx::info (type);
                            if (k >= ti.numParams) return std::nullopt; // this slot type has no such parameter
                            const auto v = parseValue (ti.params[(size_t) k], t);
                            if (! v) return std::nullopt;
                            return sonoveil::fx::normalised (type, k, *v);
                        };
                    }
                }
                layout.add (std::make_unique<sonoveil::CheckedFloatParameter> (sonoveil::clampedToRange (std::move (parser)), pid, str (d.name), rangeFor (d), d.defaultValue, attrs));
                break;
            }
            case sonoveil::ParamKind::toggle:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, str (d.name), d.defaultValue >= 0.5f,
                                                                        juce::AudioParameterBoolAttributes().withAutomatable (d.automatable)));
                break;
            case sonoveil::ParamKind::choice:
            {
                juce::StringArray items;
                for (auto c : d.choices) items.add (str (c));
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, str (d.name), items, juce::roundToInt (d.defaultValue),
                                                                          juce::AudioParameterChoiceAttributes().withAutomatable (d.automatable)));
                break;
            }
        }
    }
    return layout;
}

SonoveilAudioProcessor::SonoveilAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          // Optional external sidechain (SPEC §2). Declared now so the bus layout
                          // does not change after projects exist; unused until Phase 4A.
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), false)),
      apvts (*this, nullptr, "SONOVEIL_PARAMS", createParameterLayout (slotTypes))
{
    juce::AudioProcessor::addListener (&hostNotifier); // the only listener JUCE itself knows
    jassert (sonoveil::params::validateRegistry().empty());
    for (const auto& d : sonoveil::params::all())
    {
        auto* raw = apvts.getRawParameterValue (str (d.id));
        jassert (raw != nullptr);
        rawValues.push_back (raw);
    }
    outputGainDb = apvts.getRawParameterValue (str (sonoveil::params::masterOutputGain));
    presetLevelDb = apvts.getRawParameterValue (str (sonoveil::params::presetLevel));
    jassert (outputGainDb != nullptr && presetLevelDb != nullptr);
    outputMinDb = sonoveil::params::find (sonoveil::params::masterOutputGain)->minValue;
    for (int s = 0; s < sonoveil::fx::numSlots; ++s)
        slotTypes->type[(size_t) s].store (apvts.getRawParameterValue (str (sonoveil::fx::slotParamId (s, "type"))));
    paramValues.assign (rawValues.size(), 0.0f);
    effectiveMeters = std::make_unique<std::atomic<float>[]> (rawValues.size());
    numEffectiveMeters = rawValues.size();
    {
        auto index = [] (const std::string& id) { const auto i = sonoveil::params::indexOf (id); return i ? (int) *i : -1; };
        for (size_t l = 0; l < 4; ++l)
        {
            const auto layer = std::string ("layer.") + (char) ('a' + (int) l);
            tailIndex.layerEnabled[l] = index (layer + ".enabled");
            tailIndex.layerRelease[l] = index (layer + ".amp.release");
        }
        for (int slot = 0; slot < sonoveil::fx::numSlots; ++slot)
        {
            tailIndex.slotType[(size_t) slot] = index (sonoveil::fx::slotParamId (slot, "type"));
            for (int k = 0; k < sonoveil::fx::numSlotParams; ++k)
                tailIndex.slotParam[(size_t) slot][(size_t) k] = index (sonoveil::fx::slotParamId (slot, "p" + std::to_string (k + 1)));
        }
        for (int t = 0; t < sonoveil::fx::numTypes; ++t) tailIndex.isReverb[(size_t) t] = sonoveil::fx::info (t).category == "Reverb";
    }
    publishedModData.publish (modData); // the audio thread starts from the default shapes
    publishedFxData.publish (fxData);
    // Start from the Init preset when present (factory "00 Init" = all defaults).
    if (! sonoveil::presets::factory().empty() && sonoveil::presets::factory().front().name == "Init") loadFactoryPreset (0);
    publishStateModel();
    startTimerHz (15);
}

std::function<void()> SonoveilAudioProcessor::testHookInAsyncUpdate;

SonoveilAudioProcessor::~SonoveilAudioProcessor()
{
    // No callback starts after these two; one that is running on the message thread (when the host
    // destroys the processor from another thread) holds callbackLock until it returns.
    stopTimer();
    cancelPendingUpdate();
    { const std::lock_guard running (callbackLock); }
    juce::AudioProcessor::removeListener (&hostNotifier);
    for (auto& t : slotTypes->type) t.store (nullptr); // the layout's text functions may outlive the parameters' owner
}

std::vector<float> SonoveilAudioProcessor::currentValues() const
{
    std::vector<float> v (rawValues.size());
    for (size_t i = 0; i < rawValues.size(); ++i) v[i] = rawValues[i]->load();
    return v;
}

void SonoveilAudioProcessor::syncFx()
{
    const ApplyScope scope (*this);
    syncFxLocked (false);
}

// The FX units for the slot types as they are now, and the latency that goes with them: always together
// and under applyLock, so the reported latency is never that of a half-applied sound. wholeState: a
// restored state (FxRack::requestSnap). No latency goes with them: SONOVEIL has none (D-076), and the
// plug-in never calls setLatencySamples - JUCE's initial 0 is never written, so the host and the wrapper
// read a value that no thread changes (this is what removes L-1, docs/JUCE_LATENCY_THREAD_SAFETY.md).
void SonoveilAudioProcessor::syncFxLocked (bool wholeState)
{
    const auto values = currentValues();
    if (wholeState) engine.requestFxSnap (values);
    else engine.requestFx (values);
}

void SonoveilAudioProcessor::adoptSoundOwn (const sonoveil::presets::Preset& p)
{
    soundOwn = p;
    soundOwnRevision = p.isFactory ? juce::String() : p.revision;
    soundFromProject = false;
    soundOwnValues.clear();
    if (p.uuid.isEmpty() && p.name.isEmpty()) return;
    const auto base = sonoveil::state::validate (sonoveil::state::currentStateVersion, p.parameters); // as loadPreset fills it
    if (base.ok) soundOwnValues = base.values;
}

void SonoveilAudioProcessor::rememberOwnedRevision (const sonoveil::presets::Preset& p)
{
    if (! p.isFactory && p.uuid.isNotEmpty() && p.revision.isNotEmpty()) ownedRevisions[p.uuid] = p.revision;
}

bool SonoveilAudioProcessor::isPresetDirty() const
{
    if (soundOwnValues.empty()) return false;
    const auto descriptors = sonoveil::params::all();
    for (size_t i = 0; i < descriptors.size() && i < soundOwnValues.size(); ++i)
    {
        if (descriptors[i].id == sonoveil::params::masterOutputGain) continue; // OUT is the mix, not the sound
        const float tolerance = 1.0e-4f * juce::jmax (1.0f, descriptors[i].maxValue - descriptors[i].minValue);
        if (std::abs (rawValues[i]->load() - soundOwnValues[i]) > tolerance) return true;
    }
    if (modRoutes.size() != soundOwn.routes.size()) return true;
    for (size_t i = 0; i < modRoutes.size(); ++i)
    {
        const auto& a = modRoutes[i];
        const auto& b = soundOwn.routes[i];
        if (a.source != b.source || a.destination != b.destination || a.via != b.via || a.bipolar != b.bipolar || a.enabled != b.enabled
            || a.curve != b.curve || std::abs (a.amount - b.amount) > 1.0e-4f || std::abs (a.smoothing - b.smoothing) > 1.0e-4f)
            return true;
    }
    return false;
}

void SonoveilAudioProcessor::applyValues (const std::vector<float>& values)
{
    const auto descriptors = sonoveil::params::all();
    for (std::size_t i = 0; i < descriptors.size(); ++i)
        if (auto* p = apvts.getParameter (str (descriptors[i].id)))
        {
            const float norm = p->convertTo0to1 (values[i]);
            if (! juce::approximatelyEqual (p->getValue(), norm)) p->setValueNotifyingHost (norm);
        }
    snapParameters = true; // a preset / state: the engine takes these values at once (no glide from the old sound)
}

juce::File SonoveilAudioProcessor::userLibraryRootOverride;

sonoveil::presets::UserLibrary& SonoveilAudioProcessor::userLibrary()
{
    if (users == nullptr)
        users = std::make_unique<sonoveil::presets::UserLibrary> (userLibraryRootOverride != juce::File() ? userLibraryRootOverride
                                                                                                       : sonoveil::presets::UserLibrary::defaultRoot());
    return *users;
}

bool SonoveilAudioProcessor::loadPreset (const sonoveil::presets::Preset& source, bool withUndo, const sonoveil::presets::PartTarget& target)
{
    using sonoveil::presets::Kind;
    const ModelChange change (*this); // from here to the end no host thread applies a state
    sonoveil::presets::Preset preset;
    const int targetSlot = target.slot >= 0 ? target.slot : sonoveil::fx::firstSlot[sonoveil::fx::busMaster];
    if (auto error = sonoveil::presets::remapToTarget (source, target.bus, targetSlot, preset); error.isNotEmpty())
    {
        lastLoadWarning = error;
        return false;
    }
    // OUT is not the sound's (D-089): a Full Sound built in memory that still names it is read as a file is
    if (preset.kind == Kind::fullSound) sonoveil::presets::moveOutputGainToPresetLevel (preset);
    const auto result = sonoveil::state::validate (sonoveil::state::currentStateVersion, preset.parameters);
    if (! result.ok) return false;
    // Partial kinds (SPEC §12): only owned parameters / routes change; owned parameters missing from
    // the file take their defaults (the part is self-contained), everything else keeps its value.
    std::vector<float> values = result.values;
    // OUT stays where the project has it through every load, a Full Sound included (D-089)
    if (const auto out = sonoveil::params::indexOf (sonoveil::params::masterOutputGain)) values[*out] = rawValues[*out]->load();
    std::vector<sonoveil::mod::Route> routes = preset.routes;
    const bool fxKind = sonoveil::presets::isFxKind (preset.kind);
    const auto region = sonoveil::presets::fxRegion (preset.kind, target.bus, targetSlot);
    auto inRegion = [&region] (const juce::String& id) {
        for (const auto& prefix : region)
            if (id.startsWith (prefix)) return true;
        return false;
    };
    juce::StringArray loadNotes;
    if (fxKind)
    {
        // FX kinds (D-054): their region always; the modulator settings and routes only with applyModulation,
        // and a modulator the sound uses elsewhere is left alone (its routes from the preset are skipped)
        routes.clear();
        std::vector<sonoveil::mod::Route> withSettings; // the routes whose modulators' settings come with the preset
        // the sound's own FX coming back while its Motion is still its own: a modulator shared with the
        // sound is the same one these routes were made for (its settings are left as they are)
        const bool sharedIsOwn = target.soundsOwn && currentMotionName.isEmpty();
        if (target.applyModulation)
            for (const auto& r : preset.routes)
            {
                bool free = true;
                juce::StringArray notes;
                for (const int m : sonoveil::presets::modulatorsOf ({ r }))
                    if (! sonoveil::presets::modulatorOnlyIn (modRoutes, m, juce::StringArray { "fx." })) // other FX may share it
                    {
                        free = false;
                        notes.addIfNotAlreadyThere (juce::String (std::string (sonoveil::mod::sourceName (m))) + " is used by the sound; its FX modulation was not applied");
                    }
                if (free) { routes.push_back (r); withSettings.push_back (r); }
                else if (sharedIsOwn) routes.push_back (r);
                else for (const auto& n : notes) loadNotes.addIfNotAlreadyThere (n);
            }
        const auto descriptors = sonoveil::params::all();
        for (size_t i = 0; i < descriptors.size(); ++i)
        {
            const auto id = str (descriptors[i].id);
            const bool owned = inRegion (id) || (target.applyModulation && sonoveil::presets::isModulatorParameterOf (withSettings, id));
            if (! owned) values[i] = rawValues[i]->load();
        }
        int macroOff = 0;
        for (auto r : modRoutes)
        {
            const int s = sonoveil::mod::sourceFromId (r.source);
            const bool soundMacro = s >= sonoveil::mod::macroSound1 && s <= sonoveil::mod::macroSound8; // the sound's own
            if (! (soundMacro || ! (target.applyModulation && inRegion (juce::String (r.destination))))) continue;
            // a sound macro stays, but not on a P1..P8 that now means something else (Hall "Decay" -> Chorus "Rate")
            std::string typeId;
            int k = 0;
            if (soundMacro && r.enabled && slotParamOf (juce::String (r.destination), typeId, k))
            {
                const auto ti = *sonoveil::params::indexOf (typeId);
                if (! sameMeaning (juce::roundToInt (rawValues[ti]->load()), juce::roundToInt (values[ti]), k)) { r.enabled = false; ++macroOff; }
            }
            routes.push_back (r);
        }
        if (macroOff > 0)
            loadNotes.add (juce::String (macroOff) + " sound macro assignment(s) switched off: the effect they drove was replaced by a different one");
    }
    else if (preset.kind != Kind::fullSound)
    {
        const auto descriptors = sonoveil::params::all();
        for (size_t i = 0; i < descriptors.size(); ++i)
            if (! sonoveil::presets::kindOwnsParameter (preset.kind, str (descriptors[i].id))) values[i] = rawValues[i]->load();
        // FX-owned modulation stays through a Motion load (a template's LFO into its effects, D-061),
        // with that modulator's settings and shape - unless the Motion preset uses the modulator itself
        std::vector<sonoveil::mod::Route> fxOwned;
        if (preset.kind == Kind::motion)
        {
            const auto incoming = sonoveil::presets::modulatorsOf (preset.routes);
            for (const auto& r : modRoutes)
            {
                if (! isFxOwnedModulation (r, modRoutes)) continue;
                bool taken = false;
                for (const int m : sonoveil::presets::modulatorsOf ({ r }))
                    if (std::find (incoming.begin(), incoming.end(), m) != incoming.end())
                    {
                        taken = true;
                        loadNotes.addIfNotAlreadyThere (juce::String (std::string (sonoveil::mod::sourceName (m))) + " is used by this motion; its FX modulation was removed");
                    }
                if (! taken) fxOwned.push_back (r);
            }
            for (size_t i = 0; i < descriptors.size(); ++i)
                if (sonoveil::presets::isModulatorParameterOf (fxOwned, str (descriptors[i].id))) values[i] = rawValues[i]->load();
            if (! fxOwned.empty())
            {
                if (! preset.hasModData) { preset.modData = sonoveil::mod::defaultModData(); preset.hasModData = true; }
                for (const int m : sonoveil::presets::modulatorsOf (fxOwned))
                {
                    if (m >= sonoveil::mod::mseg1 && m <= sonoveil::mod::mseg8) preset.modData.msegs[(size_t) (m - sonoveil::mod::mseg1)] = modData.msegs[(size_t) (m - sonoveil::mod::mseg1)];
                    if (m >= sonoveil::mod::seq1 && m <= sonoveil::mod::seq4) preset.modData.seqs[(size_t) (m - sonoveil::mod::seq1)] = modData.seqs[(size_t) (m - sonoveil::mod::seq1)];
                }
            }
        }
        for (const auto& r : modRoutes)
            if (! sonoveil::presets::kindOwnsRoute (preset.kind, r)) routes.push_back (r);
        for (const auto& r : fxOwned) routes.push_back (r);
    }
    sonoveil::mod::CompiledGraph check;
    if (! sonoveil::mod::compile (routes, check).empty()) return false;
    // the shapes and patterns too, before anything is applied (a preset from a file was checked when it was
    // read; one built in memory - Explore, a captured part - is checked here), so a load is all or nothing
    if (preset.hasModData && ! sonoveil::mod::validate (preset.modData).empty()) return false;
    if (! sonoveil::fx::validate (preset.fxData).empty()) return false;
    if (withUndo) pushUndoPoint();
    hostNotifier.soundApplied (++applySerial);
    applyValues (values);
    // the modulator data first: the routes are compiled against the real scopes and Math inputs
    if (sonoveil::presets::kindOwnsModData (preset.kind)) setModData (preset.hasModData ? preset.modData : sonoveil::mod::defaultModData());
    const auto routeNote = setLoadedRoutes (std::move (routes));
    if (preset.kind == Kind::fullSound || preset.kind == Kind::fx) setFxData (preset.fxData);
    else if (fxKind)
    {
        auto merged = fxData; // a chain / slot replaces only its own slots' patterns
        for (int s = 0; s < sonoveil::fx::numSlots; ++s)
            if (inRegion (str (sonoveil::fx::slotParamId (s, "")))) merged.slots[(size_t) s] = preset.fxData.slots[(size_t) s];
        setFxData (merged);
    }
    syncFx();
    if (preset.kind == Kind::space) currentSpaceName = preset.name;
    if (preset.kind == Kind::motion) currentMotionName = preset.name;
    if (preset.kind == Kind::fx) currentFxName = preset.name;
    if (routeNote.isNotEmpty()) loadNotes.add (routeNote);
    loadNotes.addArray (preset.warnings);
    lastLoadWarning = loadNotes.joinIntoString ("; ");
    if (preset.kind != Kind::fullSound)
    {
        publishStateModel();
        ++presetGeneration; // the sound keeps its name / tags; only a part was replaced
        return true;
    }
    adoptSoundOwn (preset);
    rememberOwnedRevision (preset); // a user preset read from the folder: the version this instance knows
    currentSound = preset;
    currentSpaceName = currentMotionName = currentFxName = {}; // a Full Sound carries its own parts
    currentSound.parameters.clear(); // metadata only
    currentSound.routes.clear();
    currentPreset = -1;
    const auto& f = sonoveil::presets::factory();
    for (size_t i = 0; i < f.size(); ++i)
        if (preset.isFactory && f[i].uuid == preset.uuid) currentPreset = (int) i;
    publishStateModel();
    ++presetGeneration;
    return true;
}

void SonoveilAudioProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    buffer.clear();           // all channels: the side-chain input shares this buffer and must not reach the output
    for (const auto meta : midi) keyboardDisplay.push (meta.data, meta.numBytes); // the keys still follow the MIDI
    midi.clear();
    numCarried = 0;           // MIDI carried from an empty block before the bypass: its Note Offs may come now, and are dropped (D-102)
    panicRequested = true;    // un-bypassed with a clean engine (no hung notes, no old tails)
}

void SonoveilAudioProcessor::panic()
{
    using sonoveil::fx::Type;
    for (int s = 0; s < sonoveil::fx::numSlots; ++s)
    {
        auto* type = apvts.getParameter (str (sonoveil::fx::slotParamId (s, "type")));
        if (type == nullptr || juce::roundToInt (type->convertFrom0to1 (type->getValue())) != (int) Type::freezeReverb) continue;
        if (auto* freeze = apvts.getParameter (str (sonoveil::fx::slotParamId (s, "p4")))) // Freeze's "freeze" (P4)
            freeze->setValueNotifyingHost (0.0f);
    }
    panicRequested = true;
}

bool SonoveilAudioProcessor::restoreSoundsOwn (sonoveil::presets::Kind kind)
{
    using sonoveil::presets::Kind;
    const ModelChange change (*this);
    if (! hasSoundsOwn() || kind == Kind::fullSound) return false;
    auto part = soundOwn; // the sound as a Space / Motion / FX preset: only that part is loaded
    part.kind = kind;
    part.name = {};       // shown as "Sound's own"
    part.isFactory = false;
    part.warnings.clear();
    auto ownValue = [this] (const std::string& id) { // the sound's own value of a parameter (its default when the file left it out)
        for (const auto& e : soundOwn.parameters)
            if (e.id == id) return (float) e.value;
        const auto* d = sonoveil::params::find (id);
        return d != nullptr ? d->defaultValue : 0.0f;
    };
    std::vector<sonoveil::mod::Route> routes;
    int skipped = 0;
    for (const auto& r : soundOwn.routes)
    {
        const int src = sonoveil::mod::sourceFromId (r.source);
        const bool soundMacro = src >= sonoveil::mod::macroSound1 && src <= sonoveil::mod::macroSound8;
        if (kind == Kind::fx)
        {
            // FX: the routes into the FX, except the sound macros' (an FX load never removes those)
            if (! soundMacro && r.destination.starts_with ("fx.")) routes.push_back (r);
            continue;
        }
        if (! sonoveil::presets::kindOwnsRoute (kind, r)) continue;
        if (kind == Kind::motion)
        {
            if (isFxOwnedModulation (r, soundOwn.routes)) continue; // the FX part's (it comes back with "Sound's own FX")
            // not onto an effect that was replaced by a different one since
            std::string typeId;
            int k = 0;
            if (slotParamOf (juce::String (r.destination), typeId, k))
            {
                const auto ti = *sonoveil::params::indexOf (typeId);
                if (! sameMeaning (juce::roundToInt (ownValue (typeId)), juce::roundToInt (rawValues[ti]->load()), k)) { ++skipped; continue; }
            }
        }
        routes.push_back (r);
    }
    part.routes = routes;
    if (! sonoveil::presets::kindOwnsModData (kind)) part.hasModData = false;
    sonoveil::presets::PartTarget target;
    target.applyModulation = true;
    target.soundsOwn = true;
    if (! loadPreset (part, true, target)) return false;
    if (kind == Kind::fx)
    {
        // the sound macros' assignments into the FX: switched on / off as the sound has them (an FX
        // preset loaded in between may have switched some off)
        auto now = modRoutes;
        bool changed = false;
        for (auto& r : now)
        {
            const int src = sonoveil::mod::sourceFromId (r.source);
            if (! (src >= sonoveil::mod::macroSound1 && src <= sonoveil::mod::macroSound8) || ! r.destination.starts_with ("fx.")) continue;
            for (const auto& o : soundOwn.routes)
                if (o.source == r.source && o.destination == r.destination && o.via == r.via && o.enabled != r.enabled) { r.enabled = o.enabled; changed = true; }
        }
        if (changed) setLoadedRoutes (std::move (now));
    }
    if (skipped > 0)
    {
        const auto note = juce::String (skipped) + " route(s) into the FX left out: that effect was replaced by a different one";
        lastLoadWarning = lastLoadWarning.isEmpty() ? note : lastLoadWarning + "; " + note;
    }
    return true;
}

juce::String SonoveilAudioProcessor::getCurrentPartName (sonoveil::presets::Kind kind) const
{
    using sonoveil::presets::Kind;
    return kind == Kind::space ? currentSpaceName : kind == Kind::motion ? currentMotionName : kind == Kind::fx ? currentFxName : currentSound.name;
}

bool SonoveilAudioProcessor::loadFactorySpace (int index)
{
    const auto& f = sonoveil::presets::factoryOf (sonoveil::presets::Kind::space);
    if (! juce::isPositiveAndBelow (index, (int) f.size())) return false;
    return loadPreset (f[(size_t) index], true);
}

bool SonoveilAudioProcessor::loadFactoryPreset (int index)
{
    const auto& f = sonoveil::presets::factory();
    if (! juce::isPositiveAndBelow (index, (int) f.size())) return false;
    return loadPreset (f[(size_t) index], false);
}

void SonoveilAudioProcessor::setCurrentSoundMetadata (const sonoveil::presets::Preset& metadata)
{
    const ModelChange change (*this);
    currentSound = metadata;
    currentSound.parameters.clear();
    currentSound.routes.clear();
    publishStateModel();
    ++presetGeneration;
}

namespace
{
// a slot's settings copied to a canonical position (Master slot `pos`), with the routes that drive it
void copySlot (int slot, int pos, std::span<const sonoveil::ParameterDescriptor> descriptors, const std::vector<std::atomic<float>*>& raw,
               const std::vector<sonoveil::mod::Route>& routes, sonoveil::presets::Preset& p)
{
    const auto from = sonoveil::fx::slotParamId (slot, ""), to = sonoveil::fx::slotParamId (sonoveil::fx::firstSlot[sonoveil::fx::busMaster] + pos - 1, "");
    for (size_t i = 0; i < descriptors.size(); ++i)
        if (const std::string id (descriptors[i].id); id.starts_with (from))
            p.parameters.push_back ({ to + id.substr (from.size()), (double) raw[i]->load() });
    for (const auto& r : routes)
        if (r.destination.starts_with (from))
        {
            auto moved = r;
            moved.destination = to + r.destination.substr (from.size());
            p.routes.push_back (moved);
        }
}

// FX kinds (D-054): a modulator's routes travel with the FX only when it drives nothing else (an LFO
// used for the FX alone); then its settings travel too. A modulator shared with the sound stays Motion's.
void keepExclusiveModulation (std::span<const sonoveil::ParameterDescriptor> descriptors, const std::vector<std::atomic<float>*>& raw,
                              const std::vector<sonoveil::mod::Route>& current, const juce::StringArray& region, sonoveil::presets::Preset& p)
{
    std::vector<sonoveil::mod::Route> kept;
    for (const auto& r : p.routes)
    {
        bool ok = true;
        for (const int m : sonoveil::presets::modulatorsOf ({ r })) ok = ok && sonoveil::presets::modulatorOnlyIn (current, m, region);
        if (ok) kept.push_back (r);
    }
    p.routes = kept;
    for (size_t i = 0; i < descriptors.size(); ++i)
        if (sonoveil::presets::isModulatorParameterOf (p.routes, juce::String (std::string (descriptors[i].id))))
            p.parameters.push_back ({ std::string (descriptors[i].id), (double) raw[i]->load() });
}
} // namespace

sonoveil::presets::Preset SonoveilAudioProcessor::captureSound (const juce::String& name, sonoveil::presets::Kind kind) const
{
    auto p = currentSound;
    p.kind = kind;
    p.name = name;
    const auto descriptors = sonoveil::params::all();
    p.parameters.clear();
    for (size_t i = 0; i < descriptors.size(); ++i) // all owned values: self-contained even if defaults change later
        if (sonoveil::presets::kindOwnsParameter (kind, str (descriptors[i].id)))
            p.parameters.push_back ({ std::string (descriptors[i].id), (double) rawValues[i]->load() });
    p.routes.clear();
    for (const auto& r : modRoutes)
        if (sonoveil::presets::kindOwnsRoute (kind, r)
            && ! (kind == sonoveil::presets::Kind::motion && isFxOwnedModulation (r, modRoutes))) // the FX's own (a template's LFO, D-061)
            p.routes.push_back (r);
    p.hasModData = sonoveil::presets::kindOwnsModData (kind);
    p.modData = modData;
    p.fxData = sonoveil::presets::kindOwnsFxData (kind) ? fxData : sonoveil::fx::FxData {};
    if (sonoveil::presets::isFxKind (kind)) keepExclusiveModulation (descriptors, rawValues, modRoutes, sonoveil::presets::fxRegion (kind, 0, 0), p);
    if (kind != sonoveil::presets::Kind::fullSound)
    {
        // a part carries no sound identity (family, macro names)
        p.familyId = p.familyName = p.variantRole = {};
        p.category = {};
        p.macroNames = {};
        p.xyNames = {};
    }
    return p;
}


sonoveil::presets::Preset SonoveilAudioProcessor::captureFxChain (int bus, const juce::String& name) const
{
    using namespace sonoveil;
    presets::Preset p;
    p.kind = presets::Kind::fxChain;
    p.name = name;
    p.uuid = juce::Uuid().toDashedString();
    const auto list = params::all();
    const int count = fx::slotsPerBus[(size_t) bus];
    int order[fx::maxSlotsPerBus] {};
    auto* orderParam = apvts.getRawParameterValue (str (fx::busParamId (bus, "order")));
    fx::decodeOrder (orderParam != nullptr ? (int) orderParam->load() : 0, count, order);
    int pos = 0;
    for (int k = 0; k < count; ++k)
    {
        const int slot = fx::firstSlot[(size_t) bus] + order[k];
        auto* type = apvts.getRawParameterValue (str (fx::slotParamId (slot, "type")));
        if (type == nullptr || type->load() < 0.5f) continue; // empty slots are not part of the chain
        ++pos;
        copySlot (slot, pos, list, rawValues, modRoutes, p);
        p.fxData.slots[(size_t) (fx::firstSlot[fx::busMaster] + pos - 1)] = fxData.slots[(size_t) slot];
    }
    // exclusivity is judged at the source place (the bus), then routes are already canonical: map the region
    keepExclusiveModulation (list, rawValues, modRoutes, presets::fxRegion (presets::Kind::fxChain, bus, 0), p);
    return p;
}

sonoveil::presets::Preset SonoveilAudioProcessor::captureFxSlot (int slot, const juce::String& name) const
{
    using namespace sonoveil;
    presets::Preset p;
    p.kind = presets::Kind::fxSlot;
    p.name = name;
    p.uuid = juce::Uuid().toDashedString();
    const auto list = params::all();
    copySlot (slot, 1, list, rawValues, modRoutes, p);
    p.fxData.slots[(size_t) fx::firstSlot[fx::busMaster]] = fxData.slots[(size_t) slot];
    keepExclusiveModulation (list, rawValues, modRoutes, presets::fxRegion (presets::Kind::fxSlot, 0, slot), p);
    return p;
}

juce::String SonoveilAudioProcessor::saveUserPart (sonoveil::presets::Preset part, const juce::String* expectedRevision)
{
    part.name = part.name.trim();
    part.uuid = juce::Uuid().toDashedString(); // same kind and name: the library keeps that preset's uuid (overwrite)
    part.author = "User";
    part.status = "user";
    part.isFactory = false;
    return userLibrary().save (part, { true, expectedRevision });
}

SonoveilAudioProcessor::SaveTarget SonoveilAudioProcessor::userSaveTarget (const juce::String& name, sonoveil::presets::Kind kind)
{
    auto& lib = userLibrary();
    lib.rescan(); // another instance may have saved or deleted since this one last looked
    SaveTarget target;
    target.name = name.trim();
    // several files of that name (a preset file copied by hand): the one this instance loaded or saved, if it is there
    const bool sound = kind == sonoveil::presets::Kind::fullSound;
    const auto* existing = lib.findByName (target.name, kind, sound ? soundOwnRevision : juce::String(), sound ? soundOwn.file.getFileName() : juce::String());
    if (existing == nullptr) return target;
    target.exists = true;
    target.name = existing->name;
    target.revision = existing->revision;
    const bool isCurrentSound = kind == sonoveil::presets::Kind::fullSound && ! currentSound.isFactory && currentSound.uuid == existing->uuid;
    // a sound that came with a project: this instance never loaded the file, which may be newer than the project
    target.fromProject = isCurrentSound && soundFromProject;
    target.changedElsewhere = isCurrentSound && ! target.fromProject && existing->revision != soundOwnRevision;
    target.needsConfirmation = ! isCurrentSound || target.changedElsewhere || target.fromProject;
    return target;
}

juce::String SonoveilAudioProcessor::saveUserPreset (const juce::String& name, sonoveil::presets::Kind kind, const juce::String* expectedRevision)
{
    const ModelChange change (*this);
    auto& lib = userLibrary();
    auto p = captureSound (name.trim(), kind);
    // The same name AND kind is the same preset (the library decides that from the folder as it is at that
    // moment); a part never takes the sound's identity. A user sound saved again under its name keeps its uuid.
    const bool ownName = kind == sonoveil::presets::Kind::fullSound && ! currentSound.isFactory && currentSound.name == p.name && currentSound.uuid.isNotEmpty();
    p.uuid = ownName ? currentSound.uuid : juce::Uuid().toDashedString();
    p.author = "User";
    p.status = "user";
    p.isFactory = false;
    sonoveil::presets::Preset saved;
    // several files with this preset (one copied by hand): the one this sound was loaded from or saved to
    const auto ownFile = ownName ? soundOwn.file.getFileName() : juce::String();
    if (auto error = lib.save (p, { true, expectedRevision, ownFile }, &saved); error.isNotEmpty()) return error;
    if (kind != sonoveil::presets::Kind::fullSound) return {}; // the current sound keeps its identity
    p.uuid = saved.uuid;
    p.revision = saved.revision;
    p.file = saved.file;
    adoptSoundOwn (p);
    rememberOwnedRevision (p);
    currentSound = p;
    currentSpaceName = currentMotionName = currentFxName = {}; // the saved sound now carries these parts as its own
    currentSound.parameters.clear();
    currentSound.routes.clear();
    currentPreset = -1;
    publishStateModel();
    ++presetGeneration;
    return {};
}

void SonoveilAudioProcessor::pushUndoPoint()
{
    juce::MemoryBlock blob;
    getStateInformation (blob);
    undoStack.push_back (std::move (blob));
    if (undoStack.size() > 64) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void SonoveilAudioProcessor::restoreForUndo (const juce::MemoryBlock& before, const juce::MemoryBlock&)
{
    undoStack.push_back (before);
    if (undoStack.size() > 64) undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void SonoveilAudioProcessor::restoreSnapshot (const juce::MemoryBlock& blob)
{
    // the host is told after `restoringOwnSnapshot` is back: a state it restores from inside a notification is a project's
    const HostNotifier::Deferral notifications (hostNotifier);
    // undo / redo: this instance's own earlier state, not a project (adoptRestoredModel)
    const juce::ScopedValueSetter<bool> own (restoringOwnSnapshot, true);
    // Undo / redo go back to another sound; OUT is the level in the mix and stays as it is now (D-089), as through
    // the load that is being undone. (A project's state restores OUT: that is the host's setStateInformation.)
    auto* out = apvts.getParameter (str (sonoveil::params::masterOutputGain));
    const float outNow = out != nullptr ? out->getValue() : 0.0f;
    setStateInformation (blob.getData(), (int) blob.getSize());
    if (out != nullptr && ! juce::approximatelyEqual (out->getValue(), outNow)) out->setValueNotifyingHost (outNow);
}

void SonoveilAudioProcessor::undo()
{
    if (undoStack.empty()) return;
    juce::MemoryBlock current;
    getStateInformation (current);
    redoStack.push_back (std::move (current));
    auto blob = std::move (undoStack.back());
    undoStack.pop_back();
    restoreSnapshot (blob);
}

void SonoveilAudioProcessor::redo()
{
    if (redoStack.empty()) return;
    juce::MemoryBlock current;
    getStateInformation (current);
    undoStack.push_back (std::move (current));
    auto blob = std::move (redoStack.back());
    redoStack.pop_back();
    restoreSnapshot (blob);
}

juce::String SonoveilAudioProcessor::setModRoutes (std::vector<sonoveil::mod::Route> routes)
{
    const ModelChange change (*this);
    const auto context = modContext();
    sonoveil::mod::CompiledGraph compiled;
    const auto error = sonoveil::mod::compile (routes, context, compiled);
    if (! error.empty()) return juce::String (error); // keep the previous graph (SPEC §9.1)
    modRoutes = std::move (routes);
    dspRoutes = modRoutes;
    ++routesVersion;
    compiledContext = context;
    modError = {};
    publishedGraph.publish (compiled);
    publishStateModel();
    return {};
}

namespace
{
// Routes from a preset / state that do not compile in the real context (scopes, Math inputs): the
// loader checked them without it, and with it some cannot run (e.g. a Poly source into a Global target,
// a cycle through a Math input). Keeping the previous sound's routes would be wrong and would lose
// these on the next save: only the routes that break the graph are switched off, they stay in the
// list. Returns how many were switched off (and the first reason).
int switchOffUnrunnable (std::vector<sonoveil::mod::Route>& routes, const sonoveil::mod::Context& context, juce::String& firstError)
{
    std::vector<sonoveil::mod::Route> kept;
    int off = 0;
    for (auto& r : routes)
    {
        kept.push_back (r);
        if (! r.enabled) continue;
        sonoveil::mod::CompiledGraph check;
        if (const auto error = sonoveil::mod::compile (kept, context, check); ! error.empty())
        {
            kept.back().enabled = false;
            ++off;
            if (firstError.isEmpty()) firstError = juce::String (error);
        }
    }
    routes = std::move (kept);
    return off;
}
} // namespace

juce::String SonoveilAudioProcessor::setLoadedRoutes (std::vector<sonoveil::mod::Route> routes)
{
    const ModelChange change (*this);
    if (setModRoutes (routes).isEmpty()) return {};
    juce::String firstError;
    const int off = switchOffUnrunnable (routes, modContext(), firstError);
    if (setModRoutes (routes).isNotEmpty()) setModRoutes ({}); // cannot happen with the offenders off; never keep the old sound's routes
    return juce::String (off) + " modulation route(s) switched off because they cannot run with the current modulator settings (" + firstError + ")";
}

juce::String SonoveilAudioProcessor::addModRoute (const juce::String& sourceId, const juce::String& paramId)
{
    namespace m = sonoveil::mod;
    const int s = m::sourceFromId (sourceId.toStdString());
    if (s < 0) return "unknown source " + sourceId;
    const ModelChange change (*this);
    auto routes = modRoutes;
    m::Route r;
    r.source = sourceId.toStdString();
    r.destination = paramId.toStdString();
    r.amount = 0.25f;
    r.bipolar = m::defaultRouteBipolar (s);
    routes.push_back (r);
    return editModRoutes (std::move (routes));
}

std::pair<float, float> SonoveilAudioProcessor::modulationRange (const juce::String& paramId) const
{
    float lo = 0.0f, hi = 0.0f;
    const auto id = paramId.toStdString();
    for (const auto& r : modRoutes)
    {
        if (! r.enabled || r.destination != id) continue;
        const float a = r.amount;
        if (r.bipolar) { lo -= std::abs (a); hi += std::abs (a); }
        else if (a >= 0.0f) hi += a;
        else lo += a;
    }
    return { lo, hi };
}

juce::String SonoveilAudioProcessor::modulationSummary (const juce::String& paramId) const
{
    juce::StringArray lines;
    const auto id = paramId.toStdString();
    for (const auto& r : modRoutes)
    {
        if (r.destination != id) continue;
        const int s = sonoveil::mod::sourceFromId (r.source);
        juce::String line = s >= 0 ? str (sonoveil::mod::sourceName (s)) : juce::String (r.source);
        line << "  " << (r.amount >= 0.0f ? "+" : "") << juce::String (r.amount * 100.0f, 1) << " %";
        if (! r.via.empty())
        {
            const int v = sonoveil::mod::sourceFromId (r.via);
            line << "  via " << (v >= 0 ? str (sonoveil::mod::sourceName (v)) : juce::String (r.via));
        }
        if (r.enabled && routeIsPoly (r)) line << "  (each note)";
        if (! r.enabled) line << "  (off)";
        lines.add (line);
    }
    return lines.joinIntoString ("\n");
}

juce::String SonoveilAudioProcessor::editModRoutes (std::vector<sonoveil::mod::Route> routes)
{
    const ModelChange change (*this);
    {
        // nothing to do (or nothing that would compile): no undo step
        sonoveil::mod::CompiledGraph check;
        if (const auto error = sonoveil::mod::compile (routes, modContext(), check); ! error.empty()) return juce::String (error);
    }
    juce::MemoryBlock before;
    getStateInformation (before);
    const auto error = setModRoutes (std::move (routes));
    if (error.isEmpty())
    {
        juce::MemoryBlock after;
        getStateInformation (after);
        if (! (before == after)) restoreForUndo (before, after);
    }
    return error;
}

void SonoveilAudioProcessor::beginModRouteDrag()
{
    routeDragBefore.reset();
    getStateInformation (routeDragBefore);
    routeDragging = true;
}

juce::String SonoveilAudioProcessor::dragModRoutes (std::vector<sonoveil::mod::Route> routes)
{
    if (! routeDragging) return editModRoutes (std::move (routes));
    const ModelChange change (*this);
    return setModRoutes (std::move (routes)); // (an error keeps the routes as they were)
}

void SonoveilAudioProcessor::endModRouteDrag()
{
    if (! routeDragging) return;
    routeDragging = false;
    juce::MemoryBlock after;
    getStateInformation (after);
    if (! (routeDragBefore == after)) restoreForUndo (routeDragBefore, after);
    routeDragBefore.reset();
}

juce::String SonoveilAudioProcessor::routeProblemFor (const juce::String& sourceId, const juce::String& paramId) const
{
    namespace m = sonoveil::mod;
    const int s = m::sourceFromId (sourceId.toStdString());
    if (s < 0) return "unknown source " + sourceId;
    const auto* d = sonoveil::params::find (paramId.toStdString());
    if (d == nullptr) return "unknown destination " + paramId;
    if (! d->modulatable) return str (d->name) + " cannot be modulated";
    int enabled = 0;
    for (const auto& r : modRoutes) enabled += r.enabled ? 1 : 0;
    if (enabled >= m::maxRoutes) return "all " + juce::String (m::maxRoutes) + " routes are in use";
    auto routes = modRoutes;
    m::Route r;
    r.source = sourceId.toStdString();
    r.destination = paramId.toStdString();
    r.amount = 0.25f;
    routes.push_back (r);
    m::CompiledGraph check;
    const auto context = modContext();
    if (const auto error = m::compile (routes, context, check); ! error.empty())
    {
        // the common cases in words
        if (routeIsPoly (r) && m::voiceSlot ((int) *sonoveil::params::indexOf (r.destination)) < 0)
            return str (m::sourceName (s)) + " is per note (Poly): it can only move per-note knobs (layer level, pan, pitch, filter, oscillator, FM, wavetable, noise), not " + str (d->name);
        if (juce::String (error).startsWith ("modulation cycle")) return "this would make a loop (" + juce::String (error) + ")";
        return juce::String (error);
    }
    return {};
}

bool SonoveilAudioProcessor::routeIsPoly (const sonoveil::mod::Route& r) const
{
    namespace m = sonoveil::mod;
    const auto poly = m::polyNodes (modContext());
    const int s = m::sourceFromId (r.source), v = r.via.empty() ? -1 : m::sourceFromId (r.via);
    return (s >= 0 && poly[(size_t) s]) || (v >= 0 && poly[(size_t) v]);
}

juce::String SonoveilAudioProcessor::routeProblem (int index) const
{
    namespace m = sonoveil::mod;
    if (index < 0 || index >= (int) modRoutes.size()) return {};
    const auto& r = modRoutes[(size_t) index];
    {
        // would it run? (the route enabled, the others as they are)
        auto routes = modRoutes;
        routes[(size_t) index].enabled = true;
        m::CompiledGraph check;
        if (const auto error = m::compile (routes, modContext(), check); ! error.empty())
        {
            const juce::String e (error);
            if (e.contains ("Poly -> Global")) return "per-note source on a global knob";
            if (e.startsWith ("modulation cycle")) return "loop";
            if (e.startsWith ("unknown")) return e;
            if (! r.enabled) return "off (" + e + ")";
            return e;
        }
    }
    if (! r.enabled) return "off";
    // runs, but the destination is silent now
    const juce::String dest (r.destination);
    if (dest.startsWith ("layer.") && dest.length() > 7)
    {
        const auto layer = dest.substring (0, 7); // "layer.a"
        if (auto* on = apvts.getRawParameterValue (layer + ".enabled"); on != nullptr && on->load() < 0.5f)
            return "Layer " + layer.substring (6).toUpperCase() + " is off";
    }
    if (dest.startsWith ("fx."))
        for (int slot = 0; slot < sonoveil::fx::numSlots; ++slot)
        {
            const auto typeId = juce::String (sonoveil::fx::slotParamId (slot, "type"));
            if (! dest.startsWith (typeId.dropLastCharacters (4))) continue;
            if (auto* t = apvts.getRawParameterValue (typeId); t != nullptr && juce::roundToInt (t->load()) == 0) return "FX slot is empty";
            break;
        }
    return {};
}

sonoveil::mod::Context SonoveilAudioProcessor::modContext() const
{
    namespace m = sonoveil::mod;
    m::Context c;
    auto value = [this] (const std::string& id) {
        const auto i = sonoveil::params::indexOf (id);
        return i ? rawValues[*i]->load() : 0.0f;
    };
    for (int s = m::lfo1; s <= m::seq4; ++s) c.polyScope[(size_t) s] = value (m::modulatorPrefix (s) + "scope") >= 0.5f;
    for (int i = 0; i < m::numMaths; ++i)
    {
        const auto p = m::modulatorPrefix (m::math1 + i);
        c.mathA[(size_t) i] = juce::roundToInt (value (p + "inA")) - 1; // choice 0 = None
        c.mathB[(size_t) i] = juce::roundToInt (value (p + "inB")) - 1;
    }
    const double rate = preparedRate.load();
    c.controlRate = (rate > 0.0 ? rate : 48000.0) / sonoveil::dsp::Engine::controlInterval;
    return c;
}

// The routes the DSP runs (dspRoutes: also those of a host state whose model the message thread has not
// taken over yet), compiled again when the scopes, the Math inputs or the control rate changed.
std::optional<juce::String> SonoveilAudioProcessor::recompileIfContextChanged (bool keepContextOnError)
{
    const auto c = modContext();
    if (c.polyScope == compiledContext.polyScope && c.mathA == compiledContext.mathA && c.mathB == compiledContext.mathB
        && juce::approximatelyEqual (c.controlRate, compiledContext.controlRate))
        return std::nullopt;
    auto compiled = std::make_unique<sonoveil::mod::CompiledGraph>();
    const auto error = sonoveil::mod::compile (dspRoutes, c, *compiled);
    if (! error.empty())
    {
        if (! keepContextOnError) compiledContext = c; // do not retry every tick; a later change retries
        return "Modulation not updated: " + juce::String (error);
    }
    compiledContext = c;
    publishedGraph.publish (*compiled);
    return juce::String();
}

void SonoveilAudioProcessor::setModData (const sonoveil::mod::ModData& data)
{
    const ModelChange change (*this);
    if (! sonoveil::mod::validate (data).empty()) return;
    modData = data;
    publishedModData.publish (modData);
    publishStateModel();
}

void SonoveilAudioProcessor::setFxData (const sonoveil::fx::FxData& data)
{
    const ModelChange change (*this);
    if (! sonoveil::fx::validate (data).empty()) return;
    fxData = data;
    publishedFxData.publish (fxData);
    publishStateModel();
}

void SonoveilAudioProcessor::timerCallback()
{
    const std::lock_guard running (callbackLock);
    const ModelChange change (*this); // (takes over a waiting host state; normally the async update has done it)
    syncFxLocked (false);
    if (const auto error = recompileIfContextChanged (false)) modError = *error;
    // (what goes to the host goes when `change` ends: applyLock is released, callbackLock is still held -
    // see "host state" below for why, and for a host that runs the message loop in there)
}

void SonoveilAudioProcessor::handleAsyncUpdate()
{
    const std::lock_guard running (callbackLock);
    if (testHookInAsyncUpdate) testHookInAsyncUpdate();
    commitPendingState();
}

void SonoveilAudioProcessor::stepPreset (int delta)
{
    const int n = (int) sonoveil::presets::factory().size();
    if (n == 0) return;
    // from a user or edited sound (no factory index): > goes to the first factory sound, < to the last
    const int target = currentPreset < 0 ? (delta > 0 ? 0 : n - 1) : ((currentPreset + delta) % n + n) % n;
    pushUndoPoint(); // the header's < > replace the sound: one Undo brings an edited, unsaved sound back
    loadFactoryPreset (target);
}

double SonoveilAudioProcessor::getTailLengthSeconds() const
{
    // Longest layer release plus the FX tails (SPEC §14: report FX tails to the host). Reverbs: decay
    // + pre-delay; delays: time until the repeats fall 60 dB. Conservative: the tails are summed.
    // (a host may ask from the audio thread: indices resolved in the constructor, no strings here)
    auto value = [this] (int index) { return index >= 0 ? rawValues[(size_t) index]->load (std::memory_order_relaxed) : 0.0f; };
    float tail = 0.0f;
    for (size_t l = 0; l < 4; ++l)
        if (value (tailIndex.layerEnabled[l]) >= 0.5f) tail = std::max (tail, value (tailIndex.layerRelease[l]));
    using sonoveil::fx::Type;
    for (int s = 0; s < sonoveil::fx::numSlots; ++s)
    {
        const auto t = (Type) juce::jlimit (0, sonoveil::fx::numTypes - 1, juce::roundToInt (value (tailIndex.slotType[(size_t) s])));
        if (! sonoveil::fx::info (t).hasTail) continue;
        auto p = [&] (int k) { return sonoveil::fx::physical (t, k, value (tailIndex.slotParam[(size_t) s][(size_t) k])); };
        if (t == Type::freezeReverb)
            tail += p (1);                          // while frozen it holds until released (not a tail)
        else if (t == Type::reverseReverb)
            tail += p (1) + p (2) * 0.002f;         // the reversed windows replay up to 2 x Length later
        else if (t == Type::shimmer)
            tail += 2.0f * p (1) + p (2) * 0.001f;  // the pitched feedback keeps the tail going longer
        else if (tailIndex.isReverb[(size_t) t])
            tail += p (1) + p (2) * 0.001f;
        else if (t == Type::resonator)
            tail += p (2);                          // Decay = T60 of the resonators
        else if (t == Type::flanger)
        {
            const float fb = juce::jlimit (0.0f, 0.95f, std::abs (p (3)) * 0.01f);
            tail += (fb > 0.001f ? std::log (0.001f) / std::log (fb) : 1.0f) * 0.04f; // repeats x the longest sweep delay (40 ms)
        }
        else if (t == Type::combFilter)
        {
            const float fb = juce::jlimit (0.0f, 0.95f, std::abs (p (1)) * 0.01f);
            tail += (fb > 0.001f ? std::log (0.001f) / std::log (fb) : 1.0f) / juce::jmax (20.0f, p (0));
        }
        else if (t == Type::multiTapDelay)
        {
            const float fb = juce::jlimit (0.0f, 0.9f, p (6) * 0.01f);
            const float repeats = fb > 0.001f ? std::log (0.001f) / std::log (fb) : 1.0f;
            tail += std::max (p (0), p (3)) * 0.001f * (repeats + 1.0f);
        }
        else
        {
            const float fb = juce::jlimit (0.0f, 0.95f, p (3) * 0.01f);
            const float repeats = fb > 0.001f ? std::log (0.001f) / std::log (fb) : 1.0f;
            const float sync = p (2);
            const float seconds = sync >= 1.0f ? (float) (sonoveil::fx::syncBeats ((int) sync) * 60.0 / 60.0) // >= 60 bpm assumed
                                               : std::max (p (0), p (1)) * 0.001f;
            tail += seconds * (repeats + 1.0f) * (t == Type::reverseDelay ? 2.0f : 1.0f); // reversed windows replay up to 2 x Time later
        }
    }
    return (double) std::min (tail, 240.0f);
}

bool SonoveilAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()) return false;
    for (const auto& in : layouts.inputBuses)
        if (! in.isDisabled() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

float SonoveilAudioProcessor::outputGainTarget() const noexcept
{
    // OUT at its minimum is silence (-inf dB). The Preset Level is a plain gain: 0 dB is exactly 1, so the product
    // is then exactly the OUT gain (a sound without the value plays as it did before the parameter existed).
    return juce::Decibels::decibelsToGain (outputGainDb->load (std::memory_order_relaxed), outputMinDb)
         * juce::Decibels::decibelsToGain (presetLevelDb->load (std::memory_order_relaxed), -100.0f);
}

void SonoveilAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto* d = sonoveil::params::find (sonoveil::params::masterOutputGain);
    outputGain.reset (sampleRate, (double) d->smoothingMs * 0.001);
    outputGain.setCurrentAndTargetValue (outputGainTarget());
    outputRampSteps = juce::jmax (1, (int) std::floor ((double) d->smoothingMs * 0.001 * sampleRate));
    outputSilenceRamp = {};
    loadMeasurer.reset (sampleRate, samplesPerBlock);
    engineBlock = juce::jlimit (64, 1024, samplesPerBlock); // <= 1024: the envelope followers' fixed look-back (D-043)
    // what this function tells the host (parameter values it moves) goes out when it has done all of its work
    const HostNotifier::Deferral notifications (hostNotifier);
    {
        // audio is not running here; a state restore or the timer on another thread waits for the lock
        const ApplyScope scope (*this);
        preparedRate = sampleRate;
        engine.prepare (sampleRate, engineBlock);
        const auto values = currentValues();
        engine.buildFx (values); // (no latency to report: D-076)
        // The routes' smoothing times depend on the sample rate: compiled again here, on whatever thread
        // the host prepares (an offline render may start before the message thread runs again). The
        // error text belongs to the message thread: there it is set now, elsewhere the timer tries again.
        if (calledFromHostStateThread()) recompileIfContextChanged (true);
        else if (const auto error = recompileIfContextChanged (false)) modError = *error;
    }
    numCarried = 0;
    spaceMeter.prepare (sampleRate);
    renderL.assign ((size_t) engineBlock, 0.0f);
    sideL.assign ((size_t) engineBlock, 0.0f); // one chunk of the external sidechain (processBlock)
    sideR.assign (sideL.size(), 0.0f);
    renderR.assign ((size_t) engineBlock, 0.0f);
    lastUiPitchBend = lastUiModWheel = 2.0f; // (out of range) the engine was reset: the on-screen wheels are sent again
    outputMeter.peakL.store (0.0f);
    outputMeter.peakR.store (0.0f);
}

void SonoveilAudioProcessor::LostEvents::add (const sonoveil::dsp::MidiEvent& e) noexcept
{
    using Type = sonoveil::dsp::MidiEvent::Type;
    if (! any) sampleOffset = e.sampleOffset;
    any = true;
    switch (e.type)
    {
        case Type::sustain: sustain = e.value; break;
        case Type::pitchBend: pitchBend = e.value; break;
        case Type::modWheel: modWheel = e.value; break;
        case Type::aftertouch: aftertouch = e.value; break;
        case Type::allSoundOff: soundOff = true; break;
        case Type::noteOn: case Type::noteOff: case Type::allNotesOff: break; // covered by the release of every note
    }
}

int SonoveilAudioProcessor::LostEvents::write (sonoveil::dsp::MidiEvent* to) const noexcept
{
    using Type = sonoveil::dsp::MidiEvent::Type;
    if (! any) return 0;
    int n = 0;
    to[n++] = { sampleOffset, soundOff ? Type::allSoundOff : Type::allNotesOff, 0, 0.0f };
    if (sustain >= 0.0f) to[n++] = { sampleOffset, Type::sustain, 0, sustain };
    if (pitchBend >= -1.0f) to[n++] = { sampleOffset, Type::pitchBend, 0, pitchBend };
    if (modWheel >= 0.0f) to[n++] = { sampleOffset, Type::modWheel, 0, modWheel };
    if (aftertouch >= 0.0f) to[n++] = { sampleOffset, Type::aftertouch, 0, aftertouch };
    return n;
}

void SonoveilAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    juce::AudioProcessLoadMeasurer::ScopedTimer timer (loadMeasurer, buffer.getNumSamples());
    const int numSamples = buffer.getNumSamples();
    auto out = getBusBuffer (buffer, false, 0);
    if (renderL.empty()) { out.clear(); return; } // not prepared
    if (panicRequested.exchange (false))
    {
        // before this block's MIDI is taken: what an empty block carried from before the reset / Panic / bypass is dropped,
        // what arrives from here on (this block, empty or not) is kept (D-102)
        numCarried = 0;
        engine.reset(); // voices, FX tails and frozen reverbs
        panicsDone.fetch_add (1);
        keyPressure.fill (0);
        lastUiPitchBend = lastUiModWheel = 2.0f; // the reset zeroed the engine's wheels: send the on-screen ones again
    }

    // ---- parameters -> engine (one snapshot per block; base values only, SPEC §9.1)
    for (size_t i = 0; i < rawValues.size(); ++i) paramValues[i] = rawValues[i]->load (std::memory_order_relaxed);
    if (snapParameters.exchange (false)) engine.snapBaseValues();
    engine.setBaseValues (paramValues);
    if (publishedGraph.take (*audioGraph)) engine.setGraph (*audioGraph);
    if (publishedModData.take (*audioModData)) engine.setModData (*audioModData);
    if (publishedFxData.take (*audioFxData)) engine.setFxData (*audioFxData);
    double bpm = 120.0, ppq = 0.0;
    bool isPlaying = false;
    int sigNum = 4, sigDen = 4;
    {
        if (auto* head = getPlayHead())
            if (const auto pos = head->getPosition())
            {
                if (const auto b = pos->getBpm()) bpm = *b;
                if (const auto q = pos->getPpqPosition()) ppq = *q;
                isPlaying = pos->getIsPlaying();
                if (const auto sig = pos->getTimeSignature()) { sigNum = sig->numerator; sigDen = sig->denominator; }
            }
        engine.setTransport (bpm, ppq, isPlaying, sigNum, sigDen);
    }

    // ---- MIDI -> engine events (sample offsets preserved, SPEC §4)
    int numEvents = numCarried; // events of an empty (0-sample) block before this one, kept at the front
    numCarried = 0;
    LostEvents lost;
    auto push = [&] (sonoveil::dsp::MidiEvent e)
    {
        if (numEvents >= maxEvents && numSamples == 0)
        {
            // Empty blocks filled the queue. All of it is one moment, so it can be replaced by what it amounts to, and what
            // arrives from here on (this block or the next) finds room again.
            LostEvents all;
            for (int i = 0; i < numEvents; ++i) all.add (events[(size_t) i]);
            numEvents = all.write (events.data());
        }
        if (numEvents < maxEvents) events[(size_t) numEvents++] = e;
        else lost.add (e);
    };
    using EType = sonoveil::dsp::MidiEvent::Type;
    // On-screen keyboard and wheels (Standalone): lock-free, applied at the block start.
    {
        const auto scope = uiNotes.read (uiNotes.getNumReady());
        auto take = [&] (int start, int count) {
            for (int i = 0; i < count; ++i)
            {
                const auto& n = uiNoteBuffer[(size_t) (start + i)];
                push ({ 0, n.isOn ? EType::noteOn : EType::noteOff, n.note, n.isOn ? n.velocity : 0.0f });
            }
        };
        take (scope.startIndex1, scope.blockSize1);
        take (scope.startIndex2, scope.blockSize2);
    }
    // the queue overflowed (audio stalled while keys were played): note-offs may be missing, so release everything
    if (uiNotesOverflowed.exchange (false)) push ({ 0, EType::allNotesOff, 0, 0.0f });
    if (const float b = uiPitchBend.load(); ! juce::exactlyEqual (b, lastUiPitchBend)) { lastUiPitchBend = b; push ({ 0, EType::pitchBend, 0, b }); }
    if (const float w = uiModWheel.load(); ! juce::exactlyEqual (w, lastUiModWheel)) { lastUiModWheel = w; push ({ 0, EType::modWheel, 0, w }); }
    // The on-screen keyboard shows the notes received as MIDI (display only: a lock-free queue to the editor)
    for (const auto meta : midi) keyboardDisplay.push (meta.data, meta.numBytes);
    for (const auto meta : midi)
    {
        // Only channel messages (2 or 3 bytes) are used. A juce::MidiMessage of more than 8 bytes allocates
        // its own copy (SysEx dumps can be long): such a message is skipped without being copied.
        if (meta.numBytes < 2 || meta.numBytes > 3 || meta.data[0] >= 0xf0) continue;
        const auto m = meta.getMessage();
        const int t = juce::jlimit (0, juce::jmax (0, numSamples - 1), meta.samplePosition);
        if (m.isNoteOn()) push ({ t, EType::noteOn, m.getNoteNumber(), m.getFloatVelocity() });
        else if (m.isNoteOff())
        {
            push ({ t, EType::noteOff, m.getNoteNumber(), 0.0f });
            if (usesKeyPressure && keyPressure[(size_t) juce::jlimit (0, 127, m.getNoteNumber())] != 0)
            {
                keyPressure[(size_t) juce::jlimit (0, 127, m.getNoteNumber())] = 0; // a released key no longer presses
                push ({ t, EType::aftertouch, 0, (float) *std::max_element (keyPressure.begin(), keyPressure.end()) / 127.0f });
            }
        }
        else if (m.isSustainPedalOn()) push ({ t, EType::sustain, 0, 1.0f });
        else if (m.isSustainPedalOff()) push ({ t, EType::sustain, 0, 0.0f });
        else if (m.isPitchWheel())
        {
            const float bend = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
            push ({ t, EType::pitchBend, 0, bend });
            midiPitchBend.store (bend, std::memory_order_relaxed); // the on-screen wheel's display
            midiPitchBendDirty.store (true, std::memory_order_relaxed);
        }
        else if (m.isAllNotesOff()) push ({ t, EType::allNotesOff, 0, 0.0f });
        else if (m.isControllerOfType (1))
        {
            const float wheel = (float) m.getControllerValue() / 127.0f;
            push ({ t, EType::modWheel, 0, wheel });
            midiModWheel.store (wheel, std::memory_order_relaxed);
            midiModWheelDirty.store (true, std::memory_order_relaxed);
        }
        else if (m.isChannelPressure()) push ({ t, EType::aftertouch, 0, (float) m.getChannelPressureValue() / 127.0f });
        else if (m.isAftertouch())
        {
            // polyphonic aftertouch: the Aftertouch source follows the hardest-pressed key
            // (one value for all notes; a per-note source is not implemented)
            keyPressure[(size_t) juce::jlimit (0, 127, m.getNoteNumber())] = (std::uint8_t) m.getAfterTouchValue();
            usesKeyPressure = true;
            push ({ t, EType::aftertouch, 0, (float) *std::max_element (keyPressure.begin(), keyPressure.end()) / 127.0f });
        }
        else if (m.isAllSoundOff()) push ({ t, EType::allSoundOff, 0, 0.0f });
    }

    numEvents += lost.write (events.data() + numEvents); // (at or after the last queued event: both are in time order)

    // ---- render (in chunks if the host block exceeds the prepared size)
    // optional external sidechain (SPEC §2) for the envelope followers and the FX: the input bus shares channels with the
    // output, so each chunk of it is copied just before that chunk of the output is written (any host block size)
    const float* sideInL = nullptr;
    const float* sideInR = nullptr;
    if (getBusCount (true) > 0 && getBus (true, 0) != nullptr && getBus (true, 0)->isEnabled())
    {
        const auto sc = getBusBuffer (buffer, true, 0);
        if (sc.getNumChannels() > 0)
        {
            sideInL = sc.getReadPointer (0);
            sideInR = sc.getReadPointer (juce::jmin (1, sc.getNumChannels() - 1));
        }
    }
    const bool hasSidechain = sideInL != nullptr;
    const int channels0 = out.getNumChannels();
    for (int ch = hasSidechain ? 2 : 0; ch < channels0; ++ch) // every chunk writes channels 0 and 1; clear the rest (or all, without a sidechain to keep)
        out.clear (ch, 0, numSamples);
    if (numSamples == 0) { numCarried = numEvents; return; } // nothing to render: the events wait for the next block
    int eventIndex = 0;
    for (int start = 0; start < numSamples; start += engineBlock)
    {
        const int len = juce::jmin (engineBlock, numSamples - start);
        int n = 0;
        while (eventIndex < numEvents && events[(size_t) eventIndex].sampleOffset < start + len)
        {
            auto e = events[(size_t) eventIndex++];
            e.sampleOffset -= start;
            chunkEvents[(size_t) n++] = e;
        }
        // a host block longer than the engine block runs in chunks: each chunk starts at its own song position
        if (start > 0) engine.setTransport (bpm, ppq + (double) start / getSampleRate() * bpm / 60.0, isPlaying, sigNum, sigDen);
        if (hasSidechain)
        {
            juce::FloatVectorOperations::copy (sideL.data(), sideInL + start, len);
            juce::FloatVectorOperations::copy (sideR.data(), sideInR + start, len);
            for (int i = 0; i < len; ++i) // a broken plug-in upstream must not poison the envelope followers
            {
                if (! std::isfinite (sideL[(size_t) i])) sideL[(size_t) i] = 0.0f;
                if (! std::isfinite (sideR[(size_t) i])) sideR[(size_t) i] = 0.0f;
            }
        }
        engine.setSidechain (hasSidechain ? sideL.data() : nullptr, hasSidechain ? sideR.data() : nullptr);
        engine.process (renderL.data(), renderR.data(), len, std::span<const sonoveil::dsp::MidiEvent> (chunkEvents.data(), (size_t) n));
        engine.setSidechain (nullptr, nullptr);
        if (channels0 > 0) juce::FloatVectorOperations::copy (out.getWritePointer (0, start), renderL.data(), len);
        if (channels0 > 1) juce::FloatVectorOperations::copy (out.getWritePointer (1, start), renderR.data(), len);
    }
    activeVoices.store (engine.activeVoiceCount(), std::memory_order_relaxed);
    for (int s = 0; s < sonoveil::mod::numSources; ++s) sourceMeters[(size_t) s].store (engine.getSourceValue (s), std::memory_order_relaxed);
    engine.publishModMeters (effectiveMeters.get(), meterVoiceNote); // the rings' live values (reads only, D-090)
    meterBlocks.fetch_add (1, std::memory_order_relaxed);

    // Output gain (smoothed) and safety stage. Real code path, exercised by tests.
    // Order (D-088): engine (layers -> every FX bus, a Master Limiter included -> Space Designer) -> Preset Level x OUT (one
    // smoothed gain) -> non-finite guard and hard ceiling -> meters -> MONO listening. The Preset Level therefore
    // scales the finished sound: it changes neither the balance of the layers nor what any effect receives, and
    // the meter and LIMIT show what the host gets.
    const float gainTarget = outputGainTarget();
    float peak[2] = { 0.0f, 0.0f };
    const int channels = juce::jmin (2, out.getNumChannels());
    auto& ramp = outputSilenceRamp;
    if (ramp.active || ((gainTarget == 0.0f) != (outputGain.getCurrentValue() == 0.0f)))
    {
        // To or from silence: a linear ramp (see SilenceRamp). A new target during the ramp restarts it from the
        // value reached, as the smoother does. When it ends, the smoother takes over at the value reached.
        if (! ramp.active || ! juce::exactlyEqual (gainTarget, ramp.target))
        {
            if (! ramp.active) ramp.value = outputGain.getCurrentValue();
            ramp.active = true;
            ramp.target = gainTarget;
            ramp.stepsLeft = outputRampSteps;
            ramp.step = (ramp.target - ramp.value) / (float) ramp.stepsLeft;
        }
        for (int i = 0; i < numSamples; ++i)
        {
            if (ramp.stepsLeft > 0)
            {
                ramp.value += ramp.step;
                if (--ramp.stepsLeft == 0) ramp.value = ramp.target;
            }
            for (int ch = 0; ch < channels; ++ch) out.getWritePointer (ch)[i] *= ramp.value;
        }
        if (ramp.stepsLeft == 0)
        {
            ramp.active = false;
            outputGain.setCurrentAndTargetValue (ramp.target);
        }
    }
    else if (outputGain.setTargetValue (gainTarget); outputGain.isSmoothing())
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = outputGain.getNextValue();
            for (int ch = 0; ch < channels; ++ch) out.getWritePointer (ch)[i] *= g;
        }
    }
    else
    {
        out.applyGain (outputGain.getTargetValue());
    }
    for (int ch = 0; ch < channels; ++ch)
    {
        auto* x = out.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
        {
            if (! std::isfinite (x[i])) x[i] = 0.0f; // never pass NaN / Inf to the host
            x[i] = juce::jlimit (-4.0f, 4.0f, x[i]); // hard ceiling (+12 dBFS); limiter arrives with FX
            peak[ch] = juce::jmax (peak[ch], std::abs (x[i]));
        }
    }
    // Meter: keep the max until the UI reads and resets it.
    auto raise = [] (std::atomic<float>& a, float v) {
        float cur = a.load (std::memory_order_relaxed);
        while (v > cur && ! a.compare_exchange_weak (cur, v, std::memory_order_relaxed)) {}
    };
    raise (outputMeter.peakL, peak[0]);
    raise (outputMeter.peakR, channels > 1 ? peak[1] : peak[0]);
    // SPACE page meters (correlation, vectorscope) see what the host receives
    if (channels > 1)
    {
        spaceMeter.process (out.getReadPointer (0), out.getReadPointer (1), numSamples);
        // mono listening (monitoring aid, not a parameter, not saved): after the meters
        if (monitorMono.load (std::memory_order_relaxed))
        {
            auto* l = out.getWritePointer (0);
            auto* r = out.getWritePointer (1);
            for (int i = 0; i < numSamples; ++i) l[i] = r[i] = 0.5f * (l[i] + r[i]);
        }
    }
}

void SonoveilAudioProcessor::pushUiNote (int note, float velocity, bool isOn)
{
    // Message thread only (single producer). Drops the event when the queue is full.
    const auto scope = uiNotes.write (1);
    if (scope.blockSize1 > 0) uiNoteBuffer[(size_t) scope.startIndex1] = { note, velocity, isOn };
    else if (scope.blockSize2 > 0) uiNoteBuffer[(size_t) scope.startIndex2] = { note, velocity, isOn };
    else uiNotesOverflowed = true;
}

// ---------------------------------------------------------------------------------------------- host state
// Hosts normally save and restore on the message thread, but the plug-in formats do not promise it (VST3:
// from the processing thread when rendering offline; an Audio Unit host from a thread of its own;
// pluginval does). The model these calls read and write belongs to the message thread, and the message
// thread may be stopped while the host renders. So:
//
//   One sound at a time (applyLock). A state restore, a preset load, an edit of the routes / shapes /
//   patterns, the FX request, and prepareToPlay each run under the lock from the first value to the
//   last: two of them never interleave, and the last one to take the lock is the sound in the DSP and in
//   what getStateInformation answers.
//
//   set, on any thread: decodes and validates first (a state that fails touches nothing - not the sound,
//   not a valid state that still waits for the message thread; only its message is left for the editor).
//   A valid state goes to the DSP at once: parameters, shapes, patterns, the compiled routes, the FX
//   units (taken by silent slots at the next block without fades). The snapshot for
//   getStateInformation / getProgramName is replaced in the same step. On the message thread the model
//   (what the editor shows, undo) follows immediately; from a host thread it waits in pendingState.
//
//   The message thread takes a waiting model over before it changes anything itself (ModelChange), and
//   only if no other sound was applied since (the serial): it copies the model, it does not publish
//   anything to the DSP again.
//
//   get, on any thread: the latest valid model with the parameters as they are at that moment (a state
//   that waits is answered from its decoded model, not from the bytes the host sent: automation since,
//   values moved into range and routes switched off are in the answer).
//
// What the lock does not do: the audio thread never takes it. Parameters set one by one (automation, a
// knob) are not part of a transaction.
//
// The host is never called with the lock held (docs/PRE_RELEASE_HOST_NOTIFICATION_REVIEW.md). On the
// message thread the VST3 wrapper calls the host synchronously for a changed parameter (performEdit) and
// for any audioProcessorChanged (restartComponent); a host may in there wait for another of its threads
// that is in get / setStateInformation or prepareToPlay, or call back on the same thread. So the lock is
// taken only through ApplyScope: inside it the parameters still notify the plug-in's own listeners
// (APVTS, the editor), but what would go to the host is collected by `hostNotifier` and delivered when
// the thread has released its outermost hold of the lock - same thread, same order, before the call that
// applied the sound returns (no message loop is needed). What the host reads or restores from inside a
// notification is therefore one whole sound. A value collected for a sound that another one has replaced
// since is passed as the parameter is now (HostNotifier.h).
//
// Latency (L-1, solved by design - docs/JUCE_LATENCY_THREAD_SAFETY.md, D-076): JUCE 9.0.6 keeps the latency
// in a plain int that the wrapper and the host read from any thread, so any write of it after construction
// could race with those reads. SONOVEIL has no processing latency and never calls setLatencySamples: the
// value stays JUCE's initial 0, nothing writes it, and there is nothing to race with. An effect with a
// latency must not be added while JUCE leaves that int unprotected (Tests/ZeroLatencyTests.cpp guards it).
//
// Destruction: after every call into the processor has returned (the host's part); a timer or async
// callback that is running is waited for (callbackLock), to the end of what it tells the host - the
// wrapper's listeners are used there, so the processor must not go before. That lock is recursive: a host
// that runs the message loop inside a notification lets the timer or the async update run again on the
// same thread, which is safe because the outer callback has finished its own work and holds no applyLock
// when the host is told. What remains the host's part: not to wait, inside a notification, for a thread
// that is destroying this plug-in.
bool SonoveilAudioProcessor::calledFromHostStateThread() const
{
    // no MessageManager (never the case in a plug-in): whoever drives the processor owns the model
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    return mm != nullptr && ! mm->isThisTheMessageThread();
}

const juce::String SonoveilAudioProcessor::getProgramName (int)
{
    const auto model = stateModelNow();
    return model != nullptr ? model->sound.name : juce::String();
}

void SonoveilAudioProcessor::publishStateModel()
{
    auto model = std::make_shared<StateModel>();
    model->sound = currentSound;      // names, tags, family only: the shapes and patterns have their own elements
    model->sound.hasModData = false;
    model->sound.fxData = {};
    model->spaceName = currentSpaceName;
    model->motionName = currentMotionName;
    model->fxName = currentFxName;
    model->routes = modRoutes;
    model->modData = modData;
    model->fxData = fxData;
    const std::lock_guard lock (stateLock);
    stateModel = std::move (model);
}

std::shared_ptr<const SonoveilAudioProcessor::StateModel> SonoveilAudioProcessor::stateModelNow() const
{
    const std::lock_guard lock (stateLock);
    return stateModel;
}

juce::MemoryBlock SonoveilAudioProcessor::encodeState (const StateModel& model) const
{
    std::vector<sonoveil::state::Entry> entries;
    const auto descriptors = sonoveil::params::all();
    entries.reserve (descriptors.size());
    for (std::size_t i = 0; i < descriptors.size(); ++i)
        entries.push_back ({ std::string (descriptors[i].id), (double) rawValues[i]->load() });
    const sonoveil::stateio::Meta meta { model.sound.name, model.sound.uuid, model.spaceName, model.routes, sonoveil::presets::toJson (model.sound), model.modData,
                                         model.motionName, model.fxName, model.fxData };
    return sonoveil::stateio::encode (entries, meta);
}

void SonoveilAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // under the lock: the parameters and the model are those of one application, never a mix of two
    const ApplyScope scope (*this);
    if (! calledFromHostStateThread())
    {
        commitPendingState();
        publishStateModel(); // from the model as it is now (every change publishes; this makes the answer independent of that)
    }
    destData = encodeState (*stateModelNow());
}

void SonoveilAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    // what the host is told (values, latency) goes out when everything below is done, on this thread
    const HostNotifier::Deferral notifications (hostNotifier);
    sonoveil::stateio::Meta meta;
    const auto result = sonoveil::stateio::read (data, sizeInBytes, &meta);
    const bool hostThread = calledFromHostStateThread();
    if (! result.ok)
    {
        // Nothing is touched (SPEC §12: atomic application): the sound, the model and a valid state that
        // still waits for the message thread stay; only the message is left for the editor.
        const ApplyScope scope (*this);
        if (! hostThread) commitPendingState();
        {
            const std::lock_guard state (stateLock);
            pendingRejection = { true, applySerial, "State not loaded: " + juce::String (result.error) };
        }
        if (hostThread) triggerAsyncUpdate();
        else commitPendingState();
        return;
    }
    auto restored = prepareRestoredState (result, std::move (meta)); // outside the lock: no member is read
    {
        const ApplyScope scope (*this);
        applyRestoredToDsp (restored);
        if (! hostThread)
        {
            {
                const std::lock_guard state (stateLock);
                pendingState = {}; // a state still waiting from a host thread is superseded by this one
            }
            adoptRestoredModel (restored);
            return;
        }
        const std::lock_guard state (stateLock);
        pendingState = { applySerial, std::make_shared<const RestoredState> (std::move (restored)) };
    }
    triggerAsyncUpdate();
}

// The decoded state as the model it stands for: the routes, the shapes, the patterns and the sound's
// metadata (tags, family, names). Uses nothing of the processor.
SonoveilAudioProcessor::RestoredState SonoveilAudioProcessor::prepareRestoredState (const sonoveil::state::Result& result, sonoveil::stateio::Meta meta)
{
    RestoredState r;
    r.values = result.values;
    r.warnings = result.warnings;
    auto& sound = r.model.sound;
    // Read into a preset of its own: what is unreadable never reaches the current sound
    sonoveil::presets::Preset metadata;
    if (meta.soundJson.isNotEmpty()) r.metadataError = sonoveil::presets::parse (meta.soundJson, metadata, true);
    sound = r.metadataError.isEmpty() ? metadata : sonoveil::presets::Preset {};
    const auto& f = sonoveil::presets::factory();
    // an old state without the sound's metadata: tags, family and names from the factory sound of that name
    if (meta.soundJson.isEmpty() && meta.presetName.isNotEmpty())
        for (const auto& p : f)
            if (p.name == meta.presetName && (meta.presetUuid.isEmpty() || meta.presetUuid == p.uuid))
            {
                sound = p;
                if (meta.presetUuid.isEmpty()) meta.presetUuid = p.uuid;
            }
    if (meta.presetName.isNotEmpty()) sound.name = meta.presetName;
    else
    {
        // no name in the state: "Init" only when it really is the initial sound
        bool initial = meta.routes.empty();
        const auto descriptors = sonoveil::params::all();
        for (size_t i = 0; i < descriptors.size() && initial; ++i)
            initial = std::abs (result.values[i] - descriptors[i].defaultValue) <= 1.0e-4f * juce::jmax (1.0f, std::abs (descriptors[i].maxValue - descriptors[i].minValue));
        sound.name = initial ? "Init" : "Untitled";
    }
    sound.uuid = meta.presetUuid;
    sound.parameters.clear();
    sound.routes.clear();
    sound.isFactory = false;
    for (const auto& p : f)
        if (meta.presetUuid.isNotEmpty() && p.uuid == meta.presetUuid) sound.isFactory = true;
    sound.hasModData = false; // the shapes and patterns have their own place in the model
    sound.modData = sonoveil::mod::defaultModData();
    sound.fxData = {};
    r.model.spaceName = meta.spaceName;
    r.model.motionName = meta.motionName;
    r.model.fxName = meta.fxName;
    r.model.routes = std::move (meta.routes);
    r.model.modData = meta.modData;
    r.model.fxData = meta.fxData;
    return r;
}

// One whole state into the DSP, in a fixed order, and into the snapshot getStateInformation answers from.
void SonoveilAudioProcessor::applyRestoredToDsp (RestoredState& restored)
{
    hostNotifier.soundApplied (++applySerial);
    applyValues (restored.values);
    publishedModData.publish (restored.model.modData); // decode validated the shapes and the patterns
    publishedFxData.publish (restored.model.fxData);
    {
        restored.context = modContext(); // from the parameters just applied: the real scopes and Math inputs
        auto& routes = restored.model.routes;
        auto graph = std::make_unique<sonoveil::mod::CompiledGraph>();
        if (! sonoveil::mod::compile (routes, restored.context, *graph).empty())
        {
            juce::String firstError;
            const int off = switchOffUnrunnable (routes, restored.context, firstError);
            if (! sonoveil::mod::compile (routes, restored.context, *graph).empty())
            {
                routes.clear(); // cannot happen with the offenders off; never keep the old sound's routes
                *graph = {};
            }
            restored.routeNote = juce::String (off) + " modulation route(s) switched off because they cannot run with the current modulator settings (" + firstError + ")";
        }
        publishedGraph.publish (*graph);
        dspRoutes = routes;
        compiledContext = restored.context;
    }
    syncFxLocked (true);
    const std::lock_guard state (stateLock);
    stateModel = std::make_shared<const StateModel> (restored.model);
}

// The model of a state that is already in the DSP: copied, nothing is published again.
void SonoveilAudioProcessor::adoptRestoredModel (const RestoredState& restored)
{
    const auto& m = restored.model;
    modData = m.modData;
    fxData = m.fxData;
    modRoutes = m.routes;
    ++routesVersion;
    modError = {};
    currentSound = m.sound;
    currentSpaceName = m.spaceName;
    currentMotionName = m.motionName;
    currentFxName = m.fxName;
    currentPreset = -1;
    adoptSoundOwn ({});
    const auto& f = sonoveil::presets::factory();
    for (size_t i = 0; i < f.size(); ++i)
        if (m.sound.uuid.isNotEmpty() && f[i].uuid == m.sound.uuid) { currentPreset = (int) i; adoptSoundOwn (f[i]); }
    if (currentPreset < 0 && m.sound.uuid.isNotEmpty()) // a user sound: from the library, if it is still there
        for (const auto& p : userLibrary().presets())
            if (p.uuid == m.sound.uuid && p.kind == sonoveil::presets::Kind::fullSound)
            {
                // For "Sound's own" and the edited mark. The file as it is now is not a version this instance
                // has loaded: the project may be older than the file, so a save under the name asks first
                // (userSaveTarget). An undo / redo step is this instance's own earlier state: it has the version
                // this instance loaded or saved, if there is one - a sound that came with a project stays one
                // through undo and redo, and a file changed elsewhere since is seen as changed.
                adoptSoundOwn (p);
                const auto owned = ownedRevisions.find (p.uuid);
                if (restoringOwnSnapshot && owned != ownedRevisions.end())
                {
                    soundOwnRevision = owned->second;
                    continue;
                }
                if (! restoringOwnSnapshot) ownedRevisions.erase (p.uuid); // a project's sound replaces what was loaded before
                soundOwnRevision = {};
                soundFromProject = true;
            }
    ++presetGeneration;
    lastStateRejected = false;
    juce::StringArray notes;
    // A parameter missing from the state (one added in a later version) silently takes its default: that is
    // the compatibility rule, not a problem to report. Shown in red it alarmed on every project saved before
    // the parameter existed (user, 2026-11-29: Chord Smoothing in a state from before Phase 6). Values moved
    // into range, unknown parameters and dropped routes are still reported.
    for (const auto& w : restored.warnings)
        if (! juce::String (w).startsWith ("missing parameter set to default")) notes.add (juce::String (w));
    if (restored.routeNote.isNotEmpty()) notes.add (restored.routeNote);
    if (restored.metadataError.isNotEmpty()) notes.add ("the sound's tags and names were not readable (" + restored.metadataError + ")");
    lastStateMessage = notes.joinIntoString ("; ");
}

void SonoveilAudioProcessor::commitPendingState()
{
    const ApplyScope scope (*this);
    PendingState pending;
    PendingRejection rejection;
    {
        const std::lock_guard state (stateLock);
        pending = std::move (pendingState);
        pendingState = {};
        rejection = std::move (pendingRejection);
        pendingRejection = {};
    }
    // only the state that is the sound now: one that another application has replaced since is history
    if (pending.restored != nullptr && pending.serial == applySerial) adoptRestoredModel (*pending.restored);
    if (rejection.waiting && rejection.serial == applySerial)
    {
        lastStateRejected = true;
        lastStateMessage = rejection.message;
        DBG (lastStateMessage);
    }
}

juce::AudioProcessorEditor* SonoveilAudioProcessor::createEditor() { return new SonoveilAudioProcessorEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SonoveilAudioProcessor(); }
