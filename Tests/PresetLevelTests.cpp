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
} // namespace
