// What the plug-in tells the host, and when (docs/PRE_RELEASE_HOST_NOTIFICATION_REVIEW.md, E0..E11, and
// docs/PRE_RELEASE_HOST_NOTIFICATION_FIX_REPORT.md): the host is never called while the state lock is held,
// so a host that waits inside a notification for another of its threads (state save / restore,
// prepareToPlay), calls back on the same thread or runs the message loop does not stop the plug-in, and
// what it reads from inside a notification is one whole sound. Nothing is lost on the way: every changed
// parameter and every latency change still reaches the host, in order, on the same thread.
//
// The mock host stands for the wrapper's AudioProcessorListener. The tests run on the message thread
// without a message loop unless they run one themselves; a std::thread stands in for a host thread.
// Two cases can only fail by never returning: they run in a child process with a time limit.
#include "Core/FxTypes.h"
#include "Core/ParameterRegistry.h"
#include "DSP/Engine.h"
#include "Plugin/HostNotifier.h"
#include "Presets/PresetLibrary.h"
#include "PluginProcessor.h"

#include <CoreFoundation/CoreFoundation.h>

#include <atomic>
#include <cstdio>
#include <functional>
#include <mutex>
#include <thread>
#include <unistd.h>

namespace
{
using namespace sonoveil;

constexpr double rate = 48000.0;

std::atomic<int> globalSequence { 0 }; // one order over every host and every internal listener

struct Event
{
    enum Kind { changed, gestureBegin, gestureEnd, processorChanged } kind;
    juce::AudioProcessor* processor;
    int index;
    float value;
    bool latencyChanged;
    int latencyRead;       // what the wrapper would read when it is told
    std::thread::id thread;
    bool messageThread;
    int sequence;
};

// The host: records what it is told and may act from inside a call. `inSetState` stands for the VST3
// wrapper, which passes no parameter value on while the host restores a state (the latency it does).
struct MockHost final : juce::AudioProcessorListener
{
    void record (Event e)
    {
        e.thread = std::this_thread::get_id();
        e.messageThread = juce::MessageManager::getInstance()->isThisTheMessageThread();
        e.sequence = ++globalSequence;
        int ordinal = 0;
        {
            const std::lock_guard lock (mutex);
            events.push_back (e);
            ordinal = (int) events.size();
            if (e.kind == Event::changed) view[e.index] = e.value;
            if (e.kind == Event::processorChanged && e.latencyChanged) { ++latencyCalls; lastLatency = e.latencyRead; }
        }
        if (onEvent) onEvent (e, ordinal);
    }
    void audioProcessorParameterChanged (juce::AudioProcessor* p, int index, float value) override
    {
        if (inSetState) return;
        record ({ Event::changed, p, index, value, false, 0, {}, false, 0 });
    }
    void audioProcessorChanged (juce::AudioProcessor* p, const ChangeDetails& d) override
    {
        record ({ Event::processorChanged, p, -1, 0.0f, d.latencyChanged, readsLatency ? p->getLatencySamples() : -1, {}, false, 0 });
    }
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor* p, int index) override { record ({ Event::gestureBegin, p, index, 0.0f, false, 0, {}, false, 0 }); }
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor* p, int index) override { record ({ Event::gestureEnd, p, index, 0.0f, false, 0, {}, false, 0 }); }

    std::vector<Event> taken()
    {
        const std::lock_guard lock (mutex);
        return std::exchange (events, {});
    }
    int count (Event::Kind kind)
    {
        const std::lock_guard lock (mutex);
        return (int) std::count_if (events.begin(), events.end(), [kind] (const Event& e) { return e.kind == kind; });
    }
    // The host's picture of the parameters: what it had, updated by everything it was told.
    void startView (juce::AudioProcessor& p)
    {
        const std::lock_guard lock (mutex);
        view.clear();
        for (int i = 0; i < p.getParameters().size(); ++i) view[i] = p.getParameters()[i]->getValue();
    }
    int viewMismatches (juce::AudioProcessor& p)
    {
        const std::lock_guard lock (mutex);
        int wrong = 0;
        for (const auto& [index, value] : view)
            if (std::abs (p.getParameters()[index]->getValue() - value) > 1.0e-5f) ++wrong;
        return wrong;
    }

    std::mutex mutex;
    std::vector<Event> events;
    std::map<int, float> view;
    int latencyCalls = 0, lastLatency = -1;
    bool inSetState = false;
    // The wrapper reads the latency when it is told (JUCE's plain int, without a lock: getLatencySamples is
    // JUCE's). Off only where another thread applies a sound at that very moment: that read and the other
    // thread's setLatencySamples are a data race in JUCE 9.0.6 (KNOWN, UNSOLVED: L-1,
    // docs/JUCE_LATENCY_THREAD_SAFETY.md). A clean ThreadSanitizer run with the read left out says nothing
    // about L-1; Tests/KnownIssueLatencyRace.cpp runs the same test with the read in.
    bool readsLatency = true;
    std::function<void (const Event&, int)> onEvent;
};

// Inside a notification: has another thread do `work` and waits for it, for at most deadlineMs.
struct OtherThreadCall
{
    bool finishedInTime = false;
    int waitedMs = 0;
    std::thread thread;
    std::shared_ptr<std::atomic<bool>> done = std::make_shared<std::atomic<bool>> (false);

    void runAndWait (std::function<void()> work, int deadlineMs = 2000)
    {
        thread = std::thread ([task = std::move (work), d = done] { task(); d->store (true); });
        const auto start = juce::Time::getMillisecondCounter();
        while (! done->load() && (int) (juce::Time::getMillisecondCounter() - start) < deadlineMs) juce::Thread::sleep (1);
        finishedInTime = done->load();
        waitedMs = (int) (juce::Time::getMillisecondCounter() - start);
    }
    void join() { if (thread.joinable()) thread.join(); } // after the notification has returned
    juce::String report() const
    {
        return finishedInTime ? "finished in " + juce::String (waitedMs) + " ms" : "NOT finished within " + juce::String (waitedMs) + " ms (it waited for a lock the notifying thread held)";
    }
};

