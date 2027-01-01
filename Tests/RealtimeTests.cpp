// The audio thread does not allocate or free (SPEC §2), also with long MIDI messages in the block
// (docs/PRE_RELEASE_QUALITY_REPORT.md §3.4).
//
// How allocations are seen: macOS calls `malloc_logger` for every malloc / calloc / realloc / free of
// the default allocator, whoever makes the call - operator new, a direct malloc inside a library, the
// C++ runtime. Replacing operator new alone would miss the direct calls (juce::MidiMessage uses malloc
// for messages longer than 8 bytes). What this does not see: locks, system calls, memory mapped
// directly with mmap / vm_allocate. Under AddressSanitizer / ThreadSanitizer the hook is not called;
// the test notices that and says so instead of passing blindly.
// Windows has no such hook: CheebowAudioKit's AllocationWatch counts there (operator new / delete, the program's own calls of
// the C runtime's allocation functions, and every HeapAlloc / HeapReAlloc / HeapFree of the C runtime, whoever called it).
#include "Core/ParameterRegistry.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

#include <atomic>

#if JUCE_WINDOWS
 #include <cheebow/testing/AllocationWatch.h>
 #include <optional>
#else
 #include <pthread.h>
#endif

#if JUCE_MAC
extern "C" void (*malloc_logger) (uint32_t type, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t result, uint32_t numHotFramesToSkip);
#endif

namespace
{
using namespace sonoveil;

#if JUCE_MAC
// Which thread is watched: an atomic pthread_t compared with pthread_self(), not a thread_local. The hook runs on every
// thread of the process, and a thread's first touch of a thread_local can itself allocate - inside the hook that recurses
// (a bus error in one CI run, Kit stage 6H-1; the same fault as in FXtend 0.1.4 and what CheebowAudioKit's AllocationWatch
// avoids). pthread_self() only reads the thread's register.
static_assert (std::atomic<pthread_t>::is_always_lock_free, "the watched thread must be read without a lock");
std::atomic<bool> watching { false };
std::atomic<pthread_t> watchedThread {};
std::atomic<int> heapEvents { 0 };

void countHeapEvent (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)
{
    if (watching.load (std::memory_order_relaxed) && pthread_equal (watchedThread.load (std::memory_order_relaxed), pthread_self()) != 0)
        heapEvents.fetch_add (1, std::memory_order_relaxed);
}

// Counts the heap calls made by this thread while it is alive.
struct HeapWatch
{
    HeapWatch()
    {
        heapEvents = 0;
        watchedThread.store (pthread_self(), std::memory_order_relaxed);
        previous = malloc_logger;
        malloc_logger = countHeapEvent;
        watching.store (true, std::memory_order_relaxed);
        active = true;
    }
    ~HeapWatch() { stop(); }
    int stop()
    {
        if (active)
        {
            watching.store (false, std::memory_order_relaxed);
            malloc_logger = previous;
            active = false;
        }
        return heapEvents.load();
    }
    void (*previous) (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t) = nullptr;
    bool active = false;
};

#endif

#if JUCE_WINDOWS
struct HeapWatch
{
    HeapWatch() { watch.emplace(); }
    int stop()
    {
        watch.reset();
        return cheebow::audio::test::AllocationWatch::count();
    }
    std::optional<cheebow::audio::test::AllocationWatch> watch;
};
#endif

#if JUCE_MAC || JUCE_WINDOWS
// Does the hook see operator new and a direct malloc here? (Not under the sanitizers.)
bool heapWatchWorks()
{
    int seen = 0;
    {
        HeapWatch watch;
        void* volatile direct = std::malloc (64);
        std::free (direct);
        seen = watch.stop();
    }
    int seenNew = 0;
    {
        HeapWatch watch;
        auto* volatile viaNew = new int[32];
        delete[] viaNew;
        seenNew = watch.stop();
    }
    return seen >= 2 && seenNew >= 2;
}
#endif

// A block of MIDI with everything the processor reads, and optionally long messages around it.
void fillMidi (juce::MidiBuffer& midi, int block, bool withLongMessages, const juce::MemoryBlock& sysex)
{
    midi.clear();
    const int phase = block % 32;
    if (withLongMessages) midi.addEvent (sysex.getData(), (int) sysex.getSize(), 0);
    if (phase == 0)
        for (const int note : { 48, 55, 60, 64 }) midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.7f), 3);
    if (phase == 4) midi.addEvent (juce::MidiMessage::pitchWheel (1, 9000), 10);
    if (phase == 6) midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, 90), 20);
    if (phase == 8) midi.addEvent (juce::MidiMessage::channelPressureChange (1, 70), 5);
    if (phase == 9) midi.addEvent (juce::MidiMessage::aftertouchChange (1, 60, 80), 6);
    if (phase == 10) midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 127), 0);
    if (withLongMessages) midi.addEvent (sysex.getData(), (int) sysex.getSize(), 40);
    if (phase == 20)
        for (const int note : { 48, 55, 60, 64 }) midi.addEvent (juce::MidiMessage::noteOff (1, note), 50);
    if (phase == 22) midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, 0), 0);
    if (phase == 30) midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
    if (withLongMessages)
    {
        const juce::uint8 songPosition[] = { 0xf2, 0x10, 0x20 }; // system common, 3 bytes: not a channel message
        midi.addEvent (songPosition, 3, 60);
        midi.addEvent (juce::MidiMessage::midiClock(), 61);
        midi.addEvent (sysex.getData(), (int) sysex.getSize(), 255);
    }
}

