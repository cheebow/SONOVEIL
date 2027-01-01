// SONOVEIL reports no latency (D-076): Spectral Blur was removed and the Limiter has no look-ahead, so no
// effect has a processing latency, the plug-in never calls setLatencySamples, and JUCE's latency (a plain
// int in JUCE 9.0.6, read by the wrapper and the host from any thread) is never written after construction.
// That is what removes L-1 (docs/JUCE_LATENCY_THREAD_SAFETY.md): with no write there is no data race.
//
// These tests hold that in place:
//   - every FX type, every sample rate, every FX configuration: no latency, reported or compensated;
//   - the signal is in time: Mix 0 and a bypassed slot give the input back exactly, a non-limiting Limiter
//     in series and on one parallel layer changes nothing;
//   - the processor never reports a latency and never tells the host one (prepare at every rate, every
//     factory sound, state restores, FX type changes, undo / redo);
//   - the Limiter without look-ahead: ceiling, release, stereo link, block sizes, no heap use, finite;
//   - a stored Spectral Blur (FX type 55) is read as Off, not clamped into Multiband Stereo Imager (54);
//   - the former L-1 reproductions (X1, X2a, X2b: Tests/KnownIssueLatencyRace.cpp at commit bddff53) as
//     regular tests: the same threads, the latency read everywhere, every read 0. Under ThreadSanitizer
//     they must be clean; before D-076 they reported JUCE's race on every run.
#include "Core/FxMigration.h"
#include "Core/FxTypes.h"
#include "Core/ParameterRegistry.h"
#include "DSP/Engine.h"
#include "DSP/FX/FxRack.h"
#include "Plugin/StateIO.h"
#include "Presets/PresetLibrary.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <cmath>
#include <random>
#include <thread>

#if JUCE_WINDOWS
 #include <cheebow/testing/AllocationWatch.h>
#else
 #include <pthread.h>
#endif

#if JUCE_MAC
extern "C" void (*malloc_logger) (uint32_t type, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t result, uint32_t numHotFramesToSkip);
#endif

namespace
{
using namespace sonoveil;
using namespace sonoveil::dsp;
using fx::Type;

constexpr double rates[] = { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 };
constexpr double rate = 48000.0;

struct Stereo
{
    std::vector<float> l, r;
};

Stereo noise (int n, std::uint32_t seed, float amp)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> u (-amp, amp);
    Stereo s { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i) { s.l[(size_t) i] = u (rng); s.r[(size_t) i] = u (rng); }
    return s;
}

void setType (FxSlotValues& s, Type t, float mix = 1.0f)
{
    s.type = (int) t;
    s.on = true;
    s.mix = mix;
    const auto& ti = fx::info (t);
    for (int k = 0; k < fx::numSlotParams; ++k)
        s.p[(size_t) k] = k < ti.numParams ? fx::normalised (t, k, ti.params[(size_t) k].defaultValue) : 0.5f;
}

FxTypes typesOf (const FxValues& v)
{
    FxTypes t {};
    for (int i = 0; i < fx::numSlots; ++i) t[(size_t) i] = v.slots[(size_t) i].type;
    return t;
}

Stereo runBus (FxRack& rack, const FxValues& v, int bus, Stereo in, int block)
{
    size_t pos = 0;
    while (pos < in.l.size())
    {
        const int len = (int) std::min<size_t> ((size_t) block, in.l.size() - pos);
        fxunits::Context c { rate, 120.0 };
        c.beat0 = (double) pos / rate * 2.0;
        rack.beginBlock (v, c);
        rack.processBus (bus, in.l.data() + pos, in.r.data() + pos, len);
        pos += (size_t) len;
    }
    return in;
}

float maxDiff (const Stereo& a, const Stereo& b)
{
    float m = 0.0f;
    for (size_t i = 0; i < a.l.size(); ++i) m = std::max ({ m, std::abs (a.l[i] - b.l[i]), std::abs (a.r[i] - b.r[i]) });
    return m;
}

bool allFinite (const Stereo& s)
{
    for (size_t i = 0; i < s.l.size(); ++i)
        if (! std::isfinite (s.l[i]) || ! std::isfinite (s.r[i])) return false;
    return true;
}

// The Limiter as a unit, on its own: Ceiling (dB), Release (ms), in blocks of `block`.
Stereo limit (Stereo in, float ceilingDb, float releaseMs, int block = 256, double sampleRate = rate)
{
    auto unit = fxunits::makeUnit (Type::limiter);
    unit->prepare (sampleRate, 512);
    const float v[fx::numSlotParams] { ceilingDb, releaseMs };
    fxunits::Context c { sampleRate, 120.0 };
    for (size_t pos = 0; pos < in.l.size(); pos += (size_t) block)
        unit->process (in.l.data() + pos, in.r.data() + pos, (int) std::min<size_t> ((size_t) block, in.l.size() - pos), v, c);
    return in;
}

