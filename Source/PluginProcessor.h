// SONOVEIL — AudioProcessor (Phase 0 shell).
// Phase 1: VA / FM layers A and B, prototype Ensemble / Hall / Imager (docs/IMPLEMENTATION_STATUS.md).
#pragma once

#include "Core/FxTypes.h"
#include "Core/ParameterRegistry.h"
#include "DSP/Space/StereoMeter.h"
#include "Core/ModRouting.h"
#include "Core/LatestValue.h"
#include "Plugin/HostNotifier.h"
#include "Plugin/KeyboardDisplayFeed.h"
#include "Plugin/StateIO.h"
#include "Presets/PresetLibrary.h"
#include "DSP/Engine.h"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

#include <map>
#include <mutex>

// Threads: the sound model below (routes, shapes, patterns, names, the user library, undo) belongs to the
// message thread; the editor reads it there without locks. The audio thread sees parameters as atomics
// and structures through Core/LatestValue.h, and takes no lock. A host may call get / setStateInformation
// and prepareToPlay from a thread of its own while the message thread is working (never from the audio
// callback): see "host state" in the .cpp for what is serialised (applyLock) and what the host must still
// guarantee. Everything else marked "message thread" must stay there.
// The host is never called while applyLock is held: what the plug-in tells the host meanwhile is collected
// by `hostNotifier` and delivered after the lock is released (Plugin/HostNotifier.h).
class SonoveilAudioProcessor final : public juce::AudioProcessor, private juce::Timer, private juce::AsyncUpdater
{
    mutable HostNotifier hostNotifier; // before every other member: created first, destroyed last
public:
    SonoveilAudioProcessor();
    ~SonoveilAudioProcessor() override;