class RealtimeTests final : public juce::UnitTest
{
public:
    RealtimeTests() : juce::UnitTest ("Realtime", "realtime") {}

    void runTest() override
    {
        juce::MemoryBlock sysex (32 * 1024, true); // a long SysEx dump (F0 ... F7); a juce::MidiBuffer event holds up to 65534 bytes
        static_cast<juce::uint8*> (sysex.getData())[0] = 0xf0;
        static_cast<juce::uint8*> (sysex.getData())[sysex.getSize() - 1] = 0xf7;
        beginTest ("long SysEx and system messages in a block change nothing: notes, note-offs and their timing are the same");
        {
            juce::MidiBuffer probe;
            fillMidi (probe, 1, true, sysex);
            int longEvents = 0;
            for (const auto meta : probe)
                if (meta.numBytes == (int) sysex.getSize()) ++longEvents;
            expectEquals (longEvents, 3, "the test blocks really carry the long messages");
        }
        {
            auto render = [&] (bool withLongMessages) {
                SonoveilAudioProcessor p;
                p.setPlayConfigDetails (0, 2, 48000.0, 256);
                p.prepareToPlay (48000.0, 256);
                p.loadFactoryPreset (1);
                p.syncFx();
                juce::AudioBuffer<float> out (2, 256 * 96), buffer (2, 256);
                juce::MidiBuffer midi;
                for (int block = 0; block < 96; ++block)
                {
                    fillMidi (midi, block, withLongMessages, sysex);
                    buffer.clear();
                    p.processBlock (buffer, midi);
                    for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, block * 256, buffer, ch, 0, 256);
                }
                return out;
            };
            const auto plain = render (false), busy = render (true);
            expect (plain.getMagnitude (0, plain.getNumSamples()) > 1.0e-3f, "there is sound to compare");
            bool same = true;
            for (int ch = 0; ch < 2 && same; ++ch)
                same = std::memcmp (plain.getReadPointer (ch), busy.getReadPointer (ch), sizeof (float) * (size_t) plain.getNumSamples()) == 0;
            expect (same, "the output differs when long messages are present");
        }

