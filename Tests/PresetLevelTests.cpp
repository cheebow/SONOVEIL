// Preset Level (docs/DECISIONS.md D-088): the sound's own level trim, `preset.level`, -24 .. +24 dB.
//   - a plain gain after the engine (layers, every FX bus, a Limiter on the Master bus, Space Designer) and next to OUT,
//     before the safety ceiling and the output meter: 0 dB changes nothing, any other value scales the whole sound
//   - saved with a Full Sound preset and with the host state; absent (older presets / projects) = 0 dB
//   - kept through Motion / Space / FX / chain / slot / Sound-only loads; independent of OUT
//   - host automatable, not a modulation destination; registered last, version hint 2
#include "Core/FxTypes.h"
#include "Core/ParameterRegistry.h"
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "Presets/PresetLibrary.h"

#include <juce_core/juce_core.h>

#include <optional>

namespace
{
using namespace sonoveil;

constexpr const char* levelId = "preset.level";
constexpr const char* outId = "master.outputGainDb";
constexpr int blockSize = 256;

juce::String str (std::string_view s) { return juce::String (juce::CharPointer_UTF8 (s.data()), s.size()); }
float value (SonoveilAudioProcessor& p, const juce::String& id) { return p.apvts.getRawParameterValue (id)->load(); }
void set (SonoveilAudioProcessor& p, const juce::String& id, float physical)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (physical));
}

void prepare (SonoveilAudioProcessor& p)
{
    p.setPlayConfigDetails (0, 2, 48000.0, blockSize);
    p.prepareToPlay (48000.0, blockSize);
}

// A held chord through the real processBlock. `perBlock` runs before each block (automation).
juce::AudioBuffer<float> render (SonoveilAudioProcessor& p, int blocks, const std::function<void (int)>& perBlock = {})
{
    juce::AudioBuffer<float> all (2, blocks * blockSize), buffer (2, blockSize);
    juce::MidiBuffer midi;
    for (int b = 0; b < blocks; ++b)
    {
        midi.clear();
        if (b == 0)
            for (const int note : { 48, 55, 60, 64 }) midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);
        if (perBlock) perBlock (b);
        buffer.clear();
        p.processBlock (buffer, midi);
        for (int ch = 0; ch < 2; ++ch) all.copyFrom (ch, b * blockSize, buffer, ch, 0, blockSize);
    }
    return all;
}

float peakOf (const juce::AudioBuffer<float>& b, int from = 0) { return b.getMagnitude (from, b.getNumSamples() - from); }

// Largest |a - gain * b|, relative to the peak of gain * b.
float scaledDifference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b, float gain, int from = 0)
{
    float worst = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = from; i < a.getNumSamples(); ++i)
            worst = juce::jmax (worst, std::abs (a.getSample (ch, i) - gain * b.getSample (ch, i)));
    return worst / juce::jmax (1.0e-9f, gain * peakOf (b, from));
}

bool identical (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    for (int ch = 0; ch < 2; ++ch)
        if (std::memcmp (a.getReadPointer (ch), b.getReadPointer (ch), sizeof (float) * (size_t) a.getNumSamples()) != 0) return false;
    return true;
}

struct Watcher final : juce::AudioProcessorParameter::Listener
{
    explicit Watcher (juce::AudioProcessorParameter& p) : param (p) { param.addListener (this); }
    ~Watcher() override { param.removeListener (this); }
    void parameterValueChanged (int, float) override { ++changes; }
    void parameterGestureChanged (int, bool starting) override { ++(starting ? begins : ends); }
    juce::AudioProcessorParameter& param;
    int changes = 0, begins = 0, ends = 0;
};

ui::HostKnob* findKnob (juce::Component& root, const juce::String& paramId)
{
    if (auto* k = dynamic_cast<ui::HostKnob*> (&root))
        if (auto* p = dynamic_cast<juce::AudioProcessorParameterWithID*> (k->getParameter()); p != nullptr && p->paramID == paramId) return k;
    for (auto* child : root.getChildren())
        if (auto* found = findKnob (*child, paramId)) return found;
    return nullptr;
}

bool shownIn (const juce::Component& c, const juce::Component& root)
{
    for (auto* x = &c; x != nullptr; x = x->getParentComponent())
    {
        if (x == &root) return true; // the editor itself is not on the desktop in a test
        if (! x->isVisible()) return false;
    }
    return false;
}

class PresetLevelTests final : public juce::UnitTest
{
public:
    PresetLevelTests() : juce::UnitTest ("Preset Level", "presetlevel") {}

