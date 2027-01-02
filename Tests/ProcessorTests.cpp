#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

namespace
{
class ProcessorTests final : public juce::UnitTest
{
public:
    ProcessorTests() : juce::UnitTest ("Processor", "processor") {}

    void runTest() override
    {
        beginTest ("bus layouts: stereo out required, optional stereo sidechain");
        {
            SonoveilAudioProcessor p;
            juce::AudioProcessor::BusesLayout l;
            l.outputBuses.add (juce::AudioChannelSet::stereo());
            l.inputBuses.add (juce::AudioChannelSet::disabled());
            expect (p.checkBusesLayoutSupported (l));
            l.inputBuses.getReference (0) = juce::AudioChannelSet::stereo();
            expect (p.checkBusesLayoutSupported (l));
            l.inputBuses.getReference (0) = juce::AudioChannelSet::mono();
            expect (! p.checkBusesLayoutSupported (l));
            l.inputBuses.getReference (0) = juce::AudioChannelSet::disabled();
            l.outputBuses.getReference (0) = juce::AudioChannelSet::mono();
            expect (! p.checkBusesLayoutSupported (l));
            expectEquals (p.getTotalNumOutputChannels(), 2);
            expect (p.acceptsMidi() && ! p.producesMidi() && ! p.isMidiEffect());
        }

        beginTest ("finite, bounded output at every rate and variable block size; garbage input never leaks");
        for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
        {
            SonoveilAudioProcessor p;
            p.setPlayConfigDetails (0, 2, sr, 4096);
            p.prepareToPlay (sr, 4096);
            juce::Random rng (7);
            juce::AudioBuffer<float> buffer (2, 4096);
            for (int block : { 1, 7, 64, 256, 333, 512, 1024, 4096 })
            {
                juce::MidiBuffer midi;
                midi.addEvent (juce::MidiMessage::noteOn (1, 48 + (block % 24), (juce::uint8) 100), 0);
                midi.addEvent (juce::MidiMessage::noteOff (1, 60), block - 1);
                midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, block % 2 == 0 ? 127 : 0), block / 2);
                midi.addEvent (juce::MidiMessage::pitchWheel (1, 4000 + block), block / 3);
                // Garbage in the buffer must not leak out (host may pass stale data).
                buffer.setSize (2, block, false, false, true);
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < block; ++i) buffer.setSample (ch, i, rng.nextFloat() * 10.0f);
                buffer.setSample (0, 0, std::numeric_limits<float>::quiet_NaN());
                // automate output gain while processing
                p.getParameters()[0]->setValueNotifyingHost (rng.nextFloat());
                p.processBlock (buffer, midi);
                bool ok = true;
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < block; ++i)
                        ok = ok && std::isfinite (buffer.getSample (ch, i)) && std::abs (buffer.getSample (ch, i)) <= 4.0f;
                expect (ok, "rate " + juce::String (sr) + " block " + juce::String (block));
            }
            // the input garbage (sidechain bus is disabled) never reaches the output: idle = silence
            juce::MidiBuffer none;
            none.addEvent (juce::MidiMessage::allSoundOff (1), 0);
            for (int k = 0; k < 2000; ++k)
            {
                buffer.setSize (2, 256, false, false, true);
                p.processBlock (buffer, none);
                none.clear();
            }
            for (int k = 0; k < 4; ++k)
            {
                buffer.setSize (2, 256, false, false, true);
                for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 256; ++i) buffer.setSample (ch, i, 7.0f);
                p.processBlock (buffer, none);
            }
            expectEquals (buffer.getMagnitude (0, 256), 0.0f);
            p.releaseResources();
        }

        beginTest ("events of a 0-sample block are played in the next block; polyphonic aftertouch drives Aftertouch");
        {
            SonoveilAudioProcessor p;
            p.setPlayConfigDetails (0, 2, 48000.0, 512);
            p.prepareToPlay (48000.0, 512);
            juce::AudioBuffer<float> empty (2, 0), buffer (2, 512);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 0);
            p.processBlock (empty, midi);
            midi.clear();
            float peak = 0.0f;
            for (int k = 0; k < 20; ++k)
            {
                buffer.clear();
                p.processBlock (buffer, midi);
                peak = juce::jmax (peak, buffer.getMagnitude (0, 512));
            }
            expect (peak > 1.0e-3f, "the note of the empty block sounds");
            expectEquals (p.activeVoices.load(), 1);
            // key pressure: the hardest-pressed key; released keys no longer count
            midi.addEvent (juce::MidiMessage::noteOn (1, 64, (juce::uint8) 100), 0);
            midi.addEvent (juce::MidiMessage::aftertouchChange (1, 60, 100), 10);
            midi.addEvent (juce::MidiMessage::aftertouchChange (1, 64, 40), 20);
            buffer.clear();
            p.processBlock (buffer, midi);
            midi.clear();
            buffer.clear();
            p.processBlock (buffer, midi);
            expectWithinAbsoluteError (p.sourceMeters[(size_t) sonoveil::mod::aftertouch].load(), 100.0f / 127.0f, 0.02f);
            midi.addEvent (juce::MidiMessage::noteOff (1, 60), 0);
            buffer.clear();
            p.processBlock (buffer, midi);
            midi.clear();
            buffer.clear();
            p.processBlock (buffer, midi);
            expectWithinAbsoluteError (p.sourceMeters[(size_t) sonoveil::mod::aftertouch].load(), 40.0f / 127.0f, 0.02f);
            p.releaseResources();
        }

        beginTest ("editor: Simple/Advanced switch and resize do not change state");
        {
            SonoveilAudioProcessor p;
            juce::Random rng (3);
            for (auto* param : p.getParameters()) param->setValueNotifyingHost (rng.nextFloat());
            juce::MemoryBlock before;
            p.getStateInformation (before);
            {
                std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
                auto* sed = dynamic_cast<SonoveilAudioProcessorEditor*> (ed.get());
                expect (sed != nullptr);
                expectEquals (ed->getWidth(), SonoveilAudioProcessorEditor::defaultWidth);
                expectEquals (ed->getHeight(), SonoveilAudioProcessorEditor::defaultHeight);
                expect (! sed->isKeyboardShown(), "keyboard strip is Standalone-only");
                sed->showPage (true);
                expect (sed->isAdvancedVisible());
                ed->setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
                ed->setSize (2000, 1400);
                sed->showPage (false);
                expect (! sed->isAdvancedVisible());
            }
            juce::MemoryBlock after;
            p.getStateInformation (after);
            expect (before == after);
        }

        beginTest ("Standalone keyboard strip: MIDI notes light the keys (chords, channels, All Notes Off) and are not played twice; the wheels follow MIDI");
        {
            juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Standalone);
            SonoveilAudioProcessor p;
            juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);
            p.setPlayConfigDetails (0, 2, 48000.0, 512);
            p.prepareToPlay (48000.0, 512);
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            auto* sed = dynamic_cast<SonoveilAudioProcessorEditor*> (ed.get());
            expect (sed != nullptr && sed->isKeyboardShown());
            if (sed == nullptr) return;
            auto& keys = sed->getKeyboardState();
            juce::AudioBuffer<float> buffer (2, 512);
            // one block with these messages, then what the editor's timer does
            const auto play = [&] (std::initializer_list<juce::MidiMessage> messages) {
                juce::MidiBuffer m;
                int t = 0;
                for (const auto& message : messages) m.addEvent (message, t++);
                buffer.clear();
                p.processBlock (buffer, m);
                sed->showMidiOnKeyboard();
            };
            const auto block = [&] { juce::MidiBuffer m; buffer.clear(); p.processBlock (buffer, m); };
            const auto anyLit = [&] { for (int c = 1; c <= 16; ++c) for (int n = 0; n < 128; ++n) if (keys.isNoteOn (c, n)) return true; return false; };

            play ({ juce::MidiMessage::noteOn (2, 64, (juce::uint8) 100) });
            expect (keys.isNoteOn (2, 64));
            const int voices = p.activeVoices.load();
            expect (voices > 0);
            block();
            block();
            expectEquals (p.activeVoices.load(), voices, "a lit key is not played again");
            play ({ juce::MidiMessage::noteOff (2, 64) });
            expect (! keys.isNoteOn (2, 64));

            play ({ juce::MidiMessage::noteOn (1, 60, (juce::uint8) 90), juce::MidiMessage::noteOn (1, 64, (juce::uint8) 90), juce::MidiMessage::noteOn (1, 67, (juce::uint8) 90) });
            expect (keys.isNoteOn (1, 60) && keys.isNoteOn (1, 64) && keys.isNoteOn (1, 67));
            play ({ juce::MidiMessage::noteOff (1, 64), juce::MidiMessage::noteOn (1, 67, (juce::uint8) 0) });
            expect (keys.isNoteOn (1, 60) && ! keys.isNoteOn (1, 64) && ! keys.isNoteOn (1, 67));
            play ({ juce::MidiMessage::noteOn (3, 50, (juce::uint8) 90) });
            play ({ juce::MidiMessage::allNotesOff (1) });
            expect (! keys.isNoteOn (1, 60) && keys.isNoteOn (3, 50));
            play ({ juce::MidiMessage::allSoundOff (3) });
            expect (! anyLit());

            // a key held on screen stays down through MIDI for the same key
            keys.noteOn (1, 72, 0.8f);
            block();
            play ({ juce::MidiMessage::noteOn (1, 72, (juce::uint8) 90), juce::MidiMessage::noteOff (1, 72), juce::MidiMessage::allNotesOff (1) });
            expect (keys.isNoteOn (1, 72));
            keys.noteOff (1, 72, 0.0f);
            expect (! keys.isNoteOn (1, 72));

            // bypassed: the keys still follow the MIDI
            play ({ juce::MidiMessage::noteOn (1, 55, (juce::uint8) 90) });
            {
                juce::MidiBuffer m;
                m.addEvent (juce::MidiMessage::noteOff (1, 55), 0);
                p.processBlockBypassed (buffer, m);
                sed->showMidiOnKeyboard();
            }
            expect (! keys.isNoteOn (1, 55));

            // more than the queue holds between two timer calls: nothing stays lit
            {
                juce::MidiBuffer flood;
                for (int i = 0; i < 1500; ++i) flood.addEvent (juce::MidiMessage::noteOn (1, 30 + i % 60, (juce::uint8) 90), i % 512);
                for (int i = 0; i < 60; ++i) flood.addEvent (juce::MidiMessage::noteOff (1, 30 + i), 511);
                buffer.clear();
                p.processBlock (buffer, flood);
                sed->showMidiOnKeyboard();
                expect (! anyLit());
            }

            // the wheels follow MIDI pitch bend and CC 1 (the editor's timer takes the values for the wheels)
            {
                juce::MidiBuffer m;
                m.addEvent (juce::MidiMessage::pitchWheel (1, 16383), 0);
                m.addEvent (juce::MidiMessage::controllerEvent (1, 1, 127), 1);
                buffer.clear();
                p.processBlock (buffer, m);
                float bend = 0.0f, mod = 0.0f;
                expect (p.takeMidiPitchBend (bend) && bend > 0.99f);
                expect (p.takeMidiModWheel (mod) && mod > 0.99f);
                expect (! p.takeMidiPitchBend (bend) && ! p.takeMidiModWheel (mod), "taken once");
                play ({ juce::MidiMessage::pitchWheel (1, 8192), juce::MidiMessage::controllerEvent (1, 1, 0) });
                expect (! p.takeMidiPitchBend (bend) && ! p.takeMidiModWheel (mod), "the editor took the values");
            }

            // closing the editor clears the lit keys; notes received while it is closed are not shown by the next one
            play ({ juce::MidiMessage::noteOn (1, 48, (juce::uint8) 90) });
            expect (keys.isNoteOn (1, 48));
            ed.reset(); // `sed` and `keys` are gone from here on
            {
                // a note while no editor is open: the processor alone gets the block
                juce::MidiBuffer m;
                m.addEvent (juce::MidiMessage::noteOn (1, 49, (juce::uint8) 90), 0);
                buffer.clear();
                p.processBlock (buffer, m);
            }
            std::unique_ptr<juce::AudioProcessorEditor> next (p.createEditor());
            auto* nextEditor = dynamic_cast<SonoveilAudioProcessorEditor*> (next.get());
            expect (nextEditor != nullptr && nextEditor->isKeyboardShown());
            if (nextEditor == nullptr) return;
            auto& nextKeys = nextEditor->getKeyboardState();
            nextEditor->showMidiOnKeyboard(); // what its timer does
            expect (! nextKeys.isNoteOn (1, 48), "the note lit in the closed editor is not shown by the next one");
            expect (! nextKeys.isNoteOn (1, 49), "a note received while no editor was open is not shown by the next one");
            {
                // the next editor shows what comes from now on
                juce::MidiBuffer m;
                m.addEvent (juce::MidiMessage::noteOn (1, 50, (juce::uint8) 90), 0);
                buffer.clear();
                p.processBlock (buffer, m);
                nextEditor->showMidiOnKeyboard();
                expect (nextKeys.isNoteOn (1, 50));
                expect (! nextKeys.isNoteOn (1, 48) && ! nextKeys.isNoteOn (1, 49));
            }
        }

        beginTest ("plug-in: no keyboard strip, so MIDI notes are not queued for a display");
        {
            SonoveilAudioProcessor p;
            p.setPlayConfigDetails (0, 2, 48000.0, 512);
            p.prepareToPlay (48000.0, 512);
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            auto* sed = dynamic_cast<SonoveilAudioProcessorEditor*> (ed.get());
            expect (sed != nullptr && ! sed->isKeyboardShown());
            juce::AudioBuffer<float> buffer (2, 512);
            juce::MidiBuffer m;
            m.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 90), 0);
            p.processBlock (buffer, m);
            if (sed != nullptr) sed->showMidiOnKeyboard();
            if (sed != nullptr) expect (! sed->getKeyboardState().isNoteOn (1, 60));
        }
    }
};

static ProcessorTests processorTests;
} // namespace