       #if JUCE_WINDOWS
        beginTest ("Windows: the heap watch sees operator new and direct calls of malloc");
        expect (cheebow::audio::test::AllocationWatch::seesDirectHeapCalls() && heapWatchWorks(), "the heap calls would not be seen: the tests below prove nothing");
       #endif
       #if JUCE_MAC || JUCE_WINDOWS
        beginTest ("processBlock makes no heap call: every factory sound, long SysEx, block sizes from 0 to beyond the prepared size");
        if (! heapWatchWorks())
        {
            logMessage ("NOT CHECKED: the allocator hook is not called in this build (a sanitizer replaces the allocator)");
            expect (true); // the other tests of this file ran
        }
        else
        {
            const auto& factory = presets::factory();
            juce::StringArray offenders;
            int blocks = 0;
            for (size_t index = 0; index < factory.size(); ++index)
            {
                SonoveilAudioProcessor p;
                p.setPlayConfigDetails (0, 2, 48000.0, 256);
                p.prepareToPlay (48000.0, 256);
                p.loadFactoryPreset ((int) index);
                p.syncFx();
                // everything the blocks need exists before the watch starts
                juce::AudioBuffer<float> buffer (2, 1024);
                std::vector<juce::MidiBuffer> midi (24);
                for (int block = 0; block < (int) midi.size(); ++block) fillMidi (midi[(size_t) block], block * 2, true, sysex);
                const int sizes[] = { 256, 256, 0, 64, 256, 1, 255, 256, 1024, 256, 17, 256 }; // 1024: four times the prepared block
                int events = 0;
                {
                    HeapWatch watch;
                    for (int block = 0; block < (int) midi.size(); ++block)
                    {
                        const int n = sizes[(size_t) block % std::size (sizes)];
                        juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), 2, n);
                        p.processBlock (view, midi[(size_t) block]);
                    }
                    events = watch.stop();
                }
                blocks += (int) midi.size();
                if (events != 0) offenders.add (factory[index].name + " (" + juce::String (events) + ")");
                // parameters moved and the FX structure changed from the message thread, then watched again:
                // the audio thread takes the new units and hands the old ones back without freeing them
                p.loadFactoryPreset ((int) ((index + 37) % factory.size()));
                p.syncFx();
                {
                    HeapWatch watch;
                    for (int block = 0; block < 8; ++block)
                    {
                        juce::AudioBuffer<float> view (buffer.getArrayOfWritePointers(), 2, 256);
                        p.processBlock (view, midi[(size_t) block]);
                    }
                    events = watch.stop();
                }
                if (events != 0) offenders.add (factory[index].name + " after a preset change (" + juce::String (events) + ")");
            }
            expect (offenders.isEmpty(), "heap calls on the audio thread: " + offenders.joinIntoString (", "));
            expect (blocks > 1000);
        }

        beginTest ("more MIDI than a block can carry makes no heap call, empty blocks included (D-100)");
        if (heapWatchWorks())
        {
            SonoveilAudioProcessor p;
            p.setPlayConfigDetails (0, 2, 48000.0, 256);
            p.prepareToPlay (48000.0, 256);
            juce::AudioBuffer<float> buffer (2, 256), empty (2, 0);
            juce::MidiBuffer midi;
            for (int i = 0; i < 9000; ++i) midi.addEvent (juce::MidiMessage::noteOn (1, i % 128, (juce::uint8) (i % 3 == 0 ? 0 : 90)), i / 64);
            int events = 0;
            {
                HeapWatch watch;
                p.processBlock (empty, midi);
                p.processBlock (buffer, midi);
                p.processBlock (empty, midi);
                p.processBlock (buffer, midi);
                events = watch.stop();
            }
            expectEquals (events, 0);
        }
        else
            expect (true);

        beginTest ("the bypassed block and the tail query make no heap call");
        if (heapWatchWorks())
        {
            SonoveilAudioProcessor p;
            p.setPlayConfigDetails (0, 2, 48000.0, 256);
            p.prepareToPlay (48000.0, 256);
            juce::AudioBuffer<float> buffer (2, 256);
            juce::MidiBuffer midi;
            fillMidi (midi, 0, true, sysex);
            int events = 0;
            {
                HeapWatch watch;
                p.processBlockBypassed (buffer, midi);
                (void) p.getTailLengthSeconds();
                p.reset();
                events = watch.stop();
            }
            expectEquals (events, 0);
        }
        else
            expect (true);
       #endif
    }
};

RealtimeTests realtimeTests;
} // namespace