    // FX slot P1..P8 show their value in the slot type's units; `slotTypes` (may be null) supplies the
    // slot types of the instance being built.
    struct SlotTypeLookup
    {
        std::array<std::atomic<std::atomic<float>*>, sonoveil::fx::numSlots> type {};
    };
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout (std::shared_ptr<SlotTypeLookup> slotTypes = nullptr);

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    // Host bypass: silence (also on the sidechain channels, which share the buffer) and a clean engine
    // when it ends: the note-offs sent while bypassed never reach the engine, so MIDI carried from before it is dropped too.
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlockBypassed;
    void reset() override { panicRequested = true; } // host reset: voices, FX tails, modulator phases, carried MIDI (at the start of the next block, before its MIDI)
    // VST3: the stereo input is a side-chain (Aux), not a main input (hosts offer their side-chain routing for Aux buses only)
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return &vst3Extensions; }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return productName(); }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    // One host program, as in POLYBRISK / FMLUME: the sounds are chosen in the plug-in's own browser. With the
    // factory presets exposed as programs, Cubase restored its (never updated) program 0 after the state when a
    // project was reopened, and the sound became Init (user, 2026-11-29, HOST_TEST C6, D-069).
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override; // any thread (a host may ask while the message thread renames the sound)
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;   // any non-realtime thread
    // The wrapper's listeners go to the relay; JUCE's own list holds only the relay (HostNotifier.h).
    void addListener (juce::AudioProcessorListener* listener) override { hostNotifier.add (listener); }
    void removeListener (juce::AudioProcessorListener* listener) override { hostNotifier.remove (listener); }
    void setStateInformation (const void* data, int sizeInBytes) override; // any non-realtime thread

    static juce::String productName();

    // ---- presets (message thread) ----
    // Applies a preset atomically (validated first). `withUndo`: the previous state can be restored.
    bool loadPreset (const sonoveil::presets::Preset& preset, bool withUndo = true, const sonoveil::presets::PartTarget& target = {});
    // One bus's chain (its effects in processing order, empty slots skipped) / one slot as a preset,
    // with the routes that drive them and the settings of the modulators those use (D-054).
    sonoveil::presets::Preset captureFxChain (int bus, const juce::String& name) const;
    sonoveil::presets::Preset captureFxSlot (int slot, const juce::String& name) const;
    // a captured part into the user library; same kind and name = overwrite (expectedRevision: see userSaveTarget)
    juce::String saveUserPart (sonoveil::presets::Preset part, const juce::String* expectedRevision = nullptr);
    bool loadFactoryPreset (int index);
    void stepPreset (int delta);
    int getCurrentPresetIndex() const { return currentPreset; }   // -1 = state not from a factory preset
    juce::String getCurrentPresetName() const { return currentSound.name; }
    const sonoveil::presets::Preset& getCurrentSound() const { return currentSound; } // metadata only
    juce::String getCurrentSpaceName() const { return currentSpaceName; }          // empty: the sound's own
    juce::String getCurrentPartName (sonoveil::presets::Kind kind) const;          // last Space / Motion / FX preset
    // The current sound's own Space / Motion / FX (as saved in the sound) back after another Space /
    // Motion / FX preset was loaded (undoable). False when the sound's preset is not known (e.g. Init).
    bool restoreSoundsOwn (sonoveil::presets::Kind kind);
    bool hasSoundsOwn() const { return ! soundOwn.parameters.empty(); }
    // The sound differs from the preset it came from (parameters except the output gain, and routes):
    // the header shows " *" (as FMLUME). False when the sound's preset is unknown (message thread).
    bool isPresetDirty() const;
    juce::String getLastLoadWarning() const { return lastLoadWarning; }
    // Panic (message thread): silences every voice and FX tail at the next block and releases every
    // Freeze (SPEC §8: Freeze stops by an explicit release or Panic).
    void panic();
    int panicCount() const noexcept { return panicsDone.load(); }
    bool loadFactorySpace (int index);
    void setCurrentSoundMetadata (const sonoveil::presets::Preset& metadata);         // tags / names / family edits
    // Captures the current sound as a self-contained Full Sound (all parameters, routes, names).
    sonoveil::presets::Preset captureSound (const juce::String& name, sonoveil::presets::Kind kind = sonoveil::presets::Kind::fullSound) const;
    // Saves the current sound (or its Sound-only / Motion part) as a user preset; same name = overwrite.
    // expectedRevision (UI): the revision userSaveTarget reported (it names the preset - uuid and kind - and
    // its content; empty: nothing was there). When the folder holds something else by the time of the save
    // (changed, deleted or newly created in another instance), nothing is saved and the error says so.
    juce::String saveUserPreset (const juce::String& name, sonoveil::presets::Kind kind = sonoveil::presets::Kind::fullSound,
                                 const juce::String* expectedRevision = nullptr);
    // What a save under this name would replace, from the user folder as it is now (it is read again).
    struct SaveTarget
    {
        bool exists = false;             // a user preset of this name and kind is there
        bool needsConfirmation = false;  // ... and it is not simply the current sound saved again: ask before replacing it
        bool changedElsewhere = false;   // it is the current sound's preset, but changed since this instance loaded or saved it
        bool fromProject = false;        // it is the current sound's preset, but the sound came with a project (host state): the file may be newer
        juce::String name, revision;     // revision: pass to the save (empty when nothing exists)
    };
    SaveTarget userSaveTarget (const juce::String& name, sonoveil::presets::Kind kind);
    sonoveil::presets::UserLibrary& userLibrary();
    static juce::File userLibraryRootOverride; // tests: redirect the user folder

    // Undo / redo of preset loads and other whole-sound changes (SPEC §12: loads are undoable).
    void pushUndoPoint();
    // Records `before` as an undo step for a change already applied (current state = `after`).
    void restoreForUndo (const juce::MemoryBlock& before, const juce::MemoryBlock& after);
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }
    void undo();
    void redo();
    // ---- modulation routes (message thread). Compiled and handed to the audio thread (Core/LatestValue.h).
    // Returns an error (and keeps the current routes) when the routes do not compile (e.g. a cycle).
    juce::String setModRoutes (std::vector<sonoveil::mod::Route> routes);
    // Routes from a preset / state: any that cannot run in the real context are switched off (kept in the list); returns a note or empty.
    juce::String setLoadedRoutes (std::vector<sonoveil::mod::Route> routes);
    // MSEG points / step values (D-042), handed over like the routes.
    const sonoveil::mod::ModData& getModData() const { return modData; }
    void setModData (const sonoveil::mod::ModData& data);
    // FX slot patterns (Trance Gate / Volume Shaper, D-051). Message thread.
    const sonoveil::fx::FxData& getFxData() const { return fxData; }
    void setFxData (const sonoveil::fx::FxData& data);
    // Compile context from the current parameters (modulator scopes, Math inputs). When a scope or a
    // Math input change makes the routes invalid, the previous graph stays and this says why.
    sonoveil::mod::Context modContext() const;
    juce::String getModError() const { return modError; }
    // Adds one route (amount 25 %, the polarity of its source: mod::defaultRouteBipolar) as an undo point.
    juce::String addModRoute (const juce::String& sourceId, const juce::String& paramId);
    // Normalised range the enabled routes can move a parameter by, and a readable list of them.
    std::pair<float, float> modulationRange (const juce::String& paramId) const;
    juce::String modulationSummary (const juce::String& paramId) const;
    // ---- route editing for every entrance (D-090: MODULATION, MACROS, the knobs' menu, drops; one list, modRoutes)
    // Replaces the routes as one undo step (none when they do not compile: the error is returned, nothing changes).
    juce::String editModRoutes (std::vector<sonoveil::mod::Route> routes);
    // A ring handle's drag (PS-002 R31): the routes follow the mouse (dragModRoutes), and the whole drag is one
    // undo step (recorded by endModRouteDrag when something changed). Outside a drag, dragModRoutes = editModRoutes.
    void beginModRouteDrag();
    juce::String dragModRoutes (std::vector<sonoveil::mod::Route> routes);
    void endModRouteDrag();
    // Why `sourceId` -> `paramId` cannot be added now (empty: it can): unknown, not modulatable, Poly -> Global,
    // a cycle, 128 routes. Checked against the current routes and modulator settings (message thread).
    juce::String routeProblemFor (const juce::String& sourceId, const juce::String& paramId) const;
    // Why route `index` does nothing now (empty: it runs): off, would not compile (cycle, Poly -> Global), its layer
    // or FX slot is off or empty. For the lists (PS-002 R23).
    juce::String routeProblem (int index) const;
    // The route runs per voice (its source or via is Poly with the current modulator settings).
    bool routeIsPoly (const sonoveil::mod::Route& r) const;
    // Live values (audio thread -> UI, PS-002 R21): the normalised value a modulated destination had at the end of
    // the last block, and the note of the voice shown for per-voice destinations (-1: none). meterBlocks counts the
    // blocks (no new blocks: the values are old).
    float getEffectiveNormalised (int registryIndex) const noexcept
    {
        return registryIndex >= 0 && (size_t) registryIndex < numEffectiveMeters ? effectiveMeters[(size_t) registryIndex].load (std::memory_order_relaxed) : 0.0f;
    }
    int getMeterVoiceNote() const noexcept { return meterVoiceNote.load (std::memory_order_relaxed); }
    std::uint32_t getMeterBlocks() const noexcept { return meterBlocks.load (std::memory_order_relaxed); }
    std::atomic<bool> snapParameters { false };           // set by a preset / state load: no parameter glide for the next block
    std::atomic<int> routesVersion { 0 };                  // incremented when the routes change
    // Current Global value of every modulation source (audio thread -> UI), natural range.
    std::array<std::atomic<float>, sonoveil::mod::numSources> sourceMeters {};
    const std::vector<sonoveil::mod::Route>& getModRoutes() const { return modRoutes; }

    // Incremented whenever a preset or a host state is applied (UI polls it to refresh).
    std::atomic<int> presetGeneration { 0 };

