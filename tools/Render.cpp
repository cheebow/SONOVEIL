// sonoveil_render — renders every factory preset through the real AudioProcessor with the fixed
// fixtures (tools/Fixtures.h) to 48 kHz / 24-bit WAV, plus a dry variant (all FX bypassed), and
// writes measurements to <out>/summary.md (PRESET_DESIGN.md §6 automatic checks).
// Measurements never replace listening: every preset stays "candidate" until a human approves it.
//
//   sonoveil_render [outDir=renders] [presetNameFilter]
#include "Fixtures.h"
#include "Song.h"
#include "Core/FxTypes.h"
#include "PluginProcessor.h"
#include "Presets/Explorer.h"
#include "Presets/PresetLibrary.h"

#include <juce_audio_formats/juce_audio_formats.h>

#include <atomic>
#include <functional>
#include <thread>

namespace
{
constexpr double sampleRate = 48000.0;
constexpr int blockSize = 256;
constexpr double tailSeconds = 6.0;

struct Metrics
{
    double brightnessHz = 0.0, peakDb = -200.0, rmsDb = -200.0, dc = 0.0, correlation = 0.0, monoLossDb = 0.0, tailDb = -200.0;
    int nonFinite = 0;
};

double toDb (double x) { return x > 1.0e-10 ? 20.0 * std::log10 (x) : -200.0; }

Metrics measure (const juce::AudioBuffer<float>& b, int steadyFrom, int steadyTo)
{
    Metrics m;
    const float* l = b.getReadPointer (0);
    const float* r = b.getReadPointer (1);
    const int n = b.getNumSamples();
    double peak = 0.0, dcSum = 0.0;
    for (int i = 0; i < n; ++i)
    {
        if (! std::isfinite (l[i]) || ! std::isfinite (r[i])) { ++m.nonFinite; continue; }
        peak = std::max ({ peak, (double) std::abs (l[i]), (double) std::abs (r[i]) });
        dcSum += 0.5 * (l[i] + r[i]);
    }
    m.peakDb = toDb (peak);
    m.dc = dcSum / std::max (1, n);
    double sll = 0.0, srr = 0.0, slr = 0.0, smm = 0.0, sdd = 0.0;
    steadyTo = std::min (steadyTo, n);
    for (int i = steadyFrom; i < steadyTo; ++i)
    {
        sll += (double) l[i] * l[i];
        srr += (double) r[i] * r[i];
        slr += (double) l[i] * r[i];
        const double mono = 0.5 * (l[i] + r[i]);
        smm += mono * mono;
        if (i > steadyFrom)
        {
            const double d = mono - 0.5 * (l[i - 1] + r[i - 1]);
            sdd += d * d;
        }
    }
    const int count = std::max (1, steadyTo - steadyFrom);
    const double stereoMs = 0.5 * (sll + srr) / count;
    m.rmsDb = toDb (std::sqrt (stereoMs));
    m.correlation = (sll > 0.0 && srr > 0.0) ? slr / std::sqrt (sll * srr) : 0.0;
    // Brightness proxy: mean frequency from the derivative energy (sr / 2pi * rms(dx) / rms(x)).
    m.brightnessHz = smm > 0.0 ? sampleRate / juce::MathConstants<double>::twoPi * std::sqrt (sdd / smm) : 0.0;
    m.monoLossDb = stereoMs > 0.0 ? 10.0 * std::log10 ((smm / count) / stereoMs) : 0.0;
    double tail = 0.0;
    const int tailFrom = std::max (0, n - (int) (0.25 * sampleRate));
    for (int i = tailFrom; i < n; ++i) tail += 0.5 * ((double) l[i] * l[i] + (double) r[i] * r[i]);
    m.tailDb = toDb (std::sqrt (tail / std::max (1, n - tailFrom)));
    return m;
}

// Host transport for the renders: playing from bar 1 at the fixture tempo, so arpeggiators, gates
// and step sequencers lock to the chords exactly as in a DAW.
class FixturePlayHead final : public juce::AudioPlayHead
{
public:
    double bpm = 100.0;
    juce::int64 samplePosition = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo info;
        info.setBpm (bpm);
        info.setTimeInSamples (samplePosition);
        info.setTimeInSeconds ((double) samplePosition / sampleRate);
        info.setPpqPosition ((double) samplePosition / sampleRate * bpm / 60.0);
        info.setIsPlaying (true);
        info.setTimeSignature (TimeSignature { 4, 4 });
        return info;
    }
};

