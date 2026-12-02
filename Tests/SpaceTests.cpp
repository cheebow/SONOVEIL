// Space Designer tests (SPEC §7, §15 Phase 3 "unity時の周波数特性、mono、幅/奥行き、相関計測", §16 M/S,
// crossover): flat band split, neutral transparency, mono-sum invariance, width cap, loudness of
// Depth / Elevation, block-size invariance, correlation meter, extremes.
#include "Core/ParameterRegistry.h"
#include "DSP/Engine.h"
#include "DSP/Space/SpaceDesigner.h"
#include "DSP/Space/StereoMeter.h"

#include <juce_core/juce_core.h>

#include <cmath>
#include <complex>
#include <random>

namespace
{
using namespace sonoveil;
using namespace sonoveil::dsp;

// Magnitude response (dB) of an impulse response at log-spaced frequencies; returns the max |dB|.
double maxDeviationDb (const std::vector<double>& ir, double sr)
{
    double worst = 0.0;
    for (int k = 0; k < 120; ++k)
    {
        const double f = 20.0 * std::pow (0.45 * sr / 20.0, k / 119.0);
        std::complex<double> acc = 0.0;
        const double w = -2.0 * space::pi * f / sr;
        for (size_t n = 0; n < ir.size(); ++n) acc += ir[n] * std::polar (1.0, w * (double) n);
        worst = std::max (worst, std::abs (20.0 * std::log10 (std::abs (acc))));
    }
    return worst;
}

std::vector<float> noise (int n, std::uint32_t seed)
{
    std::mt19937 rng (seed);
    std::uniform_real_distribution<float> u (-0.5f, 0.5f);
    std::vector<float> v ((size_t) n);
    for (auto& x : v) x = u (rng);
    return v;
}

// Paul Kellet pink noise (pad-like spectrum for loudness checks)
std::vector<float> pink (int n, std::uint32_t seed)
{
    auto w = noise (n, seed);
    float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    for (auto& x : w)
    {
        const float white = x;
        b0 = 0.99886f * b0 + white * 0.0555179f; b1 = 0.99332f * b1 + white * 0.0750759f;
        b2 = 0.96900f * b2 + white * 0.1538520f; b3 = 0.86650f * b3 + white * 0.3104856f;
        b4 = 0.55000f * b4 + white * 0.5329522f; b5 = -0.7616f * b5 - white * 0.0168980f;
        x = (b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362f) * 0.11f;
        b6 = white * 0.115926f;
    }
    return w;
}

double rmsDb (const std::vector<float>& l, const std::vector<float>& r, size_t from)
{
    double s = 0;
    for (size_t i = from; i < l.size(); ++i) s += (double) l[i] * l[i] + (double) r[i] * r[i];
    return 10.0 * std::log10 (s / (double) (2 * (l.size() - from)) + 1e-30);
}

struct Stereo
{
    std::vector<float> l, r;
};

Stereo runGlobal (const SpaceValues& v, std::vector<float> l, std::vector<float> r, double sr = 48000.0, int block = 256)
{
    space::GlobalSpace g;
    g.prepare (sr);
    const int n = (int) l.size();
    for (int s = 0; s < n; s += block)
        g.process (l.data() + s, r.data() + s, std::min (block, n - s), (std::uint64_t) s, v);
    return { std::move (l), std::move (r) };
}

class SpaceTests final : public juce::UnitTest
{
public:
    SpaceTests() : juce::UnitTest ("Space", "SONOVEIL") {}