float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }

void prepare (SonoveilAudioProcessor& p, double sampleRate = rate, int block = 256)
{
    p.setPlayConfigDetails (0, 2, sampleRate, block);
    p.prepareToPlay (sampleRate, block);
}

void setPhysical (SonoveilAudioProcessor& p, const juce::String& id, float physical)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (physical));
}

void restore (SonoveilAudioProcessor& p, const juce::MemoryBlock& blob) { p.setStateInformation (blob.getData(), (int) blob.getSize()); }

juce::MemoryBlock stateNow (SonoveilAudioProcessor& p)
{
    juce::MemoryBlock b;
    p.getStateInformation (b);
    return b;
}

// A factory sound with a Limiter on Master 5 - before D-076 the latency of such a state was 72 samples at
// 48 kHz, and with Spectral Blur 4458: the states the L-1 reproductions alternated between.
juce::MemoryBlock stateWithLimiter (int factoryIndex)
{
    SonoveilAudioProcessor p;
    prepare (p);
    p.loadFactoryPreset (factoryIndex);
    setPhysical (p, "fx.master.5.type", (float) Type::limiter);
    p.syncFx();
    return stateNow (p);
}

juce::MemoryBlock stateOfFactory (int factoryIndex)
{
    SonoveilAudioProcessor p;
    prepare (p);
    p.loadFactoryPreset (factoryIndex);
    return stateNow (p);
}

// Stands for the wrapper's listener and a host: reads the latency in every call it gets.
struct ReadingListener final : juce::AudioProcessorListener
{
    void audioProcessorParameterChanged (juce::AudioProcessor* p, int, float) override { read (p); }
    void audioProcessorChanged (juce::AudioProcessor* p, const ChangeDetails& d) override
    {
        ++processorCalls;
        if (d.latencyChanged) ++latencyChanges;
        read (p);
    }
    void read (juce::AudioProcessor* p)
    {
        ++reads;
        if (p->getLatencySamples() != 0) ++nonZero;
    }
    std::atomic<int> reads { 0 }, nonZero { 0 }, processorCalls { 0 }, latencyChanges { 0 };
};

#if JUCE_MAC
// The watched thread is an atomic pthread_t, not a thread_local (see Tests/RealtimeTests.cpp: the hook runs on every thread)
std::atomic<bool> watching { false };
std::atomic<pthread_t> watchedThread {};
std::atomic<int> heapEvents { 0 };
void countHeapEvent (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)
{
    if (watching.load (std::memory_order_relaxed) && pthread_equal (watchedThread.load (std::memory_order_relaxed), pthread_self()) != 0)
        heapEvents.fetch_add (1, std::memory_order_relaxed);
}
// As Tests/RealtimeTests.cpp: counts the heap calls of this thread; -1 when the hook is not called (sanitizers).
int heapCallsDuring (const std::function<void()>& work)
{
    auto* previous = malloc_logger;
    heapEvents = 0;
    watchedThread.store (pthread_self(), std::memory_order_relaxed);
    malloc_logger = countHeapEvent;
    watching.store (true, std::memory_order_relaxed);
    void* volatile probe = std::malloc (64); // the hook must see this one
    std::free (probe);
    const int probeEvents = heapEvents.exchange (0);
    work();
    watching.store (false, std::memory_order_relaxed);
    malloc_logger = previous;
    return probeEvents >= 2 ? heapEvents.load() : -1;
}
#elif JUCE_WINDOWS
// CheebowAudioKit's watch (see Tests/RealtimeTests.cpp)
int heapCallsDuring (const std::function<void()>& work)
{
    using cheebow::audio::test::AllocationWatch;
    if (! AllocationWatch::seesDirectHeapCalls()) return -1;
    {
        const AllocationWatch watch;
        work();
    }
    return AllocationWatch::count();
}
#endif

class ZeroLatencyTests final : public juce::UnitTest
{
public:
    ZeroLatencyTests() : juce::UnitTest ("Zero latency (D-076)", "zerolatency") {}