    void runTest() override
    {
        const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sonoveil-tests-" + juce::Uuid().toDashedString());
        SonoveilAudioProcessor::userLibraryRootOverride = root;

        beginTest ("the parameter: -24 .. +24 dB, default 0, automatable, not a modulation destination, registered last with version hint 2");
        {
            const auto* d = params::find (levelId);
            expect (d != nullptr);
            if (d == nullptr) return;
            expectEquals (str (d->name), juce::String ("Preset Level"));
            expectEquals (d->minValue, -24.0f);
            expectEquals (d->maxValue, 24.0f);
            expectEquals (d->defaultValue, 0.0f);
            expectEquals (str (d->unit), juce::String ("dB"));
            expect (d->kind == ParamKind::continuous && d->automatable && ! d->modulatable);
            expectEquals (d->versionHint, 2);
            expect (params::all().back().id == std::string_view (levelId), "appended at the end: the host order of the earlier parameters is unchanged");
            expect (params::all().front().id == params::masterOutputGain);
            int others = 0;
            for (const auto& o : params::all())
                if (o.id != std::string_view (levelId) && o.versionHint != 1) ++others;
            expectEquals (others, 0, "the parameters of the released versions keep version hint 1");

            SonoveilAudioProcessor p;
            auto* host = dynamic_cast<juce::RangedAudioParameter*> (p.getParameters().getLast());
            expect (host != nullptr && host->getParameterID() == levelId);
            if (host == nullptr) return;
            expectEquals (host->getVersionHint(), 2);
            expect (host->isAutomatable());
            expectEquals (host->getName (64), juce::String ("Preset Level"));
            expectEquals (host->getLabel(), juce::String ("dB"));
            expectWithinAbsoluteError (host->convertFrom0to1 (host->getDefaultValue()), 0.0f, 1.0e-6f);
            expectEquals (host->getDefaultValue(), 0.5f, "0 dB in the middle");
            expectEquals (host->getText (host->convertTo0to1 (-24.0f), 64), juce::String ("-24.0 dB"), "the lower end is a level, not silence");
            expectWithinAbsoluteError (host->convertFrom0to1 (host->getValueForText ("6 dB")), 6.0f, 1.0e-4f);
            expectWithinAbsoluteError (host->convertFrom0to1 (host->getValueForText ("-7.5")), -7.5f, 1.0e-4f);
            expectEquals (host->getValueForText ("999"), 1.0f);
            expectEquals (host->getValueForText ("-999 dB"), 0.0f);
            expectWithinAbsoluteError (value (p, levelId), 0.0f, 1.0e-6f, "a new instance (Init) starts at 0 dB");
        }

        beginTest ("the signal: positive and negative gain scale the finished sound (after every FX, a Master Limiter included)");
        {
            // a factory sound with its Space and FX, and a Limiter that is working on the Master bus
            auto make = [] (SonoveilAudioProcessor& p, float levelDb, float outDb) {
                p.loadFactoryPreset (5);
                const int slot = fx::firstSlot[fx::busMaster] + fx::slotsPerBus[(size_t) fx::busMaster] - 1; // the last Master slot
                set (p, str (fx::slotParamId (slot, "type")), (float) fx::Type::limiter);
                set (p, str (fx::slotParamId (slot, "on")), 1.0f);
                set (p, str (fx::slotParamId (slot, "p1")), 0.0f); // Ceiling -24 dB: it limits all the time
                set (p, levelId, levelDb);
                set (p, outId, outDb);
                p.syncFx();
                prepare (p);
            };
            const int blocks = 240, settled = 0; // the gain is set before prepareToPlay: no glide
            SonoveilAudioProcessor reference, again;
            make (reference, 0.0f, 0.0f);
            make (again, 0.0f, 0.0f);
            const auto ref = render (reference, blocks);
            expect (identical (ref, render (again, blocks)), "the render is repeatable (needed by the comparisons below)");
            const float refPeak = peakOf (ref);
            expect (refPeak > 1.0e-3f && refPeak < 0.25f, "audible, and limited: peak " + juce::String (refPeak));

            for (const float db : { 6.0f, 12.0f, 24.0f, -6.0f, -12.0f, -24.0f, 0.1f, -0.1f })
            {
                SonoveilAudioProcessor p;
                make (p, db, 0.0f);
                const auto out = render (p, blocks);
                const float gain = juce::Decibels::decibelsToGain (db);
                expect (scaledDifference (out, ref, gain, settled) < 2.0e-6f, juce::String (db) + " dB: not the same sound times the gain ("
                                                                                 + juce::String (scaledDifference (out, ref, gain, settled)) + ")");
                expectWithinAbsoluteError (juce::Decibels::gainToDecibels (peakOf (out) / refPeak), db, 0.001f);
            }

            // independent of OUT: the two gains multiply; either one alone does the same to the signal
            {
                SonoveilAudioProcessor both, outOnly, opposite;
                make (both, 6.0f, -9.0f);
                expect (scaledDifference (render (both, blocks), ref, juce::Decibels::decibelsToGain (-3.0f)) < 2.0e-6f, "Preset Level +6 dB and OUT -9 dB");
                make (outOnly, 0.0f, 6.0f);
                SonoveilAudioProcessor levelOnly;
                make (levelOnly, 6.0f, 0.0f);
                expect (scaledDifference (render (levelOnly, blocks), render (outOnly, blocks), 1.0f) < 2.0e-6f, "+6 dB by Preset Level = +6 dB by OUT");
                make (opposite, -12.0f, 12.0f);
                expect (scaledDifference (render (opposite, blocks), ref, 1.0f) < 2.0e-6f, "Preset Level -12 dB and OUT +12 dB cancel");
                SonoveilAudioProcessor silent;
                make (silent, 24.0f, -60.0f);
                expectEquals (peakOf (render (silent, blocks)), 0.0f, "OUT at -inf dB stays silent whatever the Preset Level");
            }
        }

        beginTest ("0 dB: the gain stage is exactly the OUT gain alone; the meter and the safety ceiling come after the Preset Level");
        {
            // without FX and without Space the output of one block is the engine's render times one gain: at 0 dB / 0 dB
            // that gain is exactly 1, so the samples must be bit-identical to those of OUT alone at any OUT value
            for (const float outDb : { 0.0f, -6.0f, 3.5f })
            {
                SonoveilAudioProcessor a, b;
                for (auto* p : { &a, &b })
                {
                    p->loadFactoryPreset (5);
                    set (*p, outId, outDb);
                }
                set (b, levelId, 5.0f);
                set (b, levelId, 0.0f); // back at 0 dB after an edit
                prepare (a);
                prepare (b);
                expect (identical (render (a, 60), render (b, 60)), "OUT " + juce::String (outDb) + " dB");
            }
            // meter: the peak the header shows is the peak of what the host receives
            for (const float db : { -12.0f, 0.0f, 12.0f })
            {
                SonoveilAudioProcessor p;
                p.loadFactoryPreset (5);
                set (p, levelId, db);
                prepare (p);
                (void) p.getPeak (0);
                (void) p.getPeak (1);
                const auto out = render (p, 120);
                const float l = p.getPeak (0), r = p.getPeak (1);
                expectEquals (l, out.getMagnitude (0, 0, out.getNumSamples()), "left meter at " + juce::String (db) + " dB");
                expectEquals (r, out.getMagnitude (1, 0, out.getNumSamples()), "right meter at " + juce::String (db) + " dB");
            }
            // ceiling: +24 dB and OUT +12 dB on a loud sound never pass +12 dBFS
            {
                SonoveilAudioProcessor p;
                p.loadFactoryPreset (5);
                for (const char* layer : { "layer.a.level", "layer.b.level" }) set (p, layer, 6.0f);
                set (p, levelId, 24.0f);
                set (p, outId, 12.0f);
                prepare (p);
                const auto out = render (p, 120);
                expect (peakOf (out) <= 4.0f, "peak " + juce::String (peakOf (out)));
                expect (peakOf (out) > 1.0f, "the test sound reaches the ceiling region");
            }
        }

        beginTest ("automation: a change glides (no step), ends at the new gain, and leaves OUT alone");
        {
            SonoveilAudioProcessor reference, automated;
            for (auto* p : { &reference, &automated })
            {
                p->loadFactoryPreset (5);
                set (*p, "fx.bypassAll", 1.0f);
                prepare (*p);
            }
            const int blocks = 200, changeAt = 100;
            auto* host = automated.apvts.getParameter (levelId);
            auto* outParam = automated.apvts.getParameter (outId);
            const float outBefore = outParam->getValue();
            const auto ref = render (reference, blocks);
            const auto out = render (automated, blocks, [&] (int b) { if (b == changeAt) host->setValueNotifyingHost (host->convertTo0to1 (-12.0f)); });
            expectEquals (outParam->getValue(), outBefore, "OUT moved with the Preset Level");
            const int at = changeAt * blockSize;
            juce::AudioBuffer<float> head (2, at), headRef (2, at);
            for (int ch = 0; ch < 2; ++ch) { head.copyFrom (ch, 0, out, ch, 0, at); headRef.copyFrom (ch, 0, ref, ch, 0, at); }
            expect (identical (head, headRef), "before the change");
            const float target = juce::Decibels::decibelsToGain (-12.0f);
            expect (scaledDifference (out, ref, target, at + 4800) < 1.0e-5f, "100 ms after the change: the new gain");
            // inside the glide the gain moves monotonically from 1 to the target (never a jump to it)
            float previous = 1.0f;
            bool monotonic = true, jumped = false;
            int measured = 0;
            for (int i = at; i < at + 960; ++i)
            {
                const float x = ref.getSample (0, i);
                if (std::abs (x) < 0.02f) continue;
                const float g = out.getSample (0, i) / x;
                monotonic = monotonic && g <= previous + 1.0e-3f && g >= target - 1.0e-3f;
                if (measured == 0 && g < 0.9f) jumped = true;
                previous = g;
                ++measured;
            }
            expect (measured > 50 && monotonic && ! jumped, "the gain glides over the smoothing time");
        }

        beginTest ("M10-RT: OUT to and from -inf dB glides (no silent stretch followed by a jump, no instant cut)");
        {
            // Before the fix, OUT leaving its minimum gave non-finite gains (the multiplicative smoother from 0), which the
            // output guard turned into silence: a fade-in stayed silent for as long as OUT kept moving, then jumped.
            const int blocks = 320, changeAt = 100;
            const float minDb = sonoveil::params::find (sonoveil::params::masterOutputGain)->minValue;
            SonoveilAudioProcessor reference;
            reference.loadFactoryPreset (5);
            set (reference, "fx.bypassAll", 1.0f);
            prepare (reference);
            const auto ref = render (reference, blocks);
            const int at = changeAt * blockSize;

            // the gain of `out` against the reference, where the reference is loud enough to measure it
            struct Gains { int measured = 0; float first = -1.0f, largestStep = 0.0f, lowest = 1.0e9f, highest = -1.0e9f; bool finite = true; };
            const auto gains = [&] (const juce::AudioBuffer<float>& out, int from, int to)
            {
                Gains g;
                float previous = 0.0f;
                for (int i = from; i < to; ++i)
                {
                    g.finite = g.finite && std::isfinite (out.getSample (0, i));
                    const float x = ref.getSample (0, i);
                    if (std::abs (x) < 0.02f) continue;
                    const float now = out.getSample (0, i) / x;
                    if (g.measured == 0) g.first = now; else g.largestStep = juce::jmax (g.largestStep, std::abs (now - previous));
                    g.lowest = juce::jmin (g.lowest, now);
                    g.highest = juce::jmax (g.highest, now);
                    previous = now;
                    ++g.measured;
                }
                return g;
            };
            const auto startAt = [&] (SonoveilAudioProcessor& p, float outDb)
            {
                p.loadFactoryPreset (5);
                set (p, "fx.bypassAll", 1.0f);
                set (p, outId, outDb);
                prepare (p);
            };

            {
                // one step from -inf dB to 0 dB: rises over the smoothing time (20 ms = 960 samples), then is the reference
                SonoveilAudioProcessor p;
                startAt (p, minDb);
                const auto out = render (p, blocks, [&] (int b) { if (b == changeAt) set (p, outId, 0.0f); });
                expectEquals (out.getMagnitude (0, at), 0.0f, "silent before the change");
                const auto g = gains (out, at, at + 960);
                expect (g.finite && g.measured > 50, "the glide can be measured");
                expect (g.first >= 0.0f && g.first < 0.2f, "starts from silence, first gain " + juce::String (g.first));
                expect (g.highest > 0.8f, "has risen within the smoothing time, highest gain " + juce::String (g.highest));
                expect (g.largestStep < 0.1f, "no jump, largest step " + juce::String (g.largestStep));
                expect (scaledDifference (out, ref, 1.0f, at + 4800) < 1.0e-5f, "100 ms after the change: the 0 dB gain");
            }
            {
                // a fade-in automated block by block (5.3 ms blocks, shorter than the smoothing time), over 100 blocks
                SonoveilAudioProcessor p;
                startAt (p, minDb);
                const int fadeBlocks = 100;
                const auto out = render (p, blocks, [&] (int b)
                {
                    if (b >= changeAt && b <= changeAt + fadeBlocks)
                        set (p, outId, minDb + (0.0f - minDb) * (float) (b - changeAt) / (float) fadeBlocks);
                });
                const auto early = gains (out, at + 10 * blockSize, at + 50 * blockSize);
                const auto whole = gains (out, at, at + (fadeBlocks + 10) * blockSize);
                expect (whole.finite && early.measured > 50, "the fade can be measured");
                expect (early.highest > 0.0f, "the fade is audible while OUT is still moving");
                expect (whole.largestStep < 0.1f, "no jump at the end of the fade, largest step " + juce::String (whole.largestStep));
                expect (scaledDifference (out, ref, 1.0f, at + (fadeBlocks + 20) * blockSize) < 1.0e-5f, "after the fade: the 0 dB gain");
            }
            {
                // 0 dB to -inf dB: falls over the smoothing time, then is exactly silent
                SonoveilAudioProcessor p;
                startAt (p, 0.0f);
                const auto out = render (p, blocks, [&] (int b) { if (b == changeAt) set (p, outId, minDb); });
                const auto g = gains (out, at, at + 960);
                expect (g.finite && g.measured > 50, "the glide can be measured");
                expect (g.first > 0.8f, "no instant cut, first gain " + juce::String (g.first));
                expect (g.largestStep < 0.1f, "no jump, largest step " + juce::String (g.largestStep));
                expectEquals (out.getMagnitude (at + 4800, blocks * blockSize - at - 4800), 0.0f, "100 ms after the change: silent");
            }
            {
                // -inf dB -> 0 dB -> -inf dB again before the first glide has ended: stays continuous, ends silent
                SonoveilAudioProcessor p;
                startAt (p, minDb);
                const auto out = render (p, blocks, [&] (int b) { if (b == changeAt) set (p, outId, 0.0f); if (b == changeAt + 1) set (p, outId, minDb); });
                const auto g = gains (out, at, at + 4 * 960);
                expect (g.finite && g.highest > 0.0f && g.highest < 0.9f && g.largestStep < 0.1f, "turned round inside the glide");
                expectEquals (out.getMagnitude (at + 4800, blocks * blockSize - at - 4800), 0.0f, "ends silent");
            }
        }

        beginTest ("host state: saved and restored; a state without the parameter (an older project) reads as 0 dB without a message");
        {
            SonoveilAudioProcessor a, b;
            a.loadFactoryPreset (9);
            set (a, levelId, -7.5f);
            set (a, outId, -3.0f);
            juce::MemoryBlock blob;
            a.getStateInformation (blob);
            b.setStateInformation (blob.getData(), (int) blob.getSize());
            expect (! b.lastStateWasRejected());
            expectWithinAbsoluteError (value (b, levelId), -7.5f, 1.0e-5f);
            expectWithinAbsoluteError (value (b, outId), -3.0f, 1.0e-5f);

            auto xml = juce::AudioProcessor::getXmlFromBinary (blob.getData(), (int) blob.getSize());
            expect (xml != nullptr);
            int removed = 0;
            if (xml != nullptr)
                if (auto* list = xml->getChildByName ("PARAMS"))
                    for (auto* e = list->getFirstChildElement(); e != nullptr;)
                    {
                        auto* next = e->getNextElement();
                        if (e->getStringAttribute ("id") == levelId) { list->removeChildElement (e, true); ++removed; }
                        e = next;
                    }
            expectEquals (removed, 1, "the state holds the parameter once");
            juce::MemoryBlock old;
            juce::AudioProcessor::copyXmlToBinary (*xml, old);
            SonoveilAudioProcessor c;
            set (c, levelId, 9.0f);
            c.setStateInformation (old.getData(), (int) old.getSize());
            expect (! c.lastStateWasRejected());
            expect (c.getLastStateMessage().isEmpty(), c.getLastStateMessage());
            expectWithinAbsoluteError (value (c, levelId), 0.0f, 1.0e-6f, "missing = 0 dB");
            expectWithinAbsoluteError (value (c, outId), -3.0f, 1.0e-5f);
            // every other parameter of the older state is read as before
            const auto descriptors = params::all();
            int different = 0;
            for (const auto& d : descriptors)
                if (d.id != std::string_view (levelId) && std::abs (value (c, str (d.id)) - value (a, str (d.id))) > 1.0e-5f * juce::jmax (1.0f, d.maxValue - d.minValue)) ++different;
            expectEquals (different, 0);
        }

        beginTest ("Full Sound presets: saved with the sound and restored by a load; presets without the value (every factory sound) load at 0 dB");
        {
            SonoveilAudioProcessor a;
            a.loadFactoryPreset (12);
            expect (! a.isPresetDirty());
            set (a, levelId, 4.5f);
            expect (a.isPresetDirty(), "the Preset Level is part of the sound: the edited mark");
            set (a, levelId, 0.0f);
            expect (! a.isPresetDirty());
            set (a, levelId, 4.5f);

            const auto captured = a.captureSound ("Level Sound");
            int entries = 0;
            for (const auto& e : captured.parameters)
                if (e.id == levelId) { ++entries; expectWithinAbsoluteError ((float) e.value, 4.5f, 1.0e-5f); }
            expectEquals (entries, 1);
            presets::Preset parsed;
            expectEquals (presets::parse (presets::toJson (captured), parsed), juce::String());

            SonoveilAudioProcessor b;
            set (b, levelId, -20.0f);
            expect (b.loadPreset (parsed));
            expectWithinAbsoluteError (value (b, levelId), 4.5f, 1.0e-5f, "restored from the preset");
            expect (! b.isPresetDirty());

            // through the user folder
            expectEquals (a.saveUserPreset ("Level Sound"), juce::String());
            SonoveilAudioProcessor c;
            const auto* saved = c.userLibrary().findByName ("Level Sound");
            expect (saved != nullptr);
            if (saved != nullptr)
            {
                expect (c.loadPreset (*saved));
                expectWithinAbsoluteError (value (c, levelId), 4.5f, 1.0e-5f);
            }

            // a preset written before the parameter existed: the same file without the entry
            auto older = captured;
            older.parameters.erase (std::remove_if (older.parameters.begin(), older.parameters.end(), [] (const auto& e) { return e.id == levelId; }), older.parameters.end());
            presets::Preset olderParsed;
            expectEquals (presets::parse (presets::toJson (older), olderParsed), juce::String());
            expect (c.loadPreset (olderParsed));
            expectWithinAbsoluteError (value (c, levelId), 0.0f, 1.0e-6f, "missing = 0 dB");
            expect (c.getLastLoadWarning().isEmpty(), c.getLastLoadWarning());

            // factory sounds: none carries the value (they are not re-levelled), each loads at 0 dB
            const auto& factory = presets::factory();
            expect (factory.size() > 100);
            int carrying = 0, notZero = 0;
            SonoveilAudioProcessor f;
            for (size_t i = 0; i < factory.size(); ++i)
            {
                for (const auto& e : factory[i].parameters)
                    if (e.id == levelId) ++carrying;
                set (f, levelId, 11.0f);
                f.loadFactoryPreset ((int) i);
                if (std::abs (value (f, levelId)) > 1.0e-6f) ++notZero;
            }
            expectEquals (carrying, 0);
            expectEquals (notZero, 0);

            // undo of a load brings the level of the sound before it back
            SonoveilAudioProcessor u;
            u.loadFactoryPreset (3);
            set (u, levelId, -5.0f);
            expect (u.loadPreset (presets::factory()[4])); // as the browser loads it: an undo point
            expectWithinAbsoluteError (value (u, levelId), 0.0f, 1.0e-6f);
            expect (u.canUndo());
            u.undo();
            expectWithinAbsoluteError (value (u, levelId), -5.0f, 1.0e-5f);
        }

        beginTest ("partial presets: Motion, Space, FX, chain, slot and Sound-only never carry or change the Preset Level; Sound's own neither");
        {
            using presets::Kind;
            SonoveilAudioProcessor source;
            source.loadFactoryPreset (17);
            set (source, levelId, 8.0f);
            for (const auto kind : { Kind::soundOnly, Kind::motion, Kind::space, Kind::fx, Kind::fxChain, Kind::fxSlot })
            {
                expect (! presets::kindOwnsParameter (kind, levelId), presets::kindId (kind) + " owns the Preset Level");
                const auto part = kind == Kind::fxChain ? source.captureFxChain (fx::busMaster, "Part")
                                : kind == Kind::fxSlot ? source.captureFxSlot (fx::firstSlot[fx::busMaster], "Part")
                                                       : source.captureSound ("Part", kind);
                for (const auto& e : part.parameters) expect (e.id != levelId, presets::kindId (kind) + " carries the Preset Level");

                SonoveilAudioProcessor p;
                p.loadFactoryPreset (30);
                set (p, levelId, -6.5f);
                expect (p.loadPreset (part), presets::kindId (kind) + ": " + p.getLastLoadWarning());
                expectWithinAbsoluteError (value (p, levelId), -6.5f, 1.0e-5f, presets::kindId (kind) + " changed the Preset Level");
            }
            expect (presets::kindOwnsParameter (Kind::fullSound, levelId));

            // a part file that names the parameter is not a valid part (as for any parameter outside its region)
            presets::Preset bad;
            expect (presets::parse (R"({"schemaVersion":1,"uuid":"x","kind":"motion","name":"Bad","payload":{"parameters":{"preset.level":3}}})", bad).isNotEmpty());

            // every factory Motion / Space / FX preset, and the sound's own parts coming back
            SonoveilAudioProcessor p;
            p.loadFactoryPreset (30);
            set (p, levelId, 3.25f);
            int loaded = 0, changed = 0;
            for (const auto kind : { Kind::motion, Kind::space, Kind::fx })
                for (const auto& part : presets::factoryOf (kind))
                {
                    if (! p.loadPreset (part)) continue;
                    ++loaded;
                    if (std::abs (value (p, levelId) - 3.25f) > 1.0e-5f) ++changed;
                }
            expect (loaded > 20, juce::String (loaded) + " factory parts loaded");
            expectEquals (changed, 0);
            for (const auto kind : { Kind::motion, Kind::space, Kind::fx })
            {
                expect (p.restoreSoundsOwn (kind));
                expectWithinAbsoluteError (value (p, levelId), 3.25f, 1.0e-5f, "Sound's own " + presets::kindId (kind));
            }
            expectEquals (p.getCurrentPresetName(), presets::factory()[30].name, "the sound keeps its name");
        }

        beginTest ("OUT and the Preset Level are separate parameters: moving one never moves the other");
        {
            SonoveilAudioProcessor p;
            p.loadFactoryPreset (7);
            set (p, outId, -4.0f);
            set (p, levelId, 10.0f);
            expectWithinAbsoluteError (value (p, outId), -4.0f, 1.0e-5f);
            set (p, outId, 2.0f);
            expectWithinAbsoluteError (value (p, levelId), 10.0f, 1.0e-5f);
            // OUT alone is not an edit of the sound (D-069); that rule is unchanged
            set (p, levelId, 0.0f);
            expect (! p.isPresetDirty());
        }

        beginTest ("UI: one Preset Level knob on Advanced > LAYERS (ALL LAYERS), at least S size; double-click = 0 dB as one gesture");
        {
            for (const bool minimum : { false, true })
            {
                SonoveilAudioProcessor p;
                std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
                auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
                if (minimum) ed.setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
                auto* knob = findKnob (ed, levelId);
                expect (knob != nullptr, "no knob for preset.level");
                if (knob == nullptr) return;
                expectEquals (knob->getCaption(), juce::String ("Preset Level"));
                ed.showPage (true);
                ed.getAdvancedPage().tabs.setCurrentTabIndex (0);
                expect (shownIn (*knob, ed), "not visible on Advanced > LAYERS");
                expect (ed.getAdvancedPage().isParentOf (knob));
                const int dial = juce::jmin (knob->slider.getWidth(), knob->slider.getHeight() - knob->slider.getTextBoxHeight());
                expect (dial >= ui::knobSize::S - 1, "dial " + juce::String (dial) + " px");
                expect (ed.getLocalBounds().contains (ed.getLocalArea (knob, knob->getLocalBounds())), "outside the editor");
                // it overlaps none of its siblings (the voice settings around it)
                for (auto* sibling : knob->getParentComponent()->getChildren())
                    if (sibling != knob && sibling->isVisible())
                        expect (! sibling->getBounds().intersects (knob->getBounds()), "overlaps " + sibling->getName() + " " + sibling->getBounds().toString());

                auto* host = p.apvts.getParameter (levelId);
                host->setValueNotifyingHost (host->convertTo0to1 (-9.0f));
                expectWithinAbsoluteError ((float) knob->slider.getValue(), -9.0f, 1.0e-4f, "the knob follows the parameter");
                expect (knob->slider.getTextFromValue (knob->slider.getValue()).contains ("dB"));
                {
                    Watcher w (*host);
                    const juce::MouseEvent click (juce::Desktop::getInstance().getMainMouseSource(), { 5.0f, 5.0f }, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                                  &knob->slider, &knob->slider, juce::Time::getCurrentTime(), { 5.0f, 5.0f }, juce::Time::getCurrentTime(), 2, false);
                    knob->slider.mouseDoubleClick (click);
                    expectWithinAbsoluteError (value (p, levelId), 0.0f, 1.0e-6f, "double-click = 0 dB");
                    expectEquals (w.begins, 1);
                    expectEquals (w.ends, 1);
                }
                // the header's OUT is still the output gain, and did not move
                auto* out = p.apvts.getParameter (outId);
                expectEquals (out->getValue(), out->getDefaultValue());
            }
        }

        root.deleteRecursively();
        SonoveilAudioProcessor::userLibraryRootOverride = juce::File();
    }
};

