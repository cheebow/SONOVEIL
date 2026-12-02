// SONOVEIL — Space Designer building blocks (SPEC §7, Phase 3). JUCE-free, real-time safe: buffers are
// sized in prepare(); process paths never allocate.
//
//   Svf            TPT state-variable filter (Zavalishin), LP / BP / HP outputs, used for the crossovers
//   Lr4Split       Linkwitz-Riley 24 dB/oct crossover: LP + HP sum to a 2nd-order all-pass (flat magnitude)
//   AllPass2       the same all-pass on its own (phase compensation of the bands that skip a split)
//   FourBandSplit  3 crossovers -> 4 bands whose sum is flat in magnitude (all bands share one phase)
//   Shelf          RBJ low / high shelf biquad (elevation weight / air, depth damping)
//   Decorrelator   Schroeder all-pass chain: flat magnitude, smeared phase; used to make Side from Mid
//   EarlyReflections  a short stereo multi-tap (depth cue), length scaled by Size
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace sonoveil::dsp::space
{
inline constexpr double pi = 3.141592653589793;

struct Svf
{
    double g = 0.1, k = 1.4142135623730951, a1 = 0, a2 = 0, a3 = 0;
    double ic1 = 0, ic2 = 0;
    void set (double hz, double sampleRate, double q = 0.7071067811865476) noexcept
    {
        g = std::tan (pi * std::clamp (hz, 10.0, 0.45 * sampleRate) / sampleRate);
        k = 1.0 / q;
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() noexcept { ic1 = ic2 = 0; }
    // returns v1 (band-pass) and v2 (low-pass); high-pass = x - k*v1 - v2
    inline void tick (double x, double& bp, double& lp) noexcept
    {
        const double v3 = x - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0 * v1 - ic1;
        ic2 = 2.0 * v2 - ic2;
        bp = v1;
        lp = v2;
    }
};

// LR4 = two cascaded Butterworth stages. LP4 + HP4 = AP2 (same w0, Q = 1/sqrt2), exactly also after the
// bilinear transform because every stage uses the same prewarped g.
struct Lr4Split
{
    Svf lp1, lp2, hp1, hp2;
    void set (double hz, double sr) noexcept { lp1.set (hz, sr); lp2.set (hz, sr); hp1.set (hz, sr); hp2.set (hz, sr); }
    void reset() noexcept { lp1.reset(); lp2.reset(); hp1.reset(); hp2.reset(); }
    inline void tick (double x, double& low, double& high) noexcept
    {
        double bp, lp;
        lp1.tick (x, bp, lp);
        const double l1 = lp;
        lp2.tick (l1, bp, lp);
        low = lp;
        hp1.tick (x, bp, lp);
        const double h1 = x - hp1.k * bp - lp;
        hp2.tick (h1, bp, lp);
        high = h1 - hp2.k * bp - lp;
    }
};

struct AllPass2
{
    Svf f;
    void set (double hz, double sr) noexcept { f.set (hz, sr); }
    void reset() noexcept { f.reset(); }
    // LP2 * LP2 + HP2 * HP2 of a Butterworth pair = (s^2 - sqrt2 s + 1)/(s^2 + sqrt2 s + 1) = x - 2k*bp (k = sqrt2)
    inline double tick (double x) noexcept
    {
        double bp, lp;
        f.tick (x, bp, lp);
        return x - 2.0 * f.k * bp;
    }
};

// Bands: [0] < f1 < [1] < f2 < [2] < f3 < [3]. Band 0 and 1 get the all-passes of the later splits so the
// four bands stay in phase and their sum is AP(f1) AP(f2) AP(f3) x (flat magnitude).
struct FourBandSplit
{
    Lr4Split s1, s2, s3;
    AllPass2 ap2for0, ap3for0, ap3for1;
    void set (const double hz[3], double sr) noexcept
    {
        s1.set (hz[0], sr);
        s2.set (hz[1], sr);
        s3.set (hz[2], sr);
        ap2for0.set (hz[1], sr);
        ap3for0.set (hz[2], sr);
        ap3for1.set (hz[2], sr);
    }
    void reset() noexcept
    {
        s1.reset(); s2.reset(); s3.reset();
        ap2for0.reset(); ap3for0.reset(); ap3for1.reset();
    }
    inline void tick (double x, double band[4]) noexcept
    {
        double low, rest, mid, rest2;
        s1.tick (x, low, rest);
        s2.tick (rest, mid, rest2);
        s3.tick (rest2, band[2], band[3]);
        band[0] = ap3for0.tick (ap2for0.tick (low));
        band[1] = ap3for1.tick (mid);
    }
};

// RBJ cookbook shelf (S = 1). gainDb == 0 gives the identity (b == a).
struct Shelf
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1[2] {}, z2[2] {};
    void set (bool high, double hz, double gainDb, double sr) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * pi * std::clamp (hz, 10.0, 0.45 * sr) / sr;
        const double cw = std::cos (w), sw = std::sin (w);
        const double alpha = sw / 2.0 * std::sqrt (2.0);
        const double sa = 2.0 * std::sqrt (A) * alpha;
        double B0, B1, B2, A0, A1, A2;
        if (high)
        {
            B0 = A * ((A + 1) + (A - 1) * cw + sa);
            B1 = -2 * A * ((A - 1) + (A + 1) * cw);
            B2 = A * ((A + 1) + (A - 1) * cw - sa);
            A0 = (A + 1) - (A - 1) * cw + sa;
            A1 = 2 * ((A - 1) - (A + 1) * cw);
            A2 = (A + 1) - (A - 1) * cw - sa;
        }
        else
        {
            B0 = A * ((A + 1) - (A - 1) * cw + sa);
            B1 = 2 * A * ((A - 1) - (A + 1) * cw);
            B2 = A * ((A + 1) - (A - 1) * cw - sa);
            A0 = (A + 1) + (A - 1) * cw + sa;
            A1 = -2 * ((A - 1) + (A + 1) * cw);
            A2 = (A + 1) + (A - 1) * cw - sa;
        }
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    inline float tick (int ch, float xf) noexcept // transposed direct form II
    {
        const double x = xf;
        const double y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return (float) y;
    }
};

// Schroeder all-pass chain (flat magnitude). Delay lengths are mutually prime-ish and short (< 12 ms) so
// pads keep their attack; used only to derive an extra Side component from Mid (mono sum unchanged).
class Decorrelator
{
public:
    static constexpr int stages = 4;
    void prepare (double sr)
    {
        static constexpr double ms[stages] = { 1.31, 2.97, 5.21, 8.93 };
        for (int s = 0; s < stages; ++s)
        {
            len[s] = std::max (1, (int) std::lround (ms[s] * 0.001 * sr));
            buf[s].assign ((size_t) len[s], 0.0f);
        }
        reset();
    }
    void reset() noexcept
    {
        for (int s = 0; s < stages; ++s) { std::fill (buf[s].begin(), buf[s].end(), 0.0f); pos[s] = 0; }
    }
    inline float tick (float x) noexcept
    {
        for (int s = 0; s < stages; ++s)
        {
            auto& b = buf[s];
            const float delayed = b[(size_t) pos[s]];
            const float v = x - gain * delayed;
            b[(size_t) pos[s]] = v;
            x = delayed + gain * v;
            if (++pos[s] >= len[s]) pos[s] = 0;
        }
        return x;
    }

private:
    static constexpr float gain = 0.5f;
    std::vector<float> buf[stages];
    int len[stages] {}, pos[stages] {};
};

// Short stereo multi-tap from the mono sum (early-reflection cue for Depth). Taps alternate sides.
class EarlyReflections
{
public:
    static constexpr int taps = 8;
    static constexpr double maxScale = 1.5;
    void prepare (double sr)
    {
        sampleRate = sr;
        size = 1;
        while (size < (int) (0.060 * maxScale * sr) + 4) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        reset();
    }
    void reset() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
    // scale 0.5..1.5 (Size). Returns the reflection pair for the current input sample.
    inline void tick (float monoIn, float scale, float& outL, float& outR) noexcept
    {
        static constexpr float ms[taps] = { 7.1f, 11.3f, 16.7f, 21.9f, 29.3f, 35.1f, 43.7f, 53.3f };
        static constexpr float gain[taps] = { 0.62f, 0.55f, 0.47f, 0.41f, 0.34f, 0.29f, 0.23f, 0.18f };
        buf[(size_t) pos] = monoIn;
        float l = 0, r = 0;
        const int mask = size - 1;
        for (int t = 0; t < taps; ++t)
        {
            const int d = (int) (ms[t] * 0.001f * scale * (float) sampleRate);
            const float v = buf[(size_t) ((pos - d) & mask)] * gain[t];
            if ((t & 1) == 0) { l += v; r += 0.35f * v; }
            else { r += v; l += 0.35f * v; }
        }
        pos = (pos + 1) & mask;
        outL = l * 0.5f;
        outR = r * 0.5f;
    }

private:
    double sampleRate = 48000.0;
    std::vector<float> buf;
    int size = 0, pos = 0;
};
} // namespace sonoveil::dsp::space