    void runTest() override
    {
        // ------------------------------------------------------------------------------------------ the FX
        beginTest ("every FX type at every supported sample rate: no latency (type table and prepared unit)");
        {
            expectEquals (fx::numTypes, 55, "Spectral Blur (55) is gone, nothing else");
            expectEquals ((int) fx::typeNames().size(), 55);
            expectEquals (fx::typeFromId ("tex.spectralBlur"), -1);
            for (int t = 0; t < fx::numTypes; ++t)
            {
                expectEquals (fx::info (t).latencySeconds, 0.0, juce::String (fx::info (t).name.data()));
                for (const double sr : rates)
                {
                    expectEquals (fx::latencySamples ((Type) t, sr), 0);
                    if (auto unit = fxunits::makeUnit ((Type) t))
                    {
                        unit->prepare (sr, 512);
                        expectEquals (unit->latency(), 0, juce::String (fx::info (t).name.data()) + " at " + juce::String (sr));
                    }
                }
            }
        }

        beginTest ("every FX configuration: the bus latencies and the engine's FX latency are 0 (each type everywhere, 2000 random chains)");
        {
            std::mt19937 rng (76);
            std::uniform_int_distribution<int> anyType (0, fx::numTypes - 1);
            auto check = [&] (const FxTypes& types) {
                for (const double sr : rates)
                {
                    for (int bus = 0; bus < fx::numBuses; ++bus)
                        if (FxRack::latencyFor (types, bus, sr) != 0) return false;
                    std::vector<float> values;
                    for (const auto& d : params::all()) values.push_back (d.defaultValue);
                    for (int s = 0; s < fx::numSlots; ++s) values[*params::indexOf (fx::slotParamId (s, "type"))] = (float) types[(size_t) s];
                    if (Engine::fxLatencyFor (values, sr) != 0) return false;
                }
                return true;
            };
            bool ok = true;
            for (int t = 0; t < fx::numTypes; ++t) { FxTypes types; types.fill (t); ok = ok && check (types); }
            for (int k = 0; k < 2000; ++k) { FxTypes types; for (auto& t : types) t = anyType (rng); ok = ok && check (types); }
            expect (ok);
            // and the units the rack actually holds
            FxRack rack;
            rack.prepare (rate, 512);
            for (int t = 0; t < fx::numTypes; ++t)
            {
                FxTypes types;
                types.fill (t);
                rack.buildNow (types);
                for (int bus = 0; bus < fx::numBuses; ++bus) expectEquals (rack.busLatency (bus), 0);
            }
        }

        beginTest ("the signal is in time: every type at Mix 0 and switched off gives the input back (no dry delay)");
        {
            const auto in = noise (4096, 3, 0.4f);
            for (int t = 1; t < fx::numTypes; ++t)
                for (const bool switchedOff : { false, true })
                {
                    FxValues v;
                    v.spillover = false;
                    const int s0 = fx::firstSlot[fx::busMaster];
                    setType (v.slots[(size_t) s0], (Type) t, switchedOff ? 1.0f : 0.0f);
                    v.slots[(size_t) s0].on = ! switchedOff;
                    FxRack rack;
                    rack.prepare (rate, 512);
                    rack.buildNow (typesOf (v));
                    const auto out = runBus (rack, v, fx::busMaster, in, 256);
                    const float d = maxDiff (out, in);
                    expect (d < 1.0e-6f, juce::String (fx::info (t).name.data()) + (switchedOff ? " off" : " Mix 0") + ": " + juce::String (d));
                }
        }

        beginTest ("the signal is in time: a non-limiting Limiter in series (Master) and on one parallel path (Layer A) changes nothing");
        {
            std::vector<float> values;
            for (const auto& d : params::all()) values.push_back (d.defaultValue);
            auto set = [&] (std::vector<float>& vals, const std::string& id, float v) { vals[*params::indexOf (id)] = v; };
            for (const char* l : { "a", "b" })
            {
                set (values, std::string ("layer.") + l + ".enabled", 1.0f);
                set (values, std::string ("layer.") + l + ".engine", 0.0f);
                set (values, std::string ("layer.") + l + ".amp.attack", 0.001f);
                set (values, std::string ("layer.") + l + ".level", -18.0f);
            }
            set (values, "fx.sendA.fromA", 30.0f); // a send and its return run in parallel with the dry layers
            set (values, "fx.sendA.fromB", 30.0f);
            auto render = [&] (const std::vector<float>& vals) {
                Engine e;
                e.prepare (rate, 512);
                e.setBaseValues (vals);
                e.buildFx (vals);
                std::vector<float> l (24064), r (24064);
                for (size_t pos = 0; pos < l.size(); pos += 256)
                {
                    std::vector<MidiEvent> ev;
                    if (pos == 0) ev.push_back ({ 0, MidiEvent::Type::noteOn, 57, 1.0f });
                    e.process (l.data() + pos, r.data() + pos, 256, ev);
                }
                return Stereo { l, r };
            };
            const auto plain = render (values);
            for (const char* where : { "fx.a.1", "fx.master.1", "fx.sendA.2" })
            {
                auto limited = values;
                set (limited, std::string (where) + ".type", (float) Type::limiter);
                set (limited, std::string (where) + ".p1", 1.0f); // ceiling 0 dB: never reached here
                expectEquals (Engine::fxLatencyFor (limited, rate), 0);
                // not bit-exact: at Mix 100 % the slot still adds dry * cos (pi / 2) ~ 6e-17 and rounds the wet
                // gain sin (pi / 2); a delay of even one sample would differ by the size of the signal
                const float d = maxDiff (render (limited), plain);
                float peak = 0.0f;
                for (const float x : plain.l) peak = std::max (peak, std::abs (x));
                expect (peak > 0.01f, "the sound is too quiet to tell");
                expect (d < 1.0e-6f, juce::String (where) + ": the Limiter changed or delayed the sound by " + juce::String (d));
            }
        }

        // ------------------------------------------------------------------------------------ the Limiter
        beginTest ("Limiter: an impulse far over the ceiling comes out at its own sample, at the ceiling; nothing before it");
        {
            Stereo in { std::vector<float> (4800), std::vector<float> (4800) };
            in.l[1000] = 4.0f;
            in.r[1000] = -2.0f;
            const auto out = limit (in, -6.0f, 60.0f);
            const float ceiling = dbToGain (-6.0f);
            expectWithinAbsoluteError (out.l[1000], ceiling, 1.0e-6f);
            expectWithinAbsoluteError (out.r[1000], -0.5f * ceiling, 1.0e-6f); // the same gain on both sides (stereo link)
            float before = 0.0f, after = 0.0f;
            for (size_t i = 0; i < 1000; ++i) before = std::max (before, std::abs (out.l[i]));
            for (size_t i = 1001; i < out.l.size(); ++i) after = std::max ({ after, std::abs (out.l[i]), std::abs (out.r[i]) });
            expectEquals (before, 0.0f);
            expectEquals (after, 0.0f);
            expect (allFinite (out));
        }

        beginTest ("Limiter: a sine over the ceiling settles at the ceiling, without overshoot or wobble; the gain then holds");
        {
            for (const double sr : rates)
            {
                const int n = (int) sr; // 1 s
                Stereo in { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
                for (int i = 0; i < n; ++i) in.l[(size_t) i] = in.r[(size_t) i] = (float) std::sin (2.0 * 3.141592653589793 * 220.0 * i / sr);
                const auto out = limit (in, -6.0f, 60.0f, 256, sr);
                const float ceiling = dbToGain (-6.0f);
                float peak = 0.0f, lateLow = 1.0f, lateHigh = 0.0f;
                for (int i = 0; i < n; ++i) peak = std::max (peak, std::abs (out.l[(size_t) i]));
                // from 0.5 s on: the peak of each cycle (220 Hz) stays the same
                const int cycle = (int) (sr / 220.0) + 1;
                for (int start = n / 2; start + cycle <= n; start += cycle)
                {
                    float m = 0.0f;
                    for (int i = start; i < start + cycle; ++i) m = std::max (m, std::abs (out.l[(size_t) i]));
                    lateLow = std::min (lateLow, m);
                    lateHigh = std::max (lateHigh, m);
                }
                const auto label = "at " + juce::String (sr);
                expect (peak <= ceiling + 1.0e-6f, label + ": over the ceiling " + juce::String (peak));
                expect (lateHigh - lateLow < 0.02f * ceiling, label + ": the cycle peaks wobble " + juce::String (lateLow) + ".." + juce::String (lateHigh));
                expect (lateLow > 0.9f * ceiling, label + ": limited far below the ceiling " + juce::String (lateLow));
                expect (allFinite (out));
            }
        }

        beginTest ("Limiter: after a sudden peak the gain comes back with Release; a shorter Release comes back sooner");
        {
            auto recovery = [&] (float releaseMs) {
                const int n = 96000; // 2 s
                Stereo in { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
                for (int i = 0; i < n; ++i)
                {
                    const float s = (float) std::sin (2.0 * 3.141592653589793 * 330.0 * i / rate);
                    const bool burst = i >= 4800 && i < 5280; // 10 ms at 4.0
                    in.l[(size_t) i] = in.r[(size_t) i] = (burst ? 4.0f : 0.1f) * s;
                }
                const auto out = limit (in, -6.0f, releaseMs);
                expect (allFinite (out));
                float peak = 0.0f;
                for (const float x : out.l) peak = std::max (peak, std::abs (x));
                expect (peak <= dbToGain (-6.0f) + 1.0e-6f);
                // the first sample after the burst where the gain (out / in on the louder samples) is back to 0.95
                // (from 0.125: a one-pole release takes 2.86 time constants)
                for (int i = 5280; i < n; ++i)
                    if (std::abs (in.l[(size_t) i]) > 0.05f && std::abs (out.l[(size_t) i] / in.l[(size_t) i]) > 0.95f) return i - 5280;
                return n;
            };
            const int fast = recovery (10.0f), slow = recovery (500.0f);
            logMessage ("back to 0.95 after " + juce::String (fast) + " samples (Release 10 ms), " + juce::String (slow) + " (500 ms)");
            expect (fast < slow);
            expect (fast < 48000 / 10, "Release 10 ms did not come back within 100 ms");
            expect (slow > 48000 && slow < 96000 - 5280, "Release 500 ms: not back in about 1.4 s");
        }

        beginTest ("Limiter: every Ceiling holds on loud noise; long continuous input stays bounded and finite");
        {
            const auto in = noise (96000, 5, 3.0f);
            for (const float ceilingDb : { -24.0f, -12.0f, -6.0f, -1.0f, 0.0f })
                for (const float releaseMs : { 1.0f, 60.0f, 1000.0f })
                {
                    const auto out = limit (in, ceilingDb, releaseMs);
                    float peak = 0.0f;
                    for (size_t i = 0; i < out.l.size(); ++i) peak = std::max ({ peak, std::abs (out.l[i]), std::abs (out.r[i]) });
                    expect (allFinite (out));
                    expect (peak <= dbToGain (ceilingDb) + 1.0e-6f, "ceiling " + juce::String (ceilingDb) + " dB: " + juce::String (peak));
                    expect (peak > 0.5f * dbToGain (ceilingDb), "the output collapsed");
                }
            Stereo huge = noise (4800, 6, 1.0e6f); // extreme finite input
            const auto out = limit (huge, -1.0f, 60.0f);
            expect (allFinite (out));
        }

        beginTest ("Limiter: stereo link - a loud left lowers the right by the same gain");
        {
            const int n = 9600;
            Stereo in { std::vector<float> ((size_t) n), std::vector<float> ((size_t) n) };
            for (int i = 0; i < n; ++i)
            {
                in.l[(size_t) i] = 2.0f * (float) std::sin (2.0 * 3.141592653589793 * 200.0 * i / rate);
                in.r[(size_t) i] = 0.1f * (float) std::sin (2.0 * 3.141592653589793 * 3000.0 * i / rate);
            }
            const auto out = limit (in, -6.0f, 60.0f);
            float worst = 0.0f;
            for (int i = 0; i < n; ++i)
                if (std::abs (in.l[(size_t) i]) > 0.2f && std::abs (in.r[(size_t) i]) > 0.02f && std::abs (out.l[(size_t) i]) < dbToGain (-6.0f) - 1.0e-4f)
                    worst = std::max (worst, std::abs (out.l[(size_t) i] / in.l[(size_t) i] - out.r[(size_t) i] / in.r[(size_t) i]));
            expect (worst < 1.0e-4f, "the two sides got different gains: " + juce::String (worst));
            float rightPeak = 0.0f; // after the first 20 ms (before the left reaches the ceiling nothing is lowered)
            for (size_t i = 960; i < out.r.size(); ++i) rightPeak = std::max (rightPeak, std::abs (out.r[i]));
            expect (rightPeak < 0.06f, "the quiet right side was not lowered with the left: " + juce::String (rightPeak));
        }

        beginTest ("Limiter: the same output for every block size (1, 7, 64, 256, 512)");
        {
            const auto in = noise (24000, 8, 1.5f);
            const auto reference = limit (in, -3.0f, 40.0f, 512);
            for (const int block : { 1, 7, 64, 256 })
                expectEquals (maxDiff (limit (in, -3.0f, 40.0f, block), reference), 0.0f, "block " + juce::String (block));
        }

        beginTest ("Limiter in a slot: switched off and at Mix 0 the input comes out unchanged and in time; Mix 100 % is bounded");
        {
            const auto in = noise (9600, 9, 1.5f);
            for (const int mode : { 0, 1, 2 }) // 0: off, 1: Mix 0, 2: Mix 100 %
            {
                FxValues v;
                v.spillover = false;
                const int s0 = fx::firstSlot[fx::busMaster];
                setType (v.slots[(size_t) s0], Type::limiter, mode == 1 ? 0.0f : 1.0f);
                v.slots[(size_t) s0].p[0] = fx::normalised (Type::limiter, 0, -6.0f);
                v.slots[(size_t) s0].on = mode != 0;
                FxRack rack;
                rack.prepare (rate, 512);
                rack.buildNow (typesOf (v));
                const auto out = runBus (rack, v, fx::busMaster, in, 64);
                if (mode < 2) expect (maxDiff (out, in) < 1.0e-6f, mode == 0 ? "off" : "Mix 0");
                else
                {
                    float peak = 0.0f;
                    for (size_t i = 0; i < out.l.size(); ++i) peak = std::max ({ peak, std::abs (out.l[i]), std::abs (out.r[i]) });
                    expect (peak <= dbToGain (-6.0f) + 1.0e-5f, "Mix 100 %: " + juce::String (peak));
                }
            }
        }

       #if JUCE_MAC || JUCE_WINDOWS
        beginTest ("Limiter: process makes no heap call");
        {
            auto unit = fxunits::makeUnit (Type::limiter);
            unit->prepare (rate, 512);
            auto in = noise (512, 10, 2.0f);
            const float v[fx::numSlotParams] { -6.0f, 60.0f };
            fxunits::Context c { rate, 120.0 };
            const int calls = heapCallsDuring ([&] { for (int k = 0; k < 200; ++k) unit->process (in.l.data(), in.r.data(), 512, v, c); });
            if (calls < 0) logMessage ("the heap hook is not called in this build (sanitizers): not checked");
            else expectEquals (calls, 0);
        }
       #endif

        // ------------------------------------------------------------------------------------ the plug-in
        beginTest ("the processor never reports a latency and never tells the host one: prepare at every rate and block size");
        {
            SonoveilAudioProcessor p;
            ReadingListener host;
            p.addListener (&host);
            expectEquals (p.getLatencySamples(), 0);
            for (const double sr : rates)
                for (const int block : { 32, 256, 1024 })
                {
                    prepare (p, sr, block);
                    expectEquals (p.getLatencySamples(), 0);
                }
            p.removeListener (&host);
            expectEquals (host.latencyChanges.load(), 0);
            expectEquals (host.nonZero.load(), 0);
        }

        beginTest ("the processor never reports a latency: every factory sound, state restores, FX type changes in every slot, undo / redo");
        {
            SonoveilAudioProcessor p;
            prepare (p);
            ReadingListener host;
            p.addListener (&host);
            const int count = (int) presets::factory().size();
            expectEquals (count, 145); // the 129 of 0.1.x + the 16 added in 0.2.0 (D-097)
            for (int i = 0; i < count; ++i)
            {
                p.loadFactoryPreset (i);
                expectEquals (p.getLatencySamples(), 0, presets::factory()[(size_t) i].name);
            }
            const auto limited = stateWithLimiter (7);
            for (int k = 0; k < 6; ++k)
            {
                restore (p, k % 2 == 0 ? limited : stateOfFactory (k));
                expectEquals (p.getLatencySamples(), 0);
            }
            for (int slot = 0; slot < fx::numSlots; ++slot)
                for (const Type t : { Type::limiter, Type::hall, Type::multibandImager, Type::off })
                {
                    setPhysical (p, juce::String (fx::slotParamId (slot, "type")), (float) t);
                    p.syncFx();
                }
            expectEquals (p.getLatencySamples(), 0);
            p.loadFactoryPreset (3);
            p.loadFactoryPreset (73);
            while (p.canUndo()) { p.undo(); expectEquals (p.getLatencySamples(), 0); }
            while (p.canRedo()) { p.redo(); expectEquals (p.getLatencySamples(), 0); }
            p.removeListener (&host);
            expect (host.reads.load() > 0);
            expectEquals (host.latencyChanges.load(), 0);
            expectEquals (host.processorCalls.load(), 0, "audioProcessorChanged was called (nothing should tell the host a change of the processor)");
            expectEquals (host.nonZero.load(), 0);
        }

        // --------------------------------------------------------------------- a stored Spectral Blur (55)
        beginTest ("a host state with Spectral Blur (type 55) restores it as Off - not Multiband Stereo Imager - and leaves the rest alone");
        {
            // as a state saved before D-076: Master 3 = Spectral Blur (with its route), Master 2 = Multiband Imager (54)
            const auto base = stateOfFactory (73);
            auto decoded = stateio::decode (base.getData(), (int) base.getSize());
            expect (decoded.ok);
            auto setEntry = [&] (const std::string& id, double value) {
                for (auto& e : decoded.entries) if (e.id == id) { e.value = value; return; }
                decoded.entries.push_back ({ id, value });
            };
            setEntry ("fx.master.3.type", 55.0);
            setEntry ("fx.master.3.mix", 45.0);
            setEntry ("fx.master.3.p2", 0.5);
            setEntry ("fx.master.2.type", 54.0);
            setEntry ("fx.a.1.type", 11.0); // Limiter stays a Limiter
            mod::Route toRemoved, toMix, toOther;
            toRemoved.source = "macro.fx.6"; toRemoved.destination = "fx.master.3.p2"; toRemoved.amount = 0.3f;
            toMix.source = "macro.fx.5";     toMix.destination = "fx.master.3.mix";    toMix.amount = 0.3f;
            toOther.source = "macro.fx.6";   toOther.destination = "fx.master.2.p2";   toOther.amount = 0.2f;
            decoded.meta.routes = { toRemoved, toMix, toOther };
            const auto old = stateio::encode (decoded.entries, decoded.meta);

            const auto read = stateio::decode (old.getData(), (int) old.getSize());
            int routesToRemoved = 0;
            for (const auto& r : read.meta.routes) routesToRemoved += r.destination == "fx.master.3.p2";
            expectEquals (routesToRemoved, 0, "a route to the removed effect's parameter is still there");
            expectEquals ((int) read.meta.routes.size(), 2);

            SonoveilAudioProcessor p;
            prepare (p);
            ReadingListener host;
            p.addListener (&host);
            restore (p, old);
            expect (! p.lastStateWasRejected());
            auto value = [&] (const char* id) { return p.apvts.getRawParameterValue (id)->load(); };
            expectEquals ((int) value ("fx.master.3.type"), (int) Type::off);
            expectEquals ((int) value ("fx.master.2.type"), (int) Type::multibandImager);
            expectEquals ((int) value ("fx.a.1.type"), (int) Type::limiter);
            expectWithinAbsoluteError (value ("fx.master.3.mix"), 45.0f, 1.0e-4f);
            expectEquals (p.getLatencySamples(), 0);
            p.removeListener (&host);
            expectEquals (host.nonZero.load(), 0);
            // and it renders: finite, not silent
            juce::AudioBuffer<float> buffer (2, 256);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
            float level = 0.0f;
            bool finite = true;
            for (int b = 0; b < 200; ++b)
            {
                buffer.clear();
                p.processBlock (buffer, midi);
                midi.clear();
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < 256; ++i) finite = finite && std::isfinite (buffer.getSample (c, i));
                level = std::max (level, buffer.getMagnitude (0, 256));
            }
            expect (finite && level > 1.0e-3f, "the restored sound does not play: " + juce::String (level));
        }

        beginTest ("migration: only 55 is turned off; 54 and 56 are as before (56 is out of range and clamped, as any broken value); routes elsewhere stay");
        {
            std::vector<state::Entry> e { { "fx.master.1.type", 55.0 }, { "fx.master.2.type", 54.0 }, { "fx.master.3.type", 55.4 },
                                          { "fx.master.4.type", 11.0 }, { "fx.a.2.type", 56.0 }, { "fx.b.1.type", 0.0 } };
            std::vector<mod::Route> routes;
            for (const char* d : { "fx.master.1.p1", "fx.master.1.p8", "fx.master.1.on", "fx.master.2.p1", "fx.master.3.p4", "fx.master.4.p1" })
            {
                mod::Route r;
                r.source = "lfo1";
                r.destination = d;
                routes.push_back (r);
            }
            expectEquals (fx::migrateRemovedTypes (e, routes), 2);
            expectEquals (e[0].value, 0.0);
            expectEquals (e[1].value, 54.0);
            expectEquals (e[2].value, 0.0);
            expectEquals (e[3].value, 11.0);
            expectEquals (e[4].value, 56.0);
            juce::StringArray left;
            for (const auto& r : routes) left.add (r.destination);
            expectEquals (left.joinIntoString (","), juce::String ("fx.master.1.on,fx.master.2.p1,fx.master.4.p1"));
            const auto validated = state::validate (state::currentStateVersion, e);
            expect (validated.ok);
            expectEquals ((int) validated.values[*params::indexOf ("fx.a.2.type")], fx::numTypes - 1); // clamped, as before D-076
            expectEquals ((int) validated.values[*params::indexOf ("fx.master.1.type")], 0);
            // nothing to do: nothing changes
            std::vector<state::Entry> clean { { "fx.master.1.type", 17.0 } };
            std::vector<mod::Route> none = routes;
            expectEquals (fx::migrateRemovedTypes (clean, none), 0);
            expectEquals ((int) none.size(), (int) routes.size());
            // non-finite: left for validation to reject
            std::vector<state::Entry> nan { { "fx.master.1.type", std::numeric_limits<double>::quiet_NaN() } };
            expectEquals (fx::migrateRemovedTypes (nan, none), 0);
            expect (! state::validate (state::currentStateVersion, nan).ok);
        }

        beginTest ("a preset file with Spectral Blur (an FX Chain as C02 Dissolve was) reads it as Off and drops its route");
        {
            const juce::String json = R"({ "schemaVersion": 1, "uuid": "00000000-0000-4000-8000-000000000076", "kind": "fxChain", "name": "Old Dissolve",
                "author": "test", "status": "candidate", "description": "", "tags": {}, "familyId": null, "familyName": null, "variantRole": null,
                "payload": { "parameters": { "fx.master.1.type": 55, "fx.master.1.on": 1, "fx.master.1.mix": 30, "fx.master.1.p2": 0.45,
                                             "fx.master.2.type": 21, "fx.master.3.type": 17 },
                             "routes": [ { "source": "macro.fx.1", "destination": "fx.master.3.mix", "amount": 0.3, "polarity": "bipolar", "curve": "linear", "enabled": true },
                                         { "source": "macro.fx.6", "destination": "fx.master.1.p2", "amount": 0.3, "polarity": "bipolar", "curve": "linear", "enabled": true } ] } })";
            presets::Preset preset;
            const auto error = presets::parse (json, preset);
            expect (error.isEmpty(), error);
            double type1 = -1.0, type2 = -1.0;
            for (const auto& e : preset.parameters)
            {
                if (e.id == "fx.master.1.type") type1 = e.value;
                if (e.id == "fx.master.2.type") type2 = e.value;
            }
            expectEquals (type1, 0.0);
            expectEquals (type2, 21.0);
            expectEquals ((int) preset.routes.size(), 1);
            expect (preset.routes.size() == 1 && preset.routes[0].destination == "fx.master.3.mix");
        }

