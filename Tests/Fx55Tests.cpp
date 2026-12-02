// Phase 5-5 dynamics / rhythm FX tests (SPEC §8: Gate / Shaper tempo-synced, up to 64 editable steps
// and smoothing; Sidechain: external input, or the internal tempo-synced mode / explicit bypass).
// The FxTests "every type" test covers the new types for finiteness, bounds and block-size invariance.
#include "Core/FxData.h"
#include "Core/FxTypes.h"
#include "DSP/FX/FxRack.h"
#include "PluginProcessor.h"
#include "Presets/FxDataJson.h"
#include "Presets/PresetLibrary.h"

#include <juce_core/juce_core.h>

#include <algorithm>
#include <cmath>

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

struct Options
{
    const fx::FxData* patterns = nullptr;
    const std::vector<float>* side = nullptr; // mono sidechain (both channels)
    double bpm = 120.0;
    double beatOffset = 0.0;
};

// Master bus in blocks of 480 samples; the beat clock runs from beatOffset at `bpm`.
Run render (const FxValues& values, double seconds, const std::function<float (size_t)>& input, const Options& o = {})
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
        fxunits::Context c { rate, o.bpm };
        c.beat0 = o.beatOffset + (double) pos / rate * o.bpm / 60.0;
        c.patterns = o.patterns;
        if (o.side != nullptr) c.sideL = c.sideR = o.side->data() + pos;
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

double peakDb (const Run& x, double from, double to)
{
    double m = 0.0;
    for (size_t i = (size_t) (from * rate); i < std::min (x.l.size(), (size_t) (to * rate)); ++i) m = std::max (m, (double) std::abs (x.l[i]));
    return 20.0 * std::log10 (m + 1.0e-30);
}

float sineAt (size_t i, double hz = 220.0, float a = 0.3f) { return a * (float) std::sin (2.0 * 3.141592653589793 * hz * (double) i / rate); }

// spectral centroid (Hz) of the left channel over [from, to): via 64 Goertzel bins
double centroid (const Run& x, double from, double to)
{
    double num = 0.0, den = 0.0;
    const size_t a = (size_t) (from * rate), b = (size_t) (to * rate);
    for (int bin = 1; bin <= 64; ++bin)
    {
        const double hz = 100.0 * std::pow (1.07, bin);
        const double w = 2.0 * 3.141592653589793 * hz / rate, c = 2.0 * std::cos (w);
        double s1 = 0.0, s2 = 0.0;
        for (size_t i = a; i < b; ++i)
        {
            const double s0 = x.l[i] + c * s1 - s2;
            s2 = s1;
            s1 = s0;
        }
        const double pw = (s1 * s1 + s2 * s2 - c * s1 * s2) * hz; // x hz: per-octave weighting of a log grid
        num += pw * hz;
        den += pw;
    }
    return num / (den + 1.0e-30);
}

float noiseAt (size_t i)
{
    std::uint32_t h = (std::uint32_t) i * 2654435761u;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return ((float) (h & 0xffff) / 65535.0f - 0.5f) * 0.6f;
}

class Fx55Tests final : public juce::UnitTest
{
public:
    Fx55Tests() : juce::UnitTest ("FX Phase 5-5", "SONOVEIL") {}