void onOtherThread (std::function<void()> work) { std::thread t (std::move (work)); t.join(); }

void setType (SonoveilAudioProcessor& p, fx::Type type)
{
    auto* param = p.apvts.getParameter ("fx.master.5.type");
    param->setValueNotifyingHost (param->convertTo0to1 ((float) type));
}

int dspLatency (SonoveilAudioProcessor& p)
{
    std::vector<float> values;
    for (const auto& d : params::all()) values.push_back (p.apvts.getRawParameterValue (juce::String (std::string (d.id)))->load());
    return dsp::Engine::fxLatencyFor (values, rate);
}

void prepare (SonoveilAudioProcessor& p)
{
    p.setPlayConfigDetails (0, 2, rate, 256);
    p.prepareToPlay (rate, 256);
}

juce::MemoryBlock stateNow (SonoveilAudioProcessor& p)
{
    juce::MemoryBlock b;
    p.getStateInformation (b);
    return b;
}

// The state of a factory sound, optionally with Spectral Blur on the master bus (a latency) and one
// parameter moved; a restore / save round trip first, so that it compares equal to what a restore of it gives.
juce::MemoryBlock stateOf (int factoryIndex, bool withLatency = false, const char* movedParameter = nullptr)
{
    SonoveilAudioProcessor source;
    prepare (source);
    source.loadFactoryPreset (factoryIndex);
    if (withLatency) { setType (source, fx::Type::spectralBlur); source.syncFx(); }
    if (movedParameter != nullptr)
    {
        auto* param = source.apvts.getParameter (movedParameter);
        param->setValueNotifyingHost (param->getValue() > 0.5f ? 0.2f : 0.8f);
    }
    auto blob = stateNow (source);
    for (int i = 0; i < 2; ++i)
    {
        SonoveilAudioProcessor again;
        prepare (again);
        again.setStateInformation (blob.getData(), (int) blob.getSize());
        blob = stateNow (again);
    }
    return blob;
}

void restore (SonoveilAudioProcessor& p, const juce::MemoryBlock& blob) { p.setStateInformation (blob.getData(), (int) blob.getSize()); }

// As the wrapper does it: no parameter value is passed on while the host restores.
void restoreAsHost (SonoveilAudioProcessor& p, MockHost& host, const juce::MemoryBlock& blob)
{
    host.inSetState = true;
    restore (p, blob);
    host.inSetState = false;
}

void pumpRunLoop (double seconds) { CFRunLoopRunInMode (kCFRunLoopDefaultMode, seconds, false); }

juce::String factoryName (int index) { return presets::factory()[(size_t) index].name; }

// A parameter listener of the plug-in's own (as APVTS and the editor have): called at once, inside the apply.
struct InternalListener final : juce::AudioProcessorParameter::Listener
{
    void parameterValueChanged (int, float) override
    {
        if (firstSequence == 0) firstSequence = ++globalSequence;
        ++calls;
        if (auto f = std::exchange (once, nullptr)) f();
    }
    void parameterGestureChanged (int, bool) override {}
    int calls = 0, firstSequence = 0;
    std::function<void()> once;
};

} // namespace

// Set by `sonoveil_tests --known-issue latency-race-hostnotify` only (Tests/KnownIssueLatencyRace.cpp): the
// mock hosts of the several-threads test read the latency when they are told, as the wrappers do.
bool sonoveilHostNotifyStressReadsLatency = false;

namespace
{
class HostNotificationTests final : public juce::UnitTest
{
public:
    HostNotificationTests() : juce::UnitTest ("Host notification", "hostnotify") {}

    void waitsFor (const juce::String& name, const OtherThreadCall& call)
    {
        logMessage (name + ": " + call.report());
        expect (call.finishedInTime, name + ": " + call.report());
    }

