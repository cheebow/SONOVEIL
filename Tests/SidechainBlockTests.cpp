// The external sidechain (SPEC §2) in a host block larger than the processor's input copy. The input bus shares its channels with
// the output, so the sidechain must be read before the output overwrites it; the engine renders the host block in chunks of the
// prepared size. A host block of N chunks must therefore sound exactly like N host blocks of one chunk each (the same chunks reach
// the engine). This compares only such pairs: other block-size differences of the modulation are a separate, known matter.
#include "Core/ModRouting.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

#include <cmath>
#include <vector>

namespace
{
using namespace sonoveil;

constexpr double rate = 48000.0;
constexpr int prepared = 512;
constexpr int total = 3 * 16384;

mod::Route route (const std::string& src, const std::string& dest, float amount)
{
    mod::Route r;
    r.source = src;
    r.destination = dest;
    r.amount = amount;
    return r;
}

// the sidechain: bursts of a 200 Hz tone, 50 ms on, 70 ms off; right channel silent for the "left only" case
float sideAt (int i, int channel, bool leftOnly)
{
    if (leftOnly && channel == 1) return 0.0f;
    const bool on = (i % 5760) < 2400;
    return on ? 0.6f * (float) std::sin (2.0 * 3.141592653589793 * 200.0 * i / rate) : 0.0f;
}

struct Rendered
{
    std::vector<float> l, r;
    float follower = 0.0f;      // Follower 1 at the end
    bool setUp = false;         // the layout and the route were accepted
};

Rendered render (const std::vector<int>& blocks, bool sidechain, bool leftOnly, bool followerOn = true)
{
    SonoveilAudioProcessor p;
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (sidechain ? juce::AudioChannelSet::stereo() : juce::AudioChannelSet::disabled());
    layout.outputBuses.add (juce::AudioChannelSet::stereo());
    const bool layoutOk = p.setBusesLayout (layout);
    auto set = [&p] (const juce::String& id, float physical) {
        auto* prm = p.apvts.getParameter (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (physical));
    };
    set ("mod.follower1.input", 5.0f);          // Sidechain
    const bool routeOk = ! followerOn || p.setModRoutes ({ route ("follower1", "layer.a.filter.cutoff", -0.6f) }).isEmpty();
    p.setRateAndBufferSizeDetails (rate, prepared);
    p.prepareToPlay (rate, prepared);
    p.setUiPitchBend (0.0f);
    p.setUiModWheel (0.0f);

    Rendered out { std::vector<float> ((size_t) total), std::vector<float> ((size_t) total) };
    int pos = 0;
    for (size_t k = 0; pos < total; ++k)
    {
        const int n = std::min (blocks[k % blocks.size()], total - pos);
        juce::AudioBuffer<float> buffer (2, n);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < n; ++i)
                buffer.setSample (ch, i, sidechain ? sideAt (pos + i, ch, leftOnly) : 0.25f);   // without a sidechain: stale data
        juce::MidiBuffer midi;
        if (pos == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 48, (juce::uint8) 110), 0);
        p.processBlock (buffer, midi);
        std::copy_n (buffer.getReadPointer (0), n, out.l.begin() + pos);
        std::copy_n (buffer.getReadPointer (1), n, out.r.begin() + pos);
        pos += n;
    }
    out.follower = p.sourceMeters[(size_t) mod::follower1].load();
    out.setUp = layoutOk && routeOk && p.getBus (true, 0)->isEnabled() == sidechain;
    return out;
}

float maxDiff (const Rendered& a, const Rendered& b)
{
    float d = 0.0f;
    for (size_t i = 0; i < a.l.size(); ++i) d = std::max ({ d, std::abs (a.l[i] - b.l[i]), std::abs (a.r[i] - b.r[i]) });
    return d;
}

class SidechainBlockTests final : public juce::UnitTest
{
public:
    SidechainBlockTests() : juce::UnitTest ("Sidechain in large host blocks", "processor") {}

    void runTest() override
    {
        for (const bool leftOnly : { false, true })
        {
            const juce::String what = leftOnly ? "left channel only" : "stereo";
            beginTest ("A host block larger than the input copy keeps the external sidechain (" + what + ")");
            const auto reference = render ({ prepared }, true, leftOnly);
            const auto without = render ({ prepared }, false, leftOnly);
            const auto unrouted = render ({ prepared }, true, leftOnly, false);
            expect (reference.setUp && without.setUp && unrouted.setUp);
            expect (maxDiff (reference, without) > 1.0e-3f, "the sidechain changes the sound through Follower 1");
            expect (maxDiff (reference, unrouted) > 1.0e-3f);

            for (const int host : { 8192, 8704, 16384 })       // the input copy held 8192 samples; 8704 = 17 chunks
            {
                const auto big = render ({ host }, true, leftOnly);
                const auto d = maxDiff (reference, big);
                logMessage (what + ", host block " + juce::String (host) + ": largest difference " + juce::String (d, 9)
                            + ", Follower 1 " + juce::String (big.follower, 6) + " / " + juce::String (reference.follower, 6));
                expect (d == 0.0f, "host block " + juce::String (host) + " sounds like blocks of " + juce::String (prepared));
                expectEquals (big.follower, reference.follower);
            }
            // the input copy is no longer what limits the block: also a mixed schedule of chunk multiples
            expect (maxDiff (reference, render ({ 1024, 16384, 512, 9728 }, true, leftOnly)) == 0.0f);
        }
    }
};
const SidechainBlockTests sidechainBlockTests;
} // namespace