    void runTest() override
    {
        const double step = 0.125; // 1/16 at 120 BPM, seconds

        beginTest ("Trance Gate follows its pattern on the beat clock (custom pattern, Depth 100 %, Gate Length 100 %)");
        {
            auto v = slotOf (Type::tranceGate);
            setP (v, Type::tranceGate, 1, 4.0f);    // 4 steps
            setP (v, Type::tranceGate, 2, 100.0f);  // depth
            setP (v, Type::tranceGate, 3, 100.0f);  // gate length
            setP (v, Type::tranceGate, 4, 0.0f);    // smoothing
            fx::FxData d;
            auto& p = d.slots[(size_t) masterSlot];
            p.custom = true;
            p.steps.fill (0.0f);
            p.steps[0] = 1.0f;
            p.steps[2] = 0.5f;
            Options o;
            o.patterns = &d;
            const auto out = render (v, 2.0, [] (size_t i) { return sineAt (i); }, o);
            const double open = rmsDb (out, 0.505, 0.62), closed = rmsDb (out, 0.63, 0.745), half = rmsDb (out, 0.755, 0.87);
            logMessage ("steps 1 / 2 / 3: " + juce::String (open, 1) + " / " + juce::String (closed, 1) + " / " + juce::String (half, 1) + " dB");
            expect (std::abs (open - (20.0 * std::log10 (0.3) - 3.01)) < 0.5);
            expect (closed < -80.0);
            expect (std::abs (half - open + 6.02) < 0.5);
            // Steps = 4 repeats every 4 steps: step 5 (t = 1.0 s) opens again
            expect (std::abs (rmsDb (out, 1.005, 1.12) - open) < 0.5);
            // the default pattern (not custom) is the type's: step 2 of it is closed, depth 100 % -> silent
            Options defaults;
            const auto def = render (v, 1.0, [] (size_t i) { return sineAt (i); }, defaults);
            expect (rmsDb (def, step + 0.005, 2 * step - 0.005) < -80.0);
            expect (rmsDb (def, 0.005, step - 0.005) > -15.0);
        }

        beginTest ("Trance Gate: Gate Length closes the step early; Smoothing softens the edges; Depth leaves a floor");
        {
            auto v = slotOf (Type::tranceGate);
            setP (v, Type::tranceGate, 2, 100.0f);
            setP (v, Type::tranceGate, 3, 50.0f);
            setP (v, Type::tranceGate, 4, 0.0f);
            const auto out = render (v, 1.0, [] (size_t i) { return sineAt (i); });
            // the default step 1 is open: first half open, second half closed
            expect (rmsDb (out, 0.505, 0.56) > -15.0);
            expect (rmsDb (out, 0.57, 0.62) < -60.0); // 7.5 ms after the close (0.5 ms edge)
            setP (v, Type::tranceGate, 2, 70.0f);
            const auto floor = render (v, 1.0, [] (size_t i) { return sineAt (i); });
            const double cut = rmsDb (floor, 0.505, 0.56) - rmsDb (floor, 0.565, 0.62);
            logMessage ("Depth 70 %: closed part " + juce::String (cut, 1) + " dB below the open part");
            expect (std::abs (cut - (-20.0 * std::log10 (0.3))) < 0.5);
        }

        beginTest ("Volume Shaper (default: a rise over each beat) is quiet at the beat and full before the next");
        {
            auto v = slotOf (Type::volumeShaper);
            setP (v, Type::volumeShaper, 2, 100.0f);
            const auto out = render (v, 2.0, [] (size_t i) { return sineAt (i); });
            const double atBeat = rmsDb (out, 1.0, 1.03), late = rmsDb (out, 1.37, 1.40);
            logMessage ("beat start " + juce::String (atBeat, 1) + " dB, 3/4 into the beat " + juce::String (late, 1) + " dB");
            expect (atBeat < late - 12.0);
            // the slot's own 64-step pattern (constant 0.5) with Steps 64 holds -6 dB
            fx::FxData d;
            d.slots[(size_t) masterSlot].custom = true;
            d.slots[(size_t) masterSlot].steps.fill (0.5f);
            setP (v, Type::volumeShaper, 1, 64.0f);
            Options o;
            o.patterns = &d;
            const auto flat = render (v, 1.0, [] (size_t i) { return sineAt (i); }, o);
            expect (std::abs (rmsDb (flat, 0.3, 1.0) - (20.0 * std::log10 (0.15) - 3.01)) < 0.3);
        }

        beginTest ("Gate / Shaper follow the song position (same position -> same gain, any start)");
        {
            auto v = slotOf (Type::tranceGate);
            setP (v, Type::tranceGate, 4, 0.0f);
            Options a, b;
            a.beatOffset = 8.0;   // bar 3
            b.beatOffset = 16.0;  // bar 5: same position in the 16-step pattern
            const auto x = render (v, 1.0, [] (size_t i) { return sineAt (i); }, a), y = render (v, 1.0, [] (size_t i) { return sineAt (i); }, b);
            double diff = 0.0;
            for (size_t i = 4800; i < x.l.size(); ++i) diff = std::max (diff, (double) std::abs (x.l[i] - y.l[i]));
            expect (diff < 1.0e-6);
            // half a step later is a different gain
            Options c2;
            c2.beatOffset = 8.125;
            const auto z = render (v, 1.0, [] (size_t i) { return sineAt (i); }, c2);
            double d2 = 0.0;
            for (size_t i = 4800; i < x.l.size(); ++i) d2 = std::max (d2, (double) std::abs (x.l[i] - z.l[i]));
            expect (d2 > 0.05);
        }

        beginTest ("Sidechain Ducker: Internal ducks at each beat; External follows the sidechain; External without one passes");
        {
            auto v = slotOf (Type::sidechainDucker); // Auto, Depth 50 %, 1/4
            const auto internal = render (v, 2.0, [] (size_t i) { return sineAt (i); });
            const double justAfter = rmsDb (internal, 1.003, 1.02), before = rmsDb (internal, 1.4, 1.49);
            logMessage ("Auto without sidechain (internal): just after the beat " + juce::String (justAfter - before, 1) + " dB");
            expect (justAfter < before - 4.0);
            // external: a pulse at 0.5 s on the sidechain ducks then, not at the beats
            std::vector<float> side ((size_t) (2.0 * rate), 0.0f);
            for (size_t i = (size_t) (0.3 * rate); i < (size_t) (0.4 * rate); ++i) side[i] = 0.5f;
            Options o;
            o.side = &side;
            const auto ext = render (v, 2.0, [] (size_t i) { return sineAt (i); }, o);
            // Release 250 ms: the follower is back below Threshold about 1 s after the pulse
            const double during = rmsDb (ext, 0.32, 0.4), atBeat = rmsDb (ext, 1.503, 1.52), quiet = rmsDb (ext, 1.6, 1.7);
            logMessage ("external: during the pulse " + juce::String (during - quiet, 1) + " dB, at the beat " + juce::String (atBeat - quiet, 1) + " dB");
            expect (during < quiet - 4.0);
            expect (std::abs (atBeat - quiet) < 0.2);
            // Source External without a sidechain: unchanged
            setP (v, Type::sidechainDucker, 0, 1.0f);
            const auto bypass = render (v, 1.0, [] (size_t i) { return sineAt (i); });
            expect (std::abs (rmsDb (bypass, 0.1, 1.0) - (20.0 * std::log10 (0.3) - 3.01)) < 0.05);
            // Source Internal ignores a sidechain
            setP (v, Type::sidechainDucker, 0, 2.0f);
            const auto forced = render (v, 2.0, [] (size_t i) { return sineAt (i); }, o);
            expect (rmsDb (forced, 1.003, 1.02) < rmsDb (forced, 1.4, 1.49) - 4.0);
        }

        beginTest ("Envelope Filter opens with the level (Low Pass, Range +50 %); Transient Shaper lifts / softens attacks");
        {
            auto v = slotOf (Type::envelopeFilter);
            const auto loud = render (v, 1.0, [] (size_t i) { return noiseAt (i); });
            const auto soft = render (v, 1.0, [] (size_t i) { return noiseAt (i) * 0.03f; });
            const double cl = centroid (loud, 0.3, 1.0), cs = centroid (soft, 0.3, 1.0);
            logMessage ("centroid: loud " + juce::String ((int) cl) + " Hz, quiet " + juce::String ((int) cs) + " Hz");
            expect (cl > cs * 1.5);

            // a stab: 0.5 s on, 0.5 s off (sine with an instant start)
            auto stab = [] (size_t i) { return (i % 48000) < 24000 ? sineAt (i, 220.0, 0.3f) : 0.0f; };
            auto ts = slotOf (Type::transientShaper);
            setP (ts, Type::transientShaper, 0, 100.0f);
            const auto punchy = render (ts, 2.0, stab);
            const double lift = peakDb (punchy, 1.0, 1.01) - peakDb (punchy, 1.2, 1.3);
            setP (ts, Type::transientShaper, 0, -100.0f);
            const auto softened = render (ts, 2.0, stab);
            const double cutA = peakDb (softened, 1.0, 1.01) - peakDb (softened, 1.2, 1.3);
            logMessage ("Transient Attack +100: first 10 ms " + juce::String (lift, 1) + " dB over the body; -100: " + juce::String (cutA, 1) + " dB");
            expect (lift > 3.0);
            expect (cutA < -3.0);
            // steady tone: unity (the ratios are 1)
            setP (ts, Type::transientShaper, 0, 100.0f);
            setP (ts, Type::transientShaper, 1, 100.0f);
            const auto steady = render (ts, 1.0, [] (size_t i) { return sineAt (i); });
            logMessage ("steady tone, Attack / Sustain +100: " + juce::String (rmsDb (steady, 0.5, 1.0) - (20.0 * std::log10 (0.3) - 3.01), 2) + " dB");
            expect (std::abs (rmsDb (steady, 0.5, 1.0) - (20.0 * std::log10 (0.3) - 3.01)) < 0.5);
            // Sustain +100 holds the decay of a falling tone higher
            auto decaying = [] (size_t i) { const size_t k = i % 48000; return sineAt (i) * (float) std::exp (-(double) k / (0.1 * rate)); };
            setP (ts, Type::transientShaper, 0, 0.0f);
            const auto held = render (ts, 2.0, decaying);
            setP (ts, Type::transientShaper, 1, 0.0f);
            const auto plain = render (ts, 2.0, decaying);
            const double more = rmsDb (held, 1.15, 1.3) - rmsDb (plain, 1.15, 1.3);
            logMessage ("Sustain +100: decay " + juce::String (more, 1) + " dB higher");
            expect (more > 3.0);
        }

        beginTest ("FX patterns: JSON round trip, validation, host state and FX presets carry them, undo restores them");
        {
            fx::FxData d;
            d.slots[3].custom = true;
            for (int k = 0; k < fx::maxPatternSteps; ++k) d.slots[3].steps[(size_t) k] = (float) (k % 5) / 4.0f;
            d.slots[(size_t) masterSlot + 7].custom = true;
            d.slots[(size_t) masterSlot + 7].steps.fill (0.25f);
            fx::FxData back;
            expectEquals (presets::fxDataFromVar (juce::JSON::parse (juce::JSON::toString (presets::fxDataToVar (d))), back), juce::String());
            expect (back.slots[3].custom && back.slots[(size_t) masterSlot + 7].custom && ! back.slots[0].custom);
            expectWithinAbsoluteError (back.slots[3].steps[63], 0.75f, 1.0e-4f);
            expect (presets::fxDataToVar (fx::FxData {}).isVoid());
            expectEquals (presets::slotKey (masterSlot + 2), juce::String ("master.3"));
            fx::FxData bad;
            expect (presets::fxDataFromVar (juce::JSON::parse ("{\"slots\":[{\"slot\":\"master.9\",\"steps\":[1]}]}"), bad).isNotEmpty());
            expect (presets::fxDataFromVar (juce::JSON::parse ("{\"slots\":[{\"slot\":\"a.1\",\"steps\":[1.5]}]}"), bad).isNotEmpty());
            d.slots[0].steps[0] = std::numeric_limits<float>::quiet_NaN();
            expect (! fx::validate (d).empty());
            d.slots[0].steps[0] = 0.0f;

            SonoveilAudioProcessor a;
            a.setFxData (d);
            juce::MemoryBlock blob;
            a.getStateInformation (blob);
            SonoveilAudioProcessor b;
            b.setStateInformation (blob.getData(), (int) blob.getSize());
            expect (b.getFxData().slots[3].custom);
            expectWithinAbsoluteError (b.getFxData().slots[3].steps[2], 0.5f, 1.0e-4f);

            // FX preset: carries the patterns; a Motion preset may not
            const auto fxPreset = a.captureSound ("Gate test", presets::Kind::fx);
            presets::Preset parsed;
            expectEquals (presets::parse (presets::toJson (fxPreset), parsed), juce::String());
            expect (parsed.fxData.slots[(size_t) masterSlot + 7].custom);
            SonoveilAudioProcessor c;
            expect (c.loadPreset (parsed, true));
            expect (c.getFxData().slots[(size_t) masterSlot + 7].custom);
            c.undo();
            expect (! c.getFxData().slots[(size_t) masterSlot + 7].custom);
            auto motion = presets::toJson (a.captureSound ("m", presets::Kind::motion));
            expect (! motion.contains ("fxData"));
            presets::Preset wrong;
            const auto injected = motion.replace ("\"payload\": {", "\"payload\": {\n    \"fxData\": {\"slots\": [{\"slot\": \"a.1\", \"steps\": [1]}]},");
            expect (presets::parse (injected, wrong).isNotEmpty());
            // a Full Sound without fxData resets the patterns
            expect (c.loadFactoryPreset (0));
            expect (fx::isDefault (c.getFxData()));
        }
    }
};

static Fx55Tests fx55Tests;
} // namespace