        // ---------------------------------------------------------------- the former L-1 reproductions
        // Tests/KnownIssueLatencyRace.cpp (commit bddff53) ran these as "--known-issue" cases, outside the test
        // suite, because ThreadSanitizer reported JUCE's latency race in each of them on every run. The same
        // threads and the same alternation of sounds (the effects that had a latency then), now as tests.
        beginTest ("former L-1 X1 (wrapper-read): two threads apply sounds while a listener reads the latency in every notification");
        {
            const auto limited = stateWithLimiter (7), plain = stateOfFactory (3);
            SonoveilAudioProcessor p;
            prepare (p);
            ReadingListener listener;
            p.addListener (&listener);
            std::atomic<bool> stop { false };
            std::atomic<int> hostRounds { 0 };
            std::thread hostThread ([&] {
                for (int i = 0; ! stop.load(); ++i)
                {
                    restore (p, i % 2 == 0 ? limited : plain);
                    if (i % 5 == 0) p.prepareToPlay (i % 10 == 0 ? 96000.0 : rate, 256);
                    ++hostRounds;
                }
            });
            const auto start = juce::Time::getMillisecondCounter();
            int rounds = 0;
            while (juce::Time::getMillisecondCounter() - start < 1500 || (hostRounds.load() < 6 && juce::Time::getMillisecondCounter() - start < 30000))
            {
                p.loadFactoryPreset (rounds % 7);
                setPhysical (p, "fx.master.5.type", (float) (rounds % 2 == 0 ? Type::limiter : Type::off));
                p.syncFx();
                ++rounds;
            }
            stop = true;
            hostThread.join();
            p.removeListener (&listener);
            logMessage (juce::String (rounds) + " message-thread rounds, " + juce::String (hostRounds.load()) + " host-thread rounds, "
                        + juce::String (listener.reads.load()) + " reads");
            expect (rounds > 2 && hostRounds.load() > 2 && listener.reads.load() > 2);
            expectEquals (listener.nonZero.load(), 0);
            expectEquals (listener.latencyChanges.load(), 0);
        }