static PresetLevelTests presetLevelTests;

// OUT is the level in the mix (D-089): no preset carries it, no load changes it, the host state still does.
// A Full Sound saved up to 0.1.2 has an OUT entry: it becomes that preset's Preset Level.
class OutputGainAndPresetsTests final : public juce::UnitTest
{
public:
    OutputGainAndPresetsTests() : juce::UnitTest ("OUT is not part of a preset", "presetlevel") {}

    // A Full Sound as 0.1.2 wrote it: the captured sound with an OUT entry (and no Preset Level unless given).
    static presets::Preset olderPreset (SonoveilAudioProcessor& from, const juce::String& name, double outDb, std::optional<double> levelDb = {})
    {
        auto p = from.captureSound (name);
        p.uuid = juce::Uuid().toDashedString();
        p.parameters.erase (std::remove_if (p.parameters.begin(), p.parameters.end(), [] (const auto& e) { return e.id == levelId; }), p.parameters.end());
        if (levelDb) p.parameters.push_back ({ levelId, *levelDb });
        p.parameters.push_back ({ outId, outDb });
        return p;
    }
    static int count (const presets::Preset& p, const char* id)
    {
        int n = 0;
        for (const auto& e : p.parameters) if (e.id == id) ++n;
        return n;
    }
    static double entry (const presets::Preset& p, const char* id)
    {
        for (const auto& e : p.parameters) if (e.id == id) return e.value;
        return 0.0;
    }

