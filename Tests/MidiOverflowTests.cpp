// More MIDI than one block can carry (docs/DECISIONS.md D-100): the processor hands the engine at most maxEvents (4096) events a
// block. Up to that number every event is played where it was; beyond it nothing may keep sounding and what comes after must play.
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

#include <vector>

namespace
{
constexpr int blockSize = 512;
constexpr int limit = 4096; // SonoveilAudioProcessor::maxEvents

struct Rig
{
    Rig()
    {
        set ("layer.a.amp.release", 0.02f);
        p.setPlayConfigDetails (0, 2, 48000.0, blockSize);
        p.prepareToPlay (48000.0, blockSize);
        p.setUiPitchBend (0.0f);
        p.setUiModWheel (0.0f);
        run(); // the first block sends the on-screen wheels
    }
    void set (const juce::String& id, float physical)
    {
        for (auto* parameter : p.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter))
                if (ranged->paramID == id) { ranged->setValueNotifyingHost (ranged->convertTo0to1 (physical)); return; }
        jassertfalse;
    }
    // one block; returns its left channel
    std::vector<float> run (const juce::MidiBuffer& events = {}, int samples = blockSize)
    {
        juce::AudioBuffer<float> buffer (2, samples);
        buffer.clear();
        auto midi = events;
        p.processBlock (buffer, midi);
        return samples > 0 ? std::vector<float> (buffer.getReadPointer (0), buffer.getReadPointer (0) + samples) : std::vector<float>();
    }
    void flush (const juce::MidiBuffer& events) { run (events, 0); } // what a host sends in an empty block
    int voicesAfter (double seconds)
    {
        for (int i = 0; i < (int) (seconds * 48000.0 / blockSize); ++i) run();
        return p.activeVoices.load();
    }
    SonoveilAudioProcessor p;
};

using M = juce::MidiMessage;
M on (int note) { return M::noteOn (1, note, (juce::uint8) 100); }
M off (int note) { return M::noteOff (1, note); }
M pedal (bool down) { return M::controllerEvent (1, 64, down ? 127 : 0); }

// `count` events that change nothing one can hear
void fill (juce::MidiBuffer& midi, int count, int position = 0)
{
    for (int i = 0; i < count; ++i) midi.addEvent (M::pitchWheel (1, 8192), position);
}
juce::MidiBuffer single (const M& m, int position = 0) { juce::MidiBuffer b; b.addEvent (m, position); return b; }

class MidiOverflowTests final : public juce::UnitTest
{
public:
    MidiOverflowTests() : juce::UnitTest ("MIDI overflow", "processor") {}

    // after whatever happened: nothing hangs, and a new note plays and ends like any other
    void expectRecovered (Rig& r, const juce::String& what)
    {
        expectEquals (r.voicesAfter (2.0), 0, what + ": nothing keeps sounding");
        r.run (single (on (72)));
        expectEquals (r.p.activeVoices.load(), 1, what + ": a new note plays");
        r.run (single (off (72)));
        expectEquals (r.voicesAfter (2.0), 0, what + ": and ends with its Note Off (the pedal is not stuck)");
    }

