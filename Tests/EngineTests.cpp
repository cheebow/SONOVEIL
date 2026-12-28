// Engine tests (SPEC §16 Unit / Offline render): note on/off, sustain, retrigger, voice steal,
// frequency, FM spectrum, block-size invariance, extreme settings, silence.
#include "Core/ParameterRegistry.h"
#include "DSP/Engine.h"

#include <juce_core/juce_core.h>

#include <cmath>

// The Phase 1 prototype chain expressed with Phase 4A slots (as migrated, D-038): Ensemble on Master 1,
// Hall on Send A 1 fed by every layer, Stereo Imager on Master 2.
static void protoLikeFx (sonoveil::dsp::EngineParams& p, float ensembleMix, float hallMix, float width)
{
    using namespace sonoveil;
    auto slot = [&] (int bus, int n) -> dsp::FxSlotValues& { return p.fx.slots[(size_t) (fx::firstSlot[(size_t) bus] + n)]; };
    auto setType = [] (dsp::FxSlotValues& s, fx::Type t, float mix) {
        s.type = (int) t;
        s.on = true;
        s.mix = mix;
        const auto& ti = fx::info (t);
        for (int k = 0; k < ti.numParams; ++k) s.p[(size_t) k] = fx::normalised (t, k, ti.params[(size_t) k].defaultValue);
    };
    setType (slot (fx::busMaster, 0), fx::Type::ensemble, ensembleMix);
    setType (slot (fx::busSendA, 0), fx::Type::hall, 1.0f);
    setType (slot (fx::busMaster, 1), fx::Type::stereoImager, 1.0f);
    slot (fx::busMaster, 1).p[0] = fx::normalised (fx::Type::stereoImager, 0, width * 100.0f);
    for (auto& s : p.fx.send[0]) s = hallMix;
}