    void runTest() override
    {
        const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sonoveil-tests-" + juce::Uuid().toDashedString());
        SonoveilAudioProcessor::userLibraryRootOverride = root;
        using presets::Kind;

        beginTest ("no kind owns OUT; a captured or saved Full Sound does not carry it; the parameter itself is unchanged");
        {
            for (const auto kind : { Kind::fullSound, Kind::soundOnly, Kind::motion, Kind::space, Kind::fx, Kind::fxChain, Kind::fxSlot })
                expect (! presets::kindOwnsParameter (kind, outId), presets::kindId (kind));
            SonoveilAudioProcessor p;
            p.loadFactoryPreset (8);
            set (p, outId, -9.0f);
            const auto captured = p.captureSound ("No Out");
            expectEquals (count (captured, outId), 0);
            expect (! presets::toJson (captured).contains (outId));
            expectEquals (p.saveUserPreset ("No Out"), juce::String());
            const auto* saved = p.userLibrary().findByName ("No Out");
            expect (saved != nullptr);
            if (saved != nullptr)
            {
                expectEquals (count (*saved, outId), 0);
                expect (! saved->file.loadFileAsString().contains (outId), "the file names OUT");
            }
            expectWithinAbsoluteError (value (p, outId), -9.0f, 1.0e-5f, "saving moved OUT");
            expect (! p.isPresetDirty());

            const auto* d = params::find (outId);
            expect (d != nullptr && params::all().front().id == std::string_view (outId));
            if (d != nullptr)
            {
                expectEquals (d->minValue, -60.0f);
                expectEquals (d->maxValue, 12.0f);
                expectEquals (d->defaultValue, 0.0f);
                expectEquals (d->versionHint, 1);
                expect (d->automatable);
            }
        }

        beginTest ("loads keep the current OUT: factory and user Full Sounds, stepping, Explore-like in-memory sounds, parts; undo and redo too");
        {
            SonoveilAudioProcessor p;
            set (p, outId, -4.0f);
            for (int i = 0; i < 20; ++i)
            {
                p.loadFactoryPreset (i * 6);
                expectWithinAbsoluteError (value (p, outId), -4.0f, 1.0e-5f, "factory " + juce::String (i * 6));
            }
            p.stepPreset (1);
            p.stepPreset (-1);
            expectWithinAbsoluteError (value (p, outId), -4.0f, 1.0e-5f, "stepping");
            SonoveilAudioProcessor other;
            other.loadFactoryPreset (40);
            set (other, outId, 7.0f);
            expect (p.loadPreset (other.captureSound ("In Memory")));
            expectWithinAbsoluteError (value (p, outId), -4.0f, 1.0e-5f, "a captured sound");
            for (const auto kind : { Kind::motion, Kind::space, Kind::fx })
                expect (p.loadPreset (presets::factoryOf (kind).front()));
            expectWithinAbsoluteError (value (p, outId), -4.0f, 1.0e-5f, "parts");

            // undo / redo of a load: the sound goes back, OUT stays as it is now
            expect (p.loadPreset (presets::factory()[3]));
            const auto before = p.getCurrentPresetName();
            expect (p.loadPreset (presets::factory()[50]));
            set (p, outId, 2.5f); // moved after the load
            p.undo();
            expectEquals (p.getCurrentPresetName(), before);
            expectWithinAbsoluteError (value (p, outId), 2.5f, 1.0e-5f, "undo");
            p.redo();
            expectEquals (p.getCurrentPresetName(), presets::factory()[50].name);
            expectWithinAbsoluteError (value (p, outId), 2.5f, 1.0e-5f, "redo");
        }

        beginTest ("a Full Sound saved up to 0.1.2: its OUT becomes its Preset Level (same loudness with OUT at 0 dB), once");
        {
            SonoveilAudioProcessor source;
            source.loadFactoryPreset (5);
            const auto older = olderPreset (source, "Older Sound", -6.0);
            expectEquals (count (older, outId), 1);

            // what 0.1.2 played after loading that preset: OUT -6 dB (no Preset Level)
            SonoveilAudioProcessor asBefore;
            asBefore.loadFactoryPreset (5);
            set (asBefore, outId, -6.0f);
            prepare (asBefore);
            const auto reference = render (asBefore, 120);

            // read as a file is read
            presets::Preset parsed;
            expectEquals (presets::parse (presets::toJson (older), parsed), juce::String());
            expectEquals (count (parsed, outId), 0, "the OUT entry is gone");
            expectEquals (count (parsed, levelId), 1);
            expectWithinAbsoluteError ((float) entry (parsed, levelId), -6.0f, 1.0e-6f);
            expect (parsed.warnings.isEmpty(), parsed.warnings.joinIntoString ("; "));

            SonoveilAudioProcessor now;
            expect (now.loadPreset (parsed));
            expectWithinAbsoluteError (value (now, outId), 0.0f, 1.0e-5f, "OUT untouched");
            expectWithinAbsoluteError (value (now, levelId), -6.0f, 1.0e-5f);
            expect (! now.isPresetDirty(), "the moved level is the preset's own");
            expect (now.getLastLoadWarning().isEmpty(), now.getLastLoadWarning());
            prepare (now);
            // (not bit for bit: OUT's "0 dB" is -0.0000014 dB after any load, in 0.1.2 too, so the two gain products
            // differ in the last bit)
            expect (scaledDifference (render (now, 120), reference, 1.0f) < 1.0e-6f, "the same sound as 0.1.2 played");

            // never twice: loading again, an in-memory preset that still names OUT, saving and loading the saved file
            expect (now.loadPreset (parsed));
            expectWithinAbsoluteError (value (now, levelId), -6.0f, 1.0e-5f, "loaded twice");
            expect (now.loadPreset (older));
            expectWithinAbsoluteError (value (now, levelId), -6.0f, 1.0e-5f, "the in-memory preset with its OUT entry");
            expectWithinAbsoluteError (value (now, outId), 0.0f, 1.0e-5f);
            expectEquals (count (older, outId), 1, "the caller's preset is not changed by a load");
            expectEquals (now.saveUserPreset ("Older Sound Resaved"), juce::String());
            SonoveilAudioProcessor later;
            const auto* resaved = later.userLibrary().findByName ("Older Sound Resaved");
            expect (resaved != nullptr);
            if (resaved != nullptr)
            {
                expect (! resaved->file.loadFileAsString().contains (outId));
                expect (later.loadPreset (*resaved));
                expectWithinAbsoluteError (value (later, levelId), -6.0f, 1.0e-5f, "after a save: still -6 dB, not -12");
                expectWithinAbsoluteError (value (later, outId), 0.0f, 1.0e-5f);
            }

            // the file on disk as 0.1.2 left it, found by the library
            auto onDisk = older;
            onDisk.name = "Older On Disk";
            if (resaved != nullptr)
            {
                const auto target = resaved->file.getSiblingFile ("Older On Disk" + resaved->file.getFileExtension());
                expect (target.replaceWithText (presets::toJson (onDisk)));
                expect (target.loadFileAsString().contains (outId));
                SonoveilAudioProcessor reader;
                reader.userLibrary().rescan();
                const auto* found = reader.userLibrary().findByName ("Older On Disk");
                expect (found != nullptr, "the older file is listed");
                if (found != nullptr)
                {
                    set (reader, outId, -3.0f);
                    expect (reader.loadPreset (*found));
                    expectWithinAbsoluteError (value (reader, levelId), -6.0f, 1.0e-5f);
                    expectWithinAbsoluteError (value (reader, outId), -3.0f, 1.0e-5f, "the project's OUT stays");
                    expect (target.loadFileAsString().contains (outId), "a load does not rewrite the file");
                }
            }
        }

        beginTest ("moving OUT into the Preset Level: added to the file's own level, kept in range with a note, nothing for 0 dB");
        {
            SonoveilAudioProcessor source;
            source.loadFactoryPreset (5);
            auto read = [this] (const presets::Preset& p) {
                presets::Preset parsed;
                expectEquals (presets::parse (presets::toJson (p), parsed), juce::String());
                return parsed;
            };
            auto both = read (olderPreset (source, "Both", -6.0, 2.0)); // a file of the build that had both
            expectWithinAbsoluteError ((float) entry (both, levelId), -4.0f, 1.0e-6f);
            expect (both.warnings.isEmpty());

            auto zero = read (olderPreset (source, "Zero", 0.0));
            expectEquals (count (zero, outId), 0);
            expectEquals (count (zero, levelId), 0, "OUT at 0 dB: no Preset Level is invented");
            auto nearly = read (olderPreset (source, "Nearly", -1.43051e-06, 3.0)); // the float a 0.1.2 load left behind
            expectWithinAbsoluteError ((float) entry (nearly, levelId), 3.0f, 1.0e-9f);

            auto quiet = read (olderPreset (source, "Quiet", -40.0));
            expectWithinAbsoluteError ((float) entry (quiet, levelId), -24.0f, 1.0e-6f);
            expectEquals (quiet.warnings.size(), 1);
            auto silent = read (olderPreset (source, "Silent", -60.0));
            expectWithinAbsoluteError ((float) entry (silent, levelId), -24.0f, 1.0e-6f);
            expect (silent.warnings.joinIntoString ("; ").contains ("-inf"), silent.warnings.joinIntoString ("; "));
            auto loud = read (olderPreset (source, "Loud", 12.0, 20.0));
            expectWithinAbsoluteError ((float) entry (loud, levelId), 24.0f, 1.0e-6f);
            expectEquals (loud.warnings.size(), 1);
            auto fits = read (olderPreset (source, "Fits", 12.0));
            expectWithinAbsoluteError ((float) entry (fits, levelId), 12.0f, 1.0e-6f);
            expect (fits.warnings.isEmpty());

            SonoveilAudioProcessor p;
            expect (p.loadPreset (quiet));
            expect (p.getLastLoadWarning().contains ("Preset Level"), p.getLastLoadWarning());
            expectWithinAbsoluteError (value (p, levelId), -24.0f, 1.0e-5f);

            // a value no preset may hold is refused as before, not moved
            presets::Preset refused;
            expect (presets::parse (presets::toJson (olderPreset (source, "Out Of Range", -80.0)), refused).isNotEmpty());
            expect (presets::parse (presets::toJson (olderPreset (source, "Level Out Of Range", -6.0, 40.0)), refused).isNotEmpty());
            // (a preset built in memory is not range-checked by a load, as before: its OUT is then simply not used)
            expect (p.loadPreset (olderPreset (source, "Out Of Range", 30.0)));
            expectWithinAbsoluteError (value (p, outId), 0.0f, 1.0e-5f);
            expectWithinAbsoluteError (value (p, levelId), 0.0f, 1.0e-5f);
            // a part never carried OUT and still may not
            presets::Preset bad;
            expect (presets::parse (R"({"schemaVersion":1,"uuid":"x","kind":"space","name":"Bad","payload":{"parameters":{"master.outputGainDb":-6}}})", bad).isNotEmpty());
            // factory sounds: none names OUT
            int naming = 0;
            for (const auto& f : presets::factory()) naming += count (f, outId);
            expectEquals (naming, 0);
        }

        beginTest ("the host state still carries OUT, and a project is restored exactly as saved (no move, no change of loudness)");
        {
            // new state: OUT and Preset Level round trip
            SonoveilAudioProcessor a, b;
            a.loadFactoryPreset (5);
            set (a, outId, -8.0f);
            set (a, levelId, 3.0f);
            juce::MemoryBlock blob;
            a.getStateInformation (blob);
            b.setStateInformation (blob.getData(), (int) blob.getSize());
            expectWithinAbsoluteError (value (b, outId), -8.0f, 1.0e-5f);
            expectWithinAbsoluteError (value (b, levelId), 3.0f, 1.0e-5f);

            // a project of 0.1.2 whose sound is a user preset saved with OUT -6 dB: the state has OUT -6 dB and no
            // Preset Level. The preset's file is still in the folder (with its OUT entry). Restoring the project
            // must give OUT -6 dB and Preset Level 0 dB - the loudness it had - not -6 and -6.
            SonoveilAudioProcessor maker;
            maker.loadFactoryPreset (5);
            expectEquals (maker.saveUserPreset ("Project Sound"), juce::String());
            const auto* saved = maker.userLibrary().findByName ("Project Sound");
            expect (saved != nullptr);
            if (saved == nullptr) return;
            auto fileAsOlder = olderPreset (maker, "Project Sound", -6.0);
            fileAsOlder.uuid = saved->uuid;
            expect (saved->file.replaceWithText (presets::toJson (fileAsOlder)));
            set (maker, outId, -6.0f); // what the 0.1.2 load did
            juce::MemoryBlock project;
            maker.getStateInformation (project);
            auto xml = juce::AudioProcessor::getXmlFromBinary (project.getData(), (int) project.getSize());
            expect (xml != nullptr);
            if (auto* list = xml->getChildByName ("PARAMS"))
                for (auto* e = list->getFirstChildElement(); e != nullptr;)
                {
                    auto* next = e->getNextElement();
                    if (e->getStringAttribute ("id") == levelId) list->removeChildElement (e, true);
                    e = next;
                }
            juce::MemoryBlock olderProject;
            juce::AudioProcessor::copyXmlToBinary (*xml, olderProject);

            SonoveilAudioProcessor reference;
            reference.loadFactoryPreset (5);
            set (reference, outId, -6.0f);
            prepare (reference);
            const auto wanted = render (reference, 120);

            SonoveilAudioProcessor opened;
            opened.userLibrary().rescan();
            opened.setStateInformation (olderProject.getData(), (int) olderProject.getSize());
            expect (! opened.lastStateWasRejected());
            expectEquals (opened.getCurrentPresetName(), juce::String ("Project Sound"));
            expectWithinAbsoluteError (value (opened, outId), -6.0f, 1.0e-5f, "OUT as the project saved it");
            expectWithinAbsoluteError (value (opened, levelId), 0.0f, 1.0e-6f, "no Preset Level is added to a project");
            prepare (opened);
            expect (identical (render (opened, 120), wanted), "the project sounds as it did");
            // saved again by the new version and reopened: still the same
            juce::MemoryBlock again;
            opened.getStateInformation (again);
            SonoveilAudioProcessor reopened;
            reopened.setStateInformation (again.getData(), (int) again.getSize());
            expectWithinAbsoluteError (value (reopened, outId), -6.0f, 1.0e-5f);
            expectWithinAbsoluteError (value (reopened, levelId), 0.0f, 1.0e-6f);
            // the documented remainder: the project's parameters differ from the preset as it is read now
            // (Preset Level 0 against the preset's -6 dB), so the sound shows as edited
            expect (opened.isPresetDirty(), "expected: the project keeps the level in OUT, the preset has it as Preset Level");
        }

        root.deleteRecursively();
        SonoveilAudioProcessor::userLibraryRootOverride = juce::File();
    }
};

static OutputGainAndPresetsTests outputGainAndPresetsTests;
} // namespace