    void runTest() override
    {
        beginTest ("the last event of 4095, 4096 and 4097 releases the note: Note Off, pedal, All Notes Off, All Sound Off");
        for (const int total : { limit - 1, limit, limit + 1, limit + 500 })
            for (int kind = 0; kind < 4; ++kind)
            {
                Rig r;
                if (kind == 1) r.run (single (pedal (true)));
                r.run (single (on (60)));
                if (kind == 1) r.run (single (off (60)));
                expectEquals (r.voicesAfter (0.2), 1);
                juce::MidiBuffer midi;
                fill (midi, total - 1, 100);
                midi.addEvent (kind == 0 ? off (60) : kind == 1 ? pedal (false) : kind == 2 ? M::allNotesOff (1) : M::allSoundOff (1), 300);
                r.run (midi);
                expectRecovered (r, juce::String (total) + " events, kind " + juce::String (kind));
            }

        beginTest ("up to the limit the output is, sample for sample, the one without the filler events");
        for (const int total : { limit - 1, limit })
        {
            Rig full, plain;
            juce::MidiBuffer notes, crowded;
            for (auto* m : { &notes, &crowded })
            {
                m->addEvent (on (60), 10);
                m->addEvent (on (64), 200);
                m->addEvent (off (60), 400);
            }
            fill (crowded, total - 3, 200); // a bend that does not move, where a note already is
            expectEquals (crowded.getNumEvents(), total);
            bool same = full.run (crowded) == plain.run (notes);
            for (int i = 0; i < 20; ++i) same = same && full.run() == plain.run();
            expect (same, juce::String (total));
            expectEquals (full.p.activeVoices.load(), 1);
        }

        beginTest ("the first event beyond the limit: what was playing before it is played up to there");
        {
            Rig over, plain;
            over.run (single (on (60)));
            plain.run (single (on (60)));
            juce::MidiBuffer midi;
            fill (midi, limit, 0);
            midi.addEvent (off (60), 300);
            const auto a = over.run (midi), b = plain.run (single (off (60), 300));
            expect (a == b, "one Note Off too many: released exactly where it was");
        }

        beginTest ("the state of the controllers after an overflow is the last one received");
        {
            Rig r;
            juce::MidiBuffer midi;
            fill (midi, limit, 0);
            midi.addEvent (M::controllerEvent (1, 1, 127), 100);
            midi.addEvent (pedal (true), 110);
            midi.addEvent (M::channelPressureChange (1, 127), 120);
            r.run (midi);
            r.run();
            expectWithinAbsoluteError (r.p.sourceMeters[(size_t) sonoveil::mod::modWheel].load(), 1.0f, 0.01f);
            expectWithinAbsoluteError (r.p.sourceMeters[(size_t) sonoveil::mod::aftertouch].load(), 1.0f, 0.05f);
            r.run (single (on (60)));
            r.run (single (off (60)));
            expectEquals (r.voicesAfter (0.5), 1, "the pedal is down");
            r.run (single (pedal (false)));
            expectRecovered (r, "pedal up");
        }

        beginTest ("empty blocks: 4095, 4096 and 4097 events carried over, also in several blocks");
        for (const int total : { limit - 1, limit, limit + 1, 3 * limit })
            for (const int blocks : { 1, 3 })
                for (const bool withPedal : { false, true })
                {
                    Rig r;
                    if (withPedal) r.run (single (pedal (true)));
                    r.run (single (on (60)));
                    if (withPedal) r.run (single (off (60)));
                    for (int b = 0; b < blocks; ++b)
                    {
                        juce::MidiBuffer midi;
                        fill (midi, total / blocks + (b == 0 ? total % blocks : 0) - (b == blocks - 1 ? 1 : 0));
                        if (b == blocks - 1) midi.addEvent (withPedal ? pedal (false) : off (60), 0);
                        r.flush (midi);
                    }
                    expectRecovered (r, juce::String (total) + " carried in " + juce::String (blocks) + (withPedal ? ", pedal" : ", note off"));
                }

        beginTest ("empty blocks: a note that arrives after the overflow plays, in the same block and in the next");
        {
            Rig r;
            r.run (single (on (60)));
            juce::MidiBuffer midi;
            fill (midi, limit + 10);
            midi.addEvent (off (60), 0);
            midi.addEvent (on (67), 0);
            r.flush (midi);
            r.run (single (on (71), 20));
            r.voicesAfter (1.0);
            expectEquals (r.p.activeVoices.load(), 2, "the two new notes, not the old one");
            r.run (single (off (67)));
            r.run (single (off (71)));
            expectRecovered (r, "after both");
        }

        beginTest ("carried events and a full block: a release beyond the limit is not lost");
        {
            Rig r;
            r.run (single (on (60)));
            juce::MidiBuffer carried, midi;
            fill (carried, 10);
            fill (midi, limit - 10, 0);
            midi.addEvent (off (60), 50);
            r.flush (carried);
            r.run (midi);
            expectRecovered (r, "10 + 4086 + the Note Off");
        }

        beginTest ("the on-screen wheels and keys take places of their own in a full block");
        for (const bool empty : { false, true })
        {
            Rig r;
            r.run (single (on (60)));
            r.p.pushUiNote (64, 0.8f, true);
            r.run();
            expectEquals (r.p.activeVoices.load(), 2);
            r.p.setUiPitchBend (0.5f);
            r.p.setUiModWheel (0.75f);
            r.p.pushUiNote (64, 0.0f, false);
            juce::MidiBuffer midi;
            fill (midi, limit - 1, 0);
            midi.addEvent (off (60), 0);
            if (empty) r.flush (midi);
            else r.run (midi);
            r.run();
            expectWithinAbsoluteError (r.p.sourceMeters[(size_t) sonoveil::mod::modWheel].load(), 0.75f, 0.01f);
            expectRecovered (r, empty ? "empty block" : "full block");
        }

        beginTest ("Chord Smoothing and Arp-free chords: an overflow releases the whole chord, the next chord plays");
        {
            Rig r;
            r.set ("voice.chordSmooth", 1.0f);
            r.set ("voice.chordSmoothTime", 300.0f);
            juce::MidiBuffer chord, midi;
            for (const int n : { 48, 55, 60, 64 }) chord.addEvent (on (n), 0);
            r.run (chord);
            expectEquals (r.voicesAfter (0.2), 4);
            fill (midi, limit, 0);
            for (const int n : { 48, 55, 60, 64 }) midi.addEvent (off (n), 10);
            r.run (midi);
            expectEquals (r.voicesAfter (2.0), 0);
            r.run (chord);
            expectEquals (r.voicesAfter (0.2), 4, "the next chord");
            r.run (single (M::allNotesOff (1)));
            expectRecovered (r, "chord");
        }

        beginTest ("a host block longer than the engine's: the release lands in its own piece");
        {
            Rig r;
            r.run (single (on (60)));
            juce::MidiBuffer midi;
            fill (midi, limit, 0);
            midi.addEvent (off (60), 3 * blockSize + 17);
            r.run (midi, 4 * blockSize);
            expectRecovered (r, "long block");
        }
    }
};

MidiOverflowTests midiOverflowTests;
} // namespace
