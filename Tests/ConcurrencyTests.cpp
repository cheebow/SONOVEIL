// Concurrent access (docs/PRE_RELEASE_QUALITY_REPORT.md): the hand-over to the audio thread, and the
// processor used by an audio thread, the message thread and a host's state thread at the same time.
// These tests check what can be observed (consistent values, no lost update); the data races
// themselves are found by running this file under ThreadSanitizer (the report has the command).
#include "Core/LatestValue.h"
#include "Core/ModData.h"
#include "Core/ParameterRegistry.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

#include <atomic>
#include <thread>

namespace
{
// Every word carries the same number: a copy that mixes two publishes shows two numbers.
struct Payload
{
    std::array<std::uint64_t, 1024> words {};

    static Payload of (std::uint64_t n)
    {
        Payload p;
        p.words.fill (n);
        return p;
    }
    bool consistent() const
    {
        for (const auto w : words)
            if (w != words[0]) return false;
        return true;
    }
};

class ConcurrencyTests final : public juce::UnitTest
{
public:
    ConcurrencyTests() : juce::UnitTest ("Concurrency", "concurrency") {}

    void runTest() override
    {
        beginTest ("LatestValue: nothing to take before the first publish, each publish is taken once");
        {
            sonoveil::LatestValue<Payload> box;
            auto out = Payload::of (7);
            expect (! box.take (out));
            expectEquals ((int) out.words[0], 7, "a failed take leaves the caller's value alone");
            box.publish (Payload::of (1));
            expect (box.take (out));
            expectEquals ((int) out.words[0], 1);
            expect (! box.take (out), "the same value is not delivered twice");
            box.publish (Payload::of (2));
            box.publish (Payload::of (3));
            expect (box.take (out));
            expectEquals ((int) out.words[0], 3, "the newest publish wins");
            expect (! box.take (out));
            box.publish (Payload::of (4)); // left in the box: the destructor frees it (checked by ASan / leak detection)
        }

        beginTest ("LatestValue: one writer, one reader - values arrive whole, in order, and the last one arrives");
        {
            sonoveil::LatestValue<Payload> box;
            constexpr std::uint64_t last = 200000;
            std::atomic<bool> torn { false }, backwards { false };
            std::atomic<std::uint64_t> seen { 0 };
            std::atomic<int> taken { 0 };
            std::thread reader ([&] {
                auto out = std::make_unique<Payload>();
                std::uint64_t previous = 0;
                while (previous < last)
                {
                    if (! box.take (*out)) continue;
                    if (! out->consistent()) torn = true;
                    if (out->words[0] <= previous) backwards = true;
                    previous = out->words[0];
                    seen = previous;
                    ++taken;
                }
            });
            for (std::uint64_t n = 1; n <= last; ++n) box.publish (Payload::of (n));
            reader.join();
            expect (! torn.load(), "a value mixed from two publishes");
            expect (! backwards.load(), "an older value after a newer one");
            expectEquals ((juce::int64) seen.load(), (juce::int64) last, "the last publish is delivered");
            expect (taken.load() > 0);
        }

        beginTest ("LatestValue: several writers at once - values still arrive whole and every writer's last publish is seen or superseded");
        {
            sonoveil::LatestValue<Payload> box;
            constexpr int writers = 3;
            constexpr std::uint64_t perWriter = 60000;
            std::atomic<bool> torn { false }, stop { false };
            std::atomic<int> taken { 0 };
            std::atomic<std::uint64_t> lastSeen { 0 };
            std::thread reader ([&] {
                auto out = std::make_unique<Payload>();
                while (! stop.load())
                    if (box.take (*out))
                    {
                        if (! out->consistent()) torn = true;
                        lastSeen = out->words[0];
                        ++taken;
                    }
                if (box.take (*out)) // whatever was published last
                {
                    if (! out->consistent()) torn = true;
                    lastSeen = out->words[0];
                }
            });
            std::vector<std::thread> threads;
            for (int w = 0; w < writers; ++w)
                threads.emplace_back ([&box, w] {
                    for (std::uint64_t n = 1; n <= perWriter; ++n) box.publish (Payload::of ((std::uint64_t) (w + 1) * 1000000 + n));
                });
            for (auto& t : threads) t.join();
            stop = true;
            reader.join();
            expect (! torn.load(), "a value mixed from two publishes");
            expectEquals ((juce::int64) (lastSeen.load() % 1000000), (juce::int64) perWriter, "the value that ends up delivered is some writer's last one");
            expect (taken.load() > 0);
        }

        beginTest ("processor: the audio thread renders while the message thread loads presets and edits routes, shapes and patterns");
        {
            SonoveilAudioProcessor p;
            p.setPlayConfigDetails (0, 2, 48000.0, 256);
            p.prepareToPlay (48000.0, 256);
            std::atomic<bool> stop { false }, nonFinite { false };
            std::atomic<int> blocks { 0 };
            std::thread audio ([&] {
                juce::AudioBuffer<float> buffer (2, 256);
                juce::MidiBuffer midi;
                int n = 0;
                while (! stop.load())
                {
                    midi.clear();
                    if (n % 40 == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 48 + (n / 40) % 24, 0.8f), 0);
                    if (n % 40 == 30) midi.addEvent (juce::MidiMessage::noteOff (1, 48 + (n / 40) % 24), 0);
                    buffer.clear();
                    p.processBlock (buffer, midi);
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < 256; ++i)
                            if (! std::isfinite (buffer.getSample (ch, i))) nonFinite = true;
                    ++n;
                    ++blocks;
                }
            });
            const auto& factory = sonoveil::presets::factory();
            juce::Random rng (11);
            for (int round = 0; round < 60; ++round)
            {
                expect (p.loadFactoryPreset (rng.nextInt ((int) factory.size())));
                auto routes = p.getModRoutes();
                sonoveil::mod::Route r;
                r.source = "lfo1";
                r.destination = "layer.a.filter.cutoff";
                r.amount = rng.nextFloat() * 0.5f;
                routes.push_back (r);
                p.setModRoutes (routes); // may be refused (too many routes): the previous graph stays
                auto shapes = p.getModData();
                shapes.seqs[0].steps[(size_t) rng.nextInt (16)].value = rng.nextFloat() * 2.0f - 1.0f;
                p.setModData (shapes);
                auto patterns = p.getFxData();
                patterns.slots[0].custom = true;
                patterns.slots[0].steps[(size_t) rng.nextInt (16)] = rng.nextFloat();
                p.setFxData (patterns);
                p.syncFx();
                (void) p.getTailLengthSeconds();
                (void) p.getPeak (0);
                std::this_thread::sleep_for (std::chrono::milliseconds (2));
            }
            stop = true;
            audio.join();
            expect (! nonFinite.load(), "non-finite output");
            expect (blocks.load() > 0);
        }
    }
};

ConcurrencyTests concurrencyTests;
} // namespace