private:
    std::shared_ptr<SlotTypeLookup> slotTypes = std::make_shared<SlotTypeLookup>(); // before apvts (construction order)
public:
    juce::AudioProcessorValueTreeState apvts;
    // FX structure: hands units for changed slot types to the audio thread (message thread; also run by a
    // timer). Tests / tools call it after changing types. (No latency: SONOVEIL reports none, D-076.)
    void syncFx();

    // ---- UI snapshots (written on the audio thread, read on the message thread) ----
    struct Meter
    {
        std::atomic<float> peakL { 0.0f }, peakR { 0.0f };
    };
    Meter outputMeter;
    sonoveil::dsp::space::StereoMeter spaceMeter;     // SPACE page: correlation, L/R peak, vectorscope
    std::atomic<bool> monitorMono { false };          // SPACE page "MONO" listening (not saved)
    std::atomic<int> activeVoices { 0 };
    float getPeak (int channel) { return (channel == 0 ? outputMeter.peakL : outputMeter.peakR).exchange (0.0f); }

    // ---- On-screen keyboard / wheels (Standalone). Lock-free, message thread -> audio thread ----
    void pushUiNote (int note, float velocity, bool isOn);
    void setUiPitchBend (float v) { uiPitchBend.store (v); }   // -1..1
    void setUiModWheel (float v) { uiModWheel.store (v); }     // 0..1
    // The values last received over MIDI, for the wheels' display (as in POLYBRISK, D-067). Reading clears the mark.
    bool takeMidiPitchBend (float& v) noexcept { if (! midiPitchBendDirty.exchange (false)) return false; v = midiPitchBend.load(); return true; }
    bool takeMidiModWheel (float& v) noexcept { if (! midiModWheelDirty.exchange (false)) return false; v = midiModWheel.load(); return true; }
    // Notes received as MIDI, for the on-screen keyboard's display. The editor starts and stops it and shows it from
    // its timer (message thread); processBlock feeds it.
    KeyboardDisplayFeed& getKeyboardDisplay() noexcept { return keyboardDisplay; }
    double getCpuLoad() const { return loadMeasurer.getLoadAsProportion(); }

    // Result of the last setStateInformation (message thread only).
    juce::String getLastStateMessage() const { return lastStateMessage; }
    bool lastStateWasRejected() const { return lastStateRejected; }
    // Message thread: takes over the model of a state a host set from another thread (normally done by an
    // async update a moment later; tests call it to stand in for the message loop).
    void commitPendingState();
    static std::function<void()> testHookInAsyncUpdate; // tests: runs inside handleAsyncUpdate
    void deliverAsyncUpdateForTests() { handleUpdateNowIfNeeded(); } // tests: what the message loop would do

