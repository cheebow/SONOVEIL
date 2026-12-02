// Phase 5-7 Spectral Blur tests (SPEC §8: STFT overlap-add spectral smoothing; verify window, hop and
// latency; parallel paths compensated and the latency reported to the host; FFT size changes applied
// safely while playing). FxTests "every type" covers finiteness / block-size invariance.
#include "Core/FxTypes.h"
#include "DSP/FX/FxRack.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

#include <cmath>
#include <functional>

namespace
{
using namespace sonoveil;
using namespace sonoveil::dsp;
using fx::Type;

constexpr double rate = 48000.0;
const int masterSlot = fx::firstSlot[fx::busMaster];

struct Run
{
    std::vector<float> l, r;
};

FxValues blurSlot (float blur, float time, float diffuse, int size, float mix = 1.0f)
{
    FxValues v {};
    auto& s = v.slots[(size_t) masterSlot];
    s.type = (int) Type::spectralBlur;
    s.on = true;
    s.mix = mix;
    const float phys[4] = { blur, time, diffuse, (float) size };
    for (int k = 0; k < 4; ++k) s.p[(size_t) k] = fx::normalised (Type::spectralBlur, k, phys[k]);
    return v;
}

Run render (const FxValues& values, double seconds, const std::function<float (size_t, int)>& in, double sr = rate,
            const std::function<void (FxValues&, size_t)>& change = nullptr)
{
    FxRack rack;
    rack.prepare (sr, 512);
    FxTypes types {};
    for (int i = 0; i < fx::numSlots; ++i) types[(size_t) i] = values.slots[(size_t) i].type;
    rack.buildNow (types);
    auto v = values;
    const size_t n = (size_t) (seconds * sr);
    Run out { std::vector<float> (n), std::vector<float> (n) };
    for (size_t i = 0; i < n; ++i) { out.l[i] = in (i, 0); out.r[i] = in (i, 1); }
    for (size_t pos = 0; pos < n; pos += 480)
    {
        const int len = (int) std::min<size_t> (480, n - pos);
        if (change) change (v, pos);
        rack.beginBlock (v, { sr, 120.0 });
        rack.processBus (fx::busMaster, out.l.data() + pos, out.r.data() + pos, len);
    }
    return out;
}

float noiseAt (size_t i, int salt = 0)
{
    std::uint32_t h = (std::uint32_t) (i * 2 + (size_t) salt) * 2654435761u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return ((float) (h & 0xffff) / 65535.0f - 0.5f) * 0.6f;
}

double rmsDb (const std::vector<float>& x, double from, double to, double sr = rate)
{
    double s = 0.0;
    const size_t a = (size_t) (from * sr), b = std::min (x.size(), (size_t) (to * sr));
    for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return 10.0 * std::log10 (s / (double) std::max<size_t> (1, b - a) + 1.0e-30);
}

double toneDb (const std::vector<float>& x, double hz, double from, double to)
{
    const size_t a = (size_t) (from * rate), b = (size_t) (to * rate);
    const double w = 2.0 * 3.141592653589793 * hz / rate, c = 2.0 * std::cos (w);
    double s1 = 0.0, s2 = 0.0;
    for (size_t i = a; i < b; ++i)
    {
        const double s0 = x[i] + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return 10.0 * std::log10 ((s1 * s1 + s2 * s2 - c * s1 * s2) / (double) ((b - a) * (b - a)) + 1.0e-30);
}

class Fx57Tests final : public juce::UnitTest
{
public:
    Fx57Tests() : juce::UnitTest ("FX Phase 5-7", "SONOVEIL") {}

    void runTest() override
    {
        beginTest ("latency: the same for every FFT size; 4096 at 44.1 kHz, the frame fits it at 32-96 kHz; the rack reports it");
        {
            expectEquals (fx::latencySamples (Type::spectralBlur, 44100.0), 4096);
            for (const double sr : { 32000.0, 44100.0, 48000.0, 88200.0, 96000.0 })
            {
                fxunits::SpectralBlurUnit u;
                u.prepare (sr, 512);
                expectEquals (u.latency(), fx::latencySamples (Type::spectralBlur, sr));
                FxRack rack;
                rack.prepare (sr, 512);
                FxTypes types {};
                types[(size_t) masterSlot] = (int) Type::spectralBlur;
                rack.buildNow (types);
                expectEquals (rack.busLatency (fx::busMaster), u.latency());
                expectEquals (FxRack::latencyFor (types, fx::busMaster, sr), u.latency());
            }
        }

        beginTest ("Blur = Time = Diffuse = 0 reproduces the input delayed by the latency (every FFT size); Mix 50 % has no comb");
        {
            const int look = fx::latencySamples (Type::spectralBlur, rate);
            auto stereo = [] (size_t i, int ch) { return ch == 0 ? noiseAt (i) : 0.5f * noiseAt (i, 1); };
            for (int size = 0; size < 3; ++size)
            {
                const auto out = render (blurSlot (0.0f, 0.0f, 0.0f, size), 1.0, stereo);
                double err = 0.0;
                for (size_t i = (size_t) look + 4096; i < out.l.size(); ++i)
                    err = std::max ({ err, (double) std::abs (out.l[i] - stereo (i - (size_t) look, 0)), (double) std::abs (out.r[i] - stereo (i - (size_t) look, 1)) });
                logMessage ("size " + juce::String (size) + ": largest difference from the delayed input " + juce::String (err, 7));
                expect (err < 1.0e-4);
            }
            // Mix 50 % (equal power): dry (delayed by the rack) + wet = 1.414 x the delayed input
            const auto mixed = render (blurSlot (0.0f, 0.0f, 0.0f, 1, 0.5f), 1.0, stereo);
            double err = 0.0;
            for (size_t i = (size_t) look + 4096; i < mixed.l.size(); ++i) err = std::max (err, (double) std::abs (mixed.l[i] - 1.41421356f * stereo (i - (size_t) look, 0)));
            expect (err < 2.0e-4);
        }

        beginTest ("a held detuned chord stays clean (strong settings); Blur spreads the tail between harmonics; Time holds after the input stops; Diffuse decorrelates");
        {
            // three voices +-9 cents, harmonics of 220 Hz: they beat inside each bin (the case that turned into a
            // grainy floor when the whole signal was held / re-phased)
            auto detuned = [] (size_t i, int) {
                double s = 0.0;
                for (const double cents : { -9.0, 0.0, 9.0 })
                    for (int h = 1; h <= 6; ++h)
                        s += 0.05 / h * std::sin (2.0 * 3.141592653589793 * 220.0 * std::pow (2.0, cents / 1200.0) * h * (double) i / rate + h * (cents + 10.0));
                return (float) s;
            };
            const auto plain = render (blurSlot (0.0f, 0.0f, 0.0f, 1), 3.0, detuned);
            const auto strong = render (blurSlot (100.0f, 70.0f, 0.0f, 1), 3.0, detuned);
            // the gap at 770 Hz (between harmonics 3 and 4) against harmonic 3: input about -76 dB; holding the
            // whole signal gave about -40 dB (the reported grainy noise)
            const double gap = toneDb (strong.l, 770.0, 1.0, 3.0) - toneDb (strong.l, 660.0, 1.0, 3.0);
            logMessage ("held detuned chord, Blur 100 / Time 70: 770 Hz " + juce::String (gap, 1) + " dB below harmonic 3 (input "
                        + juce::String (toneDb (plain.l, 770.0, 1.0, 3.0) - toneDb (plain.l, 660.0, 1.0, 3.0), 1) + ")");
            expect (gap < -55.0);

            auto ends = [detuned] (size_t i, int ch) { return i < (size_t) rate ? detuned (i, ch) : 0.0f; };
            const auto tailOnly = render (blurSlot (0.0f, 50.0f, 0.0f, 1), 2.0, ends);
            const auto tailBlur = render (blurSlot (100.0f, 50.0f, 0.0f, 1), 2.0, ends);
            const double spread = toneDb (tailBlur.l, 770.0, 1.2, 1.6) - toneDb (tailOnly.l, 770.0, 1.2, 1.6);
            logMessage ("after the input stops, Blur 100 %: 770 Hz " + juce::String (spread, 1) + " dB more than Blur 0");
            expect (spread > 10.0);

            auto stops = [] (size_t i, int) { return i < (size_t) rate ? noiseAt (i) : 0.0f; };
            const auto held = render (blurSlot (0.0f, 50.0f, 0.0f, 1), 3.0, stops);
            const auto dry = render (blurSlot (0.0f, 0.0f, 0.0f, 1), 3.0, stops);
            const double during = rmsDb (held.l, 0.6, 1.0), after = rmsDb (held.l, 1.6, 1.8), cut = rmsDb (dry.l, 1.3, 1.8);
            logMessage ("Time 50 % (time constant 1 s): 0.5 s after the end " + juce::String (after - during, 1) + " dB; Time 0: " + juce::String (cut, 1) + " dBFS");
            expect (after > during - 15.0);
            expect (cut < -100.0);

            const auto wide = render (blurSlot (0.0f, 0.0f, 100.0f, 1), 2.0, [] (size_t i, int) { return noiseAt (i); });
            double lr = 0.0, ll = 0.0, rr = 0.0;
            for (size_t i = (size_t) rate; i < wide.l.size(); ++i) { lr += (double) wide.l[i] * wide.r[i]; ll += (double) wide.l[i] * wide.l[i]; rr += (double) wide.r[i] * wide.r[i]; }
            logMessage ("Diffuse 100 % on mono noise: L/R correlation " + juce::String (lr / std::sqrt (ll * rr), 2));
            expect (lr / std::sqrt (ll * rr) < 0.5);
        }

        beginTest ("defaults keep the level (noise and a chord within 3 dB); FFT size changes while playing stay finite and resume");
        {
            for (const auto& input : std::vector<std::function<float (size_t, int)>> {
                     [] (size_t i, int) { return noiseAt (i) * 0.5f; },
                     [] (size_t i, int) {
                         double s = 0.0;
                         for (const double hz : { 130.81, 196.0, 261.63, 329.63, 392.0 }) s += 0.08 * std::sin (2.0 * 3.141592653589793 * hz * (double) i / rate);
                         return (float) s;
                     } })
            {
                const auto ref = render (FxValues {}, 4.0, input);
                const auto out = render (blurSlot (50.0f, 30.0f, 70.0f, 1), 4.0, input);
                const double change = rmsDb (out.l, 2.0, 4.0) - rmsDb (ref.l, 2.0, 4.0);
                logMessage ("defaults (wet only): " + juce::String (change, 1) + " dB");
                expect (std::abs (change) < 3.0);
            }
            auto v = blurSlot (50.0f, 30.0f, 70.0f, 1);
            const auto switched = render (v, 4.0, [] (size_t i, int) { return noiseAt (i) * 0.5f; }, rate, [] (FxValues& x, size_t pos) {
                auto& p = x.slots[(size_t) masterSlot].p[3];
                if (pos == 48000) p = fx::normalised (Type::spectralBlur, 3, 2.0f);
                if (pos == 96000) p = fx::normalised (Type::spectralBlur, 3, 0.0f);
            });
            float peak = 0.0f;
            bool finite = true;
            for (const float s : switched.l) { peak = std::max (peak, std::abs (s)); finite = finite && std::isfinite (s); }
            expect (finite);
            expect (peak < 2.0f);
            logMessage ("after two size changes: " + juce::String (rmsDb (switched.l, 3.0, 4.0), 1) + " dBFS, before " + juce::String (rmsDb (switched.l, 0.6, 1.0), 1));
            expect (std::abs (rmsDb (switched.l, 3.0, 4.0) - rmsDb (switched.l, 0.6, 1.0)) < 3.0);
        }

        beginTest ("the plug-in reports the latency (Spectral Blur on Master) and keeps it through a state round trip");
        {
            SonoveilAudioProcessor a;
            a.setPlayConfigDetails (0, 2, rate, 256);
            a.prepareToPlay (rate, 256);
            auto* type = a.apvts.getParameter ("fx.master.5.type");
            type->setValueNotifyingHost (type->convertTo0to1 ((float) Type::spectralBlur));
            a.syncFx();
            const int expected = fx::latencySamples (Type::spectralBlur, rate) + fx::latencySamples (Type::limiter, rate) * 0;
            logMessage ("reported latency " + juce::String (a.getLatencySamples()) + " samples");
            expect (a.getLatencySamples() >= expected);
            juce::MemoryBlock blob;
            a.getStateInformation (blob);
            SonoveilAudioProcessor b;
            b.setPlayConfigDetails (0, 2, rate, 256);
            b.prepareToPlay (rate, 256);
            b.setStateInformation (blob.getData(), (int) blob.getSize());
            expectEquals (b.getLatencySamples(), a.getLatencySamples());
        }
    }
};

static Fx57Tests fx57Tests;
} // namespace