bool writeWav (const juce::File& file, const juce::AudioBuffer<float>& buffer)
{
    file.deleteFile();
    std::unique_ptr<juce::OutputStream> stream (file.createOutputStream());
    if (stream == nullptr) return false;
    juce::WavAudioFormat wav;
    auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions().withSampleRate (sampleRate).withNumChannels (2).withBitsPerSample (24));
    if (writer == nullptr) return false;
    return writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
}

void setParam (SonoveilAudioProcessor& p, const char* id, float value)
{
    if (auto* param = p.apvts.getParameter (id)) param->setValueNotifyingHost (param->convertTo0to1 (value));
}

// Renders one progression. Returns the buffer and the steady region (first chord + 0.5 s .. last chord end).
juce::AudioBuffer<float> renderProgression (SonoveilAudioProcessor& proc, const sonoveil::fixtures::Progression& prog, int& steadyFrom, int& steadyTo)
{
    struct Ev { int at; juce::MidiMessage msg; };
    std::vector<Ev> events;
    // Playing-response checks: SONOVEIL_RENDER_VELOCITY="40" (1..127, default 90) plays every note at that
    // velocity; SONOVEIL_RENDER_MODWHEEL="127" (0..127) sends the mod wheel (CC 1) before the first note.
    const auto envInt = [] (const char* name, int fallback, int low, int high) {
        const char* v = std::getenv (name);
        return v != nullptr ? juce::jlimit (low, high, juce::String (v).getIntValue()) : fallback;
    };
    const int velocity = envInt ("SONOVEIL_RENDER_VELOCITY", 90, 1, 127);
    const int wheel = envInt ("SONOVEIL_RENDER_MODWHEEL", -1, 0, 127);
    const double secondsPerBeat = 60.0 / prog.bpm;
    double t = 0.0;
    for (const auto& c : prog.chords)
    {
        const int start = (int) std::lround (t * sampleRate);
        t += c.beats * secondsPerBeat;
        const int end = (int) std::lround (t * sampleRate);
        for (int n : c.notes)
        {
            events.push_back ({ end, juce::MidiMessage::noteOff (1, n) });
            events.push_back ({ start, juce::MidiMessage::noteOn (1, n, (juce::uint8) velocity) });
        }
    }
    // note-offs before note-ons at the same instant (legato chord change)
    std::stable_sort (events.begin(), events.end(), [] (const Ev& a, const Ev& b) {
        if (a.at != b.at) return a.at < b.at;
        return a.msg.isNoteOff() && b.msg.isNoteOn();
    });
    if (wheel >= 0) events.insert (events.begin(), { 0, juce::MidiMessage::controllerEvent (1, 1, wheel) }); // before the first note
    const int total = (int) std::lround ((t + tailSeconds) * sampleRate);
    steadyFrom = (int) (0.5 * sampleRate);
    steadyTo = (int) std::lround (t * sampleRate);

    juce::AudioBuffer<float> out (2, total);
    juce::AudioBuffer<float> block (2, blockSize);
    FixturePlayHead head;
    head.bpm = prog.bpm;
    proc.setPlayHead (&head);
    size_t next = 0;
    for (int pos = 0; pos < total; pos += blockSize)
    {
        const int len = std::min (blockSize, total - pos);
        block.setSize (2, len, false, false, true);
        block.clear();
        juce::MidiBuffer midi;
        while (next < events.size() && events[next].at < pos + len)
        {
            midi.addEvent (events[next].msg, events[next].at - pos);
            ++next;
        }
        head.samplePosition = pos;
        proc.processBlock (block, midi);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, pos, block, ch, 0, len);
    }
    proc.setPlayHead (nullptr);
    return out;
}

// ---- Regression check (Phase 7-1) -------------------------------------------------------------------
// Every factory preset of every kind is rendered with a fixed fixture and its metrics are compared with a
// checked-in baseline. Intended sound changes are made by re-running with --update and committing the
// baseline together with the reason (docs). Renders are deterministic (seeded PRNGs), so the tolerances
// only absorb compiler / optimisation differences.
struct RegressCase
{
    juce::String key;     // "full/Frozen Glass/bright_100/wet"
    juce::String fixture; // fixture id
    std::function<bool (SonoveilAudioProcessor&)> setup;
};