private:
    // Raw parameter pointers in registry order (resolved once in the constructor).
    void timerCallback() override;
    // applyLock held. Nothing when the context is as it was compiled; otherwise the compile error (empty: compiled and published)
    std::optional<juce::String> recompileIfContextChanged (bool keepContextOnError);
    void syncFxLocked (bool wholeState);                              // applyLock held (inside an ApplyScope)
    sonoveil::mod::ModData modData = sonoveil::mod::defaultModData();   // message thread
    sonoveil::LatestValue<sonoveil::mod::ModData> publishedModData;      // non-realtime threads -> audio thread
    std::unique_ptr<sonoveil::mod::ModData> audioModData = std::make_unique<sonoveil::mod::ModData>(); // audio thread copy
    sonoveil::fx::FxData fxData {};                                      // message thread
    sonoveil::LatestValue<sonoveil::fx::FxData> publishedFxData;
    std::unique_ptr<sonoveil::fx::FxData> audioFxData = std::make_unique<sonoveil::fx::FxData>();     // audio thread copy
    sonoveil::mod::Context compiledContext;                              // applyLock
    std::vector<sonoveil::mod::Route> dspRoutes;                         // applyLock: the routes the published graph was compiled from
    std::atomic<double> preparedRate { 0.0 };                            // the sample rate of the last prepareToPlay (0: none yet)
    juce::String modError;
    std::vector<float> currentValues() const;
    std::vector<std::atomic<float>*> rawValues;
    std::unique_ptr<std::atomic<float>[]> effectiveMeters; // registry order (constructor; written by the audio thread)
    size_t numEffectiveMeters = 0;
    std::atomic<int> meterVoiceNote { -1 };
    std::atomic<std::uint32_t> meterBlocks { 0 };
    std::atomic<float>* outputGainDb = nullptr;
    std::atomic<float>* presetLevelDb = nullptr; // the sound's level trim (D-088): one gain together with OUT
    float outputMinDb = -60.0f;                  // OUT's lower end, shown as -inf dB: silence
    float outputGainTarget() const noexcept;     // OUT (its minimum = silence) x Preset Level; at 0 dB exactly OUT alone
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> outputGain { 1.0f };
    // A change to or from silence (gain exactly 0) cannot go through the multiplicative smoother: its step is then
    // log (0), so a fade-in from -inf dB was silence followed by a jump, and a move to -inf dB an instant cut.
    // Those changes, and only those, use a linear ramp of the same length. Audio thread only.
    struct SilenceRamp
    {
        bool active = false;
        float value = 0.0f, target = 0.0f, step = 0.0f;
        int stepsLeft = 0;
    } outputSilenceRamp;
    int outputRampSteps = 1;

    juce::AudioProcessLoadMeasurer loadMeasurer;

    struct UiNote
    {
        int note = 0;
        float velocity = 0.0f;
        bool isOn = false;
    };
    static constexpr int uiNoteCapacity = 256;
    juce::AbstractFifo uiNotes { uiNoteCapacity };
    std::array<UiNote, uiNoteCapacity> uiNoteBuffer {};
    std::atomic<float> uiPitchBend { 0.0f }, uiModWheel { 0.0f };
    std::atomic<bool> uiNotesOverflowed { false };
    std::atomic<float> midiPitchBend { 0.0f }, midiModWheel { 0.0f };       // received over MIDI (display only)
    std::atomic<bool> midiPitchBendDirty { false }, midiModWheelDirty { false };
    KeyboardDisplayFeed keyboardDisplay;
    int numCarried = 0; // audio thread: events received in a 0-sample block
    std::array<std::uint8_t, 128> keyPressure {}; // audio thread: polyphonic aftertouch per key
    bool usesKeyPressure = false;
    struct TailIndex    // registry indices for getTailLengthSeconds (-1 = none)
    {
        std::array<int, 4> layerEnabled {}, layerRelease {};
        std::array<int, sonoveil::fx::numSlots> slotType {};
        std::array<std::array<int, sonoveil::fx::numSlotParams>, sonoveil::fx::numSlots> slotParam {};
        std::array<bool, sonoveil::fx::numTypes> isReverb {};
    };
    TailIndex tailIndex;
    float lastUiPitchBend = 0.0f, lastUiModWheel = 0.0f;

    // ---- engine (audio thread) ----
    sonoveil::dsp::Engine engine;
    std::vector<sonoveil::mod::Route> modRoutes;                 // message thread
    sonoveil::LatestValue<sonoveil::mod::CompiledGraph> publishedGraph;
    std::unique_ptr<sonoveil::mod::CompiledGraph> audioGraph = std::make_unique<sonoveil::mod::CompiledGraph>(); // audio thread copy
    std::vector<float> paramValues;                       // registry order, physical units
    // MIDI of one block. Beyond maxEvents nothing more is queued: every note is released and the controllers take their last
    // value (LostEvents, D-100), in places kept free for it behind the queue.
    static constexpr int maxEvents = 4096;
    struct LostEvents
    {
        bool any = false, soundOff = false;
        int sampleOffset = 0;                                       // of the first one
        float sustain = -1.0f, modWheel = -1.0f, aftertouch = -1.0f; // the last value, < 0 = none came
        float pitchBend = -2.0f;                                     // < -1 = none came
        void add (const sonoveil::dsp::MidiEvent&) noexcept;
        static constexpr int maxWritten = 5;
        int write (sonoveil::dsp::MidiEvent* to) const noexcept;     // what stands for them; returns how many
    };
    std::array<sonoveil::dsp::MidiEvent, maxEvents + LostEvents::maxWritten> events {};
    std::array<sonoveil::dsp::MidiEvent, maxEvents + LostEvents::maxWritten> chunkEvents {};
    std::vector<float> renderL, renderR, sideL, sideR;
    int engineBlock = 512;
    juce::String lastStateMessage;
    bool lastStateRejected = false;

    // ---- host state (see "host state" in the .cpp)
    // What getStateInformation needs besides the parameters, as one immutable snapshot: whoever applies
    // a sound replaces it (under applyLock), any thread reads it under stateLock.
    struct StateModel
    {
        sonoveil::presets::Preset sound; // metadata only
        juce::String spaceName, motionName, fxName;
        std::vector<sonoveil::mod::Route> routes;
        sonoveil::mod::ModData modData;
        sonoveil::fx::FxData fxData;
    };
    void publishStateModel();                        // message thread, inside a ModelChange, after the model changed
    std::shared_ptr<const StateModel> stateModelNow() const;
    juce::MemoryBlock encodeState (const StateModel& model) const;
    bool calledFromHostStateThread() const;
    // A decoded, valid host state, ready to apply: nothing in it refers to the processor.
    struct RestoredState
    {
        std::vector<float> values;
        std::vector<std::string> warnings;
        StateModel model;                            // routes: as they run (the unrunnable ones switched off)
        juce::String metadataError, routeNote;
        sonoveil::mod::Context context;              // what the routes were compiled against
    };
    static RestoredState prepareRestoredState (const sonoveil::state::Result& result, sonoveil::stateio::Meta meta);
    void applyRestoredToDsp (RestoredState& restored);       // applyLock held, any non-realtime thread
    void adoptRestoredModel (const RestoredState& restored); // applyLock held, message thread
    // A state applied on a host thread: its sound is in the DSP and in stateModel, its model waits here
    // for the message thread. A rejected state leaves only its message, in a slot of its own: it never
    // displaces a valid state that is still waiting.
    struct PendingState
    {
        std::uint64_t serial = 0;                    // applySerial of that application
        std::shared_ptr<const RestoredState> restored;
    };
    struct PendingRejection
    {
        bool waiting = false;
        std::uint64_t serial = 0;                    // applySerial when it was rejected
        juce::String message;
    };
    // applyLock can only be taken through an ApplyScope: the hold of the lock and the collecting of what
    // the host is to be told always go together. The Deferral is the earlier member, so it is destroyed
    // after the lock is released; nested scopes (the lock is recursive) hand what they collected to the
    // outermost one on the thread, which delivers it when the thread no longer holds the lock.
    struct ApplyScope;
    class ApplyLock
    {
        friend struct SonoveilAudioProcessor::ApplyScope;
        std::recursive_mutex mutex;
    };
    struct ApplyScope
    {
        explicit ApplyScope (const SonoveilAudioProcessor& p) : notifications (p.hostNotifier), lock (p.applyLock.mutex) {}
        HostNotifier::Deferral notifications;
        std::lock_guard<std::recursive_mutex> lock;
    };
    // Message thread, at the start of every change of the model: no other thread applies a sound until
    // it ends, and the model of a state a host set from another thread is taken over first.
    juce::MemoryBlock routeDragBefore;               // message thread: the state before a ring handle's drag
    bool routeDragging = false;
    struct ModelChange
    {
        explicit ModelChange (SonoveilAudioProcessor& p) : scope (p) { p.commitPendingState(); }
        ApplyScope scope;
    };
    void handleAsyncUpdate() override;
    // Non-realtime threads only; never taken by the audio thread. Order: callbackLock, applyLock, then
    // stateLock or the FX rack's lock (never the other way round).
    mutable ApplyLock applyLock;                     // one whole sound at a time: values, structure, FX request, latency, stateModel
    std::uint64_t applySerial = 0;                   // applyLock: counts the whole-sound applications (hostNotifier is told each one)
    mutable std::mutex stateLock;                    // stateModel, pendingState, pendingRejection
    // Held while a timer / async callback runs, to the end of what it tells the host: the destructor waits
    // for it. Recursive: a host may run the message loop inside a notification, and the timer or the async
    // update then runs again on the same thread (the outer callback has finished its own work by then).
    std::recursive_mutex callbackLock;
    std::shared_ptr<const StateModel> stateModel;
    PendingState pendingState;
    PendingRejection pendingRejection;
    int currentPreset = -1;
    struct Vst3Extensions final : juce::VST3ClientExtensions
    {
        bool getPluginHasMainInput() const override { return false; }
    };
    Vst3Extensions vst3Extensions;
    sonoveil::presets::Preset currentSound;
    sonoveil::presets::Preset soundOwn; // the current sound's preset in full (parameters, routes, patterns), for restoreSoundsOwn
    std::vector<float> soundOwnValues;  // soundOwn's parameters as loaded (defaults filled in); empty = no preset known
    juce::String soundOwnRevision;      // the user preset file as this instance loaded or saved it (empty: factory / unknown / from a project)
    bool restoringOwnSnapshot = false;  // message thread: setStateInformation is an undo / redo step
    bool soundFromProject = false;      // the current sound came with a host state: the user file was never loaded by this instance
    // The version of each user sound this instance itself loaded from the folder or saved there (uuid -> revision).
    // An undo / redo step back to such a sound takes its version from here, never from the folder as it is now:
    // a sound that is not here (it came with a project) asks before it replaces the file (userSaveTarget).
    std::map<juce::String, juce::String> ownedRevisions;
    void rememberOwnedRevision (const sonoveil::presets::Preset& p);
    void adoptSoundOwn (const sonoveil::presets::Preset& p);
    juce::String currentSpaceName, currentMotionName, currentFxName, lastLoadWarning;
    std::atomic<bool> panicRequested { false };
    std::atomic<int> panicsDone { 0 };
    std::unique_ptr<sonoveil::presets::UserLibrary> users;
    std::vector<juce::MemoryBlock> undoStack, redoStack;
    void applyValues (const std::vector<float>& values);
    void restoreSnapshot (const juce::MemoryBlock& blob);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SonoveilAudioProcessor)
};
