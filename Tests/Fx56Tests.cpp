// Phase 5-6 EQ / spatial FX tests (SPEC §8: frequency, gain, Q, filter type; Vocal Space dip around
// 1-4 kHz). The spatial types change Side only: the mono sum keeps its magnitude; neutral settings are
// all-passes (flat magnitude per channel). FxTests "every type" covers finiteness / block-size invariance.
#include "Core/FxTypes.h"
#include "DSP/FX/FxRack.h"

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

FxValues slotOf (Type t)
{
    FxValues v {};
    auto& s = v.slots[(size_t) masterSlot];
    s.type = (int) t;
    s.on = true;
    s.mix = 1.0f;
    const auto& ti = fx::info (t);
    for (int k = 0; k < fx::numSlotParams; ++k)
        s.p[(size_t) k] = k < ti.numParams ? fx::normalised (t, k, ti.params[(size_t) k].defaultValue) : 0.5f;
    return v;
}

void setP (FxValues& v, Type t, int k, float physical) { v.slots[(size_t) masterSlot].p[(size_t) k] = fx::normalised (t, k, physical); }

// stereo input: in(i, ch)
Run render (const FxValues& values, double seconds, const std::function<float (size_t, int)>& in)
{
    FxRack rack;
    rack.prepare (rate, 512);
    FxTypes types {};
    for (int i = 0; i < fx::numSlots; ++i) types[(size_t) i] = values.slots[(size_t) i].type;
    rack.buildNow (types);
    const size_t n = (size_t) (seconds * rate);
    Run out { std::vector<float> (n), std::vector<float> (n) };
    for (size_t i = 0; i < n; ++i) { out.l[i] = in (i, 0); out.r[i] = in (i, 1); }
    for (size_t pos = 0; pos < n; pos += 480)
    {
        const int len = (int) std::min<size_t> (480, n - pos);
        rack.beginBlock (values, { rate, 120.0 });
        rack.processBus (fx::busMaster, out.l.data() + pos, out.r.data() + pos, len);
    }
    return out;
}