int factoryIndex (const char* name)
{
    const auto& all = sonoveil::presets::factory();
    for (size_t i = 0; i < all.size(); ++i)
        if (all[i].name == juce::String (name)) return (int) i;
    return -1;
}

std::vector<RegressCase> regressCases()
{
    using namespace sonoveil::presets;
    std::vector<RegressCase> cases;
    const auto& full = factory();
    for (size_t i = 0; i < full.size(); ++i)
    {
        const int index = (int) i;
        const auto name = full[i].name;
        for (const char* fixture : { "bright_100", "stabs_100" })
            cases.push_back ({ "full/" + name + "/" + fixture + "/wet", fixture, [index] (SonoveilAudioProcessor& p) { return p.loadFactoryPreset (index); } });
        cases.push_back ({ "full/" + name + "/bright_100/dry", "bright_100", [index] (SonoveilAudioProcessor& p) {
                              const bool ok = p.loadFactoryPreset (index);
                              setParam (p, "fx.bypassAll", 1.0f);
                              return ok;
                          } });
    }
    // Partial kinds on a fixed host sound: Motion on a sustained pad, Space / FX / chains on a wide bright one.
    struct Part { Kind kind; const char* group; const char* sound; const char* fixture; };
    for (const auto& part : { Part { Kind::motion, "motion", "Warm Linen", "bright_100" }, Part { Kind::space, "space", "Open Horizon", "bright_100" },
                              Part { Kind::fx, "fx", "Open Horizon", "stabs_100" }, Part { Kind::fxChain, "chain", "Open Horizon", "stabs_100" } })
        for (const auto& preset : factoryOf (part.kind))
        {
            const Preset copy = preset;
            const juce::String sound (part.sound);
            cases.push_back ({ juce::String (part.group) + "/" + preset.name + "/" + part.fixture + "/wet", part.fixture, [copy, sound] (SonoveilAudioProcessor& p) {
                                  return p.loadFactoryPreset (factoryIndex (sound.toRawUTF8())) && p.loadPreset (copy, false, PartTarget {});
                              } });
        }
    return cases;
}

juce::var metricsToVar (const Metrics& m)
{
    auto* o = new juce::DynamicObject();
    auto round = [] (double v, double step) { return std::round (v / step) * step; };
    o->setProperty ("rmsDb", round (m.rmsDb, 0.01));
    o->setProperty ("peakDb", round (m.peakDb, 0.01));
    o->setProperty ("brightnessHz", round (m.brightnessHz, 0.1));
    o->setProperty ("correlation", round (m.correlation, 0.001));
    o->setProperty ("monoLossDb", round (m.monoLossDb, 0.01));
    o->setProperty ("tailDb", round (m.tailDb, 0.01));
    o->setProperty ("nonFinite", m.nonFinite);
    return juce::var (o);
}

// Differences beyond these tolerances fail. Tails below -90 dBFS are treated as silence.
juce::StringArray compareMetrics (const juce::var& base, const Metrics& m)
{
    juce::StringArray diffs;
    auto check = [&] (const char* field, double now, double tol, bool relative = false) {
        const double was = (double) base.getProperty (field, 0.0);
        const double allowed = relative ? tol * std::max (std::abs (was), 1.0) : tol;
        if (std::abs (now - was) > allowed)
            diffs.add (juce::String (field) + " " + juce::String (was, 3) + " -> " + juce::String (now, 3));
    };
    check ("rmsDb", m.rmsDb, 0.2);
    check ("peakDb", m.peakDb, 0.5);
    check ("brightnessHz", m.brightnessHz, 0.03, true);
    check ("correlation", m.correlation, 0.03);
    check ("monoLossDb", m.monoLossDb, 0.2);
    const double baseTail = (double) base.getProperty ("tailDb", -200.0);
    if (baseTail > -90.0 || m.tailDb > -90.0) check ("tailDb", m.tailDb, 1.5);
    if (m.nonFinite > 0) diffs.add ("non-finite samples: " + juce::String (m.nonFinite));
    return diffs;
}