    void runTest() override
    {
        beginTest ("4-band split sums flat (LR4 + all-pass compensation), several rates and crossovers");
        {
            const double rates[] = { 44100.0, 48000.0, 96000.0, 192000.0 };
            const double xo[][3] = { { 120, 600, 3000 }, { 40, 150, 800 }, { 500, 4000, 16000 } };
            for (double sr : rates)
                for (const auto& x : xo)
                {
                    space::FourBandSplit split;
                    split.set (x, sr);
                    std::vector<double> ir (16384);
                    for (size_t n = 0; n < ir.size(); ++n)
                    {
                        double b[4];
                        split.tick (n == 0 ? 1.0 : 0.0, b);
                        ir[n] = b[0] + b[1] + b[2] + b[3];
                    }
                    const double dev = maxDeviationDb (ir, sr);
                    expect (dev < 0.01, "split deviation " + juce::String (dev, 4) + " dB at " + juce::String (sr) + " Hz");
                }
        }

        beginTest ("neutral Space: flat magnitude, no crosstalk");
        {
            for (double sr : { 44100.0, 96000.0 })
            {
                std::vector<float> l (16384, 0.0f), r (16384, 0.0f);
                l[0] = 1.0f;
                const auto out = runGlobal (SpaceValues {}, l, r, sr);
                std::vector<double> ir (out.l.begin(), out.l.end());
                const double dev = maxDeviationDb (ir, sr);
                expect (dev < 0.01, "neutral deviation " + juce::String (dev, 4) + " dB");
                float cross = 0;
                for (float x : out.r) cross = std::max (cross, std::abs (x));
                expect (cross < 1.0e-6f, "crosstalk " + juce::String (cross));
            }
        }

        beginTest ("mono sum (L+R) unchanged by width, band width / mono, Low Mono, diffusion (Motion moves the position: excluded)");
        {
            const int n = 48000;
            const auto l = noise (n, 1), r = noise (n, 2);
            const auto ref = runGlobal (SpaceValues {}, l, r);
            std::vector<SpaceValues> cases;
            for (float w : { 0.0f, 0.5f, 2.0f }) { SpaceValues v; v.width = w; cases.push_back (v); }
            { SpaceValues v; v.diffusion = 1.0f; cases.push_back (v); }
            { SpaceValues v; v.lowMono = 1.0f; v.bandMono[2] = true; v.bandWidth[1] = 1.7f; v.bandWidth[3] = 0.2f; cases.push_back (v); }
            for (const auto& c : cases)
            {
                const auto out = runGlobal (c, l, r);
                float worst = 0;
                for (int i = 0; i < n; ++i) worst = std::max (worst, std::abs ((out.l[(size_t) i] + out.r[(size_t) i]) - (ref.l[(size_t) i] + ref.r[(size_t) i])));
                expect (worst < 1.0e-4f, "mono sum changed by " + juce::String (worst));
            }
        }

        beginTest ("width 0 is mono; width x band width is capped at 200 %");
        {
            const int n = 48000;
            SpaceValues v;
            v.width = 0.0f;
            const auto mono = runGlobal (v, noise (n, 3), noise (n, 4));
            float diff = 0;
            for (int i = 0; i < n; ++i) diff = std::max (diff, std::abs (mono.l[(size_t) i] - mono.r[(size_t) i]));
            expect (diff < 1.0e-6f);

            // pure Side input: output Side / input Side = min(2, 2 x 2) = 2
            auto s = noise (n, 5);
            std::vector<float> l (s), r ((size_t) n);
            for (int i = 0; i < n; ++i) r[(size_t) i] = -s[(size_t) i];
            v = SpaceValues {};
            v.width = 2.0f;
            for (auto& b : v.bandWidth) b = 2.0f;
            const auto wide = runGlobal (v, l, r);
            const double ratio = std::pow (10.0, (rmsDb (wide.l, wide.r, 4800) - rmsDb (l, r, 4800)) / 20.0);
            expectWithinAbsoluteError (ratio, 2.0, 0.05);
        }

        beginTest ("Depth / Elevation keep the loudness of a pad spectrum (global within 1.5 dB, layer within 1 dB)");
        {
            const int n = 96000;
            const auto l = pink (n, 6), r = pink (n, 7);
            const double ref = rmsDb (l, r, 9600);
            for (float e : { -1.0f, 1.0f })
            {
                SpaceValues v;
                v.elevation = e;
                const auto out = runGlobal (v, l, r);
                const double d = rmsDb (out.l, out.r, 9600) - ref;
                logMessage ("global elevation " + juce::String (e) + ": " + juce::String (d, 2) + " dB");
                expect (std::abs (d) < 1.0, "global elevation " + juce::String (e) + ": " + juce::String (d, 2) + " dB");
            }
            for (float depth : { -1.0f, 1.0f })
            {
                SpaceValues v;
                v.depth = depth;
                const auto out = runGlobal (v, l, r);
                const double d = rmsDb (out.l, out.r, 9600) - ref;
                logMessage ("global depth " + juce::String (depth) + ": " + juce::String (d, 2) + " dB");
                expect (std::abs (d) < 1.5, "global depth " + juce::String (depth) + ": " + juce::String (d, 2) + " dB");
            }
            for (float e : { -1.0f, 1.0f })
            {
                space::LayerSpace ls;
                ls.prepare (48000.0);
                LayerValues lv;
                lv.elevation = e;
                auto a = l, b = r;
                std::vector<float> sl ((size_t) n), sr ((size_t) n);
                ls.process (a.data(), b.data(), sl.data(), sr.data(), n, 0, lv);
                const double d = rmsDb (a, b, 9600) - ref;
                logMessage ("layer elevation " + juce::String (e) + ": " + juce::String (d, 2) + " dB");
                expect (std::abs (d) < 1.0, "layer elevation " + juce::String (e) + ": " + juce::String (d, 2) + " dB");
            }
        }

        beginTest ("Space output does not depend on the host block size (smoothed changes included)");
        {
            const int n = 30000, change = 10000;
            const auto l0 = noise (n, 8), r0 = noise (n, 9);
            SpaceValues a, b;
            b.width = 1.6f; b.depth = 0.7f; b.elevation = -0.5f; b.diffusion = 0.8f; b.motion = 0.6f; b.pan = 0.3f;
            b.crossoverHz[0] = 200; b.bandGainDb[2] = -4; b.bandMono[0] = true;
            auto render = [&] (std::uint32_t seed) {
                space::GlobalSpace g;
                g.prepare (48000.0);
                auto l = l0, r = r0;
                std::mt19937 rng (seed);
                std::uniform_int_distribution<int> size (1, 700);
                int pos = 0;
                while (pos < n)
                {
                    int len = std::min (size (rng), n - pos);
                    if (pos < change) len = std::min (len, change - pos);
                    g.process (l.data() + pos, r.data() + pos, len, (std::uint64_t) pos, pos < change ? a : b);
                    pos += len;
                }
                return Stereo { l, r };
            };
            const auto x = render (1), y = render (2);
            expect (x.l == y.l && x.r == y.r);
        }

        beginTest ("correlation meter: mono +1, anti-phase -1, unrelated ~0, silence reads mono-safe");
        {
            const int n = 48000;
            std::vector<float> s ((size_t) n), inv ((size_t) n);
            for (int i = 0; i < n; ++i) { s[(size_t) i] = std::sin (0.05f * (float) i); inv[(size_t) i] = -s[(size_t) i]; }
            auto measure = [] (const std::vector<float>& l, const std::vector<float>& r) {
                space::Correlation c;
                c.prepare (48000.0);
                c.process (l.data(), r.data(), (int) l.size());
                return c.value();
            };
            expect (measure (s, s) > 0.999f);
            expect (measure (s, inv) < -0.999f);
            expect (std::abs (measure (noise (n, 10), noise (n, 11))) < 0.05f);
            space::Correlation silent;
            silent.prepare (48000.0);
            expect (silent.silent() && silent.value() > 0.99f);
            // the full meter: peaks and decimated points arrive on the reader side
            space::StereoMeter m;
            m.prepare (48000.0);
            m.process (s.data(), inv.data(), n);
            expectWithinAbsoluteError (m.takePeak (0), 1.0f, 0.01f);
            expect (m.getCorrelation() < -0.99f);
            std::array<space::StereoMeter::Point, 512> pts {};
            const int got = m.readPoints (pts.data(), (int) pts.size());
            expectEquals (got, 512);
            expectWithinAbsoluteError (pts[10].l, -pts[10].r, 1.0e-6f);
        }

        beginTest ("extreme / misordered settings stay finite; misordered crossovers are reordered (still flat)");
        {
            SpaceValues v;
            v.crossoverHz[0] = 500; v.crossoverHz[1] = 150; v.crossoverHz[2] = 800;
            std::vector<float> l (16384, 0.0f), r (16384, 0.0f);
            l[0] = 1.0f;
            const auto out = runGlobal (v, l, r);
            std::vector<double> ir (out.l.begin(), out.l.end());
            expect (maxDeviationDb (ir, 48000.0) < 0.01);

            std::mt19937 rng (12);
            std::uniform_real_distribution<float> u (-3.0f, 3.0f);
            space::GlobalSpace g;
            g.prepare (44100.0);
            auto a = noise (44100, 13), b = noise (44100, 14);
            for (auto& x : a) x *= 8.0f;
            bool finite = true;
            for (int s = 0; s < 44100; s += 441)
            {
                SpaceValues e;
                e.pan = u (rng); e.width = u (rng); e.depth = u (rng); e.elevation = u (rng); e.diffusion = u (rng);
                e.size = u (rng); e.motion = u (rng); e.lowMono = u (rng);
                for (auto& hz : e.crossoverHz) hz = 20000.0f * std::abs (u (rng));
                for (int k = 0; k < 4; ++k) { e.bandWidth[k] = u (rng) * 3; e.bandGainDb[k] = u (rng) * 20; e.bandMono[k] = u (rng) > 0; e.bandSolo[k] = u (rng) > 1; }
                g.process (a.data() + s, b.data() + s, 441, (std::uint64_t) s, e);
            }
            for (int i = 0; i < 44100; ++i) finite = finite && std::isfinite (a[(size_t) i]) && std::isfinite (b[(size_t) i]);
            expect (finite);
        }

        beginTest ("engine: layer Depth sends to the Hall even at Hall Mix 0; block-size invariant with Space set");
        {
            std::vector<float> values;
            for (const auto& d : params::all()) values.push_back (d.defaultValue);
            auto set = [&] (const char* id, float v) { values[*params::indexOf (id)] = v; };
            set ("layer.a.amp.release", 0.3f);
            set ("fx.sendA.fromA", 0.0f);  // no plain send: only Depth feeds Send A (default slot 1 = Hall)
            auto render = [&] (int blockSchedule) {
                Engine e;
                e.prepare (48000.0, 512);
                e.setBaseValues (values);
                e.buildFx (values);
                std::vector<float> l (48000 * 3), r (l.size());
                MidiEvent on { 0, MidiEvent::Type::noteOn, 60, 0.8f }, off { 0, MidiEvent::Type::noteOff, 60, 0.0f };
                std::mt19937 rng ((std::uint32_t) blockSchedule);
                std::uniform_int_distribution<int> size (1, 512);
                size_t pos = 0;
                bool sentOn = false, sentOff = false;
                while (pos < l.size())
                {
                    int len = blockSchedule == 0 ? 256 : size (rng);
                    len = (int) std::min<size_t> ((size_t) len, l.size() - pos);
                    if (! sentOff && pos < 48000 && pos + (size_t) len > 48000) len = (int) (48000 - pos); // note off exactly at 1 s
                    std::vector<MidiEvent> ev;
                    if (! sentOn) { ev.push_back (on); sentOn = true; }
                    else if (! sentOff && pos == 48000) { ev.push_back (off); sentOff = true; }
                    e.process (l.data() + pos, r.data() + pos, len, ev);
                    pos += (size_t) len;
                }
                return Stereo { l, r };
            };
            const auto dry = render (0);
            set ("layer.a.depth", 100.0f);
            set ("layer.a.elevation", 60.0f);
            set ("layer.a.diffusion", 70.0f);
            set ("space.depth", 40.0f);
            set ("space.width", 150.0f);
            set ("space.motion", 50.0f);
            const auto far = render (0);
            // the tail after the release carries reverb only when Depth sends to the Hall
            const double tailDry = rmsDb (dry.l, dry.r, 48000 + 48000);
            const double tailFar = rmsDb (far.l, far.r, 48000 + 48000);
            expect (tailFar > tailDry + 20.0, "tail " + juce::String (tailDry, 1) + " -> " + juce::String (tailFar, 1) + " dB");
            const auto other = render (7);
            expect (far.l == other.l && far.r == other.r, "block-size dependence");
        }
    }
};

static SpaceTests spaceTests;
} // namespace