// level of one frequency (Goertzel) in a signal given per sample, over [0.5 s, end)
double toneDb (const std::function<double (size_t)>& x, size_t n, double hz)
{
    const size_t a = (size_t) (0.5 * rate);
    const double w = 2.0 * 3.141592653589793 * hz / rate, c = 2.0 * std::cos (w);
    double s1 = 0.0, s2 = 0.0;
    for (size_t i = a; i < n; ++i)
    {
        const double s0 = x (i) + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    const double power = s1 * s1 + s2 * s2 - c * s1 * s2;
    return 10.0 * std::log10 (power / (double) ((n - a) * (n - a)) + 1.0e-30);
}
double lDb (const Run& x, double hz) { return toneDb ([&] (size_t i) { return (double) x.l[i]; }, x.l.size(), hz); }
double rDb (const Run& x, double hz) { return toneDb ([&] (size_t i) { return (double) x.r[i]; }, x.r.size(), hz); }
double sumDb (const Run& x, double hz) { return toneDb ([&] (size_t i) { return (double) x.l[i] + x.r[i]; }, x.l.size(), hz); }
double sideDb (const Run& x, double hz) { return toneDb ([&] (size_t i) { return (double) x.l[i] - x.r[i]; }, x.l.size(), hz); }

// a sum of tones, different on the two sides (L: all tones, R: the same tones at other phases and levels)
constexpr double probes[] = { 60.0, 250.0, 1000.0, 2500.0, 8000.0 };
float probeInput (size_t i, int ch)
{
    double s = 0.0;
    for (int k = 0; k < 5; ++k)
        s += (ch == 0 ? 0.12 : 0.05 + 0.02 * k) * std::sin (2.0 * 3.141592653589793 * probes[k] * (double) i / rate + (ch == 0 ? 0.0 : 0.7 * (k + 1)));
    return (float) s;
}

double correlation (const Run& x)
{
    double lr = 0.0, ll = 0.0, rr = 0.0;
    for (size_t i = (size_t) (0.5 * rate); i < x.l.size(); ++i) { lr += (double) x.l[i] * x.r[i]; ll += (double) x.l[i] * x.l[i]; rr += (double) x.r[i] * x.r[i]; }
    return lr / std::sqrt (ll * rr + 1.0e-30);
}

float noiseAt (size_t i, int salt = 0)
{
    std::uint32_t h = (std::uint32_t) (i * 2 + (size_t) salt) * 2654435761u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return ((float) (h & 0xffff) / 65535.0f - 0.5f) * 0.6f;
}

class Fx56Tests final : public juce::UnitTest
{
public:
    Fx56Tests() : juce::UnitTest ("FX Phase 5-6", "SONOVEIL") {}

    void runTest() override
    {
        const auto dry = render (FxValues {}, 2.0, probeInput);

        beginTest ("neutral settings keep the magnitude per channel (Mid/Side EQ flat, Bass Mono / Multiband at 100 %, Depth 0, Decorrelator 0)");
        {
            std::vector<FxValues> neutral;
            neutral.push_back (slotOf (Type::midSideEq));
            auto bm = slotOf (Type::bassMono); setP (bm, Type::bassMono, 1, 100.0f); neutral.push_back (bm);
            auto mb = slotOf (Type::multibandImager);
            for (int k = 3; k < 7; ++k) setP (mb, Type::multibandImager, k, 100.0f);
            neutral.push_back (mb);
            auto dd = slotOf (Type::depthDesigner); setP (dd, Type::depthDesigner, 0, 0.0f); neutral.push_back (dd);
            auto dc = slotOf (Type::stereoDecorrelator); setP (dc, Type::stereoDecorrelator, 0, 0.0f); neutral.push_back (dc);
            auto vs = slotOf (Type::vocalSpace); setP (vs, Type::vocalSpace, 0, 0.0f); neutral.push_back (vs);
            for (const auto& v : neutral)
            {
                const auto out = render (v, 2.0, probeInput);
                double worst = 0.0;
                for (const double hz : probes) worst = std::max ({ worst, std::abs (lDb (out, hz) - lDb (dry, hz)), std::abs (rDb (out, hz) - rDb (dry, hz)) });
                const auto t = (Type) v.slots[(size_t) masterSlot].type;
                logMessage (juce::String (fx::info (t).name.data(), fx::info (t).name.size()) + ": largest change " + juce::String (worst, 3) + " dB");
                expect (worst < 0.05);
            }
        }

        beginTest ("spatial types keep the mono sum (Bass Mono 0 %, Decorrelator 100 % Wide, Multiband 0 / 200 %)");
        {
            auto bm = slotOf (Type::bassMono);
            auto dc = slotOf (Type::stereoDecorrelator); setP (dc, Type::stereoDecorrelator, 0, 100.0f); setP (dc, Type::stereoDecorrelator, 2, 1.0f);
            auto mb = slotOf (Type::multibandImager);
            setP (mb, Type::multibandImager, 3, 0.0f); setP (mb, Type::multibandImager, 6, 200.0f);
            for (const auto* v : { &bm, &dc, &mb })
            {
                const auto out = render (*v, 2.0, probeInput);
                double worst = 0.0;
                for (const double hz : probes) worst = std::max (worst, std::abs (sumDb (out, hz) - sumDb (dry, hz)));
                expect (worst < 0.05, "mono sum changed by " + juce::String (worst));
            }
        }

        beginTest ("Bass Mono: Side below 150 Hz removed, above kept; Multiband: low band mono at 0 %, high Side doubled at 200 %");
        {
            const auto out = render (slotOf (Type::bassMono), 2.0, probeInput);
            logMessage ("Bass Mono Side: 60 Hz " + juce::String (sideDb (out, 60.0) - sideDb (dry, 60.0), 1) + " dB, 1 kHz " + juce::String (sideDb (out, 1000.0) - sideDb (dry, 1000.0), 2) + " dB");
            expect (sideDb (out, 60.0) < sideDb (dry, 60.0) - 20.0);
            expect (std::abs (sideDb (out, 1000.0) - sideDb (dry, 1000.0)) < 0.1);
            auto mb = slotOf (Type::multibandImager);
            setP (mb, Type::multibandImager, 3, 0.0f); setP (mb, Type::multibandImager, 6, 200.0f);
            const auto m = render (mb, 2.0, probeInput);
            logMessage ("Multiband Side: 60 Hz " + juce::String (sideDb (m, 60.0) - sideDb (dry, 60.0), 1) + ", 250 Hz " + juce::String (sideDb (m, 250.0) - sideDb (dry, 250.0), 2)
                        + ", 8 kHz " + juce::String (sideDb (m, 8000.0) - sideDb (dry, 8000.0), 2) + " dB");
            expect (sideDb (m, 60.0) < sideDb (dry, 60.0) - 20.0);
            expect (std::abs (sideDb (m, 8000.0) - sideDb (dry, 8000.0) - 6.02) < 0.3);
            expect (std::abs (sideDb (m, 250.0) - sideDb (dry, 250.0)) < 1.5); // band 2 at 100 %; 250 Hz still overlaps the muted low band (LR4 at 1.7 x 150 Hz)
        }

        beginTest ("Stereo Decorrelator widens a mono signal above Low Cut, keeps it bit-identical in the mono sum");
        {
            auto mono = [] (size_t i, int) { return noiseAt (i); };
            auto dc = slotOf (Type::stereoDecorrelator); setP (dc, Type::stereoDecorrelator, 0, 100.0f);
            const auto out = render (dc, 2.0, mono);
            const double corr = correlation (out);
            logMessage ("mono noise, Amount 100 %: L/R correlation " + juce::String (corr, 2));
            expect (corr < 0.6);
            double maxDiff = 0.0;
            for (size_t i = 0; i < out.l.size(); ++i) maxDiff = std::max (maxDiff, std::abs ((double) out.l[i] + out.r[i] - 2.0 * noiseAt (i)));
            expect (maxDiff < 1.0e-5);
            const auto low = render (dc, 2.0, [] (size_t i, int) { return 0.3f * (float) std::sin (2.0 * 3.141592653589793 * 50.0 * (double) i / rate); });
            expect (sideDb (low, 50.0) < lDb (low, 50.0) - 20.0); // 50 Hz < Low Cut 200 Hz: stays mono
        }

        beginTest ("Depth Designer: farther = darker, narrower, early reflections; closer = brighter; level within 4 dB");
        {
            auto stereoNoise = [] (size_t i, int ch) { return ch == 0 ? noiseAt (i) : 0.6f * noiseAt (i) + 0.4f * noiseAt (i, 1); };
            auto dd = slotOf (Type::depthDesigner);
            setP (dd, Type::depthDesigner, 0, 100.0f);
            const auto far = render (dd, 2.0, probeInput), farNoise = render (dd, 2.0, stereoNoise);
            setP (dd, Type::depthDesigner, 0, -100.0f);
            const auto near = render (dd, 2.0, probeInput);
            const auto ref = render (FxValues {}, 2.0, stereoNoise);
            // pad-like weighting: the probes below 1 kHz carry the level
            auto level = [] (const Run& x) { double s = 0; for (const double hz : { 60.0, 250.0, 1000.0 }) s += std::pow (10.0, sumDb (x, hz) / 10.0); return 10.0 * std::log10 (s); };
            const double tiltFar = (sumDb (far, 8000.0) - sumDb (far, 250.0)) - (sumDb (dry, 8000.0) - sumDb (dry, 250.0));
            const double tiltNear = (sumDb (near, 8000.0) - sumDb (near, 250.0)) - (sumDb (dry, 8000.0) - sumDb (dry, 250.0));
            logMessage ("8 kHz vs 250 Hz: far " + juce::String (tiltFar, 1) + " dB, near " + juce::String (tiltNear, 1) + " dB; level (< 1 kHz) far "
                        + juce::String (level (far) - level (dry), 1) + " dB, near " + juce::String (level (near) - level (dry), 1) + " dB; correlation "
                        + juce::String (correlation (ref), 2) + " -> far " + juce::String (correlation (farNoise), 2));
            expect (tiltFar < -4.0);
            expect (tiltNear > 1.5);
            expect (std::abs (level (far) - level (dry)) < 3.0 && std::abs (level (near) - level (dry)) < 3.0);
            expect (correlation (farNoise) > correlation (ref));
        }

        beginTest ("Vocal Space dips the Mid around Center only; Side focus leaves a mono signal alone; Mid/Side EQ shapes Side only");
        {
            auto mono = [] (size_t i, int) { return probeInput (i, 0); };
            const auto ref = render (FxValues {}, 2.0, mono);
            const auto out = render (slotOf (Type::vocalSpace), 2.0, mono);
            logMessage ("Vocal Space (Mid, -4 dB at 2.5 kHz): 2.5 kHz " + juce::String (lDb (out, 2500.0) - lDb (ref, 2500.0), 2) + " dB, 250 Hz "
                        + juce::String (lDb (out, 250.0) - lDb (ref, 250.0), 2) + " dB");
            expect (std::abs (lDb (out, 2500.0) - lDb (ref, 2500.0) + 4.0) < 0.2);
            expect (std::abs (lDb (out, 250.0) - lDb (ref, 250.0)) < 0.3);
            auto side = slotOf (Type::vocalSpace); setP (side, Type::vocalSpace, 3, 2.0f);
            expect (std::abs (lDb (render (side, 2.0, mono), 2500.0) - lDb (ref, 2500.0)) < 0.05);

            auto ms = slotOf (Type::midSideEq);
            setP (ms, Type::midSideEq, 5, 6.0f);    // Side High +6
            setP (ms, Type::midSideEq, 6, 150.0f);  // Side Low Cut
            const auto shaped = render (ms, 2.0, probeInput);
            expect (std::abs (sumDb (shaped, 8000.0) - sumDb (dry, 8000.0)) < 0.05);   // Mid untouched
            expect (sideDb (shaped, 8000.0) > sideDb (dry, 8000.0) + 5.0);
            expect (sideDb (shaped, 60.0) < sideDb (dry, 60.0) - 10.0);
        }
    }
};

static Fx56Tests fx56Tests;
} // namespace