namespace
{
using namespace sonoveil;
using dsp::MidiEvent;
using EType = MidiEvent::Type;

dsp::EngineParams defaultParams()
{
    std::vector<float> values;
    for (const auto& d : params::all()) values.push_back (d.defaultValue);
    dsp::EngineParams p;
    dsp::EngineParamsMapper().fill (values, p);
    return p;
}

struct Render
{
    std::vector<float> l, r;
    float peak() const
    {
        float m = 0.0f;
        for (size_t i = 0; i < l.size(); ++i) m = std::max ({ m, std::abs (l[i]), std::abs (r[i]) });
        return m;
    }
    bool finite() const
    {
        for (size_t i = 0; i < l.size(); ++i)
            if (! std::isfinite (l[i]) || ! std::isfinite (r[i])) return false;
        return true;
    }
    double rms (size_t from, size_t to) const
    {
        double s = 0.0;
        to = std::min (to, l.size());
        for (size_t i = from; i < to; ++i) s += 0.5 * ((double) l[i] * l[i] + (double) r[i] * r[i]);
        return to > from ? std::sqrt (s / (double) (to - from)) : 0.0;
    }
};

// Renders `seconds` with events given in absolute samples, using the given host block size.
Render render (dsp::Engine& e, double seconds, std::vector<MidiEvent> events, int block, double sr = 48000.0)
{
    const int total = (int) (seconds * sr);
    Render out;
    out.l.resize ((size_t) total);
    out.r.resize ((size_t) total);
    std::vector<MidiEvent> chunk;
    size_t next = 0;
    for (int start = 0; start < total; start += block)
    {
        const int len = std::min (block, total - start);
        chunk.clear();
        while (next < events.size() && events[next].sampleOffset < start + len)
        {
            auto ev = events[next++];
            ev.sampleOffset -= start;
            chunk.push_back (ev);
        }
        e.process (out.l.data() + start, out.r.data() + start, len, chunk);
    }
    return out;
}

MidiEvent on (int at, int note, float vel = 0.8f) { return { at, EType::noteOn, note, vel }; }
MidiEvent off (int at, int note) { return { at, EType::noteOff, note, 0.0f }; }

// Goertzel magnitude at frequency f (normalised to amplitude).
double toneLevel (const std::vector<float>& x, size_t from, size_t to, double f, double sr)
{
    const double w = 2.0 * juce::MathConstants<double>::pi * f / sr, c = 2.0 * std::cos (w);
    double s1 = 0.0, s2 = 0.0;
    for (size_t i = from; i < to; ++i)
    {
        const double s0 = (double) x[i] + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    const double power = s1 * s1 + s2 * s2 - c * s1 * s2;
    return 2.0 * std::sqrt (std::max (0.0, power)) / (double) (to - from);
}

class EngineTests final : public juce::UnitTest
{
public:
    EngineTests() : juce::UnitTest ("Engine", "dsp") {}

    void runTest() override
    {
        constexpr double sr = 48000.0;

        beginTest ("Init patch: note sounds, releases to silence, voices freed");
        {
            dsp::Engine e;
            e.prepare (sr, 512);
            e.setParams (defaultParams());
            auto r = render (e, 2.0, { on (0, 60), off ((int) (0.5 * sr), 60) }, 256);
            expect (r.finite());
            expect (r.rms (2400, 24000) > 0.02, "note should sound: rms " + juce::String (r.rms (2400, 24000)));
            expect (r.peak() < 2.0f, "peak " + juce::String (r.peak()));
            expect (r.rms ((size_t) (1.9 * sr), (size_t) (2.0 * sr)) < 1.0e-4, "should be silent after release");
            expectEquals (e.activeVoiceCount(), 0);
        }

        beginTest ("VA sine frequency (A4 = 440 Hz at 44.1 / 48 / 96 kHz)");
        for (double rate : { 44100.0, 48000.0, 96000.0 })
        {
            auto p = defaultParams();
            p.layers[0].va.wave[0] = dsp::VaWave::sine;
            p.layers[0].va.drift = 0.0f;
            dsp::Engine e;
            e.prepare (rate, 512);
            e.setParams (p);
            e.buildFx (p);
            auto r = render (e, 1.0, { on (0, 69) }, 512, rate);
            const size_t a = (size_t) (0.2 * rate), b = (size_t) (1.0 * rate);
            const double at440 = toneLevel (r.l, a, b, 440.0, rate);
            const double at445 = toneLevel (r.l, a, b, 452.0, rate);
            expect (at440 > 0.1 && at445 < at440 * 0.1, "rate " + juce::String (rate) + ": 440 Hz level " + juce::String (at440));
        }

        beginTest ("FM: index 0 = pure sine, index > 0 adds harmonics (PM, 2>1, ratio 1)");
        {
            auto p = defaultParams();
            p.layers[0].enabled = false;
            p.layers[1].enabled = true;
            p.layers[1].engine = dsp::EngineType::fm;
            auto measure = [&] (float index) {
                p.layers[1].fm.ops[1].index = index;
                dsp::Engine e;
                e.prepare (sr, 512);
                e.setParams (p);
                e.buildFx (p);
                auto r = render (e, 0.6, { on (0, 69) }, 512);
                const size_t a = 9600, b = 28800;
                return std::pair { toneLevel (r.l, a, b, 440.0, sr), toneLevel (r.l, a, b, 880.0, sr) };
            };
            const auto [f0, h0] = measure (0.0f);
            const auto [f1, h1] = measure (2.0f);
            expect (f0 > 0.1 && h0 < 1.0e-3, "index 0: fundamental " + juce::String (f0) + ", 2nd " + juce::String (h0));
            expect (h1 > 0.02, "index 2: 2nd harmonic " + juce::String (h1));
        }

        beginTest ("block-size invariance (same output for host blocks 1, 64, 437, 512)");
        {
            auto p = defaultParams();
            p.layers[0].va.unison = 4;
            p.layers[1].enabled = true;
            p.layers[1].fm.ops[1].index = 1.5f;
            p.layers[0].envOct = 2.0f;
            p.layers[0].cutoffHz = 800.0f;
            protoLikeFx (p, 0.5f, 0.3f, 1.0f);
            const std::vector<MidiEvent> ev { on (100, 60), on (777, 64), on (1500, 67), off (30000, 60), off (30001, 64), off (40000, 67) };
            std::vector<Render> results;
            for (int block : { 1, 64, 437, 512 })
            {
                dsp::Engine e;
                e.prepare (sr, 512);
                e.setParams (p);
                e.buildFx (p);
                results.push_back (render (e, 1.2, ev, block));
            }
            for (size_t k = 1; k < results.size(); ++k)
            {
                float maxDiff = 0.0f;
                for (size_t i = 0; i < results[0].l.size(); ++i)
                    maxDiff = std::max ({ maxDiff, std::abs (results[0].l[i] - results[k].l[i]), std::abs (results[0].r[i] - results[k].r[i]) });
                expect (maxDiff < 1.0e-5f, "block variant " + juce::String ((int) k) + " differs by " + juce::String (maxDiff));
            }
        }

        beginTest ("sustain pedal holds notes; release on pedal up");
        {
            dsp::Engine e;
            e.prepare (sr, 512);
            auto p = defaultParams();
            p.layers[0].amp.release = 0.05f;
            e.setParams (p);
            e.buildFx (p);
            auto r = render (e, 2.0, { { 0, EType::sustain, 0, 1.0f }, on (10, 60), off (4800, 60), { 48000, EType::sustain, 0, 0.0f } }, 256);
            expect (r.rms (40000, 47000) > 0.02, "held by pedal");
            expect (r.rms (60000, 96000) < 1.0e-4, "released after pedal up");
        }

        beginTest ("same-note retrigger and voice steal stay within polyphony, finite");
        {
            dsp::Engine e;
            e.prepare (sr, 512);
            auto p = defaultParams();
            p.polyphony = 16;
            p.layers[0].amp.release = 5.0f;
            p.layers[0].va.wave[0] = dsp::VaWave::sine; // smooth wave: any jump is a click
            p.layers[0].levelDb = -18.0f;
            e.setParams (p);
            e.buildFx (p);
            std::vector<MidiEvent> ev;
            for (int i = 0; i < 10; ++i) ev.push_back (on (i * 100, 60)); // same note x10
            for (int i = 0; i < 40; ++i) ev.push_back (on (2000 + i * 50, 40 + i));
            auto r = render (e, 1.0, ev, 128);
            expect (r.finite());
            expect (e.activeVoiceCount() <= 16, "active voices " + juce::String (e.activeVoiceCount()));
            // no discontinuity spikes from stealing: sample-to-sample jumps stay bounded
            float maxJump = 0.0f;
            for (size_t i = 1; i < r.l.size(); ++i) maxJump = std::max (maxJump, std::abs (r.l[i] - r.l[i - 1]));
            expect (maxJump < 0.05f, "max jump " + juce::String (maxJump));
        }

        beginTest ("extreme settings stay finite and bounded");
        {
            auto p = defaultParams();
            for (auto& l : p.layers)
            {
                l.enabled = true;
                l.levelDb = 6.0f;
                l.resonance = 1.0f;
                l.drive = 1.0f;
                l.cutoffHz = 20000.0f;
                l.keytrack = 1.0f;
                l.envOct = 5.0f;
                l.va.unison = 8;
                l.fm.unison = 8;
                l.fm.feedback = 1.0f;
                l.fm.algorithm = dsp::FmAlgorithm::stack4;
                for (auto& op : l.fm.ops) { op.index = 8.0f; op.ratio = 16.0f; }
            }
            p.layers[1].engine = dsp::EngineType::fm;
            protoLikeFx (p, 1.0f, 1.0f, 2.0f);
            for (int filterType = 0; filterType < 7; ++filterType)
            {
                for (auto& l : p.layers) l.filterType = filterType;
                dsp::Engine e;
                e.prepare (sr, 512);
                e.setParams (p);
                e.buildFx (p);
                std::vector<MidiEvent> ev;
                for (int n = 24; n <= 108; n += 7) ev.push_back (on (n, n, 1.0f));
                auto r = render (e, 0.5, ev, 512);
                expect (r.finite(), "filter type " + juce::String (filterType));
                expect (r.peak() < 64.0f, "filter type " + juce::String (filterType) + " peak " + juce::String (r.peak()));
            }
        }

        auto soloEngine = [] (dsp::EngineType type) {
            auto p = defaultParams();
            for (auto& l : p.layers) l.enabled = false;
            p.layers[2].enabled = true; // slot C
            p.layers[2].engine = type;
            return p;
        };

        beginTest ("Wavetable: frame 0 of Soft Morph is a sine at the note pitch; no aliasing at high notes");
        {
            auto p = soloEngine (dsp::EngineType::wavetable);
            dsp::Engine e;
            e.prepare (sr, 512);
            e.setParams (p);
            e.buildFx (p);
            auto r = render (e, 0.6, { on (0, 69) }, 512);
            const double f = toneLevel (r.l, 9600, 28800, 440.0, sr), h2 = toneLevel (r.l, 9600, 28800, 880.0, sr);
            expect (f > 0.05 && h2 < f * 0.01, "fundamental " + juce::String (f) + ", 2nd " + juce::String (h2));

            // bright frame, note 100 (2637 Hz): harmonic 10 (26.4 kHz) would fold to 21.6 kHz if not band-limited
            p.layers[2].wt.position = 1.0f;
            dsp::Engine e2;
            e2.prepare (sr, 512);
            e2.setParams (p);
            auto r2 = render (e2, 0.6, { on (0, 100) }, 512);
            const double fund = toneLevel (r2.l, 9600, 28800, 2637.02, sr);
            const double alias = toneLevel (r2.l, 9600, 28800, 48000.0 - 10.0 * 2637.02, sr);
            expect (alias < fund * 1.0e-3, "alias " + juce::String (alias) + " vs fundamental " + juce::String (fund));
        }

        beginTest ("Noise: sounds, decorrelation 0 = identical channels, 100 = low correlation");
        {
            for (float decor : { 0.0f, 1.0f })
            {
                auto p = soloEngine (dsp::EngineType::noise);
                p.layers[2].noise.decorrelation = decor;
                p.layers[2].noise.type = 0;
                dsp::Engine e;
                e.prepare (sr, 512);
                e.setParams (p);
                e.buildFx (p);
                auto r = render (e, 0.5, { on (0, 60) }, 512);
                expect (r.finite() && r.rms (4800, 24000) > 0.005, "noise level " + juce::String (r.rms (4800, 24000)));
                double sll = 0, srr = 0, slr = 0;
                for (size_t i = 4800; i < 24000; ++i) { sll += r.l[i] * r.l[i]; srr += r.r[i] * r.r[i]; slr += r.l[i] * r.r[i]; }
                const double corr = slr / std::sqrt (sll * srr);
                if (decor == 0.0f) expect (corr > 0.999, "corr " + juce::String (corr));
                else expect (corr < 0.3, "corr " + juce::String (corr));
            }
        }

        beginTest ("Additive: fundamental at pitch; nothing above Nyquist at very high notes");
        {
            auto p = soloEngine (dsp::EngineType::additive);
            p.layers[2].add.tiltDbPerOct = 0.0f;
            dsp::Engine e;
            e.prepare (sr, 512);
            e.setParams (p);
            e.buildFx (p);
            auto r = render (e, 0.6, { on (0, 69) }, 512);
            expect (toneLevel (r.l, 9600, 28800, 440.0, sr) > 0.01);
            dsp::Engine e2;
            e2.prepare (sr, 512);
            e2.setParams (p);
            auto r2 = render (e2, 0.6, { on (0, 108) }, 512); // C8 = 4186 Hz: partial 6 = 25.1 kHz must be dropped
            const double alias = toneLevel (r2.l, 9600, 28800, 48000.0 - 6.0 * 4186.01, sr);
            const double fund = toneLevel (r2.l, 9600, 28800, 4186.01, sr);
            expect (r2.finite() && alias < fund * 1.0e-3, "alias " + juce::String (alias));
        }

        beginTest ("attack curve: +100 % rises faster, -100 % slower than linear (same end time)");
        {
            auto levelAtHalf = [&] (float curve) {
                auto p = defaultParams();
                p.layers[0].va.wave[0] = dsp::VaWave::sine;
                p.layers[0].amp.attack = 1.0f;
                p.layers[0].amp.attackCurve = curve;
                dsp::Engine e;
                e.prepare (sr, 512);
                e.setParams (p);
                e.buildFx (p);
                auto r = render (e, 0.55, { on (0, 69) }, 512);
                return r.rms (22800, 25200);
            };
            const double lin = levelAtHalf (0.0f), fast = levelAtHalf (1.0f), slow = levelAtHalf (-1.0f);
            expect (fast > lin * 1.3 && slow < lin * 0.7, "fast " + juce::String (fast) + " lin " + juce::String (lin) + " slow " + juce::String (slow));
        }

        beginTest ("all four slots, all engines together: finite and block-size invariant");
        {
            auto p = defaultParams();
            const dsp::EngineType types[] = { dsp::EngineType::va, dsp::EngineType::fm, dsp::EngineType::wavetable, dsp::EngineType::noise };
            for (int l = 0; l < 4; ++l) { p.layers[(size_t) l].enabled = true; p.layers[(size_t) l].engine = types[l]; p.layers[(size_t) l].levelDb = -6.0f; }
            p.layers[3].engine = dsp::EngineType::additive;
            p.layers[2].wt.position = 0.5f;
            p.layers[2].wt.warp = 1;
            p.layers[2].wt.warpAmount = 0.7f;
            p.layers[1].arp.enabled = true;   // arpeggiated FM layer
            p.layers[1].arp.mode = 2;
            p.layers[1].arp.swing = 0.3f;
            p.layers[0].gate.enabled = true;  // gated VA layer
            p.layers[0].gate.pattern = 0x9249;
            const std::vector<MidiEvent> ev { on (10, 48), on (500, 55), on (900, 64), off (20000, 48), off (20000, 55), off (30000, 64) };
            std::vector<Render> results;
            for (int block : { 64, 333 })
            {
                dsp::Engine e;
                e.prepare (sr, 512);
                e.setParams (p);
                e.buildFx (p);
                results.push_back (render (e, 0.8, ev, block));
            }
            expect (results[0].finite());
            float maxDiff = 0.0f;
            for (size_t i = 0; i < results[0].l.size(); ++i) maxDiff = std::max (maxDiff, std::abs (results[0].l[i] - results[1].l[i]));
            expect (maxDiff < 1.0e-5f, "differs by " + juce::String (maxDiff));
        }

        beginTest ("arpeggiator on one layer: the other layer sustains, the arp layer steps through the chord");
        {
            auto p = defaultParams();
            p.layers[0].va.wave[0] = dsp::VaWave::sine;           // A: sustained pad
            p.layers[0].levelDb = -60.0f;                         // (silenced here so the arp can be analysed)
            p.layers[1].enabled = true;                           // B: FM sine, arpeggiated
            p.layers[1].engine = dsp::EngineType::fm;
            p.layers[1].arp.enabled = true;
            p.layers[1].arp.mode = 0;                             // Up
            p.layers[1].arp.rate = 3;                             // 1/16 at 120 BPM = 125 ms
            p.layers[1].arp.gate = 0.5f;
            p.layers[1].amp.attack = 0.002f;
            p.layers[1].amp.release = 0.01f;
            dsp::Engine e;
            e.prepare (sr, 512);
            e.setParams (p);
            e.buildFx (p);
            auto r = render (e, 1.0, { on (0, 60), on (0, 64), on (0, 67) }, 256);
            expect (r.finite());
            const double freqs[] = { 261.626, 329.628, 391.995 };
            int correct = 0;
            for (int step = 0; step < 6; ++step)
            {
                const size_t a = (size_t) (step * 6000 + 600), b = (size_t) (step * 6000 + 2800); // inside the 50 % gate
                double best = 0.0; int bestIdx = -1;
                for (int k = 0; k < 3; ++k)
                {
                    const double lvl = toneLevel (r.l, a, b, freqs[k], sr);
                    if (lvl > best) { best = lvl; bestIdx = k; }
                }
                if (bestIdx == step % 3) ++correct;
                // second half of the step is the gap (gate 50 %)
                expect (r.rms ((size_t) (step * 6000 + 3600), (size_t) (step * 6000 + 5800)) < r.rms (a, b) * 0.3, "gap after step " + juce::String (step));
            }
            expectEquals (correct, 6, "Up order C-E-G-C-E-G");

            // the non-arpeggiated layer keeps sounding continuously
            p.layers[0].levelDb = 0.0f;
            p.layers[1].levelDb = -60.0f;
            dsp::Engine e2;
            e2.prepare (sr, 512);
            e2.setParams (p);
            auto r2 = render (e2, 1.0, { on (0, 60), on (0, 64), on (0, 67) }, 256);
            double lo = 1.0e9;
            for (int step = 1; step < 7; ++step) lo = std::min (lo, r2.rms ((size_t) (step * 6000 + 3600), (size_t) (step * 6000 + 5800)));
            expect (lo > 0.02, "layer A must sustain between arp steps: " + juce::String (lo));
        }

        beginTest ("arpeggiator: a rate change with a key held goes on with the next step of the new grid, without an extra note (M9-Bugfix-1)");
        {
            // One key, a short percussive sound, gate 50 %: every step is a separate burst, so the steps can be
            // counted in the audio (a release tail is not a step). The rate changes in the gap between two steps,
            // in the middle of a step of the new grid.
            auto p = defaultParams();
            p.layers[0].levelDb = -60.0f;
            p.layers[1].enabled = true;
            p.layers[1].engine = dsp::EngineType::fm;
            p.layers[1].arp.enabled = true;
            p.layers[1].arp.mode = 0;
            p.layers[1].arp.gate = 0.5f;
            p.layers[1].amp.attack = 0.002f;
            p.layers[1].amp.release = 0.01f;

            const auto onsets = [] (const std::vector<float>& x)
            {
                const size_t win = 96; // 2 ms
                std::vector<double> env;
                double top = 0.0;
                for (size_t i = 0; i + win <= x.size(); i += win)
                {
                    double sum = 0.0;
                    for (size_t k = i; k < i + win; ++k) sum += (double) x[k] * x[k];
                    env.push_back (std::sqrt (sum / (double) win));
                    top = std::max (top, env.back());
                }
                std::vector<int> result;
                bool high = false;
                for (size_t i = 0; i < env.size(); ++i)
                {
                    if (! high && env[i] > 0.3 * top) { high = true; result.push_back ((int) (i * win)); }
                    else if (high && env[i] < 0.1 * top) high = false;
                }
                return result;
            };

            const int stepOf[] = { 24000, 12000, 8000, 6000, 4000, 3000 }; // samples at 120 BPM, 48 kHz
            int cases = 0, extraNote = 0, offGrid = 0, tooFew = 0, hung = 0;
            for (const bool playing : { false, true })
                for (const int block : { 64, 256 })
                    for (const int from : { 0, 1, 3, 5 })
                        for (const int to : { 0, 1, 3, 5 })
                        {
                            if (from == to) continue;
                            const int oldStep = stepOf[from], step = stepOf[to];
                            const int steps = from == 5 ? 10 : (from == 3 ? 8 : (from == 1 ? 4 : 2));
                            const int changeTime = (int) ((steps + (from == 5 ? 0.8 : 0.7)) * oldStep) / block * block;
                            const int releaseTime = changeTime + 8 * step, total = releaseTime + 48000;

                            dsp::Engine e;
                            e.prepare (sr, 512);
                            p.layers[1].arp.rate = from;
                            e.setParams (p);
                            e.buildFx (p);
                            std::vector<float> l ((size_t) total), r ((size_t) total);
                            for (int start = 0; start < total; start += block)
                            {
                                const int len = std::min (block, total - start);
                                if (start == changeTime) { p.layers[1].arp.rate = to; e.setParams (p); }
                                e.setTransport (120.0, (double) start / 24000.0, playing);
                                std::vector<MidiEvent> ev;
                                if (start == 0) ev.push_back (on (0, 60));
                                if (start <= releaseTime && releaseTime < start + len) ev.push_back (off (releaseTime - start, 60));
                                e.process (l.data() + start, r.data() + start, len, ev);
                            }
                            ++cases;

                            std::vector<int> after;
                            for (const int t : onsets (l))
                                if (t >= changeTime - 96) after.push_back (t);
                            bool grid = true;
                            for (const int t : after)
                            {
                                const int phase = t % step;
                                grid = grid && (phase < 400 || phase > step - 200); // the burst is found up to a few ms late
                            }
                            // the first new note is the next step of the new grid, not a note at the change
                            extraNote += (! after.empty() && after[0] < changeTime + (step - changeTime % step) - 200) ? 1 : 0;
                            offGrid += grid ? 0 : 1;
                            tooFew += (int) after.size() >= 7 && (int) after.size() <= 8 ? 0 : 1; // new notes go on, one per step
                            hung += e.activeVoiceCount() == 0 ? 0 : 1;
                        }

            expectEquals (cases, 2 * 2 * 4 * 3);
            expectEquals (extraNote, 0, "an extra note at the moment of the change");
            expectEquals (offGrid, 0, "a note off the grid of the new rate");
            expectEquals (tooFew, 0, "the steps of the new rate do not go on, one note per step");
            expectEquals (hung, 0, "a voice is left after the key is up");
        }

        beginTest ("arpeggiator: a rate change around a step boundary, and with a chord, quick changes, the pedal and released keys (M9-Bugfix-2)");
        {
            auto p = defaultParams();
            p.layers[0].levelDb = -60.0f;
            p.layers[1].enabled = true;
            p.layers[1].engine = dsp::EngineType::fm;
            p.layers[1].arp.enabled = true;
            p.layers[1].arp.mode = 0;
            p.layers[1].arp.gate = 0.5f;
            p.layers[1].amp.attack = 0.002f;
            p.layers[1].amp.release = 0.01f;

            const auto onsets = [] (const std::vector<float>& x)
            {
                const size_t win = 96; // 2 ms
                std::vector<double> env;
                double top = 0.0;
                for (size_t i = 0; i + win <= x.size(); i += win)
                {
                    double sum = 0.0;
                    for (size_t k = i; k < i + win; ++k) sum += (double) x[k] * x[k];
                    env.push_back (std::sqrt (sum / (double) win));
                    top = std::max (top, env.back());
                }
                std::vector<int> result;
                bool high = false;
                for (size_t i = 0; i < env.size(); ++i)
                {
                    if (! high && env[i] > 0.3 * top) { high = true; result.push_back ((int) (i * win)); }
                    else if (high && env[i] < 0.1 * top) high = false;
                }
                return result;
            };
            // which of the keys a burst plays (the strongest fundamental)
            const auto keyOf = [] (const std::vector<float>& x, int at, std::initializer_list<int> keys)
            {
                int best = -1;
                double top = 0.0;
                for (const int key : keys)
                {
                    const double level = toneLevel (x, (size_t) at + 96, (size_t) at + 1056, 440.0 * std::pow (2.0, (key - 69) / 12.0), sr);
                    if (level > top) { top = level; best = key; }
                }
                return best;
            };
            const int stepOf[] = { 24000, 12000, 8000, 6000, 4000, 3000 }; // samples at 120 BPM, 48 kHz

            // 1. Three keys; the rate changes a few control ticks before, at and after sample 96000 (4 beats: the head of a
            //    step of the old and of the new grid). From there: one note per step of the new grid, and the Up order of
            //    the three keys goes on (a note played twice at the boundary would skip a key). Gate 20 %: the note of
            //    the slowest rate ends before the next step of the fastest, so every note is a burst of its own.
            int cases = 0, wrongCount = 0, offGrid = 0, orderBroken = 0, hung = 0;
            p.layers[1].arp.gate = 0.2f;
            for (const bool playing : { false, true })
                for (const int from : { 0, 1, 3 })
                    for (const int to : { 0, 1, 3 })
                    {
                        if (from == to) continue;
                        for (const int delta : { -64, -16, 0, 16, 32, 64 })
                        {
                            const int block = 16, step = stepOf[to];
                            const int changeTime = 96000 + delta, releaseTime = 96000 + 6 * step - 480, total = releaseTime + 48000;
                            dsp::Engine e;
                            e.prepare (sr, 512);
                            p.layers[1].arp.rate = from;
                            e.setParams (p);
                            e.buildFx (p);
                            std::vector<float> l ((size_t) total), r ((size_t) total);
                            for (int start = 0; start < total; start += block)
                            {
                                const int len = std::min (block, total - start);
                                if (start == changeTime) { p.layers[1].arp.rate = to; e.setParams (p); }
                                e.setTransport (120.0, (double) start / 24000.0, playing);
                                std::vector<MidiEvent> ev;
                                if (start == 0) { ev.push_back (on (0, 60)); ev.push_back (on (0, 64)); ev.push_back (on (0, 67)); }
                                if (start <= releaseTime && releaseTime < start + len)
                                    for (const int key : { 60, 64, 67 }) ev.push_back (off (releaseTime - start, key));
                                e.process (l.data() + start, r.data() + start, len, ev);
                            }
                            ++cases;

                            const auto all = onsets (l);
                            int after = 0;
                            bool grid = true, order = true;
                            int previous = -1;
                            for (const int t : all)
                            {
                                const int key = keyOf (l, t, { 60, 64, 67 });
                                if (previous >= 0) order = order && key == (previous == 60 ? 64 : (previous == 64 ? 67 : 60));
                                previous = key;
                                if (t < 96000 - 96) continue;
                                ++after;
                                const int phase = (t - 96000) % step;
                                grid = grid && (phase < 400 || phase > step - 200);
                            }
                            wrongCount += after == 6 ? 0 : 1;
                            offGrid += grid ? 0 : 1;
                            orderBroken += order ? 0 : 1;
                            hung += e.activeVoiceCount() == 0 ? 0 : 1;
                        }
                    }
            p.layers[1].arp.gate = 0.5f;
            expectEquals (cases, 2 * 6 * 6);
            expectEquals (wrongCount, 0, "not one note per step from the boundary on");
            expectEquals (offGrid, 0, "a note off the grid of the new rate");
            expectEquals (orderBroken, 0, "the Up order of the keys does not go on (a note played twice, or one missing)");
            expectEquals (hung, 0, "a voice is left after the keys are up");

            // 2. Four keys; three rate changes within 70 ms; two keys released; the pedal goes down and the last keys
            //    are released (the pedal keeps the arpeggio); the pedal goes up (it stops).
            for (const bool playing : { false, true })
                for (const int block : { 64, 256 })
                {
                    const int total = 348000;
                    const auto at = [block] (int t) { return (t + block - 1) / block * block; };
                    dsp::Engine e;
                    e.prepare (sr, 512);
                    p.layers[1].arp.rate = 3;
                    e.setParams (p);
                    e.buildFx (p);
                    std::vector<float> l ((size_t) total), r ((size_t) total);
                    for (int start = 0; start < total; start += block)
                    {
                        const int len = std::min (block, total - start);
                        const auto rate = [&] (int t, int value) { if (start == at (t)) { p.layers[1].arp.rate = value; e.setParams (p); } };
                        rate (30000, 1);
                        rate (60000, 5);
                        rate (61600, 3);
                        rate (63200, 0);
                        e.setTransport (120.0, (double) start / 24000.0, playing);
                        std::vector<MidiEvent> ev;
                        if (start == 0) for (const int key : { 60, 64, 67, 72 }) ev.push_back (on (0, key));
                        if (start == at (150000)) { ev.push_back (off (0, 67)); ev.push_back (off (0, 72)); }
                        if (start == at (200000)) ev.push_back ({ 0, EType::sustain, 0, 1.0f });
                        if (start == at (210000)) { ev.push_back (off (0, 60)); ev.push_back (off (0, 64)); }
                        if (start == at (300000)) ev.push_back ({ 0, EType::sustain, 0, 0.0f });
                        e.process (l.data() + start, r.data() + start, len, ev);
                    }

                    int during = 0, quarters = 0, pedalled = 0, late = 0;
                    bool grid = true, keys = true;
                    for (const int t : onsets (l))
                    {
                        during += t >= 60000 + 400 && t < 72000 - 200 ? 1 : 0;        // no note at any of the three changes
                        if (t >= 72000 - 96 && t < 300000 - 200)
                        {
                            ++quarters;
                            const int phase = t % 24000;
                            grid = grid && (phase < 400 || phase > 24000 - 200);
                        }
                        if (t >= 168000 - 96 && t < 300000 - 200) keys = keys && keyOf (l, t, { 60, 64, 67, 72 }) <= 64;
                        pedalled += t >= 216000 - 96 && t < 300000 - 200 ? 1 : 0;
                        late += t >= 300000 + 400 ? 1 : 0;
                    }
                    const juce::String where = juce::String (playing ? " (host playing" : " (internal clock") + ", block " + juce::String (block) + ")";
                    expectEquals (during, 0, "a note at one of the quick changes" + where);
                    expectEquals (quarters, 10, "quarter notes after the last change, one per step" + where);
                    expect (grid, "a note off the quarter-note grid" + where);
                    expect (keys, "a released key is still played" + where);
                    expectEquals (pedalled, 4, "the pedal keeps the arpeggio after all keys are up" + where);
                    expectEquals (late, 0, "a note after the pedal is up" + where);
                    expectEquals (e.activeVoiceCount(), 0, "a voice is left" + where);
                }
        }

        beginTest ("arpeggiator Chord mode retriggers all held notes on each step; release of keys stops it");
        {
            auto p = defaultParams();
            p.layers[0].va.wave[0] = dsp::VaWave::sine;
            p.layers[0].arp.enabled = true;
            p.layers[0].arp.mode = 5;
            p.layers[0].arp.rate = 1;   // 1/8 = 250 ms
            p.layers[0].arp.gate = 0.3f;
            p.layers[0].amp.attack = 0.002f;
            p.layers[0].amp.release = 0.01f;
            dsp::Engine e;
            e.prepare (sr, 512);
            e.setParams (p);
            e.buildFx (p);
            auto r = render (e, 1.5, { on (0, 60), on (0, 67), off (48000, 60), off (48000, 67) }, 256);
            const double f0 = toneLevel (r.l, 12000 + 500, 12000 + 3000, 261.626, sr), f1 = toneLevel (r.l, 12000 + 500, 12000 + 3000, 391.995, sr);
            expect (f0 > 0.01 && f1 > 0.01, "both chord notes on step 2");
            expect (r.rms (60000, 72000) < 1.0e-4, "silent after the keys are released");
        }

        beginTest ("rhythm gate: alternating 1/16 pattern chops the layer level");
        {
            auto p = defaultParams();
            p.layers[0].va.wave[0] = dsp::VaWave::sine;
            p.layers[0].gate.enabled = true;
            p.layers[0].gate.pattern = 0x5555; // steps 0, 2, 4 ... open
            p.layers[0].gate.rate = 1;         // 1/16 = 125 ms at 120 BPM
            p.layers[0].gate.depth = 1.0f;
            p.layers[0].gate.smooth = 0.05f;
            dsp::Engine e;
            e.prepare (sr, 512);
            e.setParams (p);
            e.buildFx (p);
            auto r = render (e, 1.2, { on (0, 69) }, 256);
            for (int step = 2; step < 8; ++step)
            {
                const double level = r.rms ((size_t) (step * 6000 + 1500), (size_t) (step * 6000 + 4500));
                if (step % 2 == 0) expect (level > 0.02, "open step " + juce::String (step));
                else expect (level < 0.002, "closed step " + juce::String (step) + ": " + juce::String (level));
            }
        }

        beginTest ("all sound off silences within 10 ms; idle engine outputs exact zeros");
        {
            dsp::Engine e;
            e.prepare (sr, 512);
            auto p = defaultParams();
            p.layers[0].amp.release = 10.0f;
            e.setParams (p);
            e.buildFx (p);
            auto r = render (e, 0.5, { on (0, 60), on (0, 64), { 9600, EType::allSoundOff, 0, 0.0f } }, 256);
            // 5 ms fade; the layer DC blocker (5 Hz) lets a tiny residue decay over a few tens of ms
            expect (r.rms (9600 + 480, 24000) < 1.0e-3, "after all sound off: " + juce::String (r.rms (9600 + 480, 24000)));
            expect (r.rms (9600 + 9600, 24000) < 1.0e-5, "50 ms later: " + juce::String (r.rms (9600 + 9600, 24000)));
            dsp::Engine idle;
            idle.prepare (sr, 512);
            idle.setParams (defaultParams());
            auto z = render (idle, 0.2, {}, 512);
            expect (z.peak() == 0.0f);
        }

        beginTest ("a note no layer plays takes no voice (it does not steal the sounding one)");
        {
            dsp::Engine e;
            e.prepare (sr, 512);
            auto p = defaultParams();
            p.polyphony = 1;
            for (auto& l : p.layers) { l.keyLow = 36; l.keyHigh = 84; }
            e.setParams (p);
            e.buildFx (p);
            // C4 held; at 0.25 s a key above every layer's range
            auto r = render (e, 0.5, { on (0, 60), on (12000, 100) }, 256);
            expectEquals (e.activeVoiceCount(), 1);
            const double before = r.rms (7200, 12000), after = r.rms (14400, 24000);
            expect (before > 1.0e-3 && after > 0.7 * before, "the held note goes on: " + juce::String (before) + " -> " + juce::String (after));
        }

        beginTest ("noise colours keep their audible level at 176.4 / 192 kHz (white, pink, brown)");
        {
            // level below 5 kHz (one-pole low-pass): the same sound at every rate, within 1.5 dB
            auto level = [] (double rate, int type) {
                dsp::Engine e;
                e.prepare (rate, 512);
                auto p = defaultParams();
                for (auto& l : p.layers) l.enabled = false;
                p.layers[0].enabled = true;
                p.layers[0].engine = dsp::EngineType::noise;
                p.layers[0].noise.type = type;
                p.layers[0].noise.variation = 0.0f;
                p.layers[0].cutoffHz = 20000.0f;
                e.setParams (p);
                e.buildFx (p);
                auto r = render (e, 1.5, { on (0, 60) }, 512, rate);
                const double k = 1.0 - std::exp (-2.0 * juce::MathConstants<double>::pi * 5000.0 / rate);
                double z = 0.0, sum = 0.0;
                const size_t from = (size_t) (0.5 * rate);
                for (size_t i = 0; i < r.l.size(); ++i)
                {
                    z += k * ((double) r.l[i] - z);
                    if (i >= from) sum += z * z;
                }
                return 10.0 * std::log10 (sum / (double) (r.l.size() - from) + 1.0e-20);
            };
            for (int type = 0; type < 3; ++type)
            {
                const double ref = level (48000.0, type);
                for (double rate : { 44100.0, 96000.0, 192000.0 })
                    expectWithinAbsoluteError (level (rate, type), ref, 1.5, "type " + juce::String (type) + " at " + juce::String (rate));
            }
        }

        beginTest ("a tempo change while stopped does not move the free-running pattern position");
        {
            // rhythm gate, 1/16: the same audio whether the tempo is 120 throughout, or was 60 until the
            // first key (the pattern clock starts at the key; before the fix the position was recomputed
            // from the samples since the anchor at the new tempo, so a later change jumped it)
            auto run = [] (bool change) {
                dsp::Engine e;
                e.prepare (sr, 512);
                auto p = defaultParams();
                p.layers[0].gate.enabled = true;
                p.layers[0].gate.rate = 1;
                p.layers[0].gate.depth = 1.0f;
                e.setParams (p);
                e.buildFx (p);
                e.setTransport (120.0, 0.0, false);
                auto a = render (e, 0.5, { on (0, 60) }, 256);
                if (change) e.setTransport (60.0, 0.0, false);   // half speed from here
                auto b = render (e, 0.5, {}, 256);
                return std::pair { a, b };
            };
            const auto same = run (false), changed = run (true);
            // the first half is identical; after the change the gate goes on from the same step (no jump):
            // the very first samples after it match the unchanged run closely
            double diff = 0.0, ref = 0.0;
            for (size_t i = 0; i < 480; ++i)
            {
                diff += std::abs ((double) same.second.l[i] - (double) changed.second.l[i]);
                ref += std::abs ((double) same.second.l[i]);
            }
            expect (changed.second.finite());
            expect (diff <= 0.25 * ref + 1.0e-4, "the first 10 ms after the tempo change: difference " + juce::String (diff) + " of " + juce::String (ref));
        }
    }
};

static EngineTests engineTests;
} // namespace