    void runTest() override
    {
        const auto stateB = stateOf (7);
        const auto stateLatency = stateOf (7, true);

        beginTest ("a preset load tells the host every changed parameter once, in order, with its value, on the same thread, after the sound is whole");
        {
            SonoveilAudioProcessor p;
            prepare (p);
            p.loadFactoryPreset (3);
            std::vector<float> before;
            for (auto* param : p.getParameters()) before.push_back (param->getValue());
            MockHost host;
            p.addListener (&host);
            InternalListener internal;
            for (auto* param : p.getParameters()) param->addListener (&internal);
            juce::MemoryBlock inside;
            host.onEvent = [&] (const Event&, int ordinal) { if (ordinal == 1) inside = stateNow (p); };
            p.loadFactoryPreset (9);
            for (auto* param : p.getParameters()) param->removeListener (&internal);
            const auto events = host.taken();
            std::vector<int> expected;
            for (int i = 0; i < p.getParameters().size(); ++i)
                if (! juce::approximatelyEqual (before[(size_t) i], p.getParameters()[i]->getValue())) expected.push_back (i);
            expect (! expected.empty());
            expectEquals ((int) events.size(), (int) expected.size());
            bool sameOrder = events.size() == expected.size(), sameValues = true, sameThread = true;
            for (size_t i = 0; i < events.size() && sameOrder; ++i)
            {
                sameOrder = events[i].kind == Event::changed && events[i].index == expected[i] && events[i].processor == &p;
                sameValues = sameValues && std::abs (events[i].value - p.getParameters()[events[i].index]->getValue()) < 1.0e-6f;
                sameThread = sameThread && events[i].thread == std::this_thread::get_id();
            }
            expect (sameOrder, "the order or the set of parameters differs");
            expect (sameValues);
            expect (sameThread);
            expect (inside == stateNow (p), "the host was told before the sound was whole");
            // the plug-in's own listeners (APVTS, the editor) are still called at once, inside the apply
            expectEquals (internal.calls, (int) expected.size());
            expect (! events.empty() && internal.firstSequence < events.front().sequence);
            p.removeListener (&host);
        }

        beginTest ("a restore on the message thread without a message loop: the values, then the latency, all before it returns");
        {
            SonoveilAudioProcessor p;
            prepare (p);
            p.loadFactoryPreset (3);
            MockHost host;
            p.addListener (&host);
            restore (p, stateLatency); // the plug-in's own call (Revert, undo): the wrapper does not hold the values back
            const auto events = host.taken();
            expect (events.size() > 1);
            int latencyAt = -1, lastValueAt = -1;
            for (size_t i = 0; i < events.size(); ++i)
            {
                if (events[i].kind == Event::changed) lastValueAt = (int) i;
                if (events[i].kind == Event::processorChanged && events[i].latencyChanged) latencyAt = (int) i;
            }
            expect (latencyAt >= 0 && lastValueAt >= 0 && latencyAt > lastValueAt, "the latency comes after the values, as before");
            expectEquals (host.latencyCalls, 1);
            expect (p.getLatencySamples() > 0);
            expectEquals (host.lastLatency, p.getLatencySamples());
            expectEquals (p.getLatencySamples(), dspLatency (p));
            expectEquals (host.viewMismatches (p), 0);
            p.removeListener (&host);
        }

        beginTest ("E0 a knob edit: gesture, value, gesture, at once; another thread's getStateInformation is waited for inside");
        {
            SonoveilAudioProcessor p;
            MockHost host;
            p.addListener (&host);
            OtherThreadCall call;
            host.onEvent = [&] (const Event& e, int) { if (e.kind == Event::changed) call.runAndWait ([&] { stateNow (p); }); };
            auto* param = p.apvts.getParameter ("macro.sound.1");
            param->beginChangeGesture();
            param->setValueNotifyingHost (0.9f);
            param->endChangeGesture();
            call.join();
            waitsFor ("E0", call);
            const auto events = host.taken();
            expect (events.size() == 3 && events[0].kind == Event::gestureBegin && events[1].kind == Event::changed && events[2].kind == Event::gestureEnd);
            p.removeListener (&host);
        }

        // E1..E6: a preset load / an undo tells the host a value; the host waits for another thread
        struct Trigger { const char* name; std::function<void (SonoveilAudioProcessor&)> before, run; };
        const std::vector<Trigger> triggers {
            { "preset load", [] (SonoveilAudioProcessor& p) { p.loadFactoryPreset (3); }, [] (SonoveilAudioProcessor& p) { p.loadFactoryPreset (9); } },
            { "undo", [] (SonoveilAudioProcessor& p) { p.loadFactoryPreset (3); p.pushUndoPoint(); p.loadFactoryPreset (9); }, [] (SonoveilAudioProcessor& p) { p.undo(); } },
        };
        int e = 1;
        for (const auto& t : triggers)
            for (const char* hostCall : { "getStateInformation", "setStateInformation", "prepareToPlay" })
            {
                const auto name = "E" + juce::String (e++) + " " + t.name + " -> value -> another thread's " + hostCall;
                beginTest (name);
                SonoveilAudioProcessor p;
                prepare (p);
                t.before (p);
                MockHost host;
                p.addListener (&host);
                OtherThreadCall call;
                juce::MemoryBlock read;
                const juce::String kind (hostCall);
                host.onEvent = [&] (const Event& ev, int ordinal) {
                    if (ordinal != 1 || ! ev.messageThread) return;
                    call.runAndWait ([&] {
                        if (kind == "getStateInformation") read = stateNow (p);
                        else if (kind == "setStateInformation") restore (p, stateB);
                        else p.prepareToPlay (rate, 256);
                    });
                };
                t.run (p);
                call.join();
                waitsFor (name, call);
                if (kind == "getStateInformation" && juce::String (t.name) == "preset load")
                {
                    SonoveilAudioProcessor fresh;
                    prepare (fresh);
                    fresh.loadFactoryPreset (9);
                    expect (read == stateNow (fresh), "the other thread read something else than the loaded sound");
                }
                if (kind == "setStateInformation")
                {
                    expect (stateNow (p) == stateB, "the state the host restored did not stay");
                    expectEquals (p.getCurrentPresetName(), factoryName (7));
                }
                expectEquals (p.getLatencySamples(), dspLatency (p));
                p.removeListener (&host);
            }

        // E7: the latency (FX type changed, syncFx as the timer does it); the host waits for another thread
        for (const char* hostCall : { "getStateInformation", "setStateInformation", "prepareToPlay" })
        {
            const auto name = juce::String ("E7 FX type -> latency -> another thread's ") + hostCall;
            beginTest (name);
            SonoveilAudioProcessor p;
            prepare (p);
            MockHost host;
            p.addListener (&host);
            OtherThreadCall call;
            const juce::String kind (hostCall);
            host.onEvent = [&] (const Event& ev, int) {
                if (ev.kind != Event::processorChanged || ! ev.messageThread || call.thread.joinable()) return;
                call.runAndWait ([&] {
                    if (kind == "getStateInformation") stateNow (p);
                    else if (kind == "setStateInformation") restore (p, stateLatency);
                    else p.prepareToPlay (rate, 512);
                });
            };
            setType (p, fx::Type::spectralBlur);
            p.syncFx();
            call.join();
            waitsFor (name, call);
            expect (host.latencyCalls >= 1);
            expect (p.getLatencySamples() > 0);
            expectEquals (p.getLatencySamples(), dspLatency (p));
            expectEquals (host.lastLatency, p.getLatencySamples());
            p.removeListener (&host);
        }

        beginTest ("E8 the host restores on the message thread (no values passed on) -> latency -> another thread's getStateInformation");
        {
            SonoveilAudioProcessor p;
            prepare (p);
            MockHost host;
            p.addListener (&host);
            OtherThreadCall call;
            juce::MemoryBlock read;
            host.onEvent = [&] (const Event& ev, int) { if (ev.kind == Event::processorChanged) call.runAndWait ([&] { read = stateNow (p); }); };
            restoreAsHost (p, host, stateLatency);
            call.join();
            waitsFor ("E8", call);
            expectEquals (host.count (Event::changed), 0);
            expectEquals (host.latencyCalls, 1);
            expectEquals (host.lastLatency, p.getLatencySamples());
            expect (read == stateLatency, "the other thread read something else than the restored state");
            p.removeListener (&host);
        }

        beginTest ("E9 the processor's timer (the message loop runs) -> latency -> the same thread's and another thread's getStateInformation");
        {
            SonoveilAudioProcessor p;
            prepare (p);
            MockHost host;
            p.addListener (&host);
            OtherThreadCall call;
            bool sameThreadReturned = false;
            host.onEvent = [&] (const Event& ev, int) {
                if (ev.kind != Event::processorChanged || call.thread.joinable()) return;
                sameThreadReturned = stateNow (p).getSize() > 0;
                call.runAndWait ([&] { stateNow (p); });
            };
            setType (p, fx::Type::spectralBlur); // a knob: no lock, told at once; the timer brings the latency
            const auto start = juce::Time::getMillisecondCounter();
            while (host.latencyCalls == 0 && juce::Time::getMillisecondCounter() - start < 3000) pumpRunLoop (0.05);
            call.join();
            waitsFor ("E9", call);
            expect (sameThreadReturned);
            expectEquals (host.latencyCalls, 1);
            expectEquals (host.lastLatency, p.getLatencySamples());
            expectEquals (p.getLatencySamples(), dspLatency (p));
            p.removeListener (&host);
        }

        beginTest ("a preset with another latency (the FX request nested in the load) -> latency -> another thread's getStateInformation");
        {
            SonoveilAudioProcessor p;
            prepare (p);
            p.loadFactoryPreset (9);
            setType (p, fx::Type::spectralBlur);
            p.syncFx();
            const auto withLatency = p.captureSound ("With latency");
            p.loadFactoryPreset (3);
            expectEquals (p.getLatencySamples(), 0);
            MockHost host;
            p.addListener (&host);
            OtherThreadCall call;
            bool waited = false;
            host.onEvent = [&] (const Event& ev, int) { if (ev.kind == Event::processorChanged && ! std::exchange (waited, true)) call.runAndWait ([&] { stateNow (p); }); };
            expect (p.loadPreset (withLatency, false));
            call.join();
            waitsFor ("nested FX request", call);
            const auto events = host.taken();
            expect (! events.empty() && events.back().kind == Event::processorChanged, "the latency comes after the values");
            expectEquals (host.lastLatency, p.getLatencySamples());
            expect (p.getLatencySamples() > 0);
            // and back, and again: each time the host reads what the DSP has
            p.loadFactoryPreset (3);
            expectEquals (host.lastLatency, 0);
            expectEquals (p.getLatencySamples(), dspLatency (p));
            p.loadPreset (withLatency, false);
            expectEquals (host.lastLatency, p.getLatencySamples());
            expectEquals (p.getLatencySamples(), dspLatency (p));
            expectEquals (host.latencyCalls, 3);
            p.removeListener (&host);
        }

        beginTest ("the FX type changed several times: each latency change is told, and the host reads what the DSP has");
        {
            SonoveilAudioProcessor p;
            prepare (p);
            MockHost host;
            p.addListener (&host);
            int told = 0;
            for (const auto type : { fx::Type::spectralBlur, fx::Type::off, fx::Type::spectralBlur, fx::Type::hall, fx::Type::spectralBlur })
            {
                const int before = p.getLatencySamples();
                setType (p, type);
                p.syncFx();
                if (p.getLatencySamples() != before) ++told;
                expectEquals (p.getLatencySamples(), dspLatency (p));
                expectEquals (host.lastLatency, p.getLatencySamples());
            }
            expectEquals (host.latencyCalls, told);
            expectEquals (told, 5); // each step changes the latency (Hall has none)
            p.removeListener (&host);
        }

        beginTest ("the latency notification calls prepareToPlay on the same thread");
        {
            SonoveilAudioProcessor p;
            prepare (p);
            MockHost host;
            p.addListener (&host);
            int prepared = 0;
            host.onEvent = [&] (const Event& ev, int) { if (ev.kind == Event::processorChanged && prepared++ == 0) p.prepareToPlay (rate, 512); };
            restore (p, stateLatency);
            expectEquals (prepared, 1); // the same latency again: nothing more to tell
            expectEquals (host.lastLatency, p.getLatencySamples());
            expectEquals (p.getLatencySamples(), dspLatency (p));
            expect (stateNow (p) == stateLatency);
            p.removeListener (&host);
        }

        beginTest ("E10a the same thread reads the state from inside a notification: the loaded sound, not a mix");
        {
            SonoveilAudioProcessor p;
            prepare (p);
            p.loadFactoryPreset (3);
            const auto before = stateNow (p);
            MockHost host;
            p.addListener (&host);
            std::vector<juce::MemoryBlock> inside;
            host.onEvent = [&] (const Event&, int ordinal) { if (ordinal == 1 || ordinal == 20 || ordinal == 40) inside.push_back (stateNow (p)); };
            p.loadFactoryPreset (9);
            const auto after = stateNow (p);
            expect (after != before);
            expectEquals ((int) inside.size(), 3);
            for (const auto& blob : inside) expect (blob == after, "a state read inside a notification is not the loaded sound");
            p.removeListener (&host);
        }

        beginTest ("E10b the same thread restores a state from inside a notification: that state stays, and the host's picture is right");
        {
            SonoveilAudioProcessor p;
            prepare (p);
            p.loadFactoryPreset (3);
            MockHost host;
            p.addListener (&host);
            host.startView (p);
            host.onEvent = [&] (const Event& ev, int ordinal) {
                if (ordinal != 20 || ev.kind != Event::changed) return;
                restore (p, stateB);   // (told in full: an AU-like host; the nested call delivers its own)
            };
            p.loadFactoryPreset (9);
            expect (stateNow (p) == stateB, "the restored state did not stay");
            expectEquals (p.getCurrentPresetName(), factoryName (7));
            expectEquals (host.viewMismatches (p), 0);
            // as the VST3 wrapper: the values of the nested restore are not passed on; the host has the state it set
            SonoveilAudioProcessor q;
            prepare (q);
            q.loadFactoryPreset (3);
            MockHost host2;
            q.addListener (&host2);
            std::vector<float> toldAfterRestore;
            bool restored = false;
            host2.onEvent = [&] (const Event& ev, int ordinal) {
                if (ev.kind != Event::changed) return;
                if (restored) toldAfterRestore.push_back (std::abs (ev.value - q.getParameters()[ev.index]->getValue()));
                if (ordinal == 20) { restoreAsHost (q, host2, stateB); restored = true; }
            };
            q.loadFactoryPreset (9);
            expect (stateNow (q) == stateB);
            expect (! toldAfterRestore.empty());
            for (const float difference : toldAfterRestore) expect (difference < 1.0e-6f, "an older value reached the host after the newer state");
            p.removeListener (&host);
            q.removeListener (&host2);
        }

        beginTest ("another sound is applied while the host is being told: no older value follows it, and no parameter is left untold");
        {
            // (i) the newer state differs from the loading preset in one parameter only: it announces just that
            // one, so what the load still has to tell must not be dropped. (ii) a different sound altogether.
            for (int variant = 0; variant < 2; ++variant)
            {
                const auto newer = variant == 0 ? stateOf (9, false, "macro.sound.1") : stateB;
                SonoveilAudioProcessor p;
                prepare (p);
                p.loadFactoryPreset (3);
                MockHost host;
                p.addListener (&host);
                host.startView (p);
                OtherThreadCall call;
                host.onEvent = [&] (const Event& ev, int ordinal) { if (ordinal == 1 && ev.messageThread) call.runAndWait ([&] { restore (p, newer); }); };
                p.loadFactoryPreset (9);
                call.join();
                waitsFor ("apply during delivery", call);
                expect (stateNow (p) == newer, "the newer state did not stay");
                expectEquals (host.viewMismatches (p), 0);
                expectEquals (p.getLatencySamples(), dspLatency (p));
                p.removeListener (&host);
            }
        }

        beginTest ("another sound with the same latency is applied while the host is being told: the latency is still announced");
        {
            for (int variant = 0; variant < 2; ++variant) // 0: the newer state has the same latency, 1: none
            {
                const auto newer = variant == 0 ? stateOf (3, true) : stateOf (3);
                SonoveilAudioProcessor p;
                prepare (p);
                p.loadFactoryPreset (9);
                MockHost host;
                p.addListener (&host);
                host.startView (p);
                OtherThreadCall call;
                host.onEvent = [&] (const Event& ev, int ordinal) { if (ordinal == 1 && ev.messageThread) call.runAndWait ([&] { restore (p, newer); }); };
                restore (p, stateLatency); // values first, then the latency
                call.join();
                waitsFor ("apply during delivery (latency)", call);
                expect (stateNow (p) == newer);
                expect (host.latencyCalls >= 1, "the latency change was never announced");
                expectEquals (host.lastLatency, p.getLatencySamples());
                expectEquals (p.getLatencySamples(), dspLatency (p));
                expect ((p.getLatencySamples() > 0) == (variant == 0));
                expectEquals (host.viewMismatches (p), 0);
                p.removeListener (&host);
            }
        }

        beginTest ("undo: a state the host restores from inside the undo's notification is a project's (same thread and another thread)");
        {
            // (final review X3) The undo step itself is this instance's own earlier state; what the host
            // restores while it is told about it is not: the user file was never loaded for it, so a save
            // under the sound's name must ask first. Fails when restoreSnapshot tells the host before
            // `restoringOwnSnapshot` is back (its whole-function Deferral).
            for (int variant = 0; variant < 2; ++variant)
            {
                const auto root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sonoveil-hostnotify-undo-" + juce::Uuid().toString());
                root.createDirectory();
                const auto rootBefore = SonoveilAudioProcessor::userLibraryRootOverride;
                SonoveilAudioProcessor::userLibraryRootOverride = root;
                {
                    SonoveilAudioProcessor p;
                    prepare (p);
                    p.loadFactoryPreset (3);
                    const auto error = p.saveUserPreset ("Undo Provenance");
                    expect (error.isEmpty(), error);
                    const auto own = p.userSaveTarget ("Undo Provenance", presets::Kind::fullSound);
                    expect (own.exists && ! own.needsConfirmation && ! own.fromProject && ! own.changedElsewhere, "the saved sound is this instance's own");

                    // the project: the same user sound with one macro elsewhere, as another instance saved it
                    juce::MemoryBlock project;
                    float projectMacro = 0.0f;
                    {
                        SonoveilAudioProcessor other;
                        prepare (other);
                        restore (other, stateNow (p));
                        auto* macro = other.apvts.getParameter ("macro.sound.1");
                        macro->setValueNotifyingHost (macro->getValue() > 0.5f ? 0.2f : 0.8f);
                        projectMacro = macro->getValue();
                        project = stateNow (other);
                    }

                    p.stepPreset (1); // an undo point, then another sound
                    expect (p.getCurrentPresetName() != "Undo Provenance");

                    MockHost host;
                    p.addListener (&host);
                    OtherThreadCall call;
                    bool restoredInside = false;
                    host.onEvent = [&] (const Event& ev, int ordinal) {
                        if (ordinal != 1 || ! ev.messageThread) return;
                        restoredInside = true;
                        if (variant == 0) restore (p, project);
                        else call.runAndWait ([&] { restore (p, project); });
                    };
                    p.undo();
                    call.join();
                    p.removeListener (&host);
                    expect (restoredInside, "the undo told the host nothing");
                    if (variant == 1) waitsFor ("restore during the undo's notification", call);
                    p.commitPendingState(); // (another thread's state: its model is taken over by the message thread)

                    expectEquals (p.getCurrentPresetName(), juce::String ("Undo Provenance"));
                    expectWithinAbsoluteError (p.apvts.getParameter ("macro.sound.1")->getValue(), projectMacro, 1.0e-5f, "the state restored later did not stay");
                    const auto after = p.userSaveTarget ("Undo Provenance", presets::Kind::fullSound);
                    expect (after.exists);
                    expect (after.fromProject, "the host's state was taken for an undo step, not for a project's");
                    expect (! after.changedElsewhere);
                    expect (after.needsConfirmation, "a save under the sound's name would replace the file without asking");

                    // the remembered version is gone for good (ownedRevisions): an undo back to the sound is a project's too
                    p.stepPreset (1);
                    p.undo();
                    expectEquals (p.getCurrentPresetName(), juce::String ("Undo Provenance"));
                    const auto again = p.userSaveTarget ("Undo Provenance", presets::Kind::fullSound);
                    expect (again.fromProject && again.needsConfirmation, "the version loaded before the project was still remembered");

                    // a save that was confirmed (the reported revision is passed) makes the sound this instance's own again
                    expect (p.saveUserPreset ("Undo Provenance", presets::Kind::fullSound, &again.revision).isEmpty());
                    const auto saved = p.userSaveTarget ("Undo Provenance", presets::Kind::fullSound);
                    expect (saved.exists && ! saved.fromProject && ! saved.needsConfirmation);
                }
                SonoveilAudioProcessor::userLibraryRootOverride = rootBefore;
                root.deleteRecursively();
            }
        }

        beginTest ("ordinary edits while the host is being told pass straight through, from the same thread and from another");
        {
            SonoveilAudioProcessor p;
            prepare (p);
            p.loadFactoryPreset (3);
            std::vector<float> before;
            for (auto* param : p.getParameters()) before.push_back (param->getValue());
            {
                SonoveilAudioProcessor probe;
                prepare (probe);
                probe.loadFactoryPreset (9);
                // two parameters the load does not touch
                std::vector<int> untouched;
                for (int i = 0; i < p.getParameters().size() && untouched.size() < 2; ++i)
                    if (juce::approximatelyEqual (before[(size_t) i], probe.getParameters()[i]->getValue()) && ! p.getParameters()[i]->isDiscrete()) untouched.push_back (i);
                expectEquals ((int) untouched.size(), 2);
                MockHost host;
                p.addListener (&host);
                host.startView (p);
                int sameThreadAt = 0, otherThreadAt = 0, total = 0;
                host.onEvent = [&] (const Event& ev, int ordinal) {
                    total = ordinal;
                    if (ev.index == untouched[0] && ev.kind == Event::changed) sameThreadAt = ordinal;
                    if (ev.index == untouched[1] && ev.kind == Event::changed) otherThreadAt = ordinal;
                    if (ordinal != 1) return;
                    auto* a = p.getParameters()[untouched[0]];
                    a->beginChangeGesture();
                    a->setValueNotifyingHost (a->getValue() > 0.5f ? 0.25f : 0.75f);
                    a->endChangeGesture();
                    onOtherThread ([&] { auto* b = p.getParameters()[untouched[1]]; b->setValueNotifyingHost (b->getValue() > 0.5f ? 0.25f : 0.75f); }); // automation
                };
                p.loadFactoryPreset (9);
                expectEquals (sameThreadAt, 3);  // 1: the load's first value, 2: gesture begin, 3: the edit
                expectEquals (otherThreadAt, 5); // 4: gesture end, 5: the other thread's edit
                expect (total > 5);
                expectEquals (host.viewMismatches (p), 0);
                p.removeListener (&host);
            }
        }

        beginTest ("the relay: nested collectors, two processors on one thread, a newer sound, another thread");
        {
            SonoveilAudioProcessor p; // only as the `processor` of the calls (and for the parameters' current values)
            HostNotifier one, two;
            MockHost hostOne, hostTwo;
            one.add (&hostOne);
            two.add (&hostTwo);
            const juce::AudioProcessorListener::ChangeDetails latency = juce::AudioProcessorListener::ChangeDetails().withLatencyChanged (true);
            {
                const HostNotifier::Deferral outer (one);
                one.audioProcessorParameterChanged (&p, 5, 0.5f);
                {
                    const HostNotifier::Deferral inner (one);
                    one.audioProcessorParameterChangeGestureBegin (&p, 6);
                    one.audioProcessorParameterChanged (&p, 6, 0.6f);
                    one.audioProcessorParameterChangeGestureEnd (&p, 6);
                    {
                        const HostNotifier::Deferral other (two); // another processor's, inside
                        two.audioProcessorParameterChanged (&p, 7, 0.7f);
                        one.audioProcessorChanged (&p, latency);
                        expectEquals ((int) hostTwo.events.size(), 0);
                    }
                    expectEquals ((int) hostTwo.events.size(), 1); // its own outermost: delivered, to its own host only
                    expectEquals ((int) hostOne.events.size(), 0);
                }
                expectEquals ((int) hostOne.events.size(), 0);     // the inner one handed everything to the outer one
                onOtherThread ([&] { one.audioProcessorParameterChanged (&p, 9, 0.9f); }); // a thread that is not collecting
                expectEquals ((int) hostOne.events.size(), 1);
                one.audioProcessorParameterChanged (&p, 8, 0.8f);
            }
            const auto events = hostOne.taken();
            expectEquals ((int) events.size(), 7);
            if (events.size() == 7)
            {
                const int indices[] = { 9, 5, 6, 6, 6, -1, 8 };
                const Event::Kind kinds[] = { Event::changed, Event::changed, Event::gestureBegin, Event::changed, Event::gestureEnd, Event::processorChanged, Event::changed };
                for (size_t i = 0; i < 7; ++i) expect (events[i].index == indices[i] && events[i].kind == kinds[i], "order " + juce::String ((int) i));
                expect (juce::exactlyEqual (events[1].value, 0.5f) && juce::exactlyEqual (events[3].value, 0.6f) && juce::exactlyEqual (events[6].value, 0.8f));
                expect (events[5].latencyChanged);
            }
            expect (hostTwo.events.size() == 1 && hostTwo.events[0].index == 7);

            // a newer sound: the value as the parameter is now, the gesture and the latency as they were
            one.soundApplied (1);
            const float now = p.getParameters()[5]->getValue();
            {
                const HostNotifier::Deferral d (one);
                one.audioProcessorParameterChanged (&p, 5, now > 0.5f ? 0.125f : 0.875f);
                one.audioProcessorChanged (&p, latency);
                one.soundApplied (2);
                one.audioProcessorParameterChanged (&p, 6, 0.33f); // collected for the newer sound: as it is
            }
            const auto stale = hostOne.taken();
            expectEquals ((int) stale.size(), 3);
            if (stale.size() == 3)
            {
                expect (juce::exactlyEqual (stale[0].value, now), "an older value was passed on");
                expect (stale[1].kind == Event::processorChanged);
                expect (juce::exactlyEqual (stale[2].value, 0.33f));
            }
        }

        beginTest ("listeners: removed ones are not told; a listener may remove itself or add another while it is told; the processor may go with one registered");
        {
            HostNotifier relay;
            SonoveilAudioProcessor p;
            MockHost a, b, c, late;
            relay.add (&a);
            relay.add (&b);
            relay.add (&c);
            relay.add (&c); // twice: once
            relay.remove (&a);
            b.onEvent = [&] (const Event&, int ordinal) { if (ordinal == 1) { relay.remove (&b); relay.add (&late); } };
            {
                const HostNotifier::Deferral d (relay);
                relay.audioProcessorParameterChanged (&p, 1, 0.1f);
                relay.audioProcessorParameterChanged (&p, 2, 0.2f);
            }
            expectEquals ((int) a.events.size(), 0);
            expectEquals ((int) b.events.size(), 1);  // removed itself in its first call
            expectEquals ((int) c.events.size(), 2);
            expectEquals ((int) late.events.size(), 1); // added during the first call: told from the second on

            auto owner = std::make_unique<SonoveilAudioProcessor>();
            MockHost host, removed;
            owner->addListener (&host);
            owner->addListener (&removed);
            owner->removeListener (&removed);
            owner->loadFactoryPreset (9);
            expect (host.count (Event::changed) > 0);
            expectEquals ((int) removed.events.size(), 0);
            owner.reset(); // with `host` still registered, as the AU wrapper leaves it
            expect (true);
        }

        beginTest ("two instances: one applies inside the other's apply on the same thread; each host hears only its own processor");
        {
            SonoveilAudioProcessor one, two;
            prepare (one);
            prepare (two);
            one.loadFactoryPreset (3);
            two.loadFactoryPreset (3);
            MockHost hostOne, hostTwo;
            one.addListener (&hostOne);
            two.addListener (&hostTwo);
            InternalListener internal;
            internal.once = [&] { two.loadFactoryPreset (9); }; // inside `one`'s apply, with `one`'s lock held
            for (auto* param : one.getParameters()) param->addListener (&internal);
            one.loadFactoryPreset (9);
            for (auto* param : one.getParameters()) param->removeListener (&internal);
            const auto eventsOne = hostOne.taken(), eventsTwo = hostTwo.taken();
            expect (! eventsOne.empty() && eventsOne.size() == eventsTwo.size());
            bool own = true;
            for (const auto& ev : eventsOne) own = own && ev.processor == &one;
            for (const auto& ev : eventsTwo) own = own && ev.processor == &two;
            expect (own, "a notification reached the other instance's host");
            expect (! eventsOne.empty() && ! eventsTwo.empty() && eventsTwo.back().sequence < eventsOne.front().sequence); // `two` was whole first
            expect (stateNow (one) == stateNow (two));
            one.removeListener (&hostOne);
            two.removeListener (&hostTwo);
        }

        beginTest ("two instances and several threads: loads, restores, saves and latency changes at once; nothing waits, every host hears only its own");
        {
            SonoveilAudioProcessor one, two;
            prepare (one);
            prepare (two);
            MockHost hostOne, hostTwo;
            // L-1 (known, unsolved): with the read in, ThreadSanitizer reports JUCE's latency race here
            hostOne.readsLatency = hostTwo.readsLatency = sonoveilHostNotifyStressReadsLatency;
            one.addListener (&hostOne);
            two.addListener (&hostTwo);
            std::atomic<bool> stop { false };
            std::atomic<int> hostRounds { 0 };
            const auto plain = stateOf (3);
            std::thread hostThread ([&] {
                for (int i = 0; ! stop.load(); ++i)
                {
                    auto& p = i % 2 == 0 ? one : two;
                    restore (p, i % 3 == 0 ? stateLatency : plain);
                    stateNow (p);
                    if (i % 5 == 0) p.prepareToPlay (rate, 256);
                    ++hostRounds;
                }
            });
            const auto start = juce::Time::getMillisecondCounter();
            int rounds = 0;
            while (juce::Time::getMillisecondCounter() - start < 1500)
            {
                auto& p = rounds % 2 == 0 ? one : two;
                p.loadFactoryPreset (rounds % 7);
                setType (p, rounds % 3 == 0 ? fx::Type::spectralBlur : fx::Type::off);
                p.syncFx();
                stateNow (p);
                ++rounds;
            }
            stop = true;
            hostThread.join();
            logMessage (juce::String (rounds) + " message-thread rounds, " + juce::String (hostRounds.load()) + " host-thread rounds");
            expect (rounds > 2 && hostRounds.load() > 2);
            bool own = true;
            for (const auto& ev : hostOne.taken()) own = own && ev.processor == &one;
            for (const auto& ev : hostTwo.taken()) own = own && ev.processor == &two;
            expect (own);
            for (auto* p : { &one, &two })
            {
                p->commitPendingState();
                expectEquals (p->getLatencySamples(), dspLatency (*p));
            }
            one.removeListener (&hostOne);
            two.removeListener (&hostTwo);
        }

        beginTest ("a restore on a host thread, the message thread stopped: all of it is done and told before the call returns");
        {
            SonoveilAudioProcessor p;
            prepare (p);
            MockHost host;
            p.addListener (&host);
            host.startView (p);
            juce::MemoryBlock readBack;
            int latencyAfter = -1, toldAfter = 0;
            onOtherThread ([&] {
                restore (p, stateLatency);
                toldAfter = host.count (Event::changed);
                latencyAfter = p.getLatencySamples();
                readBack = stateNow (p);
            });
            expect (toldAfter > 0);
            expect (readBack == stateLatency);
            expect (latencyAfter > 0);
            expectEquals (latencyAfter, dspLatency (p));
            expectEquals (host.lastLatency, latencyAfter);
            expectEquals (host.viewMismatches (p), 0);
            bool offMessageThread = true;
            for (const auto& ev : host.taken()) offMessageThread = offMessageThread && ! ev.messageThread;
            expect (offMessageThread, "a notification was moved to another thread");
            p.removeListener (&host);
        }

        beginTest ("the processor is destroyed from another thread while the timer tells the host: the destructor waits for the call to return");
        {
            auto p = std::make_unique<SonoveilAudioProcessor>();
            prepare (*p);
            MockHost host;
            p->addListener (&host);
            std::atomic<bool> destroyed { false };
            bool destroyedInsideCall = true;
            std::thread destroyer;
            auto* raw = p.release();
            host.onEvent = [&] (const Event& ev, int) {
                if (ev.kind != Event::processorChanged || destroyer.joinable()) return;
                destroyer = std::thread ([&] { delete raw; destroyed = true; });
                juce::Thread::sleep (200);
                destroyedInsideCall = destroyed.load();
            };
            setType (*raw, fx::Type::spectralBlur);
            const auto start = juce::Time::getMillisecondCounter();
            while (host.latencyCalls == 0 && juce::Time::getMillisecondCounter() - start < 3000) pumpRunLoop (0.05);
            expect (destroyer.joinable());
            if (destroyer.joinable()) destroyer.join(); else delete raw;
            expect (destroyed.load() || ! destroyer.joinable());
            expect (! destroyedInsideCall, "the processor was destroyed under a running callback");
        }

        for (const char* which : { "timer-loop", "async-reentry" })
        {
            beginTest (juce::String ("child process: ") + which);
            juce::ChildProcess child;
            const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
            expect (child.start (juce::StringArray { exe.getFullPathName(), "--hostnotify-child", which }));
            const bool ended = child.waitForProcessToFinish (30000);
            const auto output = child.readAllProcessOutput();
            if (! ended) child.kill();
            logMessage (output.trim());
            expect (ended, "the child did not end");
            expectEquals ((int) child.getExitCode(), 0);
        }
    }
};

HostNotificationTests hostNotificationTests;
} // namespace

