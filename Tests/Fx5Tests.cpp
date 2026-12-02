// Phase 5 FX tests (SPEC §8, §15 Phase 5 "各アルゴリズムの音質・安定性・レイテンシ検証").
// Every new type is also covered by FxTests "every type" (finite, bounded, block-size invariant).
// 5-1 reverbs: Shimmer stays bounded at its maximum and adds the interval; Freeze holds its level,
// ignores the input while frozen and decays when released; Panic releases Freeze; Reverse Reverb
// swells after the note instead of starting loud; category-ordered menus list every type once.
#include "Core/FxTypes.h"
#include "DSP/FX/FxRack.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>
#include <random>

namespace
{
using namespace sonoveil;
using namespace sonoveil::dsp;
using fx::Type;

constexpr double rate = 48000.0;

struct Run
{
    std::vector<float> l, r;
};

void setSlot (FxSlotValues& s, Type t)
{
    s.type = (int) t;
    s.on = true;
    s.mix = 1.0f;
    const auto& ti = fx::info (t);
    for (int k = 0; k < fx::numSlotParams; ++k)
        s.p[(size_t) k] = k < ti.numParams ? fx::normalised (t, k, ti.params[(size_t) k].defaultValue) : 0.5f;
}

// Renders `seconds` through the master bus; input(i) gives the mono input, change(values, i) may edit
// the slot at block starts (blocks of 480 samples).
Run render (FxValues values, double seconds, const std::function<float (size_t)>& input,
            const std::function<void (FxValues&, size_t)>& change = nullptr)
{
    FxRack rack;
    rack.prepare (rate, 512);
    FxTypes types {};
    for (int i = 0; i < fx::numSlots; ++i) types[(size_t) i] = values.slots[(size_t) i].type;
    rack.buildNow (types);
    const size_t n = (size_t) (seconds * rate);
    Run out { std::vector<float> (n), std::vector<float> (n) };
    for (size_t i = 0; i < n; ++i) out.l[i] = out.r[i] = input (i);
    for (size_t pos = 0; pos < n; pos += 480)
    {
        const int len = (int) std::min<size_t> (480, n - pos);
        if (change) change (values, pos);
        fxunits::Context c { rate, 120.0 };
        c.beat0 = (double) pos / rate * 2.0; // the free beat clock at 120 BPM
        rack.beginBlock (values, c);
        rack.processBus (fx::busMaster, out.l.data() + pos, out.r.data() + pos, len);
    }
    return out;
}

double rmsDb (const Run& x, double from, double to)
{
    double s = 0.0;
    const size_t a = (size_t) (from * rate), b = std::min (x.l.size(), (size_t) (to * rate));
    for (size_t i = a; i < b; ++i) s += 0.5 * ((double) x.l[i] * x.l[i] + (double) x.r[i] * x.r[i]);
    return 10.0 * std::log10 (s / (double) std::max<size_t> (1, b - a) + 1.0e-30);
}

double peak (const Run& x)
{
    double m = 0.0;
    for (size_t i = 0; i < x.l.size(); ++i) m = std::max ({ m, (double) std::abs (x.l[i]), (double) std::abs (x.r[i]) });
    return m;
}

// energy at one frequency (Goertzel over [from, to) seconds, left channel)
double toneDb (const Run& x, double hz, double from, double to)
{
    const size_t a = (size_t) (from * rate), b = (size_t) (to * rate);
    const double w = 2.0 * 3.141592653589793 * hz / rate, c = 2.0 * std::cos (w);
    double s1 = 0.0, s2 = 0.0;
    for (size_t i = a; i < b; ++i)
    {
        const double s0 = x.l[i] + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    const double power = s1 * s1 + s2 * s2 - c * s1 * s2;
    return 10.0 * std::log10 (power / (double) ((b - a) * (b - a)) + 1.0e-30);
}

float noiseAt (size_t i)
{
    std::uint32_t h = (std::uint32_t) i * 2654435761u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return ((float) (h & 0xffff) / 65535.0f - 0.5f) * 0.6f;
}

void setParam (SonoveilAudioProcessor& p, const std::string& id, float v)
{
    auto* prm = p.apvts.getParameter (juce::String (id));
    prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

class Fx5Tests final : public juce::UnitTest
{
public:
    Fx5Tests() : juce::UnitTest ("FX Phase 5", "SONOVEIL") {}

    void runTest() override
    {
        beginTest ("menus: every type exactly once, grouped by category; reverbs first");
        {
            std::vector<int> seen ((size_t) fx::numTypes, 0);
            for (const int t : fx::menuOrder()) ++seen[(size_t) t];
            for (int t = 1; t < fx::numTypes; ++t) expectEquals (seen[(size_t) t], 1);
            expectEquals (seen[0], 0);
            // categories are contiguous
            std::vector<std::string_view> cats;
            for (const int t : fx::menuOrder())
                if (cats.empty() || cats.back() != fx::info (t).category) cats.push_back (fx::info (t).category);
            for (size_t i = 0; i < cats.size(); ++i)
                for (size_t j = i + 1; j < cats.size(); ++j) expect (cats[i] != cats[j], "category split: " + juce::String (cats[i].data(), cats[i].size()));
            expect (fx::info (fx::menuOrder()[0]).category == "Reverb");
        }

        beginTest ("reverb family: Chamber shorter than Hall, Cathedral longer, Dark darker (defaults, wet only)");
        {
            struct Shape { double t30, centroid, early; };
            auto shape = [] (Type t) {
                FxValues v;
                setSlot (v.slots[(size_t) fx::firstSlot[fx::busMaster]], t);
                const auto out = render (v, 12.0, [] (size_t i) { return i < (size_t) (0.05 * rate) ? noiseAt (i) : 0.0f; });
                // 20 ms energy envelope; T30 = time from the peak to -30 dB below it
                std::vector<double> env;
                for (size_t a = 0; a + 960 <= out.l.size(); a += 960)
                {
                    double e = 0.0;
                    for (size_t i = a; i < a + 960; ++i) e += (double) out.l[i] * out.l[i] + (double) out.r[i] * out.r[i];
                    env.push_back (10.0 * std::log10 (e + 1.0e-30));
                }
                const size_t pk = (size_t) (std::max_element (env.begin(), env.end()) - env.begin());
                size_t k = pk;
                while (k < env.size() && env[k] > env[pk] - 30.0) ++k;
                // spectral centroid of 0.3-1.3 s, left channel: DFT of 4096-sample frames at 46.9 Hz steps up to 12 kHz
                double num = 0.0, den = 0.0;
                for (size_t f0 = (size_t) (0.3 * rate); f0 + 4096 <= (size_t) (1.3 * rate); f0 += 4096)
                    for (int bin = 1; bin < 256; ++bin)
                    {
                        const double hz = (double) bin * rate / 4096.0 * 4.0; // every 4th bin
                        double re = 0.0, im = 0.0;
                        for (size_t i = 0; i < 4096; ++i)
                        {
                            const double w = 2.0 * 3.141592653589793 * hz * (double) i / rate;
                            re += out.l[f0 + i] * std::cos (w);
                            im -= out.l[f0 + i] * std::sin (w);
                        }
                        const double pw = re * re + im * im;
                        num += hz * pw;
                        den += pw;
                    }
                return Shape { (double) (k - pk) * 0.02, num / std::max (den, 1.0e-30), env[pk] };
            };
            const auto hall = shape (Type::hall), chamber = shape (Type::chamber), cathedral = shape (Type::cathedral), dark = shape (Type::darkReverb),
                       room = shape (Type::room), plate = shape (Type::plate);
            auto line = [] (const char* n, const Shape& s) { return juce::String (n) + " T30 " + juce::String (s.t30, 2) + " s, centroid " + juce::String ((int) s.centroid) + " Hz, peak " + juce::String (s.early, 1) + " dB; "; };
            logMessage (line ("Room", room) + line ("Chamber", chamber) + line ("Plate", plate) + line ("Hall", hall) + line ("Dark", dark) + line ("Cathedral", cathedral));
            expect (chamber.t30 < hall.t30 * 0.7, "Chamber is not shorter");
            expect (cathedral.t30 > hall.t30 * 1.5, "Cathedral is not longer");
            expect (dark.centroid < hall.centroid * 0.7, "Dark is not darker");
        }

        beginTest ("Shimmer: bounded at maximum feedback and decay; adds the interval (+12 = octave up)");
        {
            auto make = [] (float shimmer) {
                FxValues v;
                auto& s = v.slots[(size_t) fx::firstSlot[fx::busMaster]];
                setSlot (s, Type::shimmer);
                s.p[1] = 1.0f; // decay 15 s
                s.p[4] = fx::normalised (Type::shimmer, 4, shimmer);
                return v;
            };
            auto tone = [] (size_t i) { return i < (size_t) (20.0 * rate) ? 0.3f * (float) std::sin (2.0 * 3.141592653589793 * 220.0 * (double) i / rate) : 0.0f; };
            const auto full = render (make (100.0f), 40.0, tone), none = render (make (0.0f), 40.0, tone);
            logMessage ("Shimmer 100 %: peak " + juce::String (peak (full), 2) + ", RMS 8-10 s " + juce::String (rmsDb (full, 8, 10), 1) + " dB, 18-20 s "
                        + juce::String (rmsDb (full, 18, 20), 1) + " dB, after the input 21-23 s " + juce::String (rmsDb (full, 21, 23), 1) + " dB, 38-40 s "
                        + juce::String (rmsDb (full, 38, 40), 1) + " dB; 440 Hz +" + juce::String (toneDb (full, 440, 10, 20) - toneDb (none, 440, 10, 20), 1) + " dB");
            expect (peak (full) < 4.0, "peak " + juce::String (peak (full)));
            expect (rmsDb (full, 18, 20) < rmsDb (full, 8, 10) + 3.0, "grows while the input holds");
            expect (rmsDb (full, 38, 40) < rmsDb (full, 21, 23) - 6.0, "does not die away after the input stops");
            expect (toneDb (full, 440, 10, 20) > toneDb (none, 440, 10, 20) + 6.0, "no octave added");
        }

        beginTest ("Freeze: holds its level, ignores the input while frozen, decays when released; Panic releases it");
        {
            FxValues v;
            auto& s = v.slots[(size_t) fx::firstSlot[fx::busMaster]];
            setSlot (s, Type::freezeReverb);
            s.p[1] = fx::normalised (Type::freezeReverb, 1, 2.0f); // decay 2 s once released
            auto freezeFrom1To30 = [] (FxValues& vals, size_t i) {
                vals.slots[(size_t) fx::firstSlot[fx::busMaster]].p[3] = (i >= (size_t) (1.0 * rate) && i < (size_t) (30.0 * rate)) ? 1.0f : 0.0f;
            };
            const auto withInput = render (v, 36.0, [] (size_t i) { return noiseAt (i); }, freezeFrom1To30);
            const auto silentAfter = render (v, 36.0, [] (size_t i) { return i < (size_t) (1.2 * rate) ? noiseAt (i) : 0.0f; }, freezeFrom1To30);
            const double early = rmsDb (withInput, 3, 4), late = rmsDb (withInput, 29, 30), released = rmsDb (silentAfter, 35, 36);
            logMessage ("Freeze: RMS 3-4 s " + juce::String (early, 2) + " dB, 29-30 s " + juce::String (late, 2) + " dB, 5-6 s after release " + juce::String (released, 1) + " dB");
            {
                juce::String trend;
                for (double t : { 1.0, 1.5, 2.0, 3.0, 5.0, 10.0, 15.0, 20.0, 25.0, 29.0 }) trend << juce::String (t, 1) << ":" << juce::String (rmsDb (withInput, t, t + 0.5), 2) << " ";
                logMessage ("trend " + trend);
            }
            expect (early > -40.0, "frozen tail is silent");
            expect (std::abs (late - early) < 1.0, "level drifts while frozen");
            float diff = 0.0f;
            for (size_t i = (size_t) (1.5 * rate); i < (size_t) (30.0 * rate); ++i) diff = std::max (diff, std::abs (withInput.l[i] - silentAfter.l[i]));
            expect (diff < 1.0e-4f, "the input leaks into the frozen tail: " + juce::String (diff));
            expect (released < late - 40.0, "does not decay after release");

            SonoveilAudioProcessor proc;
            proc.prepareToPlay (rate, 512);
            setParam (proc, "fx.master.1.type", (float) Type::freezeReverb);
            setParam (proc, "fx.master.1.p4", 1.0f);
            setParam (proc, "fx.master.2.type", (float) Type::hall);
            setParam (proc, "fx.master.2.p4", 1.0f); // not a Freeze: Panic leaves it alone
            proc.panic();
            expectWithinAbsoluteError (proc.apvts.getRawParameterValue ("fx.master.1.p4")->load(), 0.0f, 1.0e-6f);
            expectWithinAbsoluteError (proc.apvts.getRawParameterValue ("fx.master.2.p4")->load(), 1.0f, 1.0e-6f);
            juce::AudioBuffer<float> buffer (2, 512);
            juce::MidiBuffer midi;
            proc.processBlock (buffer, midi);
            expectEquals (proc.panicCount(), 1);
            proc.releaseResources();
        }

        beginTest ("Reverse Reverb: the tail swells after the note (its peak comes late), Hall's comes early");
        {
            auto peakTime = [] (Type t) {
                FxValues v;
                setSlot (v.slots[(size_t) fx::firstSlot[fx::busMaster]], t);
                const auto out = render (v, 2.0, [] (size_t i) { return i < 48 ? 0.5f : 0.0f; });
                // 10 ms RMS envelope
                double best = -1.0, at = 0.0;
                for (size_t a = 0; a + 480 < out.l.size(); a += 240)
                {
                    double e = 0.0;
                    for (size_t i = a; i < a + 480; ++i) e += (double) out.l[i] * out.l[i] + (double) out.r[i] * out.r[i];
                    if (e > best) { best = e; at = (double) a / rate; }
                }
                return at;
            };
            const double hall = peakTime (Type::hall), rev = peakTime (Type::reverseReverb);
            logMessage ("envelope peak: Hall " + juce::String (hall * 1000.0, 0) + " ms, Reverse Reverb " + juce::String (rev * 1000.0, 0) + " ms");
            expect (hall < 0.15, "Hall peak " + juce::String (hall));
            expect (rev > 0.3, "Reverse peak " + juce::String (rev));
        }

        // ---- 5-2 delays
        const Type delays[] = { Type::stereoDelay, Type::pingPongDelay, Type::tapeDelay, Type::diffusionDelay, Type::reverseDelay, Type::modulatedDelay, Type::multiTapDelay };
        // Time L / Time R / Feedback (Multi Tap: Tap 1 Time; the rest stays at its defaults)
        auto delaySlot = [] (Type t, float timeMs, float feedback) {
            FxValues v;
            auto& s = v.slots[(size_t) fx::firstSlot[fx::busMaster]];
            setSlot (s, t);
            s.p[0] = fx::normalised (t, 0, timeMs);
            if (t == Type::multiTapDelay) return v;
            s.p[1] = fx::normalised (t, 1, timeMs);
            s.p[3] = fx::normalised (t, 3, feedback);
            return v;
        };
        auto envelopePeak = [] (const Run& out, double from, double to) {
            double best = -1.0, at = 0.0;
            for (size_t a = (size_t) (from * rate); a + 240 < std::min (out.l.size(), (size_t) (to * rate)); a += 48)
            {
                double e = 0.0;
                for (size_t i = a; i < a + 240; ++i) e += (double) out.l[i] * out.l[i] + (double) out.r[i] * out.r[i];
                if (e > best) { best = e; at = (double) a / rate; }
            }
            return at;
        };
        auto click = [] (size_t i) { return i < 48 ? 0.5f : 0.0f; };

        beginTest ("delays: a long echo is not lost to the idle detection (1 s Time, single click)");
        for (const auto t : delays)
        {
            const auto out = render (delaySlot (t, 1000.0f, 0.0f), 3.0, click);
            const double late = rmsDb (out, 0.5, 2.5);
            logMessage (juce::String (fx::info (t).name.data(), fx::info (t).name.size()) + ": RMS 0.5-2.5 s " + juce::String (late, 1) + " dB");
            expect (late > -70.0, juce::String (fx::info (t).name.data(), fx::info (t).name.size()) + " lost its echo");
        }

        beginTest ("delays: the first echo comes at Time (500 ms)");
        for (const auto t : { Type::stereoDelay, Type::tapeDelay, Type::diffusionDelay, Type::modulatedDelay })
        {
            auto v = delaySlot (t, 500.0f, 0.0f);
            const auto out = render (v, 1.0, click);
            const double at = envelopePeak (out, 0.1, 1.0);
            logMessage (juce::String (fx::info (t).name.data(), fx::info (t).name.size()) + ": first echo at " + juce::String (at * 1000.0, 1) + " ms");
            expect (std::abs (at - 0.5) < 0.04, juce::String (fx::info (t).name.data(), fx::info (t).name.size()) + " echo at " + juce::String (at));
        }

        beginTest ("delays: bounded at maximum feedback (noise for 5 s, then 35 s of repeats)");
        for (const auto t : delays)
        {
            if (t == Type::multiTapDelay) continue; // its own layout: tested below
            const float maxFb = fx::info (t).params[3].maxValue;
            auto v = delaySlot (t, 300.0f, maxFb);
            const auto out = render (v, 40.0, [] (size_t i) { return i < (size_t) (5.0 * rate) ? noiseAt (i) : 0.0f; });
            bool finite = true;
            for (size_t i = 0; i < out.l.size(); ++i) finite = finite && std::isfinite (out.l[i]) && std::isfinite (out.r[i]);
            logMessage (juce::String (fx::info (t).name.data(), fx::info (t).name.size()) + " at feedback " + juce::String (maxFb, 0) + " %: peak "
                        + juce::String (peak (out), 2) + ", RMS 3-5 s " + juce::String (rmsDb (out, 3, 5), 1) + " dB, 38-40 s " + juce::String (rmsDb (out, 38, 40), 1) + " dB");
            expect (finite);
            expect (peak (out) < 4.0, "peak " + juce::String (peak (out)));
            expect (rmsDb (out, 38, 40) < rmsDb (out, 3, 5), "repeats grow");
        }

        beginTest ("Multi Tap: tap 1 at 250 ms on the left, tap 2 at 500 ms on the right; bounded at maximum feedback");
        {
            FxValues v;
            setSlot (v.slots[(size_t) fx::firstSlot[fx::busMaster]], Type::multiTapDelay);
            v.slots[(size_t) fx::firstSlot[fx::busMaster]].p[6] = 0.0f; // no feedback: tap 1's repeat would land on tap 2
            const auto out = render (v, 1.0, click);
            auto sideDb = [&] (const std::vector<float>& x, double from, double to) {
                double e = 0.0;
                for (size_t i = (size_t) (from * rate); i < (size_t) (to * rate); ++i) e += (double) x[i] * x[i];
                return 10.0 * std::log10 (e + 1.0e-30);
            };
            const double t1 = envelopePeak (out, 0.1, 0.4), t2 = envelopePeak (out, 0.4, 0.7);
            const double tap1Lr = sideDb (out.l, 0.23, 0.3) - sideDb (out.r, 0.23, 0.3), tap2Rl = sideDb (out.r, 0.48, 0.55) - sideDb (out.l, 0.48, 0.55);
            logMessage ("Multi Tap: tap 1 at " + juce::String (t1 * 1000.0, 0) + " ms (L - R " + juce::String (tap1Lr, 1) + " dB), tap 2 at "
                        + juce::String (t2 * 1000.0, 0) + " ms (R - L " + juce::String (tap2Rl, 1) + " dB)");
            expect (std::abs (t1 - 0.25) < 0.02 && std::abs (t2 - 0.5) < 0.02);
            expect (tap1Lr > 6.0 && tap2Rl > 6.0);
            auto& s = v.slots[(size_t) fx::firstSlot[fx::busMaster]];
            s.p[1] = s.p[4] = 1.0f;   // both taps at 100 %
            s.p[6] = 1.0f;            // feedback 90 %
            const auto loud = render (v, 40.0, [] (size_t i) { return i < (size_t) (5.0 * rate) ? noiseAt (i) : 0.0f; });
            logMessage ("Multi Tap at maximum: peak " + juce::String (peak (loud), 2) + ", RMS 38-40 s " + juce::String (rmsDb (loud, 38, 40), 1) + " dB");
            expect (peak (loud) < 4.0);
            expect (rmsDb (loud, 38, 40) < rmsDb (loud, 3, 5));
        }

        beginTest ("Reverse Delay: an echo of a decaying hit swells (its envelope rises)");
        {
            auto v = delaySlot (Type::reverseDelay, 500.0f, 0.0f);
            const auto out = render (v, 2.0, [] (size_t i) { return noiseAt (i) * (float) std::exp (-(double) i / (0.03 * rate)); });
            const auto dry = render (delaySlot (Type::stereoDelay, 500.0f, 0.0f), 2.0, [] (size_t i) { return noiseAt (i) * (float) std::exp (-(double) i / (0.03 * rate)); });
            // in the reversed output the loudest moment comes well after the output starts
            size_t onset = 0;
            const double pk = envelopePeak (out, 0.0, 2.0);
            for (size_t i = 0; i < out.l.size(); ++i)
                if (std::abs (out.l[i]) > 1.0e-3f) { onset = i; break; }
            logMessage ("Reverse Delay: output from " + juce::String ((double) onset / rate * 1000.0, 0) + " ms, loudest at " + juce::String (pk * 1000.0, 0)
                        + " ms (Stereo Delay loudest at " + juce::String (envelopePeak (dry, 0.1, 2.0) * 1000.0, 0) + " ms)");
            expect (pk - (double) onset / rate > 0.1, "no swell");
        }

        // ---- 5-3 modulation
        auto modSlot = [] (Type t) {
            FxValues v;
            setSlot (v.slots[(size_t) fx::firstSlot[fx::busMaster]], t);
            return v;
        };
        auto setP = [] (FxValues& v, Type t, int k, float value) { v.slots[(size_t) fx::firstSlot[fx::busMaster]].p[(size_t) k] = fx::normalised (t, k, value); };
        auto sine = [] (double hz, float amp) { return [hz, amp] (size_t i) { return amp * (float) std::sin (2.0 * 3.141592653589793 * hz * (double) i / rate); }; };
        // rising zero crossings (linear interpolation) of one channel between two times
        auto crossings = [] (const std::vector<float>& x, double from, double to) {
            std::vector<double> t;
            for (size_t i = (size_t) (from * rate) + 1; i < (size_t) (to * rate); ++i)
                if (x[i - 1] < 0.0f && x[i] >= 0.0f) t.push_back ((double) (i - 1) + (double) (-x[i - 1] / (x[i] - x[i - 1])));
            return t;
        };
        auto meanHz = [&] (const std::vector<float>& x, double from, double to) {
            const auto t = crossings (x, from, to);
            return t.size() > 1 ? (double) (t.size() - 1) * rate / (t.back() - t.front()) : 0.0;
        };
        auto bandDb = [] (const std::vector<float>& x, double hz, double from, double to) {
            const size_t a = (size_t) (from * rate), b = (size_t) (to * rate);
            double re = 0.0, im = 0.0;
            for (size_t i = a; i < b; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos (2.0 * 3.141592653589793 * (double) (i - a) / (double) (b - a)); // Hann
                const double ph = 2.0 * 3.141592653589793 * hz * (double) i / rate;
                re += w * x[i] * std::cos (ph);
                im += w * x[i] * std::sin (ph);
            }
            return 10.0 * std::log10 ((re * re + im * im) / (double) ((b - a) * (b - a)) + 1.0e-30);
        };

        beginTest ("Frequency Shifter: 1 kHz + 100 Hz = 1.1 kHz (the other sideband and the carrier suppressed); Mirror shifts the right side down");
        {
            auto v = modSlot (Type::freqShifter);
            setP (v, Type::freqShifter, 0, 100.0f);
            const auto out = render (v, 1.0, sine (1000.0, 0.3f));
            const double up = bandDb (out.l, 1100, 0.2, 1.0), down = bandDb (out.l, 900, 0.2, 1.0), carrier = bandDb (out.l, 1000, 0.2, 1.0);
            const double rUp = bandDb (out.r, 1100, 0.2, 1.0), rDown = bandDb (out.r, 900, 0.2, 1.0);
            logMessage ("left: 1100 Hz " + juce::String (up, 1) + " dB, 900 Hz " + juce::String (down, 1) + " dB, 1000 Hz " + juce::String (carrier, 1)
                        + " dB; right (Mirror): 900 Hz " + juce::String (rDown, 1) + " dB, 1100 Hz " + juce::String (rUp, 1) + " dB");
            expect (up > down + 30.0 && up > carrier + 30.0);
            expect (rDown > rUp + 30.0);
            // low and high partials move by the same Hz (not a ratio)
            const auto low = render (v, 1.0, sine (200.0, 0.3f)), high = render (v, 1.0, sine (5000.0, 0.3f));
            expect (bandDb (low.l, 300, 0.2, 1.0) > bandDb (low.l, 100, 0.2, 1.0) + 25.0);
            expect (bandDb (high.l, 5100, 0.2, 1.0) > bandDb (high.l, 4900, 0.2, 1.0) + 25.0);
        }

        beginTest ("Vibrato: +-Depth cents at the rate; Micro Pitch: left up, right down by Detune");
        {
            auto v = modSlot (Type::vibrato);
            setP (v, Type::vibrato, 0, 5.0f);
            setP (v, Type::vibrato, 2, 20.0f);
            const auto out = render (v, 2.0, sine (440.0, 0.3f));
            const auto t = crossings (out.l, 0.5, 2.0);
            double lo = 1.0e9, hi = 0.0;
            for (size_t k = 1; k < t.size(); ++k)
            {
                const double hz = rate / (t[k] - t[k - 1]);
                lo = std::min (lo, hz);
                hi = std::max (hi, hz);
            }
            const double centsUp = 1200.0 * std::log2 (hi / 440.0), centsDown = 1200.0 * std::log2 (440.0 / lo);
            logMessage ("Vibrato 20 ct: +" + juce::String (centsUp, 1) + " / -" + juce::String (centsDown, 1) + " ct");
            expect (centsUp > 15.0 && centsUp < 26.0 && centsDown > 15.0 && centsDown < 26.0);

            auto m = modSlot (Type::microPitch);
            setP (m, Type::microPitch, 0, 10.0f);
            const auto mp = render (m, 3.0, sine (440.0, 0.3f));
            // Width 100 %, Mix 100 % (setSlot): the sides are the two shifted signals
            const double l = 1200.0 * std::log2 (meanHz (mp.l, 0.5, 3.0) / 440.0), r = 1200.0 * std::log2 (meanHz (mp.r, 0.5, 3.0) / 440.0);
            logMessage ("Micro Pitch 10 ct: left " + juce::String (l, 1) + " ct, right " + juce::String (r, 1) + " ct");
            expect (std::abs (l - 10.0) < 2.0 && std::abs (r + 10.0) < 2.0);
        }

        beginTest ("Tremolo: 50 % depth swings the level by about 6 dB; Auto Pan with zero depth passes the input");
        {
            auto v = modSlot (Type::tremolo);
            setP (v, Type::tremolo, 0, 4.0f);
            setP (v, Type::tremolo, 2, 50.0f);
            const auto out = render (v, 2.0, sine (1000.0, 0.3f));
            double lo = 1.0e9, hi = 0.0;
            for (size_t a = (size_t) (0.5 * rate); a + 480 < out.l.size(); a += 240)
            {
                double e = 0.0;
                for (size_t i = a; i < a + 480; ++i) e += (double) out.l[i] * out.l[i];
                lo = std::min (lo, e);
                hi = std::max (hi, e);
            }
            const double swing = 10.0 * std::log10 (hi / lo);
            logMessage ("Tremolo 50 %: level swing " + juce::String (swing, 1) + " dB");
            expect (swing > 5.0 && swing < 7.0);

            auto p = modSlot (Type::autoPan);
            setP (p, Type::autoPan, 2, 0.0f);
            const auto in = sine (300.0, 0.3f);
            const auto still = render (p, 0.5, in);
            float diff = 0.0f;
            for (size_t i = 0; i < still.l.size(); ++i) diff = std::max ({ diff, std::abs (still.l[i] - in (i)), std::abs (still.r[i] - in (i)) });
            expect (diff < 1.0e-4f, "Auto Pan at 0 % changes the signal: " + juce::String (diff));
        }

        beginTest ("Flanger / Phaser / Frequency Shifter: bounded at maximum feedback");
        for (const auto t : { Type::flanger, Type::phaser, Type::freqShifter })
            for (const float sign : { 1.0f, -1.0f })
            {
                if (sign < 0.0f && t != Type::flanger) continue;
                auto v = modSlot (t);
                const int k = 3; // Feedback
                setP (v, t, k, sign * fx::info (t).params[(size_t) k].maxValue);
                const auto out = render (v, 10.0, [] (size_t i) { return noiseAt (i); });
                logMessage (juce::String (fx::info (t).name.data(), fx::info (t).name.size()) + " feedback " + juce::String (sign * fx::info (t).params[(size_t) k].maxValue, 0)
                            + " %: peak " + juce::String (peak (out), 2) + ", RMS " + juce::String (rmsDb (out, 1, 10), 1) + " dB (input " + juce::String (10.0 * std::log10 (0.03), 1) + " dB)");
                expect (peak (out) < 4.0);
            }

        beginTest ("Dimension / Rotary / Chorus-like types widen a mono input and keep its level (+-3 dB)");
        for (const auto t : { Type::dimension, Type::rotary, Type::flanger, Type::phaser, Type::microPitch })
        {
            const auto out = render (modSlot (t), 4.0, [] (size_t i) { return noiseAt (i); });
            double ll = 0.0, rr = 0.0, lr = 0.0;
            for (size_t i = (size_t) rate; i < out.l.size(); ++i)
            {
                ll += (double) out.l[i] * out.l[i];
                rr += (double) out.r[i] * out.r[i];
                lr += (double) out.l[i] * out.r[i];
            }
            const double corr = lr / std::sqrt (ll * rr), level = rmsDb (out, 1, 4) - 10.0 * std::log10 (0.03);
            logMessage (juce::String (fx::info (t).name.data(), fx::info (t).name.size()) + ": L/R correlation " + juce::String (corr, 2) + ", level " + juce::String (level, 1) + " dB");
            expect (corr < 0.95, "still mono");
            expect (std::abs (level) < 3.0, "level " + juce::String (level));
        }

        // ---- 5-4 texture
        const Type textures[] = { Type::tubeSaturation, Type::tapeSaturation, Type::softClip, Type::exciter, Type::bitCrusher, Type::lofi,
                                  Type::waveShaper, Type::resonator, Type::combFilter, Type::formantFilter };
        auto texName = [] (Type t) { return juce::String (fx::info (t).name.data(), fx::info (t).name.size()); };
        // a pad-like test signal: C major chord (5 notes, about -15 dB RMS)
        auto chord = [] (size_t i) {
            constexpr double notes[] = { 130.81, 196.0, 261.63, 329.63, 392.0 };
            float s = 0.0f;
            for (const double hz : notes) s += 0.08f * (float) std::sin (2.0 * 3.141592653589793 * hz * (double) i / rate);
            return s;
        };

        beginTest ("texture: 2x oversampling passes 15 kHz unchanged in level");
        {
            fxunits::Oversampled2x os;
            double in = 0.0, out = 0.0;
            for (size_t i = 0; i < (size_t) rate; ++i)
            {
                const float x = 0.5f * (float) std::sin (2.0 * 3.141592653589793 * 15000.0 * (double) i / rate);
                const float y = os.process (x, [] (float u) { return u; });
                if (i > 4800) { in += (double) x * x; out += (double) y * y; }
            }
            const double db = 10.0 * std::log10 (out / in);
            logMessage ("identity through 2x: " + juce::String (db, 3) + " dB at 15 kHz");
            expect (std::abs (db) < 0.1);
        }

        beginTest ("texture: levels at the defaults on a chord (saturation types level-matched within 3 dB)");
        for (const auto t : textures)
        {
            const auto out = render (modSlot (t), 2.0, chord);
            Run dry { std::vector<float> (out.l.size()), std::vector<float> (out.l.size()) };
            for (size_t i = 0; i < dry.l.size(); ++i) dry.l[i] = dry.r[i] = chord (i);
            const double change = rmsDb (out, 0.5, 2.0) - rmsDb (dry, 0.5, 2.0);
            Run steady { std::vector<float> (out.l.begin() + (long) (0.5 * rate), out.l.end()), std::vector<float> (out.r.begin() + (long) (0.5 * rate), out.r.end()) };
            logMessage (texName (t) + ": " + juce::String (change, 1) + " dB, peak " + juce::String (peak (out), 2) + " (after 0.5 s " + juce::String (peak (steady), 2) + ")");
            if (t != Type::resonator && t != Type::combFilter && t != Type::formantFilter)
                expect (std::abs (change) < 3.0, texName (t) + " level " + juce::String (change));
            else
                expect (std::abs (change) < 9.0, texName (t) + " level " + juce::String (change));
        }

        beginTest ("texture: oversampled curves keep aliasing low (Wave Shaper Soft at +12 dB on 7 kHz: the 5th harmonic's alias at 13 kHz)");
        {
            auto v = modSlot (Type::waveShaper);
            setP (v, Type::waveShaper, 2, 20000.0f);
            const auto out = render (v, 1.0, sine (7000.0, 0.5f));
            const double fundamental = bandDb (out.l, 7000, 0.2, 1.0), alias = bandDb (out.l, 13000, 0.2, 1.0), third = bandDb (out.l, 21000, 0.2, 1.0);
            logMessage ("7 kHz " + juce::String (fundamental, 1) + " dB, 3rd (21 kHz) " + juce::String (third, 1) + " dB, alias of the 5th (13 kHz) " + juce::String (alias, 1) + " dB");
            expect (alias < fundamental - 60.0);
        }

        beginTest ("Soft Clip: never above Ceiling; Exciter adds harmonics above Frequency only; Bit Crusher quantises");
        {
            auto v = modSlot (Type::softClip);
            setP (v, Type::softClip, 0, 24.0f);
            setP (v, Type::softClip, 1, -6.0f);
            const auto out = render (v, 1.0, sine (220.0, 0.9f));
            logMessage ("Soft Clip -6 dB ceiling, +24 dB drive: peak " + juce::String (20.0 * std::log10 (peak (out)), 2) + " dBFS");
            expect (20.0 * std::log10 (peak (out)) < -5.7);

            const auto ex = render (modSlot (Type::exciter), 1.0, sine (3500.0, 0.3f)), exLow = render (modSlot (Type::exciter), 1.0, sine (300.0, 0.3f));
            const auto none = render (FxValues {}, 1.0, sine (3500.0, 0.3f));
            logMessage ("Exciter on 3.5 kHz: 7 kHz " + juce::String (bandDb (ex.l, 7000, 0.2, 1.0) - bandDb (none.l, 7000, 0.2, 1.0), 1) + " dB more; on 300 Hz: 600 Hz "
                        + juce::String (bandDb (exLow.l, 600, 0.2, 1.0), 1) + " dB");
            expect (bandDb (ex.l, 7000, 0.2, 1.0) > bandDb (ex.l, 3500, 0.2, 1.0) - 40.0);
            expect (bandDb (exLow.l, 600, 0.2, 1.0) < bandDb (exLow.l, 300, 0.2, 1.0) - 60.0);

            auto b = modSlot (Type::bitCrusher);
            setP (b, Type::bitCrusher, 0, 4.0f);
            const auto crushed = render (b, 0.5, sine (220.0, 0.9f));
            std::vector<float> values;
            for (const float x : crushed.l) values.push_back (std::round (x * 1.0e4f) / 1.0e4f); // the slot's dry path at Mix 100 % is cos (pi / 2) ~ 1e-8, not 0
            std::sort (values.begin(), values.end());
            values.erase (std::unique (values.begin(), values.end()), values.end());
            logMessage ("Bit Crusher 4 bits: " + juce::String ((int) values.size()) + " distinct values");
            expect (values.size() <= 17);
        }

        beginTest ("Lo-Fi: hiss and crackle stop with the music (silent 3 s after the input)");
        {
            const auto out = render (modSlot (Type::lofi), 6.0, [&] (size_t i) { return i < (size_t) (2.0 * rate) ? chord (i) : 0.0f; });
            logMessage ("Lo-Fi: RMS during " + juce::String (rmsDb (out, 0.5, 2.0), 1) + " dB, 5-6 s " + juce::String (rmsDb (out, 5.0, 6.0), 1) + " dB");
            expect (rmsDb (out, 5.0, 6.0) < -100.0);
        }

        beginTest ("Resonator rings at its note (C3); Comb Filter peaks at multiples of Frequency; Formant vowels differ");
        {
            const auto res = render (modSlot (Type::resonator), 3.0, [] (size_t i) { return noiseAt (i); });
            const double onNote = bandDb (res.l, 130.81, 0.5, 3.0), off = bandDb (res.l, 155.0, 0.5, 3.0);
            logMessage ("Resonator: 130.8 Hz " + juce::String (onNote, 1) + " dB, 155 Hz " + juce::String (off, 1) + " dB");
            expect (onNote > off + 15.0);
            std::vector<float> white ((size_t) (3.0 * rate));
            {
                std::mt19937 gen (7);
                std::uniform_real_distribution<float> dist (-0.3f, 0.3f);
                for (auto& w : white) w = dist (gen);
            }
            const auto comb = render (modSlot (Type::combFilter), 3.0, [&] (size_t i) { return white[i]; });
            const double peak2 = bandDb (comb.l, 440.0, 0.5, 3.0), between = bandDb (comb.l, 330.0, 0.5, 3.0);
            logMessage ("Comb 220 Hz: 440 Hz " + juce::String (peak2, 1) + " dB, 330 Hz " + juce::String (between, 1) + " dB");
            expect (peak2 > between + 6.0);
            auto vowel = [&] (float pos) { auto v = modSlot (Type::formantFilter); setP (v, Type::formantFilter, 0, pos); return render (v, 2.0, [] (size_t i) { return noiseAt (i); }); };
            const auto va = vowel (0.0f), vi = vowel (50.0f);
            const double aF2 = bandDb (va.l, 1150, 0.3, 2.0) - bandDb (va.l, 2100, 0.3, 2.0), iF2 = bandDb (vi.l, 1150, 0.3, 2.0) - bandDb (vi.l, 2100, 0.3, 2.0);
            logMessage ("Formant: 1150 - 2100 Hz: A " + juce::String (aF2, 1) + " dB, I " + juce::String (iF2, 1) + " dB");
            expect (aF2 > iF2 + 10.0);
        }

        beginTest ("texture: bounded at the extremes (Comb +-95 %, Resonator 5 s on its note, Wave Shaper Fold +36 dB)");
        {
            for (const float fb : { 95.0f, -95.0f })
            {
                auto v = modSlot (Type::combFilter);
                setP (v, Type::combFilter, 1, fb);
                setP (v, Type::combFilter, 2, 0.0f);
                const auto out = render (v, 5.0, sine (220.0, 0.5f));
                logMessage ("Comb " + juce::String (fb, 0) + " %: peak " + juce::String (peak (out), 2));
                expect (peak (out) < 4.0);
            }
            auto r = modSlot (Type::resonator);
            setP (r, Type::resonator, 2, 5.0f);
            const auto res = render (r, 5.0, sine (130.81, 0.5f));
            logMessage ("Resonator 5 s on C3: peak " + juce::String (peak (res), 2));
            expect (peak (res) < 4.0);
            auto w = modSlot (Type::waveShaper);
            setP (w, Type::waveShaper, 0, 36.0f);
            w.slots[(size_t) fx::firstSlot[fx::busMaster]].p[1] = fx::normalised (Type::waveShaper, 1, 1.0f);
            const auto fold = render (w, 1.0, sine (220.0, 0.9f));
            logMessage ("Wave Shaper Fold +36 dB: peak " + juce::String (peak (fold), 2));
            expect (peak (fold) < 4.0);
        }

    }
};

static Fx5Tests fx5Tests;
} // namespace
