// KNOWN ISSUE, UNSOLVED (L-1): a data race on JUCE 9.0.6's latency.
//
// juce::AudioProcessor::latencySamples is a plain int. setLatencySamples() writes it, getLatencySamples()
// reads it, neither is synchronised, and getLatencySamples() is not virtual. SONOVEIL writes it only inside
// its state lock, but the plug-in wrapper and the host read it without (docs/JUCE_LATENCY_THREAD_SAFETY.md,
// docs/PRE_RELEASE_HOST_NOTIFICATION_FINAL_REVIEW.md §2). JUCE is not patched here; the issue is for JUCE.
//
// These runs are NOT part of the test suite: nothing here is a UnitTest, `sonoveil_tests` without arguments
// and every category run leave them out, and they assert nothing about the race. They exist so that
// ThreadSanitizer can show whether the race is still there, e.g. after a JUCE update:
//
//     scripts/verify_juce_latency_race.sh        (builds with -fsanitize=thread in a folder of its own)
//     sonoveil_tests --known-issue <case>        (in a ThreadSanitizer build)
//
//   wrapper-read            X1: two threads apply sounds with different latencies; a listener reads the latency
//                           when it is told, as the VST3 wrapper does in audioProcessorChanged.
//   host-read-restore       X2a: no listener. One thread restores states, another reads the latency whenever
//                           it likes (IAudioProcessor::getLatencySamples, kAudioUnitProperty_Latency).
//   host-read-message       X2b: the message thread changes the latency (FX type); another thread reads it.
//   latency-race-hostnotify the "hostnotify" category with the read left in (its several-threads test).
//
// With JUCE 9.0.6: ThreadSanitizer reports a race in the first three on every run (X2a and X2b also on the
// commit before the host notification relay; X1 only since it). The hostnotify one depends on timing (its
// several-threads test runs for 1.5 s): some runs report the race, some do not - run it a few times. A run
// without a report is not evidence that the race is gone. Exit code 0 means the run itself worked;
// ThreadSanitizer adds its own non-zero exit code when it has reported something.
#include "Core/FxTypes.h"
#include "Presets/PresetLibrary.h"
#include "PluginProcessor.h"

#include <atomic>
#include <cstdio>
#include <thread>

extern bool sonoveilHostNotifyStressReadsLatency; // Tests/HostNotificationTests.cpp

