#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

#include <array>
#include <atomic>
#include <bitset>

// Lights the on-screen keyboard for notes that arrive as MIDI (an external keyboard in the Standalone, the host's
// notes in a plug-in). The rules are POLYBRISK's (src/PluginProcessor.cpp, showExternalNotesOnKeyboard, ee57593);
// the series spec is the Kit's docs/DESIGN_SYSTEM.md, "シンセサイザーの画面鍵盤とホイール" (D-108). The same code is in
// FMLUME and SONOVEIL (Source/Plugin/KeyboardDisplayFeed.h).
//
// Threads: push() is the audio thread (no allocation, no lock, no wait; one writer). Everything else is the message
// thread (one reader). The two meet only in a fixed lock-free queue and two atomics.
//
//  - Only incoming MIDI is shown. Notes made inside the synth (the arpeggiator) are not.
//  - Showing a note is not playing it: while show() feeds MidiKeyboardState, isShowing() is true, and the
//    keyboard listener must not send that note to the audio thread (no double notes).
//  - A key held on screen keeps its state: MIDI Note Off / All Notes Off / All Sound Off only clear keys that MIDI lit
//    and the screen does not hold (MidiKeyboardState sends no Note Off for a key it thinks is up, so clearing a held
//    key would leave its sound on after the mouse lets go).
//  - If the queue was full (the display was not read for a long time) the MIDI-lit keys are cleared after the queued
//    events are shown, so no key stays lit because its Note Off was dropped.
class KeyboardDisplayFeed
{
public:
    // Audio thread. Note On / Note Off / All Notes Off (CC 123) / All Sound Off (CC 120); anything else is ignored.
    void push (const juce::uint8* data, int numBytes) noexcept
    {
        if (numBytes != 3 || ! active.load (std::memory_order_acquire))
            return;
        const int status = data[0] & 0xf0;
        if (! (status == 0x90 || status == 0x80 || (status == 0xb0 && (data[1] == 123 || data[1] == 120))))
            return;
        const auto scope = fifo.write (1);
        if (scope.blockSize1 + scope.blockSize2 < 1)
        {
            overflow.store (true, std::memory_order_release);
            return;
        }
        queue[(size_t) (scope.blockSize1 > 0 ? scope.startIndex1 : scope.startIndex2)] = { { data[0], data[1], data[2] } };
    }

    // Message thread: a keyboard starts showing (an editor opened). Forgets what an earlier keyboard showed.
    void start (juce::MidiKeyboardState& state)
    {
        stop (state);
        { const auto scope = fifo.read (fifo.getNumReady()); } // discard: queued while nobody showed them
        overflow.store (false, std::memory_order_relaxed);
        screenHeld = {};
        active.store (true, std::memory_order_release);
    }

    // Message thread: the keyboard goes (the editor closes). Clears the keys that MIDI lit.
    void stop (juce::MidiKeyboardState& state)
    {
        active.store (false, std::memory_order_release);
        const juce::ScopedValueSetter<bool> showingNow (showing, true);
        for (int channel = 1; channel <= 16; ++channel)
            releaseChannel (state, channel);
    }

    // Message thread (a timer): shows what the audio thread received since the last call.
    void show (juce::MidiKeyboardState& state)
    {
        const juce::ScopedValueSetter<bool> showingNow (showing, true);
        const bool dropped = overflow.exchange (false, std::memory_order_acquire); // before reading: see the class comment
        const auto scope = fifo.read (fifo.getNumReady());
        const auto take = [&] (int start, int size) {
            for (int i = 0; i < size; ++i)
            {
                const auto& m = queue[(size_t) (start + i)];
                const juce::MidiMessage message (m.bytes[0], m.bytes[1], m.bytes[2]);
                const int channel = message.getChannel();
                if (message.isAllNotesOff() || message.isAllSoundOff())
                    releaseChannel (state, channel);
                else if (message.isNoteOn())
                {
                    lit[(size_t) (channel - 1)].set ((size_t) message.getNoteNumber());
                    state.processNextMidiEvent (message);
                }
                else if (message.isNoteOff())
                    releaseKey (state, channel, message.getNoteNumber());
            }
        };
        take (scope.startIndex1, scope.blockSize1);
        take (scope.startIndex2, scope.blockSize2);
        if (dropped)
            for (int channel = 1; channel <= 16; ++channel)
                releaseChannel (state, channel);
    }

    // Message thread, for the keyboard listener: true while show() / stop() change the state (not played on screen).
    bool isShowing() const noexcept { return showing; }
    // Message thread, for the keyboard listener: keys pressed and released on screen.
    void screenKeyDown (int channel, int note) noexcept { screenHeld[(size_t) ((channel - 1) & 15)].set ((size_t) (note & 127)); }
    void screenKeyUp (int channel, int note) noexcept { screenHeld[(size_t) ((channel - 1) & 15)].reset ((size_t) (note & 127)); }

private:
    void releaseKey (juce::MidiKeyboardState& state, int channel, int note)
    {
        const auto c = (size_t) ((channel - 1) & 15), n = (size_t) (note & 127);
        lit[c].reset (n);
        if (! screenHeld[c].test (n))
            state.processNextMidiEvent (juce::MidiMessage::noteOff (channel, note));
    }

    void releaseChannel (juce::MidiKeyboardState& state, int channel)
    {
        for (int note = 0; note < 128; ++note)
            if (lit[(size_t) ((channel - 1) & 15)].test ((size_t) note))
                releaseKey (state, channel, note);
    }

    struct ShortMidi { juce::uint8 bytes[3]; };
    static constexpr int capacity = 1024; // holds 1023 (AbstractFifo keeps one free)
    juce::AbstractFifo fifo { capacity };
    std::array<ShortMidi, capacity> queue {};
    std::atomic<bool> overflow { false }, active { false };

    bool showing = false;                         // message thread
    std::array<std::bitset<128>, 16> lit;         // message thread: keys MIDI lit (per channel)
    std::array<std::bitset<128>, 16> screenHeld;  // message thread: keys held on screen (per channel)
};