int runRegression (const juce::File& baselineFile, bool update)
{
    const auto cases = regressCases();
    const auto progressions = sonoveil::fixtures::all();
    std::vector<Metrics> results (cases.size());
    std::vector<int> loadFailed (cases.size(), 0);
    std::atomic<size_t> next { 0 };
    auto worker = [&] {
        for (size_t i = next++; i < cases.size(); i = next++)
        {
            SonoveilAudioProcessor proc;
            proc.setPlayConfigDetails (0, 2, sampleRate, blockSize);
            proc.prepareToPlay (sampleRate, blockSize);
            if (! cases[i].setup (proc)) { loadFailed[i] = 1; continue; }
            proc.syncFx();
            for (const auto& prog : progressions)
                if (juce::String (prog.id) == cases[i].fixture)
                {
                    int steadyFrom = 0, steadyTo = 0;
                    // rendered first, in a statement of its own: it writes the region that measure reads (the order of arguments is not fixed)
                    const auto buffer = renderProgression (proc, prog, steadyFrom, steadyTo);
                    results[i] = measure (buffer, steadyFrom, steadyTo);
                }
        }
    };
    const auto started = juce::Time::getMillisecondCounterHiRes();
    std::vector<std::thread> threads;
    const unsigned numThreads = std::max (1u, std::min (8u, std::thread::hardware_concurrency()));
    for (unsigned t = 0; t < numThreads; ++t) threads.emplace_back (worker);
    for (auto& t : threads) t.join();
    std::printf ("rendered %d cases in %.1f s\n", (int) cases.size(), (juce::Time::getMillisecondCounterHiRes() - started) / 1000.0);

    int failures = 0;
    for (size_t i = 0; i < cases.size(); ++i)
        if (loadFailed[i]) { std::printf ("FAIL %s: could not load\n", cases[i].key.toRawUTF8()); ++failures; }

    if (update)
    {
        auto* root = new juce::DynamicObject();
        auto* map = new juce::DynamicObject();
        for (size_t i = 0; i < cases.size(); ++i) map->setProperty (cases[i].key, metricsToVar (results[i]));
        root->setProperty ("version", 1);
        root->setProperty ("note", "Generated by sonoveil_render --regress --update (Phase 7-1). 48 kHz, block 256, velocity 90.");
        root->setProperty ("cases", juce::var (map));
        baselineFile.getParentDirectory().createDirectory();
        baselineFile.replaceWithText (juce::JSON::toString (juce::var (root)));
        std::printf ("baseline written: %s\n", baselineFile.getFullPathName().toRawUTF8());
        return failures == 0 ? 0 : 1;
    }

    const auto baseline = juce::JSON::parse (baselineFile);
    const auto* baseCases = baseline.getProperty ("cases", {}).getDynamicObject();
    if (baseCases == nullptr) { std::printf ("FAIL no baseline at %s (run with --update)\n", baselineFile.getFullPathName().toRawUTF8()); return 1; }
    juce::StringArray seen;
    for (size_t i = 0; i < cases.size(); ++i)
    {
        seen.add (cases[i].key);
        if (loadFailed[i]) continue;
        if (! baseCases->hasProperty (cases[i].key)) { std::printf ("FAIL %s: not in the baseline (new preset? run --update)\n", cases[i].key.toRawUTF8()); ++failures; continue; }
        const auto diffs = compareMetrics (baseCases->getProperty (cases[i].key), results[i]);
        if (! diffs.isEmpty()) { std::printf ("FAIL %s: %s\n", cases[i].key.toRawUTF8(), diffs.joinIntoString ("; ").toRawUTF8()); ++failures; }
    }
    for (const auto& prop : baseCases->getProperties())
        if (! seen.contains (prop.name.toString())) { std::printf ("FAIL %s: in the baseline but no longer rendered\n", prop.name.toString().toRawUTF8()); ++failures; }
    std::printf ("regression: %d case(s), %d failure(s)\n", (int) cases.size(), failures);
    return failures == 0 ? 0 : 1;
}
} // namespace