namespace
{
using namespace sonoveil;
constexpr double rate = 48000.0;

void prepare (SonoveilAudioProcessor& p)
{
    p.setPlayConfigDetails (0, 2, rate, 256);
    p.prepareToPlay (rate, 256);
}

void restore (SonoveilAudioProcessor& p, const juce::MemoryBlock& blob) { p.setStateInformation (blob.getData(), (int) blob.getSize()); }

void setType (SonoveilAudioProcessor& p, fx::Type type)
{
    auto* param = p.apvts.getParameter ("fx.master.5.type");
    param->setValueNotifyingHost (param->convertTo0to1 ((float) type));
}

juce::MemoryBlock stateOf (int factoryIndex, bool withLatency)
{
    SonoveilAudioProcessor source;
    prepare (source);
    source.loadFactoryPreset (factoryIndex);
    if (withLatency) { setType (source, fx::Type::spectralBlur); source.syncFx(); }
    juce::MemoryBlock blob;
    source.getStateInformation (blob);
    return blob;
}

// Stands for the wrapper's listener: reads the latency when it is told (juce_audio_plugin_client_VST3.cpp, audioProcessorChanged).
struct ReadingListener final : juce::AudioProcessorListener
{
    void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override {}
    void audioProcessorChanged (juce::AudioProcessor* p, const ChangeDetails&) override
    {
        ++calls;
        lastRead.store (p->getLatencySamples());
    }
    std::atomic<int> calls { 0 }, lastRead { -1 };
};

int wrapperRead()
{
    const auto withLatency = stateOf (7, true), plain = stateOf (3, false);
    SonoveilAudioProcessor p;
    prepare (p);
    ReadingListener listener;
    p.addListener (&listener);
    std::atomic<bool> stop { false };
    std::atomic<int> hostRounds { 0 };
    std::thread hostThread ([&] {
        for (int i = 0; ! stop.load(); ++i)
        {
            restore (p, i % 2 == 0 ? withLatency : plain);
            if (i % 5 == 0) p.prepareToPlay (rate, 256);
            ++hostRounds;
        }
    });
    const auto start = juce::Time::getMillisecondCounter();
    int rounds = 0;
    while (juce::Time::getMillisecondCounter() - start < 1500 || (hostRounds.load() < 6 && juce::Time::getMillisecondCounter() - start < 30000))
    {
        p.loadFactoryPreset (rounds % 7);
        setType (p, rounds % 2 == 0 ? fx::Type::spectralBlur : fx::Type::off);
        p.syncFx();
        ++rounds;
    }
    stop = true;
    hostThread.join();
    p.removeListener (&listener);
    std::printf ("wrapper-read: %d message-thread rounds, %d host-thread rounds, %d audioProcessorChanged\n", rounds, hostRounds.load(), listener.calls.load());
    return rounds > 2 && hostRounds.load() > 2 && listener.calls.load() > 2 ? 0 : 1;
}

int hostReadRestore()
{
    const auto withLatency = stateOf (7, true), plain = stateOf (3, false);
    SonoveilAudioProcessor p;
    prepare (p);
    std::atomic<bool> stop { false };
    std::atomic<int> sum { 0 }, reads { 0 }, writes { 0 };
    std::thread reader ([&] { while (! stop.load()) { sum += p.getLatencySamples(); ++reads; std::this_thread::yield(); } });
    std::thread writer ([&] { for (int i = 0; ! stop.load(); ++i) { restore (p, i % 2 == 0 ? withLatency : plain); ++writes; } });
    for (int i = 0; i < 300 && (i < 10 || writes.load() < 6); ++i) juce::Thread::sleep (100);
    stop = true;
    reader.join();
    writer.join();
    std::printf ("host-read-restore: %d reads, %d restores\n", reads.load(), writes.load());
    return reads.load() > 2 && writes.load() > 2 ? 0 : 1;
}

int hostReadMessage()
{
    SonoveilAudioProcessor p;
    prepare (p);
    p.loadFactoryPreset (3);
    std::atomic<bool> stop { false };
    std::atomic<int> sum { 0 }, reads { 0 };
    std::thread reader ([&] { while (! stop.load()) { sum += p.getLatencySamples(); ++reads; std::this_thread::yield(); } });
    const auto start = juce::Time::getMillisecondCounter();
    int rounds = 0;
    while (juce::Time::getMillisecondCounter() - start < 1000)
    {
        setType (p, rounds % 2 == 0 ? fx::Type::spectralBlur : fx::Type::off);
        p.syncFx();
        ++rounds;
    }
    stop = true;
    reader.join();
    std::printf ("host-read-message: %d reads, %d latency changes\n", reads.load(), rounds);
    return reads.load() > 2 && rounds > 2 ? 0 : 1;
}
} // namespace

int sonoveilKnownIssue (const juce::String& which); // called by Tests/TestMain.cpp

int sonoveilKnownIssue (const juce::String& which)
{
    std::printf ("KNOWN ISSUE L-1 (JUCE latency data race), case %s: not a test; look at what ThreadSanitizer reports\n", which.toRawUTF8());
    if (which == "wrapper-read") return wrapperRead();
    if (which == "host-read-restore") return hostReadRestore();
    if (which == "host-read-message") return hostReadMessage();
    if (which == "latency-race-hostnotify")
    {
        sonoveilHostNotifyStressReadsLatency = true;
        juce::UnitTestRunner runner;
        runner.setAssertOnFailure (false);
        runner.runTestsInCategory ("hostnotify");
        int failures = 0, passes = 0;
        for (int i = 0; i < runner.getNumResults(); ++i)
        {
            failures += runner.getResult (i)->failures;
            passes += runner.getResult (i)->passes;
        }
        std::printf ("\nSONOVEIL tests (hostnotify, the latency read left in): %d passed, %d failed\n", passes, failures);
        return failures == 0 && passes > 0 ? 0 : 1;
    }
    std::printf ("unknown case; one of: wrapper-read, host-read-restore, host-read-message, latency-race-hostnotify\n");
    return 2;
}