        beginTest ("former L-1 X2a (host-read-restore): one thread restores states and prepares, another reads the latency whenever it likes");
        {
            const auto limited = stateWithLimiter (7), plain = stateOfFactory (3);
            SonoveilAudioProcessor p;
            prepare (p);
            std::atomic<bool> stop { false };
            std::atomic<int> nonZero { 0 }, reads { 0 }, writes { 0 };
            std::thread reader ([&] { while (! stop.load()) { if (p.getLatencySamples() != 0) ++nonZero; ++reads; std::this_thread::yield(); } });
            std::thread writer ([&] {
                for (int i = 0; ! stop.load(); ++i)
                {
                    restore (p, i % 2 == 0 ? limited : plain);
                    if (i % 4 == 0) p.prepareToPlay (rates[(size_t) (i / 4) % std::size (rates)], 256);
                    ++writes;
                }
            });
            for (int i = 0; i < 300 && (i < 10 || writes.load() < 6); ++i) juce::Thread::sleep (100);
            stop = true;
            reader.join();
            writer.join();
            logMessage (juce::String (reads.load()) + " reads, " + juce::String (writes.load()) + " restores");
            expect (reads.load() > 2 && writes.load() > 2);
            expectEquals (nonZero.load(), 0);
        }

        beginTest ("former L-1 X2b (host-read-message): the message thread changes FX types, another thread reads the latency");
        {
            SonoveilAudioProcessor p;
            prepare (p);
            p.loadFactoryPreset (3);
            std::atomic<bool> stop { false };
            std::atomic<int> nonZero { 0 }, reads { 0 };
            std::thread reader ([&] { while (! stop.load()) { if (p.getLatencySamples() != 0) ++nonZero; ++reads; std::this_thread::yield(); } });
            const auto start = juce::Time::getMillisecondCounter();
            int rounds = 0;
            while (juce::Time::getMillisecondCounter() - start < 1000)
            {
                setPhysical (p, "fx.master.5.type", (float) (rounds % 3 == 0 ? Type::limiter : rounds % 3 == 1 ? Type::cloud : Type::off));
                p.syncFx();
                ++rounds;
            }
            stop = true;
            reader.join();
            logMessage (juce::String (reads.load()) + " reads, " + juce::String (rounds) + " FX type changes");
            expect (reads.load() > 2 && rounds > 2);
            expectEquals (nonZero.load(), 0);
        }
    }
};

ZeroLatencyTests zeroLatencyTests;
} // namespace