// sonoveil_tests --hostnotify-child <case>: the cases that can only fail by never returning.
// 0: passed, 1: a check failed, 42: the message thread did not come back (ended by the watchdog).
int sonoveilHostNotifyChild (const juce::String& which); // called by Tests/TestMain.cpp

int sonoveilHostNotifyChild (const juce::String& which)
{
    std::atomic<bool> finished { false };
    std::thread watchdog ([&finished] {
        for (int i = 0; i < 150 && ! finished.load(); ++i) juce::Thread::sleep (100);
        if (finished.load()) return;
        std::printf ("HANG: the message thread did not come back within 15 s\n");
        std::fflush (stdout);
        _exit (42);
    });
    int failures = 0;
    auto check = [&failures] (bool ok, const char* what) { if (! ok) { ++failures; std::printf ("FAILED: %s\n", what); } };

    if (which == "timer-loop")
    {
        // E11: the timer tells the host a new latency; the host runs the message loop in there (a modal
        // step). The timer (15 Hz) runs again on the same thread, and so does an async update.
        SonoveilAudioProcessor p;
        prepare (p);
        MockHost host;
        p.addListener (&host);
        const auto stateB = stateOf (7);
        int nested = 0;
        host.onEvent = [&] (const Event& ev, int) {
            if (ev.kind != Event::processorChanged || nested++ != 0) return;
            onOtherThread ([&] { restore (p, stateB); }); // an async update is queued too
            pumpRunLoop (1.5);
        };
        setType (p, fx::Type::spectralBlur);
        const auto start = juce::Time::getMillisecondCounter();
        while (host.latencyCalls == 0 && juce::Time::getMillisecondCounter() - start < 3000) pumpRunLoop (0.05);
        pumpRunLoop (0.3);
        check (nested >= 1, "the latency was announced");
        check (p.getCurrentPresetName() == factoryName (7), "the state restored meanwhile was taken over");
        check (p.getLatencySamples() == dspLatency (p), "latency");
        check (host.lastLatency == p.getLatencySamples(), "the host has the latency");
        // the timer still runs afterwards: another change is picked up
        setType (p, fx::Type::spectralBlur);
        const int before = host.latencyCalls;
        const auto again = juce::Time::getMillisecondCounter();
        while (host.latencyCalls == before && juce::Time::getMillisecondCounter() - again < 3000) pumpRunLoop (0.05);
        check (host.latencyCalls > before, "the timer was lost");
        check (host.lastLatency == p.getLatencySamples() && p.getLatencySamples() > 0, "latency after");
        p.removeListener (&host);
    }
    else if (which == "async-reentry")
    {
        // handleAsyncUpdate runs; inside it a newer state arrives from a host thread, the async update is
        // delivered again (nested) and the message loop runs (the timer, nested as well).
        SonoveilAudioProcessor p;
        prepare (p);
        const auto stateB = stateOf (7), stateC = stateOf (11);
        int depth = 0, entered = 0;
        SonoveilAudioProcessor::testHookInAsyncUpdate = [&] {
            ++entered;
            if (depth++ == 0)
            {
                onOtherThread ([&] { restore (p, stateC); });
                p.deliverAsyncUpdateForTests();
                pumpRunLoop (0.6);
            }
            --depth;
        };
        onOtherThread ([&] { restore (p, stateB); });
        const auto start = juce::Time::getMillisecondCounter();
        while (entered == 0 && juce::Time::getMillisecondCounter() - start < 3000) pumpRunLoop (0.05);
        pumpRunLoop (0.3);
        SonoveilAudioProcessor::testHookInAsyncUpdate = nullptr;
        check (entered >= 2, "the async update ran again inside itself");
        check (p.getCurrentPresetName() == factoryName (11), "the newer state is the model");
        check (stateNow (p) == stateC, "the newer state is the sound");
    }
    else
        check (false, "unknown case");

    finished = true;
    watchdog.join();
    std::printf ("%s: %s\n", which.toRawUTF8(), failures == 0 ? "passed" : "failed");
    return failures == 0 ? 0 : 1;
}