// The SONOVEIL_RENDER_* overrides applied on top of the loaded sound (shared by the per-preset renders and
// the song renders). Returns false on an error that would otherwise render the wrong sound silently.
static bool applyRenderEnv (SonoveilAudioProcessor& proc)
{
    // SONOVEIL_RENDER_MOTION="Breathe": load a factory Motion preset on top of the sound (Phase 4B review)
    if (const char* motion = std::getenv ("SONOVEIL_RENDER_MOTION"))
        for (const auto& m : sonoveil::presets::factoryOf (sonoveil::presets::Kind::motion))
            if (m.name == juce::String (motion)) proc.loadPreset (m, false);
    // SONOVEIL_RENDER_FXTYPE="sendA.1=reverb.chamber": put an FX type with its default settings into a
    // slot (as choosing it in the FX tab does; Phase 5 reviews)
    if (const char* fxType = std::getenv ("SONOVEIL_RENDER_FXTYPE"))
        for (const auto& item : juce::StringArray::fromTokens (fxType, ",", ""))
        {
            const auto slotKey = item.upToFirstOccurrenceOf ("=", false, false).trim();
            const int t = sonoveil::fx::typeFromId (item.fromFirstOccurrenceOf ("=", false, false).trim().toStdString());
            if (t < 0) { std::cerr << "unknown FX type id in " << item << " (e.g. reverb.dark)\n"; return false; } // never render the wrong sound silently
            const auto prefix = "fx." + slotKey.toStdString() + ".";
            const auto& ti = sonoveil::fx::info (t);
            const bool send = slotKey.startsWith ("send");
            setParam (proc, (prefix + "type").c_str(), (float) t);
            setParam (proc, (prefix + "on").c_str(), 1.0f);
            setParam (proc, (prefix + "mix").c_str(), send ? 100.0f : ti.defaultMix * 100.0f);
            for (int k = 0; k < sonoveil::fx::numSlotParams; ++k)
                setParam (proc, (prefix + "p" + std::to_string (k + 1)).c_str(),
                          k < ti.numParams ? sonoveil::fx::normalised ((sonoveil::fx::Type) t, k, ti.params[(size_t) k].defaultValue) : 0.5f);
        }
    // SONOVEIL_RENDER_EXPLORE="Warm,Dreamy@7#3": load Sound Explorer candidate 3 of seed 7 (Phase 6 reviews)
    if (const char* explore = std::getenv ("SONOVEIL_RENDER_EXPLORE"))
    {
        const juce::String spec (explore);
        sonoveil::presets::ExploreRequest request;
        request.tags = juce::StringArray::fromTokens (spec.upToFirstOccurrenceOf ("@", false, false), ",", "");
        request.tags.trim();
        request.tags.removeEmptyStrings();
        request.seed = (std::uint32_t) spec.fromFirstOccurrenceOf ("@", false, false).upToFirstOccurrenceOf ("#", false, false).getIntValue();
        const int index = spec.fromFirstOccurrenceOf ("#", false, false).getIntValue() - 1;
        const auto candidate = sonoveil::presets::exploreCandidate (request, index, nullptr);
        if (! proc.loadPreset (candidate, false)) { std::cerr << "could not load the candidate\n"; return false; }
        std::cerr << candidate.name << ": " << candidate.description << "\n";
    }
    // SONOVEIL_RENDER_FXPRESET="/path/Bloom.json@sendA": load an FX / FX Chain / FX Slot preset file (read at
    // run time, so drafts need no rebuild) into a bus (chain) or slot ("master.3"), macros / modulation applied
    if (const char* fxPreset = std::getenv ("SONOVEIL_RENDER_FXPRESET"))
        for (const auto& item : juce::StringArray::fromTokens (fxPreset, ",", ""))
        {
            sonoveil::presets::Preset part;
            const juce::File file (item.upToFirstOccurrenceOf ("@", false, false).trim());
            if (auto e = sonoveil::presets::parse (file.loadFileAsString(), part); e.isNotEmpty()) { std::cerr << file.getFullPathName() << ": " << e << "\n"; return false; }
            sonoveil::presets::PartTarget target;
            const auto where = item.fromFirstOccurrenceOf ("@", false, false).trim();
            for (int b = 0; b < sonoveil::fx::numBuses; ++b)
                if (where.upToFirstOccurrenceOf (".", false, false) == juce::String (std::string (sonoveil::fx::busId (b))))
                {
                    target.bus = b;
                    if (where.containsChar ('.')) target.slot = sonoveil::fx::firstSlot[(size_t) b] + where.fromFirstOccurrenceOf (".", false, false).getIntValue() - 1;
                }
            if (! proc.loadPreset (part, false, target)) { std::cerr << "could not load " << item << ": " << proc.getLastLoadWarning() << "\n"; return false; }
            if (proc.getLastLoadWarning().isNotEmpty()) std::cerr << "note: " << proc.getLastLoadWarning() << "\n";
        }
    // Debug / tuning aid: SONOVEIL_RENDER_SET="layer.a.enabled=0,fx.sendA.fromA=10" overrides values after
    // loading (after the Motion preset too, so a review can e.g. shorten a 32-bar LFO).
    if (const char* overrides = std::getenv ("SONOVEIL_RENDER_SET"))
        for (const auto& item : juce::StringArray::fromTokens (overrides, ",", ""))
            setParam (proc, item.upToFirstOccurrenceOf ("=", false, false).trim().toRawUTF8(), item.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
    return true;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    // sonoveil_render --regress <baseline.json> [--update]
    if (argc > 2 && juce::String (argv[1]) == "--regress")
    {
        if (! sonoveil::presets::factoryErrors().isEmpty()) return 1;
        (void) sonoveil::presets::factory();
        for (int k = 0; k < sonoveil::presets::numKinds; ++k) (void) sonoveil::presets::factoryOf ((sonoveil::presets::Kind) k); // build the static sets before the threads start
        return runRegression (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]), argc > 3 && juce::String (argv[3]) == "--update");
    }
    // sonoveil_render --layers [presetNameFilter]  (layer balance of the rhythm sounds, D-062)
    // Renders bright_100 with each switched-on layer alone (FX on) and prints its steady RMS, and the
    // rhythm layers (arpeggiator / gate) against the pad layers together. The user's reference: in
    // Starlit Arp the arpeggio sits where they set it (2026-11-25, "this much is fine").
    if (argc > 1 && juce::String (argv[1]) == "--layers")
    {
        const juce::String filter = argc > 2 ? juce::String (argv[2]) : juce::String();
        const auto& presets = sonoveil::presets::factory();
        const auto progressions = sonoveil::fixtures::all();
        const auto& prog = progressions.front(); // bright_100
        std::printf ("| Preset | Layer | Role | RMS dBFS (alone) | Peak dBFS | Brightness Hz |\n|---|---|---|---|---|---|\n");
        for (size_t pi = 0; pi < presets.size(); ++pi)
        {
            if (filter.isNotEmpty() && ! presets[pi].name.containsIgnoreCase (filter)) continue;
            auto rmsWith = [&] (int onlyLayer, bool& rhythm, bool& enabled, Metrics* full = nullptr) {
                SonoveilAudioProcessor proc;
                proc.setPlayConfigDetails (0, 2, sampleRate, blockSize);
                proc.prepareToPlay (sampleRate, blockSize);
                proc.loadFactoryPreset ((int) pi);
                rhythm = enabled = false;
                if (onlyLayer >= 0)
                {
                    const juce::String p = juce::String ("layer.") + (char) ('a' + onlyLayer) + ".";
                    enabled = proc.apvts.getRawParameterValue (p + "enabled")->load() >= 0.5f;
                    rhythm = proc.apvts.getRawParameterValue (p + "arp.enabled")->load() >= 0.5f || proc.apvts.getRawParameterValue (p + "gate.enabled")->load() >= 0.5f;
                    for (int l = 0; l < 4; ++l)
                        if (l != onlyLayer) setParam (proc, (juce::String ("layer.") + (char) ('a' + l) + ".enabled").toRawUTF8(), 0.0f);
                }
                if (onlyLayer >= 0 && ! enabled) return -200.0;
                int from = 0, to = 0;
                const auto b = renderProgression (proc, prog, from, to);
                const auto m = measure (b, from, to);
                if (full != nullptr) *full = m;
                return m.rmsDb;
            };
            bool r = false, e = false;
            const double all = rmsWith (-1, r, e);
            double padPower = 0.0, rhythmPower = 0.0;
            for (int l = 0; l < 4; ++l)
            {
                bool rhythm = false, enabled = false;
                Metrics m;
                const double db = rmsWith (l, rhythm, enabled, &m);
                if (! enabled) continue;
                (rhythm ? rhythmPower : padPower) += std::pow (10.0, db / 10.0);
                std::printf ("| %s | %c | %s | %.1f | %.1f | %d |\n", presets[pi].name.toRawUTF8(), 'A' + l, rhythm ? "rhythm" : "pad", db, m.peakDb, (int) m.brightnessHz);
            }
            std::printf ("| %s | all | | %.1f |\n", presets[pi].name.toRawUTF8(), all);
            if (rhythmPower > 0.0 && padPower > 0.0)
                std::printf ("| %s | **rhythm - pad** | | **%.1f dB** |\n", presets[pi].name.toRawUTF8(), 10.0 * std::log10 (rhythmPower / padPower));
        }
        return 0;
    }
    // sonoveil_render --song <outDir> [presetNameFilter]  (Phase 7-2 in-song listening)
    // Writes 00_guide_only.wav once and, per preset, the guide with the pad at -12 and -18 dB. "0 dB" puts a
    // preset of median loudness (bright_100 steady RMS -19.3 dBFS, Phase 7 factory set) level with the guide
    // (RMS -20 dBFS); one fixed gain for all presets keeps their own level differences. The SONOVEIL_RENDER_*
    // overrides apply as in the normal renders (e.g. an FX preset under review on a given sound).
    if (argc > 2 && juce::String (argv[1]) == "--song")
    {
        constexpr double padReferenceRmsDb = -19.3;
        const juce::File outDir = juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]);
        const juce::String filter = argc > 3 ? juce::String (argv[3]) : juce::String();
        outDir.createDirectory();
        const auto song = sonoveil::song::make();
        const int total = (int) std::lround ((song.beats * 60.0 / song.bpm + tailSeconds) * sampleRate);
        const auto guide = sonoveil::song::renderGuide (song, sampleRate, total);
        writeWav (outDir.getChildFile ("00_guide_only.wav"), guide);
        juce::String md;
        md << "# In-song renders (Phase 7-2)\n\nGuide RMS " << sonoveil::song::guideRmsDb << " dBFS. Pad gain = guide - (" << padReferenceRmsDb
           << ") + offset. Sections (beat): ";
        for (const auto& [beat, name] : song.sections) md << name << " " << beat << ", ";
        md << "\n\n| Preset | Pad RMS dBFS (song) | Mix peak at -12 dB | Mix peak at -18 dB |\n|---|---|---|---|\n";
        const auto& presets = sonoveil::presets::factory();
        for (size_t pi = 0; pi < presets.size(); ++pi)
        {
            if (filter.isNotEmpty() && ! presets[pi].name.containsIgnoreCase (filter)) continue;
            SonoveilAudioProcessor proc;
            proc.setPlayConfigDetails (0, 2, sampleRate, blockSize);
            proc.prepareToPlay (sampleRate, blockSize);
            proc.loadFactoryPreset ((int) pi);
            if (! applyRenderEnv (proc)) return 1;
            proc.syncFx();
            int steadyFrom = 0, steadyTo = 0;
            auto pad = renderProgression (proc, song.pad, steadyFrom, steadyTo);
            const auto m = measure (pad, steadyFrom, steadyTo);
            const juce::File dir = outDir.getChildFile (juce::String (pi).paddedLeft ('0', 2) + " " + presets[pi].name);
            dir.createDirectory();
            md << "| " << presets[pi].name << " | " << juce::String (m.rmsDb, 1);
            for (const int offset : { -12, -18 })
            {
                juce::AudioBuffer<float> mix (guide);
                const float gain = (float) std::pow (10.0, (sonoveil::song::guideRmsDb - padReferenceRmsDb + offset) / 20.0);
                for (int ch = 0; ch < 2; ++ch) mix.addFrom (ch, 0, pad, ch, 0, std::min (total, pad.getNumSamples()), gain);
                writeWav (dir.getChildFile ("song_pad" + juce::String (offset) + "dB.wav"), mix);
                md << " | " << juce::String (toDb (mix.getMagnitude (0, mix.getNumSamples())), 1);
            }
            md << " |\n";
            std::printf ("song %s\n", presets[pi].name.toRawUTF8());
        }
        outDir.getChildFile ("song_summary.md").replaceWithText (md);
        return 0;
    }
    const juce::File outDir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "renders");
    const juce::String filter = argc > 2 ? juce::String (argv[2]) : juce::String();
    outDir.createDirectory();

    if (! sonoveil::presets::factoryErrors().isEmpty())
    {
        for (const auto& e : sonoveil::presets::factoryErrors()) std::fprintf (stderr, "preset error: %s\n", e.toRawUTF8());
        return 1;
    }

    const auto& presets = sonoveil::presets::factory();
    const auto progressions = sonoveil::fixtures::all();
    juce::String md;
    md << "# SONOVEIL render summary\n\n"
       << "Generated by `sonoveil_render` (" << juce::Time::getCurrentTime().toISO8601 (true) << "). 48 kHz / 24-bit, block " << blockSize
       << ", velocity 90. Steady region: 0.5 s .. end of the last chord. Tail: last 0.25 s after " << tailSeconds << " s.\n"
       << "Automatic checks only (PRESET_DESIGN §6): peak <= -3 dBFS; steady RMS within +-4 dB of the group median. "
       << "**These numbers do not mean a preset is approved; listening is required.**\n\n"
       << "| Preset | Fixture | Variant | Peak dBFS | RMS dBFS | Brightness Hz | Corr L/R | Mono loss dB | DC | Tail dBFS | Non-finite |\n|---|---|---|---|---|---|---|---|---|---|---|\n";

    std::vector<std::pair<juce::String, double>> brightRms; // for the loudness-spread check
    std::vector<std::pair<juce::String, double>> brightPeak;
    int failures = 0;
    for (size_t pi = 0; pi < presets.size(); ++pi)
    {
        const auto& preset = presets[pi];
        if (filter.isNotEmpty() && ! preset.name.containsIgnoreCase (filter)) continue;
        const juce::File presetDir = outDir.getChildFile (juce::String (pi).paddedLeft ('0', 2) + " " + preset.name);
        presetDir.createDirectory();
        for (const auto& prog : progressions)
        {
            // SONOVEIL_RENDER_FIXTURE="stabs_100": render only that fixture
            if (const char* only = std::getenv ("SONOVEIL_RENDER_FIXTURE"))
                if (juce::String (prog.id) != juce::String (only)) continue;
            for (int dry = 0; dry < 2; ++dry)
            {
                SonoveilAudioProcessor proc;
                proc.setPlayConfigDetails (0, 2, sampleRate, blockSize);
                proc.prepareToPlay (sampleRate, blockSize);
                proc.loadFactoryPreset ((int) pi);
                if (! applyRenderEnv (proc)) return 1;
                if (dry == 1) setParam (proc, "fx.bypassAll", 1.0f); // dry variant: every FX slot bypassed
                proc.syncFx(); // overrides may change slot types
                int steadyFrom = 0, steadyTo = 0;
                const auto buffer = renderProgression (proc, prog, steadyFrom, steadyTo);
                const auto m = measure (buffer, steadyFrom, steadyTo);
                const juce::String variant = dry ? "dry" : "wet";
                writeWav (presetDir.getChildFile (juce::String (prog.id) + (dry ? "_dry" : "") + ".wav"), buffer);
                md << "| " << preset.name << " | " << prog.id << " | " << variant << " | " << juce::String (m.peakDb, 1) << " | " << juce::String (m.rmsDb, 1)
                   << " | " << juce::String ((int) m.brightnessHz) << " | " << juce::String (m.correlation, 2) << " | " << juce::String (m.monoLossDb, 1) << " | " << juce::String (m.dc, 5)
                   << " | " << juce::String (m.tailDb, 1) << " | " << m.nonFinite << " |\n";
                if (m.nonFinite > 0) ++failures;
                if (std::string (prog.id) == "bright_100" && dry == 0 && preset.name != "Init")
                {
                    brightRms.push_back ({ preset.name, m.rmsDb });
                    brightPeak.push_back ({ preset.name, m.peakDb });
                }
            }
        }
        std::printf ("rendered %s\n", preset.name.toRawUTF8());
    }

    if (! brightRms.empty())
    {
        std::vector<double> values;
        for (const auto& v : brightRms) values.push_back (v.second);
        std::sort (values.begin(), values.end());
        const double median = values[values.size() / 2];
        md << "\n## Loudness / peak check (bright_100, wet)\nMedian steady RMS: " << juce::String (median, 1) << " dBFS.\n\n| Preset | RMS - median dB | Peak dBFS | Result |\n|---|---|---|---|\n";
        for (size_t i = 0; i < brightRms.size(); ++i)
        {
            const double diff = brightRms[i].second - median;
            const bool ok = std::abs (diff) <= 4.0 && brightPeak[i].second <= -3.0;
            if (! ok) ++failures;
            md << "| " << brightRms[i].first << " | " << juce::String (diff, 1) << " | " << juce::String (brightPeak[i].second, 1) << " | " << (ok ? "OK" : "**CHECK**") << " |\n";
        }
    }
    outDir.getChildFile ("summary.md").replaceWithText (md);
    std::printf ("summary: %s (%d check(s) failed)\n", outDir.getChildFile ("summary.md").getFullPathName().toRawUTF8(), failures);
    return failures == 0 ? 0 : 2;
}
