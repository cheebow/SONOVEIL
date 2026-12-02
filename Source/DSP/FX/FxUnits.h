// SONOVEIL — FX units (SPEC §8, Phase 4A). One unit = one effect type in one slot.
// A unit is created and prepared off the audio thread (makeUnit, prepare), then handed to the audio
// thread (FxRack). process() is allocation- and lock-free, works in place and returns the fully
// processed ("wet") signal; the slot does Mix / Input / Output / bypass around it.
// `v` holds the type's parameters in physical units (Core/FxTypes.h, TypeInfo::params).
#pragma once

#include "Core/FxData.h"
#include "Core/FxTypes.h"
#include "DSP/FX/Chorus.h"
#include "DSP/FX/FxBlocks.h"
#include "DSP/FX/Imager.h"
#include "DSP/FX/Reverb.h"
#include "DSP/Space/SpaceDsp.h"
#include "DSP/Voice/Halfband.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <memory>
#include <vector>

namespace sonoveil::dsp::fxunits
{
struct Context
{
    double sampleRate = 48000.0;
    double bpm = 120.0;
    // beat clock at sample 0 of the block: the song position while the host plays, otherwise a free
    // clock that starts with the first note after silence (like the layer arpeggiators and gates)
    double beat0 = 0.0;
    bool playing = false;
    const float* sideL = nullptr;       // external sidechain for this block (nullptr: none)
    const float* sideR = nullptr;
    const fx::FxData* patterns = nullptr; // FX slot patterns (D-051)
    const fx::Pattern* pattern = nullptr; // the processed slot's pattern (set by the rack)
    double beatsPerSample() const noexcept { return bpm / 60.0 / sampleRate; }
};

class Unit
{
public:
    explicit Unit (fx::Type t) noexcept : type (t) {}
    virtual ~Unit() = default;
    virtual void prepare (double sampleRate, int maxBlock) = 0;   // non-RT (allocates)
    virtual void reset() noexcept = 0;
    // Clears the effect but keeps the dry delay line of a look-ahead unit: the rack calls this when a slot
    // goes idle while the bypassed (dry) signal keeps flowing through delayDry (a full reset would cut a
    // hole of latency() samples into it).
    virtual void resetWet() noexcept { reset(); }
    virtual void process (float* l, float* r, int n, const float* v, const Context& c) noexcept = 0;
    virtual int latency() const noexcept { return 0; }
    // Longest stretch of silent output while the unit still holds signal (e.g. Reverse Reverb before
    // a window replays it). The rack waits this much longer before it calls a silent slot idle.
    virtual double silentGapSeconds() const noexcept { return 0.0; }
    // Delays a signal by latency() samples (the dry / bypass path of a look-ahead unit). n <= maxBlock.
    virtual void delayDry (float*, float*, int) noexcept {}
    const fx::Type type;
};

std::unique_ptr<Unit> makeUnit (fx::Type t);   // nullptr for Type::off

// ------------------------------------------------------------------------------------- helpers
// A tempo-synced time longer than the delay line (e.g. "1 bar" below about 119 BPM) is halved until it
// fits, so the echo stays on the grid (clamping it would put it off the beat).
inline double fitToLine (double seconds, double maxSeconds) noexcept
{
    while (seconds > maxSeconds && seconds > 1.0e-3) seconds *= 0.5;
    return seconds;
}
inline float sanitize (float x) noexcept { return std::isfinite (x) ? std::clamp (x, -64.0f, 64.0f) : 0.0f; }
inline float dbToGain (float db) noexcept { return std::pow (10.0f, db * 0.05f); }
inline float onePole (double seconds, double sr) noexcept { return (float) (1.0 - std::exp (-1.0 / (std::max (seconds, 1.0e-5) * sr))); }

// RBJ biquad (transposed direct form II, double state)
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() noexcept { z1 = z2 = 0; }
    float process (float x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        if (! std::isfinite (y)) { reset(); return 0.0f; }
        return (float) y;
    }
    void set (double nb0, double nb1, double nb2, double a0, double na1, double na2) noexcept
    {
        b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
    }
    void peak (double sr, double hz, double q, double db) noexcept
    {
        const double A = std::pow (10.0, db / 40.0), w = 2.0 * 3.141592653589793 * clampHz (hz, sr) / sr, al = std::sin (w) / (2.0 * q);
        set (1 + al * A, -2 * std::cos (w), 1 - al * A, 1 + al / A, -2 * std::cos (w), 1 - al / A);
    }
    void shelf (bool high, double sr, double hz, double db, double slope = 1.0) noexcept
    {
        const double A = std::pow (10.0, db / 40.0), w = 2.0 * 3.141592653589793 * clampHz (hz, sr) / sr;
        const double cw = std::cos (w), al = std::sin (w) / 2.0 * std::sqrt ((A + 1 / A) * (1 / slope - 1) + 2), sa = 2 * std::sqrt (A) * al;
        if (high)
            set (A * ((A + 1) + (A - 1) * cw + sa), -2 * A * ((A - 1) + (A + 1) * cw), A * ((A + 1) + (A - 1) * cw - sa),
                 (A + 1) - (A - 1) * cw + sa, 2 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - sa);
        else
            set (A * ((A + 1) - (A - 1) * cw + sa), 2 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - sa),
                 (A + 1) + (A - 1) * cw + sa, -2 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - sa);
    }
    void lowPass (double sr, double hz, double q = 0.70710678) noexcept
    {
        const double w = 2.0 * 3.141592653589793 * clampHz (hz, sr) / sr, al = std::sin (w) / (2.0 * q), cw = std::cos (w);
        set ((1 - cw) / 2, 1 - cw, (1 - cw) / 2, 1 + al, -2 * cw, 1 - al);
    }
    // constant 0 dB peak gain at hz
    void bandPass (double sr, double hz, double q) noexcept
    {
        const double w = 2.0 * 3.141592653589793 * clampHz (hz, sr) / sr, al = std::sin (w) / (2.0 * q), cw = std::cos (w);
        set (al, 0.0, -al, 1 + al, -2 * cw, 1 - al);
    }
    void highPass (double sr, double hz, double q = 0.70710678) noexcept
    {
        const double w = 2.0 * 3.141592653589793 * clampHz (hz, sr) / sr, al = std::sin (w) / (2.0 * q), cw = std::cos (w);
        set ((1 + cw) / 2, -(1 + cw), (1 + cw) / 2, 1 + al, -2 * cw, 1 - al);
    }
    static double clampHz (double hz, double sr) noexcept { return std::clamp (hz, 5.0, 0.45 * sr); }
};

// ------------------------------------------------------------------------------------- Reverb
class ReverbUnit final : public Unit
{
public:
    explicit ReverbUnit (fx::Type t) : Unit (t) {}
    void prepare (double sr, int) override { reverb.prepare (sr); }
    void reset() noexcept override { reverb.reset(); }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        fxdsp::ReverbParams p;
        p.enabled = true;
        using T = fx::Type;
        using R = fxdsp::ReverbType;
        p.type = type == T::room ? R::room : type == T::plate ? R::plate : type == T::chamber ? R::chamber
               : type == T::cathedral ? R::cathedral : type == T::darkReverb ? R::dark : R::hall;
        p.mix = 1.0f;
        if (type == T::freezeReverb) // Size, Decay, Tone, Freeze, Mod Depth
        {
            p.size = v[0] * 0.01f;
            p.decaySeconds = v[1];
            p.preDelaySeconds = 0.0f;
            p.tone = v[2] * 0.01f;
            p.freeze = v[3] >= 0.5f;
            p.integerLengths = true;
            p.modDepthScale = v[4] * 0.01f;
        }
        else
        {
            p.size = v[0] * 0.01f;
            p.decaySeconds = v[1];
            p.preDelaySeconds = v[2] * 0.001f;
            p.tone = v[3] * 0.01f;
            p.diffusionScale = v[4] / 50.0f;
            p.modRateHz = v[5];
            p.modDepthScale = v[6] * 0.01f;
        }
        reverb.process (l, r, l, r, n, p); // in place: each input sample is read before its output is written
    }

private:
    fxdsp::Reverb reverb;
};

// ------------------------------------------------------------------------------------- Shimmer
// A hall whose output is pitch-shifted (Interval) and fed back into its input (Shimmer). The shifter
// reads the hall's output at least one block old, so the loop is block-size independent; a follower
// on the fed-back signal turns the feedback down when it grows (decay control: it never runs away).
class ShimmerUnit final : public Unit
{
public:
    ShimmerUnit() : Unit (fx::Type::shimmer) {}
    void prepare (double sr, int maxBlockSize) override
    {
        sampleRate = sr;
        block = std::max (1, maxBlockSize);
        reverb.prepare (sr);
        const float minDelay = (float) std::max (block, (int) (0.02 * sr));
        const float window = (float) (0.09 * sr);
        for (int c = 0; c < 2; ++c)
        {
            history[c].prepare ((int) (minDelay + window) + 16);
            shifter[c].setup (minDelay, window);
            scratch[c].assign ((size_t) block, 0.0f);
        }
        hpCoef = onePole (1.0 / (2.0 * 3.141592653589793 * 300.0), sr);
        lpCoef = onePole (1.0 / (2.0 * 3.141592653589793 * 9000.0), sr);
        levelCoef = onePole (0.3, sr);
        reset();
    }
    void reset() noexcept override
    {
        reverb.reset();
        for (int c = 0; c < 2; ++c) { history[c].reset(); shifter[c].reset(); hp[c] = lp[c] = 0.0f; }
        shifter[1].phase = 0.25f; // the two sides cross-fade at different times
        level = 0.0f;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        fxdsp::ReverbParams p;
        p.enabled = true;
        p.type = fxdsp::ReverbType::hall;
        p.size = v[0] * 0.01f;
        p.decaySeconds = v[1];
        p.preDelaySeconds = v[2] * 0.001f;
        p.tone = v[3] * 0.01f;
        p.modDepthScale = v[6] * 0.01f;
        p.mix = 1.0f;
        const float amount = std::clamp (v[4] * 0.01f, 0.0f, 1.0f) * 0.8f;
        const float ratio = std::exp2 (fx::shimmerSemitones ((int) v[5]) / 12.0f);
        for (int start = 0; start < n; start += block)
        {
            const int len = std::min (block, n - start);
            float* io[2] = { l + start, r + start };
            for (int i = 0; i < len; ++i)
            {
                float fb[2];
                for (int c = 0; c < 2; ++c)
                {
                    const float x = shifter[c].process (history[c], ratio, i);
                    hp[c] += (x - hp[c]) * hpCoef;
                    lp[c] += ((x - hp[c]) - lp[c]) * lpCoef;
                    fb[c] = lp[c];
                }
                level += (0.5f * (fb[0] * fb[0] + fb[1] * fb[1]) - level) * levelCoef;
                const float g = amount * std::min (1.0f, 0.25f / std::sqrt (level + 1.0e-12f));
                for (int c = 0; c < 2; ++c)
                {
                    const float f = g * fb[c];
                    scratch[c][(size_t) i] = io[c][i] + f / (1.0f + std::abs (f)); // soft-limited feedback
                }
            }
            reverb.process (scratch[0].data(), scratch[1].data(), io[0], io[1], len, p);
            for (int i = 0; i < len; ++i)
            {
                history[0].push (sanitize (io[0][i]));
                history[1].push (sanitize (io[1][i]));
            }
        }
    }

private:
    fxdsp::Reverb reverb;
    fxblocks::History history[2];
    fxblocks::PitchShifter shifter[2];
    std::vector<float> scratch[2];
    double sampleRate = 48000.0;
    int block = 512;
    float hp[2] {}, lp[2] {}, hpCoef = 0.0f, lpCoef = 1.0f, level = 0.0f, levelCoef = 0.001f;
};

// ------------------------------------------------------------------------------------- Cloud
// Six all-pass diffusers per side (13..79 ms, scaled by Size) smear the input into a soft, dense
// cloud before a hall with maximum diffusion. Density sets the all-pass gain and the hall diffusion.
class CloudUnit final : public Unit
{
public:
    static constexpr int numStages = 6;
    CloudUnit() : Unit (fx::Type::cloud) {}
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        reverb.prepare (sr);
        for (auto& side : stages)
            for (auto& a : side) a.prepare ((int) (0.08 * 1.4 * sr) + 4);
        reset();
    }
    void reset() noexcept override
    {
        reverb.reset();
        for (auto& side : stages)
            for (auto& a : side) a.reset();
        lastSize = -1.0f;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        static constexpr double ms[2][numStages] = { { 13.1, 21.7, 31.3, 43.9, 59.3, 77.9 }, { 14.3, 23.3, 33.1, 46.1, 61.7, 79.1 } };
        const float size = std::clamp (v[0] * 0.01f, 0.0f, 1.0f);
        if (std::abs (size - lastSize) > 1.0e-6f)
        {
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < numStages; ++k)
                    stages[(size_t) c][(size_t) k].setDelay ((int) (ms[c][k] * (0.6 + 0.8 * size) * 0.001 * sampleRate));
            lastSize = size;
        }
        const float density = std::clamp (v[4] * 0.01f, 0.0f, 1.0f);
        const float g = 0.35f + 0.35f * density;
        for (int i = 0; i < n; ++i)
        {
            float x = l[i], y = r[i];
            for (int k = 0; k < numStages; ++k)
            {
                x = stages[0][(size_t) k].process (x, g);
                y = stages[1][(size_t) k].process (y, g);
            }
            l[i] = x;
            r[i] = y;
        }
        fxdsp::ReverbParams p;
        p.enabled = true;
        p.type = fxdsp::ReverbType::hall;
        p.size = size;
        p.decaySeconds = v[1];
        p.preDelaySeconds = v[2] * 0.001f;
        p.tone = v[3] * 0.01f;
        p.diffusionScale = 1.0f + density;
        p.modRateHz = v[5];
        p.modDepthScale = v[6] * 0.01f;
        p.mix = 1.0f;
        reverb.process (l, r, l, r, n, p);
    }

private:
    fxdsp::Reverb reverb;
    std::array<std::array<fxblocks::Allpass, numStages>, 2> stages;
    double sampleRate = 48000.0;
    float lastSize = -1.0f;
};

// ------------------------------------------------------------------------------------- Reverse Reverb
// A hall whose output is played backwards in overlapping windows of Length: each note's tail swells
// up instead of dying away. Causal (no look-ahead): the swell arrives after the note.
class ReverseReverbUnit final : public Unit
{
public:
    ReverseReverbUnit() : Unit (fx::Type::reverseReverb) {}
    double silentGapSeconds() const noexcept override { return 2.0 * 2.0; } // two windows of the longest Length
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        reverb.prepare (sr);
        for (auto& h : history) h.prepare ((int) (2.0 * 2.0 * sr) + 8);
        reset();
    }
    void reset() noexcept override
    {
        reverb.reset();
        for (auto& h : history) h.reset();
        for (auto& w : windows) w.reset();
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        fxdsp::ReverbParams p;
        p.enabled = true;
        p.type = fxdsp::ReverbType::hall;
        p.size = v[0] * 0.01f;
        p.decaySeconds = v[1];
        p.preDelaySeconds = 0.0f;
        p.tone = v[3] * 0.01f;
        p.mix = 1.0f;
        reverb.process (l, r, l, r, n, p);
        const int length = (int) (std::clamp (v[2], 100.0f, 2000.0f) * 0.001f * (float) sampleRate);
        for (int i = 0; i < n; ++i)
        {
            history[0].push (sanitize (l[i]));
            history[1].push (sanitize (r[i]));
            l[i] = windows[0].process (history[0], length);
            r[i] = windows[1].process (history[1], length);
        }
    }

private:
    fxdsp::Reverb reverb;
    fxblocks::History history[2];
    fxblocks::ReverseWindows windows[2];
    double sampleRate = 48000.0;
};

// ------------------------------------------------------------------------------------- Chorus / Ensemble
class ChorusUnit final : public Unit
{
public:
    explicit ChorusUnit (fx::Type t) : Unit (t) {}
    void prepare (double sr, int) override { chorus.prepare (sr); }
    void reset() noexcept override { chorus.reset(); }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        fxdsp::ChorusParams p;
        p.enabled = true;
        p.type = type == fx::Type::ensemble ? fxdsp::ChorusType::wide : fxdsp::ChorusType::classic;
        p.rateHz = v[0];
        p.depth = v[1] * 0.01f;
        p.width = v[2] * 0.01f;
        p.mix = 1.0f; // wet only; the slot applies the same equal-power Mix law as the prototype
        chorus.process (l, r, n, p);
    }

private:
    fxdsp::Chorus chorus;
};

// ------------------------------------------------------------------------------------- Stereo Imager
class ImagerUnit final : public Unit
{
public:
    ImagerUnit() : Unit (fx::Type::stereoImager) {}
    void prepare (double sr, int) override { imager.prepare (sr); }
    void reset() noexcept override { imager.reset(); }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        fxdsp::ImagerParams p;
        p.enabled = true;
        p.width = v[0] * 0.01f;
        p.monoBass = v[1] >= 0.5f;
        imager.process (l, r, n, p);
    }

private:
    fxdsp::Imager imager;
};

// ------------------------------------------------------------------------------------- Delay
// Stereo: independent L / R lines. Ping Pong: the mono sum enters the left line and the repeats
// alternate sides (cross feedback). Feedback path: high-pass (Low Cut) and low-pass (High Cut),
// soft limited, so it stays stable up to the 95 % maximum. Wet only.
// Stereo / Ping Pong (Phase 4A) and the Phase 5-2 Tape, Diffusion and Modulated delays: one delay
// line per side with a feedback path (high-pass, low-pass, gain, soft limit; feedback <= 95 %).
// P1..P4 = Time L, Time R, Sync, Feedback for every type. Stereo / Ping Pong filter only the
// feedback (their first echo is unfiltered, as released); the Phase 5-2 types filter the echo itself,
// so every repeat, the first one included, has the type's tone.
class DelayUnit final : public Unit
{
public:
    static constexpr double maxSeconds = 2.0 + 0.03;
    static constexpr int numDiffusers = 4;
    explicit DelayUnit (fx::Type t) : Unit (t) {}
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        size = 1;
        while (size < (int) (maxSeconds * sr) + 16) size <<= 1;
        for (auto& b : line) b.assign ((size_t) size, 0.0f);
        // diffuser lengths (ms), different per side so the wash decorrelates
        constexpr double ms[2][numDiffusers] = { { 4.3, 7.9, 12.7, 19.1 }, { 5.1, 8.9, 13.9, 21.3 } };
        diffuserSamples = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            for (int k = 0; k < numDiffusers; ++k)
            {
                const int d = std::max (1, (int) std::lround (ms[ch][k] * 0.001 * sr));
                diffusers[ch][k].prepare (d + 1);
                diffusers[ch][k].setDelay (d);
            }
        for (int k = 0; k < numDiffusers; ++k) diffuserSamples += (float) (ms[0][k] * 0.001 * sr);
        reset();
    }
    void reset() noexcept override
    {
        for (auto& b : line) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& ch : diffusers)
            for (auto& d : ch) d.reset();
        write = 0;
        phase = wowPhase = driftPhase = flutterPhase = 0.0;
        for (auto& s : hpState) s = 0.0f;
        for (auto& s : lpState) s = 0.0f;
        first = true;
    }
    // the next echo can come up to one delay time after the input stopped
    double silentGapSeconds() const noexcept override { return gapSeconds; }
    void process (float* l, float* r, int n, const float* v, const Context& c) noexcept override
    {
        using T = fx::Type;
        const int sync = (int) v[2];
        double tl = v[0] * 0.001, tr = v[1] * 0.001;
        if (sync > 0)
        {
            tl = fx::syncBeats (sync) * 60.0 / std::max (c.bpm, 20.0);
            tr = tl;
        }
        const bool ping = type == T::pingPongDelay;
        if (ping) tr = tl; // ping pong: one time, alternating sides
        const bool classic = type == T::stereoDelay || ping;
        float lowHz = 150.0f, highHz = 7000.0f, rate = 0.5f, depth = 0.0f;
        float wowDepth = 0.0f, flutterDepth = 0.0f, drive = 0.0f, diffusion = 0.0f;
        if (type == T::tapeDelay)
        {
            lowHz = 120.0f; highHz = v[4];
            wowDepth = (float) (v[5] * 0.01 * 0.003 * sampleRate);      // 100 % = +-3 ms at ~0.45 Hz
            flutterDepth = (float) (v[6] * 0.01 * 0.00015 * sampleRate); // 100 % = +-0.15 ms at 6.5 Hz
            drive = 0.3f + v[7] * 0.025f;                                // tanh (k x) / k: 0.3 .. 2.8
        }
        else if (type == T::diffusionDelay)
        {
            diffusion = std::clamp (v[4] * 0.01f, 0.0f, 1.0f) * 0.72f;
            lowHz = v[5]; highHz = v[6]; rate = 0.4f;
            depth = (float) (v[7] * 0.01 * 0.002 * sampleRate);          // 100 % = +-2 ms
        }
        else if (type == T::modulatedDelay)
        {
            rate = v[4];
            depth = (float) (v[5] * 0.01 * 0.008 * sampleRate);          // 100 % = +-8 ms
            lowHz = v[6]; highHz = v[7];
        }
        else // Stereo / Ping Pong
        {
            lowHz = v[4]; highHz = v[5]; rate = v[6];
            depth = (float) (v[7] * 0.01 * 0.003 * sampleRate);          // 100 % = +-3 ms
        }
        const double maxT = maxSeconds - 0.012;
        // the diffusers add their own delay: the line is read that much earlier so Time stays the time
        const float offset = type == T::diffusionDelay ? diffuserSamples : 0.0f;
        tl = fitToLine (tl, maxT);
        tr = fitToLine (tr, maxT);
        const float targetL = (float) (std::clamp (tl, 0.001, maxT) * sampleRate) - offset;
        const float targetR = (float) (std::clamp (tr, 0.001, maxT) * sampleRate) - offset;
        gapSeconds = std::max (tl, tr) + 0.02;
        const float fb = std::clamp (v[3] * 0.01f, 0.0f, 0.95f);
        const float hp = onePole (1.0 / (2.0 * 3.141592653589793 * lowHz), sampleRate);
        const float lp = onePole (1.0 / (2.0 * 3.141592653589793 * std::min ((double) highHz, 0.45 * sampleRate)), sampleRate);
        const double inc = rate / sampleRate;
        if (first) { timeL = targetL; timeR = targetR; first = false; }
        const float ct = onePole (0.08, sampleRate);
        const int mask = size - 1;
        for (int i = 0; i < n; ++i)
        {
            timeL += (targetL - timeL) * ct;
            timeR += (targetR - timeR) * ct;
            float mL = 0.0f, mR = 0.0f;
            if (type == T::tapeDelay)
            {
                // one tape: both sides move together (wow + slower drift + flutter)
                const float m = wowDepth * (float) (0.75 * std::sin (6.283185307179586 * wowPhase) + 0.25 * std::sin (6.283185307179586 * driftPhase))
                              + flutterDepth * (float) std::sin (6.283185307179586 * flutterPhase);
                wowPhase += 0.45 / sampleRate;
                driftPhase += 0.13 / sampleRate;
                flutterPhase += 6.5 / sampleRate;
                if (wowPhase >= 1.0) wowPhase -= 1.0;
                if (driftPhase >= 1.0) driftPhase -= 1.0;
                if (flutterPhase >= 1.0) flutterPhase -= 1.0;
                mL = mR = m + wowDepth + flutterDepth; // never reads ahead of the set time by more than the depth
            }
            else if (type == T::modulatedDelay)
            {
                mL = depth * (1.0f + (float) std::sin (6.283185307179586 * phase));          // quadrature: the sides drift apart
                mR = depth * (1.0f + (float) std::cos (6.283185307179586 * phase));
            }
            else
            {
                mL = depth * (float) std::sin (6.283185307179586 * phase);
                mR = -mL;
            }
            phase += inc;
            if (phase >= 1.0) phase -= 1.0;
            float y[2] = { read (0, timeL + mL, mask), read (1, timeR + mR, mask) };
            float f[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                hpState[ch] += (y[ch] - hpState[ch]) * hp;
                const float h = y[ch] - hpState[ch];
                lpState[ch] += (h - lpState[ch]) * lp;
                if (! classic) y[ch] = lpState[ch]; // Phase 5-2 types: the echo itself carries the tone
                f[ch] = softLimit (lpState[ch] * fb);
            }
            const float inL = l[i], inR = r[i];
            float w[2];
            if (ping)
            {
                w[0] = 0.5f * (inL + inR) + f[1];
                w[1] = f[0];
            }
            else
            {
                w[0] = inL + f[0];
                w[1] = inR + f[1];
            }
            if (type == T::tapeDelay)
                for (auto& x : w) x = std::tanh (drive * x) / drive; // the record head saturates (unity for small signals)
            else if (type == T::diffusionDelay)
                for (int ch = 0; ch < 2; ++ch)
                    for (auto& d : diffusers[ch]) w[ch] = d.process (w[ch], diffusion);
            line[0][(size_t) write] = sanitize (w[0]);
            line[1][(size_t) write] = sanitize (w[1]);
            write = (write + 1) & mask;
            l[i] = y[0];
            r[i] = y[1];
        }
    }

private:
    static float softLimit (float x) noexcept { return x / std::sqrt (1.0f + 0.0625f * x * x); } // ~unity below 1, bounded at 4
    float read (int ch, float delay, int mask) const noexcept
    {
        const float pos = (float) write - std::clamp (delay, 2.0f, (float) (size - 4));
        const float fl = std::floor (pos);
        const float t = pos - fl;
        const int i1 = (int) fl & mask;
        const auto& b = line[ch];
        const float y0 = b[(size_t) ((i1 - 1) & mask)], y1 = b[(size_t) i1], y2 = b[(size_t) ((i1 + 1) & mask)], y3 = b[(size_t) ((i1 + 2) & mask)];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }
    double sampleRate = 48000.0, phase = 0.0, wowPhase = 0.0, driftPhase = 0.0, flutterPhase = 0.0, gapSeconds = 0.0;
    std::vector<float> line[2];
    fxblocks::Allpass diffusers[2][numDiffusers];
    int size = 1, write = 0;
    float timeL = 0.0f, timeR = 0.0f, hpState[2] {}, lpState[2] {}, diffuserSamples = 0.0f;
    bool first = true;
};

// Filters shared by the history-based delays: one-pole high-pass then low-pass per side.
struct EchoTone
{
    float hp = 0.0f, lp = 1.0f, hs[2] {}, ls[2] {};
    void set (float lowHz, float highHz, double sr) noexcept
    {
        hp = onePole (1.0 / (2.0 * 3.141592653589793 * lowHz), sr);
        lp = onePole (1.0 / (2.0 * 3.141592653589793 * std::min ((double) highHz, 0.45 * sr)), sr);
    }
    void reset() noexcept { hs[0] = hs[1] = ls[0] = ls[1] = 0.0f; }
    float process (int ch, float x) noexcept
    {
        hs[ch] += (x - hs[ch]) * hp;
        ls[ch] += ((x - hs[ch]) - ls[ch]) * lp;
        return ls[ch];
    }
};

inline double delaySeconds (const float* v, const Context& c, int side) noexcept
{
    const int sync = (int) v[2];
    if (sync > 0) return fx::syncBeats (sync) * 60.0 / std::max (c.bpm, 20.0);
    return v[side] * 0.001;
}

// Reverse Delay: the record path (input + feedback) is played back in windows of Time, newest
// first (fxblocks::ReverseWindows: causal, no look-ahead). Feedback re-reverses, so repeats alternate.
class ReverseDelayUnit final : public Unit
{
public:
    ReverseDelayUnit() : Unit (fx::Type::reverseDelay) {}
    double silentGapSeconds() const noexcept override { return gapSeconds; }
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        for (auto& h : history) h.prepare ((int) (2.0 * 2.0 * sr) + 8);
        reset();
    }
    void reset() noexcept override
    {
        for (auto& h : history) h.reset();
        for (auto& w : windows) w.reset();
        tone.reset();
        last[0] = last[1] = 0.0f;
    }
    void process (float* l, float* r, int n, const float* v, const Context& c) noexcept override
    {
        int length[2];
        for (int ch = 0; ch < 2; ++ch)
            length[ch] = (int) (std::clamp (fitToLine (delaySeconds (v, c, ch), 2.0), 0.05, 2.0) * sampleRate);
        gapSeconds = 2.0 * (double) std::max (length[0], length[1]) / sampleRate + 0.02;
        const float fb = std::clamp (v[3] * 0.01f, 0.0f, 0.9f);
        tone.set (v[4], v[5], sampleRate);
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                history[ch].push (sanitize (io[ch][i] + softLimit (fb * last[ch])));
                last[ch] = tone.process (ch, windows[ch].process (history[ch], length[ch]));
                io[ch][i] = last[ch];
            }
    }

private:
    static float softLimit (float x) noexcept { return x / std::sqrt (1.0f + 0.0625f * x * x); }
    fxblocks::History history[2];
    fxblocks::ReverseWindows windows[2];
    EchoTone tone;
    float last[2] {};
    double sampleRate = 48000.0, gapSeconds = 0.0;
};

// Multi Tap: a mono record path (input + feedback through the tone) read by two taps, each with its
// own time, level and equal-power pan. The feedback is the taps' sum, normalised by their levels so
// the loop gain never exceeds Feedback.
class MultiTapDelayUnit final : public Unit
{
public:
    MultiTapDelayUnit() : Unit (fx::Type::multiTapDelay) {}
    double silentGapSeconds() const noexcept override { return gapSeconds; }
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        history.prepare ((int) (2.05 * sr) + 8);
        reset();
    }
    void reset() noexcept override
    {
        history.reset();
        tone.reset();
        first = true;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float target[2] = { (float) (std::clamp ((double) v[0], 1.0, 2000.0) * 0.001 * sampleRate),
                                  (float) (std::clamp ((double) v[3], 1.0, 2000.0) * 0.001 * sampleRate) };
        gapSeconds = std::max (target[0], target[1]) / sampleRate + 0.02;
        if (first) { time[0] = target[0]; time[1] = target[1]; first = false; }
        const float g[2] = { std::clamp (v[1] * 0.01f, 0.0f, 1.0f), std::clamp (v[4] * 0.01f, 0.0f, 1.0f) };
        float panL[2], panR[2];
        for (int k = 0; k < 2; ++k)
        {
            const float a = (std::clamp (v[k == 0 ? 2 : 5], -100.0f, 100.0f) * 0.01f + 1.0f) * 0.78539816f;
            panL[k] = std::cos (a) * g[k];
            panR[k] = std::sin (a) * g[k];
        }
        const float fb = std::clamp (v[6] * 0.01f, 0.0f, 0.9f) / std::max (1.0f, g[0] + g[1]);
        tone.set (150.0f, v[7], sampleRate);
        const float ct = onePole (0.08, sampleRate);
        for (int i = 0; i < n; ++i)
        {
            float t[2];
            for (int k = 0; k < 2; ++k)
            {
                time[k] += (target[k] - time[k]) * ct;
                t[k] = history.read (time[k]);
            }
            history.push (sanitize (tone.process (0, 0.5f * (l[i] + r[i]) + softLimit (fb * (g[0] * t[0] + g[1] * t[1])))));
            l[i] = panL[0] * t[0] + panL[1] * t[1];
            r[i] = panR[0] * t[0] + panR[1] * t[1];
        }
    }

private:
    static float softLimit (float x) noexcept { return x / std::sqrt (1.0f + 0.0625f * x * x); }
    fxblocks::History history;
    EchoTone tone;
    float time[2] {};
    double sampleRate = 48000.0, gapSeconds = 0.0;
    bool first = true;
};

// ------------------------------------------------------------------------------------- Modulation (Phase 5-3)
// Rate / Sync: a Sync division other than Off sets the rate from the host tempo (one cycle per division).
inline double lfoHz (float hz, int sync, const Context& c) noexcept
{
    return sync > 0 ? std::max (c.bpm, 20.0) / 60.0 / fx::syncBeats (sync) : (double) hz;
}
// phase 0..1 -> -1..1 (Sine; Triangle and Square start at 0 rising like the sine; Square is softened)
inline float lfoShape (int shape, double ph) noexcept
{
    const double s = std::sin (6.283185307179586 * ph);
    if (shape == 1) return (float) (ph < 0.25 ? 4.0 * ph : ph < 0.75 ? 2.0 - 4.0 * ph : 4.0 * ph - 4.0);
    if (shape == 2) return (float) (std::tanh (5.0 * s) / std::tanh (5.0));
    return (float) s;
}
inline double wrap01 (double x) noexcept { return x - std::floor (x); }
inline float softClip (float x) noexcept { return x / std::sqrt (1.0f + 0.0625f * x * x); }

// Dimension: the mono sum goes through two short delays swept in opposite directions by one slow
// triangle, one per side, added to the dry signal. Mode 1..4 = deeper / a little faster. Width scales
// the difference between the sides.
class DimensionUnit final : public Unit
{
public:
    DimensionUnit() : Unit (fx::Type::dimension) {}
    void prepare (double sr, int) override { sampleRate = sr; history.prepare ((int) (0.03 * sr)); reset(); }
    void reset() noexcept override { history.reset(); phase = 0.0; }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        constexpr double rates[] = { 0.25, 0.3, 0.4, 0.5 }, depthsMs[] = { 0.6, 1.0, 1.5, 2.2 };
        const int mode = std::clamp ((int) v[0], 0, 3);
        const float width = std::clamp (v[1] * 0.01f, 0.0f, 1.0f);
        const float base = (float) (0.006 * sampleRate), depth = (float) (depthsMs[mode] * 0.001 * sampleRate);
        const double inc = rates[mode] / sampleRate;
        for (int i = 0; i < n; ++i)
        {
            history.push (sanitize (0.5f * (l[i] + r[i])));
            const float tri = lfoShape (1, phase);
            phase = wrap01 (phase + inc);
            const float a = history.read (base + depth * tri), b = history.read (base - depth * tri);
            // no inverted cross-feed: it pushed the L/R correlation below zero (phasey, poor in mono)
            const float mid = 0.5f * (a + b), side = 0.5f * (a - b) * width;
            l[i] = 0.75f * l[i] + 0.65f * (mid + side);
            r[i] = 0.75f * r[i] + 0.65f * (mid - side);
        }
    }

private:
    fxblocks::History history;
    double sampleRate = 48000.0, phase = 0.0;
};

// Flanger: per side, a delay of Delay x 2^(+-2 Depth) (0.05..40 ms) with feedback; the output is the
// delayed signal only (wet), so the slot's Mix (default 50 %) makes the comb notches.
class FlangerUnit final : public Unit
{
public:
    FlangerUnit() : Unit (fx::Type::flanger) {}
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        for (auto& h : history) h.prepare ((int) (0.05 * sr));
        reset();
    }
    void reset() noexcept override
    {
        for (auto& h : history) h.reset();
        phase = 0.0;
    }
    void process (float* l, float* r, int n, const float* v, const Context& c) noexcept override
    {
        const double inc = lfoHz (v[0], (int) v[1], c) / sampleRate;
        const float depth = std::clamp (v[2] * 0.01f, 0.0f, 1.0f) * 2.0f;
        const float fb = std::clamp (v[3] * 0.01f, -0.95f, 0.95f);
        const float manual = v[4] * 0.001f * (float) sampleRate;
        const double offset = std::clamp ((double) v[5], 0.0, 180.0) / 360.0;
        const float lo = (float) (0.00005 * sampleRate), hi = (float) (0.04 * sampleRate);
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            for (int ch = 0; ch < 2; ++ch)
            {
                const float lfo = (float) std::sin (6.283185307179586 * wrap01 (phase + (ch == 1 ? offset : 0.0)));
                const float d = std::clamp (manual * std::exp2 (depth * lfo), lo, hi);
                const float y = history[ch].read (d);
                history[ch].push (sanitize (io[ch][i] + softClip (fb * y)));
                io[ch][i] = y;
            }
            phase = wrap01 (phase + inc);
        }
    }

private:
    fxblocks::History history[2];
    double sampleRate = 48000.0, phase = 0.0;
};

// Phaser: 4..12 first-order all-pass stages per side, their corner swept Center x 2^(+-3 Depth),
// with feedback; wet only (the slot's 50 % Mix makes the notches). Coefficients follow every 8 samples.
class PhaserUnit final : public Unit
{
public:
    static constexpr int maxStages = 12;
    PhaserUnit() : Unit (fx::Type::phaser) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override
    {
        for (auto& ch : state)
            for (auto& z : ch) z = 0.0f;
        phase = 0.0;
        last[0] = last[1] = 0.0f;
        coef[0] = coef[1] = 0.0f;
        counter = 0;
    }
    void process (float* l, float* r, int n, const float* v, const Context& c) noexcept override
    {
        constexpr int stageCounts[] = { 4, 6, 8, 12 };
        const double inc = lfoHz (v[0], (int) v[1], c) / sampleRate;
        const float depth = std::clamp (v[2] * 0.01f, 0.0f, 1.0f) * 3.0f;
        const float fb = std::clamp (v[3] * 0.01f, 0.0f, 0.9f);
        const int stages = stageCounts[std::clamp ((int) v[4], 0, 3)];
        const float centre = v[5];
        const double offset = std::clamp ((double) v[6], 0.0, 180.0) / 360.0;
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            if (counter == 0)
                for (int ch = 0; ch < 2; ++ch)
                {
                    const float lfo = (float) std::sin (6.283185307179586 * wrap01 (phase + (ch == 1 ? offset : 0.0)));
                    const double hz = std::clamp ((double) centre * std::exp2 ((double) (depth * lfo)), 20.0, 0.45 * sampleRate);
                    const double t = std::tan (3.141592653589793 * hz / sampleRate);
                    coef[ch] = (float) ((t - 1.0) / (t + 1.0));
                }
            counter = (counter + 1) & 7;
            for (int ch = 0; ch < 2; ++ch)
            {
                float x = sanitize (io[ch][i] + softClip (fb * last[ch]));
                for (int s = 0; s < stages; ++s)
                {
                    const float y = coef[ch] * x + state[ch][s];
                    state[ch][s] = x - coef[ch] * y;
                    x = y;
                }
                last[ch] = x;
                io[ch][i] = x;
            }
            phase = wrap01 (phase + inc);
        }
    }

private:
    float state[2][maxStages] {}, last[2] {}, coef[2] {};
    double sampleRate = 48000.0, phase = 0.0;
    int counter = 0;
};

// Tremolo (gain 1 - Depth .. 1, per-side LFO offset = Stereo Phase) and Auto Pan (equal-power swing).
class TremoloUnit final : public Unit
{
public:
    explicit TremoloUnit (fx::Type t) : Unit (t) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override { phase = 0.0; }
    void process (float* l, float* r, int n, const float* v, const Context& c) noexcept override
    {
        const double inc = lfoHz (v[0], (int) v[1], c) / sampleRate;
        const float depth = std::clamp (v[2] * 0.01f, 0.0f, 1.0f);
        const int shape = (int) v[3];
        // Synced: the swing sits on the beat (phase 0 at each division of the song position, or of the
        // free beat clock while the host is stopped), not merely at the tempo's speed
        if (const int sync = (int) v[1]; sync > 0) phase = wrap01 (c.beat0 / fx::syncBeats (sync));
        if (type == fx::Type::autoPan)
        {
            for (int i = 0; i < n; ++i)
            {
                const float a = (depth * lfoShape (shape, phase) + 1.0f) * 0.78539816f;
                l[i] *= 1.41421356f * std::cos (a);
                r[i] *= 1.41421356f * std::sin (a);
                phase = wrap01 (phase + inc);
            }
            return;
        }
        const double offset = std::clamp ((double) v[4], 0.0, 180.0) / 360.0;
        for (int i = 0; i < n; ++i)
        {
            l[i] *= 1.0f - depth * 0.5f * (1.0f - lfoShape (shape, phase));
            r[i] *= 1.0f - depth * 0.5f * (1.0f - lfoShape (shape, wrap01 (phase + offset)));
            phase = wrap01 (phase + inc);
        }
    }

private:
    double sampleRate = 48000.0, phase = 0.0;
};

// Vibrato: a delay swept by a sine whose swing gives +-Depth cents at the rate:
// swing = (2^(cents/1200) - 1) / (2 pi rate), at most 12 ms (so slow rates get less than Depth).
class VibratoUnit final : public Unit
{
public:
    VibratoUnit() : Unit (fx::Type::vibrato) {}
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        for (auto& h : history) h.prepare ((int) (0.03 * sr));
        reset();
    }
    void reset() noexcept override
    {
        for (auto& h : history) h.reset();
        phase = 0.0;
        swing = -1.0f;
    }
    void process (float* l, float* r, int n, const float* v, const Context& c) noexcept override
    {
        const double hz = lfoHz (v[0], (int) v[1], c);
        const double inc = hz / sampleRate;
        const float target = (float) (std::min ((std::exp2 (std::clamp ((double) v[2], 0.0, 100.0) / 1200.0) - 1.0) / (6.283185307179586 * hz), 0.012) * sampleRate);
        if (swing < 0.0f) swing = target;
        const float sm = onePole (0.05, sampleRate);
        const double offset = std::clamp ((double) v[3], 0.0, 180.0) / 360.0;
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            swing += (target - swing) * sm;
            const float base = swing + 2.0f;
            for (int ch = 0; ch < 2; ++ch)
            {
                history[ch].push (sanitize (io[ch][i]));
                io[ch][i] = history[ch].read (base + swing * (float) std::sin (6.283185307179586 * wrap01 (phase + (ch == 1 ? offset : 0.0))));
            }
            phase = wrap01 (phase + inc);
        }
    }

private:
    fxblocks::History history[2];
    double sampleRate = 48000.0, phase = 0.0;
    float swing = -1.0f;
};

// Rotary: the mono sum is split at 800 Hz; the horn (high) and the drum (low) each rotate, seen by two
// virtual mics 90 degrees apart: Doppler (delay moves with the rotor's distance) and level change.
// Slow / Fast ramp with Acceleration (the heavier drum takes 2.5x as long).
class RotaryUnit final : public Unit
{
public:
    RotaryUnit() : Unit (fx::Type::rotary) {}
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        horn.prepare ((int) (0.01 * sr));
        drum.prepare ((int) (0.01 * sr));
        reset();
    }
    void reset() noexcept override
    {
        horn.reset();
        drum.reset();
        hornPhase = drumPhase = 0.0;
        hornHz = -1.0;
        split = 0.0f;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const bool fast = v[0] >= 0.5f;
        const double hornTarget = fast ? 6.7 : 0.8, drumTarget = fast ? 5.6 : 0.67;
        if (hornHz < 0.0) { hornHz = hornTarget; drumHz = drumTarget; }
        const double hornCoef = 1.0 - std::exp (-1.0 / (std::max (0.05, (double) v[1]) * sampleRate));
        const double drumCoef = 1.0 - std::exp (-1.0 / (std::max (0.05, (double) v[1] * 2.5) * sampleRate));
        const float balance = std::clamp (v[2] * 0.01f, 0.0f, 1.0f);
        const float hornGain = std::min (1.0f, 2.0f * balance), drumGain = std::min (1.0f, 2.0f * (1.0f - balance));
        const float width = std::clamp (v[3] * 0.01f, 0.0f, 1.0f);
        const float lp = onePole (1.0 / (2.0 * 3.141592653589793 * 800.0), sampleRate);
        const float base = (float) (0.002 * sampleRate);
        const float hornDoppler = (float) (0.00025 * sampleRate), drumDoppler = (float) (0.00008 * sampleRate);
        for (int i = 0; i < n; ++i)
        {
            hornHz += (hornTarget - hornHz) * hornCoef;
            drumHz += (drumTarget - drumHz) * drumCoef;
            const float m = sanitize (0.5f * (l[i] + r[i]));
            split += (m - split) * lp;
            drum.push (split);
            horn.push (m - split);
            float out[2];
            for (int mic = 0; mic < 2; ++mic)
            {
                const double micAngle = mic == 0 ? 0.0 : 0.25;
                const float ph = (float) std::cos (6.283185307179586 * wrap01 (hornPhase - micAngle)); // 1 = pointing at the mic
                const float pd = (float) std::cos (6.283185307179586 * wrap01 (drumPhase - micAngle));
                const float h = horn.read (base - hornDoppler * ph) * (1.0f + 0.35f * ph);
                const float d = drum.read (base - drumDoppler * pd) * (1.0f + 0.2f * pd);
                out[mic] = hornGain * h + drumGain * d;
            }
            const float mid = 0.5f * (out[0] + out[1]), side = 0.5f * (out[0] - out[1]) * width;
            l[i] = mid + side;
            r[i] = mid - side;
            hornPhase = wrap01 (hornPhase + hornHz / sampleRate);
            drumPhase = wrap01 (drumPhase + drumHz / sampleRate);
        }
    }

private:
    fxblocks::History horn, drum;
    double sampleRate = 48000.0, hornPhase = 0.0, drumPhase = 0.0, hornHz = -1.0, drumHz = 0.0;
    float split = 0.0f;
};

// Micro Pitch: left +Detune, right -Detune cents (fxblocks::PitchShifter, 80 ms window: at a few
// cents the taps cross very slowly), after Delay; Width scales the side difference. 50 % Mix doubles.
class MicroPitchUnit final : public Unit
{
public:
    MicroPitchUnit() : Unit (fx::Type::microPitch) {}
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        for (auto& h : history) h.prepare ((int) (0.15 * sr));
        reset();
    }
    void reset() noexcept override
    {
        for (auto& h : history) h.reset();
        for (auto& s : shifters) s.reset();
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float cents = std::clamp (v[0], 0.0f, 50.0f);
        const float ratio[2] = { std::exp2 (cents / 1200.0f), std::exp2 (-cents / 1200.0f) };
        // "Delay" is the shortest delay: the shifter reads a window that sweeps from Delay to Delay + 80 ms
        // (two crossfaded taps), so the doubled voice arrives Delay .. Delay + 80 ms late
        const float delay = 2.0f + std::clamp (v[1], 0.0f, 50.0f) * 0.001f * (float) sampleRate;
        const float width = std::clamp (v[2] * 0.01f, 0.0f, 1.0f);
        for (auto& s : shifters) s.setup (delay, (float) (0.08 * sampleRate));
        for (int i = 0; i < n; ++i)
        {
            history[0].push (sanitize (l[i]));
            history[1].push (sanitize (r[i]));
            const float a = shifters[0].process (history[0], ratio[0]), b = shifters[1].process (history[1], ratio[1]);
            const float mid = 0.5f * (a + b), side = 0.5f * (a - b) * width;
            l[i] = mid + side;
            r[i] = mid - side;
        }
    }

private:
    fxblocks::History history[2];
    fxblocks::PitchShifter shifters[2];
    double sampleRate = 48000.0;
};

// Frequency Shifter: single-sideband modulation. A pair of all-pass chains (O. Niemitalo's 90-degree
// phase-difference design, ~0.7 degree error over 20 Hz .. 20 kHz) gives the analytic signal, which
// is multiplied by a complex oscillator at Shift Hz: every partial moves by the same Hz (not a ratio).
// Mirror shifts the right side the other way; Feedback re-shifts the output (a barber-pole sweep).
class FreqShifterUnit final : public Unit
{
public:
    FreqShifterUnit() : Unit (fx::Type::freqShifter) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override
    {
        for (auto& h : hilbert) h.reset();
        phase = 0.0;
        last[0] = last[1] = 0.0f;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const double hz = std::clamp ((double) v[0], 0.0, 2000.0) * (v[1] >= 0.5f ? -1.0 : 1.0);
        const bool mirror = v[2] >= 0.5f;
        const float fb = std::clamp (v[3] * 0.01f, 0.0f, 0.9f);
        const double inc = hz / sampleRate;
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const double w = 6.283185307179586 * phase;
            const float c = (float) std::cos (w), s = (float) std::sin (w);
            for (int ch = 0; ch < 2; ++ch)
            {
                float re, im;
                hilbert[ch].process (sanitize (io[ch][i] + softClip (fb * last[ch])), re, im);
                // up: re cos + im sin (with this pair's sign of the 90-degree path); Mirror uses the conjugate (down)
                const float y = (ch == 1 && mirror) ? re * c - im * s : re * c + im * s;
                last[ch] = y;
                io[ch][i] = y;
            }
            phase = wrap01 (phase + inc);
        }
    }

private:
    struct Hilbert
    {
        static constexpr float a1[4] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
        static constexpr float a2[4] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
        float x1[4][2] {}, y1[4][2] {}, x2[4][2] {}, y2[4][2] {}, delayed = 0.0f;
        void reset() noexcept { *this = Hilbert {}; }
        static float section (float c, float x, float (&xs)[2], float (&ys)[2]) noexcept
        {
            const float y = c * (x + ys[1]) - xs[1];
            xs[1] = xs[0]; xs[0] = x;
            ys[1] = ys[0]; ys[0] = y;
            return y;
        }
        void process (float x, float& re, float& im) noexcept
        {
            float p = x, q = x;
            for (int k = 0; k < 4; ++k)
            {
                p = section (a1[k] * a1[k], p, x1[k], y1[k]);
                q = section (a2[k] * a2[k], q, x2[k], y2[k]);
            }
            re = delayed; // path 1 is one sample late relative to path 2
            delayed = p;
            im = q;
        }
    };
    Hilbert hilbert[2];
    double sampleRate = 48000.0, phase = 0.0;
    float last[2] {};
};

// ------------------------------------------------------------------------------------- Texture (Phase 5-4)
// 2x oversampling around a memoryless curve (the Phase 1 polyphase all-pass half-band pair,
// DSP/Voice/Halfband.h: 104 dB stop band, ~1.8 samples of low-frequency group delay, not reported).
struct Oversampled2x
{
    HalfbandInterpolator up;
    HalfbandDecimator down;
    void reset() noexcept { up.reset(); down.reset(); }
    template <typename Curve>
    float process (float x, Curve&& curve) noexcept
    {
        float a, b;
        up.process (x, a, b);
        return down.process (curve (a), curve (b));
    }
};

// one-pole DC blocker (~10 Hz): the asymmetric curves add an offset
struct DcBlock
{
    float x1 = 0.0f, y1 = 0.0f, r = 0.9987f;
    void prepare (double sr) noexcept { r = (float) std::exp (-2.0 * 3.141592653589793 * 10.0 / sr); }
    void reset() noexcept { x1 = y1 = 0.0f; }
    float process (float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x;
        y1 = y;
        return y;
    }
};

// Tube / Tape / Soft Clip / Wave Shaper: Drive (smoothed) into a curve at twice the rate, then Tone.
// Tube and Tape divide by the drive (unity for small signals); all three then match the input's loudness,
// so Drive changes the colour, not the level (otherwise the louder parts drop as Drive rises and hide the colour).
class SaturationUnit final : public Unit
{
public:
    explicit SaturationUnit (fx::Type t) : Unit (t) {}
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        for (auto& d : dc) d.prepare (sr);
        reset();
    }
    void reset() noexcept override
    {
        for (auto& o : os) o.reset();
        for (auto& d : dc) d.reset();
        for (auto& b : tone) b.reset();
        for (auto& b : bump) b.reset();
        drive = -1.0f;
        lastTone = lastBump = -1.0f;
        inPower = outPower = 0.0f;
        autoGain = -1.0f;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        using T = fx::Type;
        const float targetDrive = dbToGain (v[0]);
        if (drive < 0.0f) drive = targetDrive;
        const float sm = onePole (0.02, sampleRate);
        float toneHz = 20000.0f;
        float bias = 0.0f, ceiling = 1.0f;
        int shape = 0;
        if (type == T::tubeSaturation) { bias = std::clamp (v[1] * 0.01f, 0.0f, 1.0f) * 0.5f; toneHz = v[2]; }
        else if (type == T::tapeSaturation) { toneHz = v[1]; }
        else if (type == T::softClip) { ceiling = dbToGain (std::clamp (v[1], -12.0f, 0.0f)); }
        else { shape = std::clamp ((int) v[1], 0, 3); toneHz = v[2]; }
        if (std::abs (toneHz - lastTone) > 0.5f)
        {
            lastTone = toneHz;
            for (auto& b : tone) b.lowPass (sampleRate, std::min ((double) toneHz, 0.45 * sampleRate));
        }
        if (type == T::tapeSaturation && std::abs (v[2] - lastBump) > 0.01f)
        {
            lastBump = v[2];
            for (auto& b : bump) b.shelf (false, sampleRate, 90.0, v[2]);
        }
        const float tb = std::tanh (bias), slope0 = 1.0f - tb * tb;
        const float powerCoef = onePole (0.3, sampleRate), gainCoef = onePole (0.05, sampleRate);
        const bool matched = type != T::softClip;
        if (autoGain < 0.0f) // a static guess until the followers settle
            autoGain = type == T::waveShaper ? 1.0f / std::pow (std::max (1.0f, targetDrive), 0.8f) : 1.0f;
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            drive += (targetDrive - drive) * sm;
            if (matched) inPower += (0.5f * (l[i] * l[i] + r[i] * r[i]) - inPower) * powerCoef;
            const float g = drive;
            for (int ch = 0; ch < 2; ++ch)
            {
                float x = io[ch][i];
                if (type == T::tapeSaturation) x = bump[ch].process (x);
                float y;
                if (type == T::tubeSaturation)
                    y = os[ch].process (x, [&] (float u) { return (std::tanh (g * u + bias) - tb) / (g * slope0); });
                else if (type == T::tapeSaturation)
                    y = os[ch].process (x, [&] (float u) { const float w = g * u; return w / (g * std::sqrt (1.0f + w * w)); });
                else if (type == T::softClip)
                {
                    y = os[ch].process (x, [&] (float u) {
                        const float w = std::clamp (g * u / (1.5f * ceiling), -1.0f, 1.0f); // cubic: slope 1.5 at 0, flat at +-1
                        return ceiling * (1.5f * w - 0.5f * w * w * w);
                    });
                    y = std::clamp (y, -ceiling, ceiling); // the half-band filter rings a little past the knee
                }
                else
                    y = os[ch].process (x, [&] (float u) { return shapeCurve (shape, g * u); });
                if (type == T::tubeSaturation || (type == T::waveShaper && shape == 3)) y = dc[ch].process (y);
                if (type != T::softClip) y = tone[ch].process (y);
                io[ch][i] = y;
            }
            if (matched)
            {
                // auto gain: the output follows the input's loudness (300 ms power followers, at most +-12 dB),
                // so Drive changes the colour, not the level (the curves are bounded at 1)
                const float yl = l[i], yr = r[i];
                outPower += (0.5f * (yl * yl + yr * yr) - outPower) * powerCoef;
                if (inPower > 1.0e-7f && outPower > 1.0e-7f) // hold the gain through silence
                {
                    const float want = std::clamp (std::sqrt (inPower / outPower), 0.25f, 4.0f);
                    autoGain += (want - autoGain) * gainCoef;
                }
                l[i] = yl * autoGain;
                r[i] = yr * autoGain;
            }
        }
    }

private:
    static float shapeCurve (int shape, float u) noexcept
    {
        switch (shape)
        {
            case 1: return std::sin (1.5707963f * std::clamp (u, -64.0f, 64.0f));     // fold back past +-1
            case 2: return std::clamp (u, -1.0f, 1.0f);
            case 3: return u >= 0.0f ? std::tanh (u) : 0.6f * std::tanh (1.6f * u); // asymmetric (even harmonics)
            default: return std::tanh (u);
        }
    }
    Oversampled2x os[2];
    DcBlock dc[2];
    Biquad tone[2], bump[2];
    double sampleRate = 48000.0;
    float drive = -1.0f, lastTone = -1.0f, lastBump = -1.0f, inPower = 0.0f, outPower = 0.0f, autoGain = -1.0f;
};

// Exciter: the band above Frequency (2nd-order high-pass) is normalised by its own envelope and driven
// into a curve at twice the rate, so the harmonics keep the same proportion at any level (a quiet pad
// gets them too); only the new harmonics (curve minus its linear part, high-passed again, scaled back
// by the envelope) are added to the signal.
class ExciterUnit final : public Unit
{
public:
    ExciterUnit() : Unit (fx::Type::exciter) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override
    {
        for (auto& o : os) o.reset();
        for (auto& b : band) b.reset();
        for (auto& b : post) b.reset();
        lastHz = -1.0f;
        env[0] = env[1] = 0.0f;
        corr[0] = corr[1] = power[0] = power[1] = 0.0f;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        if (std::abs (v[0] - lastHz) > 0.5f)
        {
            lastHz = v[0];
            for (int ch = 0; ch < 2; ++ch)
            {
                band[ch].highPass (sampleRate, v[0]);
                post[ch].highPass (sampleRate, v[0]);
            }
        }
        const float amount = std::clamp (v[1] * 0.01f, 0.0f, 1.0f) * 2.0f;
        const bool even = v[2] < 0.5f;
        constexpr float k = 2.5f;
        const float envCoef = onePole (0.01, sampleRate);
        const float fitCoef = onePole (0.05, 2.0 * sampleRate); // (runs at the oversampled rate)
        constexpr float harmonicGain = 3.0f;                    // the harmonics alone are about 0.1-0.2 x the band
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                const float h = band[ch].process (io[ch][i]);
                env[ch] += (std::abs (h) - env[ch]) * envCoef;
                const float scale = env[ch] + 1.0e-5f;
                float& cu = corr[ch];
                float& uu = power[ch];
                float e = os[ch].process (h / scale, [&] (float u) {
                    const float w = k * u;
                    const float curved = even ? (std::tanh (w + 0.4f) - 0.37994896f) / (k * 0.85564143f) : std::tanh (w) / k;
                    // Only the new harmonics: take out the part of the curve's output that is still the band
                    // itself (its running best-fit gain). Subtracting the band at full level instead, as before,
                    // left about -0.7 x band and so cut the original highs.
                    cu += (curved * u - cu) * fitCoef;
                    uu += (u * u - uu) * fitCoef;
                    return curved - (cu / (uu + 1.0e-9f)) * u;
                });
                e = post[ch].process (e * scale);
                io[ch][i] += amount * harmonicGain * e;
            }
    }

private:
    Oversampled2x os[2];
    Biquad band[2], post[2];
    double sampleRate = 48000.0;
    float lastHz = -1.0f, env[2] {}, corr[2] {}, power[2] {};
};

// Bit Crusher: hold every Downsample-th sample, quantise to 2^(Bits - 1) steps (Bits is continuous),
// then a Tone low-pass to tame the top if wanted.
class BitCrusherUnit final : public Unit
{
public:
    BitCrusherUnit() : Unit (fx::Type::bitCrusher) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override
    {
        held[0] = held[1] = 0.0f;
        counter = 0.0f;
        for (auto& b : tone) b.reset();
        lastTone = -1.0f;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float steps = std::exp2 (std::clamp (v[0], 1.0f, 24.0f) - 1.0f);
        const float hold = std::clamp (v[1], 1.0f, 32.0f);
        if (std::abs (v[2] - lastTone) > 0.5f)
        {
            lastTone = v[2];
            for (auto& b : tone) b.lowPass (sampleRate, std::min ((double) v[2], 0.45 * sampleRate));
        }
        const bool filtered = v[2] < 19900.0f;
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            counter -= 1.0f;
            const bool take = counter <= 0.0f;
            if (take) counter += hold;
            for (int ch = 0; ch < 2; ++ch)
            {
                if (take) held[ch] = std::round (std::clamp (io[ch][i], -1.0f, 1.0f) * steps) / steps;
                io[ch][i] = filtered ? tone[ch].process (held[ch]) : held[ch];
            }
        }
    }

private:
    Biquad tone[2];
    double sampleRate = 48000.0;
    float held[2] {}, counter = 0.0f, lastTone = -1.0f;
};

// Lo-Fi: 150 Hz high-pass and a Tone low-pass (a small speaker / old record), a little saturation,
// Wobble (slow pitch drift and flutter, both sides together), and hiss / crackle scaled by an
// envelope of the input, so they stop when the music stops (the slot can go idle).
class LofiUnit final : public Unit
{
public:
    LofiUnit() : Unit (fx::Type::lofi) {}
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        for (auto& h : history) h.prepare ((int) (0.01 * sr));
        reset();
    }
    void reset() noexcept override
    {
        for (auto& h : history) h.reset();
        for (auto& b : low) b.reset();
        for (auto& b : high) b.reset();
        env = 0.0f;
        crackle = 0.0f;
        seed = 0x1234567u;
        wobblePhase = flutterPhase = 0.0;
        lastTone = -1.0f;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        if (std::abs (v[0] - lastTone) > 0.5f)
        {
            lastTone = v[0];
            for (auto& b : low) b.lowPass (sampleRate, std::min ((double) v[0], 0.45 * sampleRate));
            for (auto& b : high) b.highPass (sampleRate, 150.0);
        }
        const float wobble = std::clamp (v[1] * 0.01f, 0.0f, 1.0f);
        const float noise = std::clamp (v[2] * 0.01f, 0.0f, 1.0f) * 0.06f;
        const float crackleRate = std::clamp (v[3] * 0.01f, 0.0f, 1.0f) * (float) (30.0 / sampleRate);
        const float attack = onePole (0.005, sampleRate), release = onePole (0.3, sampleRate), crackleDecay = (float) std::exp (-1.0 / (0.0004 * sampleRate));
        const float base = (float) (0.003 * sampleRate), swing = wobble * (float) (0.0015 * sampleRate), flutter = wobble * (float) (0.00008 * sampleRate);
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const float level = std::max (std::abs (l[i]), std::abs (r[i]));
            env += (level - env) * (level > env ? attack : release);
            const float d = base + swing * (float) std::sin (6.283185307179586 * wobblePhase) + flutter * (float) std::sin (6.283185307179586 * flutterPhase);
            wobblePhase = wrap01 (wobblePhase + 0.55 / sampleRate);
            flutterPhase = wrap01 (flutterPhase + 7.0 / sampleRate);
            if (random01() < crackleRate) crackle += (random01() - 0.5f) * 2.0f * 0.4f;
            crackle *= crackleDecay;
            for (int ch = 0; ch < 2; ++ch)
            {
                history[ch].push (sanitize (io[ch][i]));
                float y = history[ch].read (d);
                y = std::tanh (1.3f * y) / 1.3f;
                y += env * (noise * (random01() - 0.5f) * 2.0f + crackle);
                io[ch][i] = low[ch].process (high[ch].process (y));
            }
        }
    }

private:
    float random01() noexcept
    {
        seed = seed * 1664525u + 1013904223u;
        return (float) (seed >> 8) / 16777216.0f;
    }
    fxblocks::History history[2];
    Biquad low[2], high[2];
    double sampleRate = 48000.0, wobblePhase = 0.0, flutterPhase = 0.0;
    float env = 0.0f, crackle = 0.0f, lastTone = -1.0f;
    std::uint32_t seed = 0x1234567u;
};

// Resonator: four constant-peak band-passes at the note's partials (Q from Decay = T60), weighted by
// Brightness (each higher partial x 0.25..1), summed and level-normalised.
class ResonatorUnit final : public Unit
{
public:
    ResonatorUnit() : Unit (fx::Type::resonator) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override
    {
        for (auto& ch : bands)
            for (auto& b : ch) b.reset();
        last[0] = last[1] = last[2] = last[3] = last[4] = -1.0f;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        constexpr float ratios[3][4] = { { 1.0f, 2.0f, 3.0f, 4.0f }, { 1.0f, 2.0f, 4.0f, 8.0f }, { 1.0f, 1.5f, 2.0f, 3.0f } };
        const int structure = std::clamp ((int) v[4], 0, 2);
        const float brightness = 0.25f + 0.75f * std::clamp (v[3] * 0.01f, 0.0f, 1.0f);
        if (! sameParams (v, last))
        {
            for (int k = 0; k < 5; ++k) last[k] = v[k];
            const int midi = std::clamp ((int) v[0], 0, 11) + 12 * (std::clamp ((int) v[1], 0, 5) + 2); // octave 1 = C1 = MIDI 24
            const double f0 = 440.0 * std::exp2 ((midi - 69) / 12.0);
            const double t60 = std::clamp ((double) v[2], 0.05, 5.0);
            for (int k = 0; k < 4; ++k)
            {
                const double f = std::min (f0 * ratios[structure][k], 0.45 * sampleRate);
                const double q = std::clamp (3.141592653589793 * f * t60 / std::log (1000.0), 0.7, 2000.0);
                for (int ch = 0; ch < 2; ++ch) bands[ch][k].bandPass (sampleRate, f, q);
                weight[k] = std::pow (brightness, (float) k);
            }
            float sum = 0.0f;
            for (float w : weight) sum += w;
            for (float& w : weight) w *= 2.0f / sum;
        }
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                const float x = io[ch][i];
                float y = 0.0f;
                for (int k = 0; k < 4; ++k) y += weight[k] * bands[ch][k].process (x);
                io[ch][i] = softClip (y);
            }
    }

private:
    static bool sameParams (const float* v, const float* last) noexcept
    {
        for (int k = 0; k < 5; ++k)
            if (std::abs (v[k] - last[k]) > 1.0e-6f) return false;
        return true;
    }
    Biquad bands[2][4];
    float weight[4] {}, last[5] {};
    double sampleRate = 48000.0;
};

// Comb Filter: a feedback comb tuned to Frequency (a damped one-pole in the loop); the right side is
// tuned up to 3 % higher by Spread. Output normalised by sqrt(1 - feedback^2) (unity for noise); wet only.
class CombFilterUnit final : public Unit
{
public:
    CombFilterUnit() : Unit (fx::Type::combFilter) {}
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        for (auto& h : history) h.prepare ((int) (sr / 20.0) + 8);
        reset();
    }
    void reset() noexcept override
    {
        for (auto& h : history) h.reset();
        damp[0] = damp[1] = 0.0f;
        first = true;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float spread = std::clamp (v[3] * 0.01f, 0.0f, 1.0f) * 0.03f;
        const float target[2] = { (float) (sampleRate / std::clamp ((double) v[0], 20.0, 5000.0)),
                                  (float) (sampleRate / (std::clamp ((double) v[0], 20.0, 5000.0) * (1.0 + spread))) };
        if (first) { time[0] = target[0]; time[1] = target[1]; first = false; }
        const float fb = std::clamp (v[1] * 0.01f, -0.95f, 0.95f);
        const float lp = 1.0f - 0.9f * std::clamp (v[2] * 0.01f, 0.0f, 1.0f);
        const float norm = std::sqrt (1.0f - fb * fb);
        const float ct = onePole (0.03, sampleRate);
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
            for (int ch = 0; ch < 2; ++ch)
            {
                time[ch] += (target[ch] - time[ch]) * ct;
                const float y = history[ch].read (time[ch]);
                damp[ch] += (y - damp[ch]) * lp;
                history[ch].push (sanitize (io[ch][i] + softClip (fb * damp[ch])));
                io[ch][i] = y * norm;
            }
    }

private:
    fxblocks::History history[2];
    float time[2] {}, damp[2] {};
    double sampleRate = 48000.0;
    bool first = true;
};

// Formant Filter: three constant-peak band-passes at the vowel's formants (A, E, I, O, U at Vowel
// 0, 25, 50, 75, 100 %, linearly morphed), moved by Shift semitones; Resonance sets their Q (4..20).
// How much of a sound the narrow bands pass depends on the sound, so the output follows the input's
// loudness (300 ms power followers, -12 .. +18 dB).
class FormantFilterUnit final : public Unit
{
public:
    FormantFilterUnit() : Unit (fx::Type::formantFilter) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override
    {
        for (auto& ch : bands)
            for (auto& b : ch) b.reset();
        counter = 0;
        inPower = outPower = 0.0f;
        gain = 4.0f;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        constexpr float formants[5][3] = { { 800, 1150, 2900 }, { 400, 1600, 2700 }, { 300, 2100, 2950 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
        constexpr float gains[3] = { 1.0f, 0.56f, 0.32f }; // 0, -5, -10 dB
        const float pos = std::clamp (v[0] * 0.01f, 0.0f, 1.0f) * 4.0f;
        const int a = std::min (3, (int) pos);
        const float t = pos - (float) a;
        const float shift = std::exp2 (std::clamp (v[1], -12.0f, 12.0f) / 12.0f);
        const double q = 4.0 + 16.0 * std::clamp ((double) v[2] * 0.01, 0.0, 1.0);
        const float powerCoef = onePole (0.3, sampleRate), gainCoef = onePole (0.05, sampleRate);
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            inPower += (0.5f * (l[i] * l[i] + r[i] * r[i]) - inPower) * powerCoef;
            if (counter == 0) // coefficients follow every 32 samples
                for (int k = 0; k < 3; ++k)
                {
                    const double f = std::min ((double) ((formants[a][k] * (1.0f - t) + formants[a + 1][k] * t) * shift), 0.45 * sampleRate);
                    for (int ch = 0; ch < 2; ++ch) bands[ch][k].bandPass (sampleRate, f, q);
                }
            counter = (counter + 1) & 31;
            for (int ch = 0; ch < 2; ++ch)
            {
                const float x = io[ch][i];
                float y = 0.0f;
                for (int k = 0; k < 3; ++k) y += gains[k] * bands[ch][k].process (x);
                io[ch][i] = y;
            }
            outPower += (0.5f * (l[i] * l[i] + r[i] * r[i]) - outPower) * powerCoef;
            if (inPower > 1.0e-7f && outPower > 1.0e-9f) // hold the gain through silence
                gain += (std::clamp (std::sqrt (inPower / outPower), 0.25f, 8.0f) - gain) * gainCoef;
            l[i] *= gain;
            r[i] *= gain;
        }
    }

private:
    float inPower = 0.0f, outPower = 0.0f, gain = 4.0f;
    Biquad bands[2][3];
    double sampleRate = 48000.0;
    int counter = 0;
};

// ------------------------------------------------------------------------------------- EQ
// Coefficients follow the parameters every 32 samples from one-pole smoothed values (no zipper on
// automation / modulation).
class ParametricEqUnit final : public Unit
{
public:
    ParametricEqUnit() : Unit (fx::Type::parametricEq) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override
    {
        for (auto& ch : bq) for (auto& b : ch) b.reset();
        first = true;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float c = onePole (0.03, sampleRate / sub);
        for (int start = 0; start < n; start += sub)
        {
            for (int k = 0; k < 8; ++k) cur[k] = first ? v[k] : cur[k] + (v[k] - cur[k]) * c;
            first = false;
            for (auto& ch : bq)
            {
                ch[0].shelf (false, sampleRate, cur[0], cur[1]);
                ch[1].peak (sampleRate, cur[2], cur[4], cur[3]);
                ch[2].shelf (true, sampleRate, cur[5], cur[6]);
                ch[3].highPass (sampleRate, cur[7]);
            }
            const bool lowCut = cur[7] > 10.5f;
            const int end = std::min (n, start + sub);
            for (int i = start; i < end; ++i)
            {
                float x[2] = { l[i], r[i] };
                for (int ch = 0; ch < 2; ++ch)
                {
                    float y = bq[ch][2].process (bq[ch][1].process (bq[ch][0].process (x[ch])));
                    if (lowCut) y = bq[ch][3].process (y);
                    x[ch] = y;
                }
                l[i] = x[0];
                r[i] = x[1];
            }
        }
    }

private:
    static constexpr int sub = 32;
    double sampleRate = 48000.0;
    Biquad bq[2][4];
    float cur[8] {};
    bool first = true;
};

class TiltEqUnit final : public Unit
{
public:
    TiltEqUnit() : Unit (fx::Type::tiltEq) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override
    {
        for (auto& ch : bq) for (auto& b : ch) b.reset();
        first = true;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float c = onePole (0.03, sampleRate / sub);
        for (int start = 0; start < n; start += sub)
        {
            tilt = first ? v[0] : tilt + (v[0] - tilt) * c;
            pivot = first ? v[1] : pivot + (v[1] - pivot) * c;
            first = false;
            // half the tilt down below the pivot, half up above: 0 dB at the pivot, +-tilt/2 at the ends
            for (auto& ch : bq)
            {
                ch[0].shelf (false, sampleRate, pivot, -0.5 * tilt, 0.5);
                ch[1].shelf (true, sampleRate, pivot, 0.5 * tilt, 0.5);
            }
            const int end = std::min (n, start + sub);
            for (int i = start; i < end; ++i)
            {
                l[i] = bq[0][1].process (bq[0][0].process (l[i]));
                r[i] = bq[1][1].process (bq[1][0].process (r[i]));
            }
        }
    }

private:
    static constexpr int sub = 32;
    double sampleRate = 48000.0;
    Biquad bq[2][2];
    float tilt = 0.0f, pivot = 1000.0f;
    bool first = true;
};

// ------------------------------------------------------------------------------------- Dynamics
// Compressor: feed-forward, stereo-linked peak detector, soft knee, makeup gain.
class CompressorUnit final : public Unit
{
public:
    CompressorUnit() : Unit (fx::Type::compressor) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override { envDb = -120.0f; makeupNow = -1000.0f; }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float thr = v[0], ratio = std::max (1.0f, v[1]), knee = std::max (0.0f, v[4]);
        const float att = onePole (v[2] * 0.001, sampleRate), rel = onePole (v[3] * 0.001, sampleRate);
        const float slope = 1.0f - 1.0f / ratio;
        const float sm = onePole (0.02, sampleRate);
        if (makeupNow < -999.0f) makeupNow = v[5];
        for (int i = 0; i < n; ++i)
        {
            const float peak = std::max (std::abs (l[i]), std::abs (r[i]));
            const float inDb = 20.0f * std::log10 (std::max (peak, 1.0e-6f));
            envDb += (inDb > envDb ? att : rel) * (inDb - envDb);
            const float over = envDb - thr;
            float grDb = 0.0f;
            if (knee > 0.0f && std::abs (over) <= 0.5f * knee)
                grDb = -slope * (over + 0.5f * knee) * (over + 0.5f * knee) / (2.0f * knee);
            else if (over > 0.0f)
                grDb = -slope * over;
            makeupNow += (v[5] - makeupNow) * sm;
            const float g = dbToGain (grDb + makeupNow);
            l[i] *= g;
            r[i] *= g;
        }
    }

private:
    double sampleRate = 48000.0;
    float envDb = -120.0f, makeupNow = -1000.0f;
};

// Limiter: 1.5 ms look-ahead. Gain = moving average (over the look-ahead) of the sliding minimum of
// the required gain, so it reaches the required value before the peak leaves the delay line; release
// is a one-pole; a final clamp at the ceiling guarantees the output bound. Latency = look-ahead.
class LimiterUnit final : public Unit
{
public:
    LimiterUnit() : Unit (fx::Type::limiter) {}
    void prepare (double sr, int maxBlock) override
    {
        sampleRate = sr;
        look = std::max (1, fx::latencySamples (fx::Type::limiter, sr));
        for (auto& d : delay) d.assign ((size_t) look + 1, 0.0f);
        for (auto& d : dryDelay) d.assign ((size_t) look + 1, 0.0f);
        dqVal.assign ((size_t) look + 2, 1.0f);
        dqPos.assign ((size_t) look + 2, 0);
        avgRing.assign ((size_t) look, 1.0f);
        (void) maxBlock;
        reset();
    }
    void reset() noexcept override
    {
        for (auto& d : dryDelay) std::fill (d.begin(), d.end(), 0.0f);
        dryPos = 0;
        resetWet();
    }
    void resetWet() noexcept override
    {
        for (auto& d : delay) std::fill (d.begin(), d.end(), 0.0f);
        std::fill (avgRing.begin(), avgRing.end(), 1.0f);
        pos = 0; avgPos = 0; avgSum = (double) look; env = 1.0f;
        dqHead = dqTail = 0; counter = 0;
    }
    int latency() const noexcept override { return look; }
    void delayDry (float* l, float* r, int n) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            const float ol = dryDelay[0][(size_t) dryPos], orr = dryDelay[1][(size_t) dryPos];
            dryDelay[0][(size_t) dryPos] = l[i];
            dryDelay[1][(size_t) dryPos] = r[i];
            dryPos = (dryPos + 1) % look;
            l[i] = ol; r[i] = orr;
        }
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float ceiling = dbToGain (std::min (0.0f, v[0]));
        const float rel = onePole (v[1] * 0.001, sampleRate);
        const int cap = look + 2;
        for (int i = 0; i < n; ++i)
        {
            const float peak = std::max (std::abs (l[i]), std::abs (r[i]));
            const float req = peak > ceiling ? ceiling / peak : 1.0f;
            // sliding minimum over the last look + 1 required gains (monotonic queue in a ring)
            while (dqHead != dqTail && dqVal[(size_t) ((dqTail - 1 + cap) % cap)] >= req) dqTail = (dqTail - 1 + cap) % cap;
            dqVal[(size_t) dqTail] = req;
            dqPos[(size_t) dqTail] = counter;
            dqTail = (dqTail + 1) % cap;
            while (dqPos[(size_t) dqHead] + (long long) look < counter) dqHead = (dqHead + 1) % cap;
            const float m = dqVal[(size_t) dqHead];
            ++counter;
            // moving average of the minimum over `look` samples
            avgSum += (double) m - (double) avgRing[(size_t) avgPos];
            avgRing[(size_t) avgPos] = m;
            avgPos = (avgPos + 1) % look;
            const float g = (float) (avgSum / (double) look);
            env = g < env ? g : env + (g - env) * rel;
            // delay the audio by `look` samples
            const float dl = delay[0][(size_t) pos], dr = delay[1][(size_t) pos];
            delay[0][(size_t) pos] = l[i];
            delay[1][(size_t) pos] = r[i];
            pos = (pos + 1) % look;
            l[i] = std::clamp (dl * env, -ceiling, ceiling);
            r[i] = std::clamp (dr * env, -ceiling, ceiling);
        }
    }

private:
    double sampleRate = 48000.0;
    int look = 72;
    std::vector<float> delay[2], dryDelay[2], dqVal, avgRing;
    std::vector<long long> dqPos;
    int pos = 0, dryPos = 0, avgPos = 0, dqHead = 0, dqTail = 0;
    long long counter = 0;
    double avgSum = 0.0;
    float env = 1.0f;
};
// ============================================================================ Phase 5-5 dynamics / rhythm

// Transient Shaper: two envelope ratios, independent of the level. A level detector (peak, 0.5 ms
// attack / 30 ms release, then 2 ms smoothing against the ripple) feeds both: Attack = level over a
// copy that rises in Speed (> 1 while a note starts); Sustain = a copy that falls in 8 x Speed over
// the level (> 1 while a note decays). A steady tone gives 1 / 1, so it passes at unity.
// Gain = ratioA^(attack k) x ratioS^(sustain k), -18 .. +15.6 dB.
class TransientShaperUnit final : public Unit
{
public:
    TransientShaperUnit() : Unit (fx::Type::transientShaper) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override { peakLevel = level = slow = hold = 0.0f; gainNow = 1.0f; }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float attack = std::clamp (v[0] * 0.01f, -1.0f, 1.0f), sustain = std::clamp (v[1] * 0.01f, -1.0f, 1.0f);
        const double speed = std::clamp ((double) v[2], 5.0, 100.0) * 0.001;
        const float quick = onePole (0.0005, sampleRate), fall = onePole (0.03, sampleRate), ripple = onePole (0.002, sampleRate);
        const float rise = onePole (speed, sampleRate), holdFall = onePole (speed * 8.0, sampleRate), gainCoef = onePole (0.0005, sampleRate);
        constexpr float eps = 1.0e-5f, k = 0.7f;
        for (int i = 0; i < n; ++i)
        {
            const float x = std::max (std::abs (l[i]), std::abs (r[i]));
            peakLevel += (x - peakLevel) * (x > peakLevel ? quick : fall);
            level += (peakLevel - level) * ripple;
            slow = level > slow ? slow + (level - slow) * rise : level;        // rises late, falls with the level
            hold = level > hold ? level : hold + (level - hold) * holdFall;    // rises with the level, falls late
            const float ra = (level + eps) / (slow + eps), rs = (hold + eps) / (level + eps);
            const float g = std::clamp (std::pow (ra, attack * k) * std::pow (rs, sustain * k), 0.125f, 6.0f);
            gainNow += (g - gainNow) * gainCoef;
            l[i] *= gainNow;
            r[i] *= gainNow;
        }
    }

private:
    double sampleRate = 48000.0;
    float peakLevel = 0.0f, level = 0.0f, slow = 0.0f, hold = 0.0f, gainNow = 1.0f;
};

// Trance Gate / Volume Shaper: the slot's pattern (FxData) on the beat clock. Steps of Rate, Steps of
// them per cycle. Gate: each step opens to its level for Gate Length of the step. Shaper: a curve
// through the step values (each step ramps to the next, bent by Curve). Depth scales the cut, and
// Smoothing is a one-pole on the gain (a share of the step time).
class PatternUnit final : public Unit
{
public:
    explicit PatternUnit (fx::Type t) : Unit (t) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override { gainNow = -1.0f; }
    void process (float* l, float* r, int n, const float* v, const Context& c) noexcept override
    {
        const bool gate = type == fx::Type::tranceGate;
        const double stepBeats = fx::patternStepBeats ((int) v[0]);
        const int length = std::clamp ((int) std::lround (v[1]), 1, fx::maxPatternSteps);
        const float depth = std::clamp (v[2] * 0.01f, 0.0f, 1.0f);
        const float shape = gate ? std::clamp (v[3] * 0.01f, 0.1f, 1.0f) : std::clamp (v[3] * 0.01f, -1.0f, 1.0f);
        const double stepSeconds = stepBeats * 60.0 / std::max (c.bpm, 20.0);
        const float coef = onePole (0.0005 + (double) std::clamp (v[4] * 0.01f, 0.0f, 1.0f) * (gate ? 0.5 : 0.25) * stepSeconds, sampleRate);
        const auto& steps = fx::stepsFor (c.pattern, type);
        const double dBeat = c.beatsPerSample();
        for (int i = 0; i < n; ++i)
        {
            const double pos = (c.beat0 + (double) i * dBeat) / stepBeats; // may be negative (count-in, pre-roll)
            const double whole = std::floor (pos);
            const int k = (int) ((((std::int64_t) whole % length) + length) % length);
            const float frac = (float) (pos - whole);
            float level;
            if (gate)
                level = frac < shape ? steps[(size_t) k] : 0.0f;
            else
            {
                const float a = steps[(size_t) k], b = steps[(size_t) ((k + 1) % length)];
                // Curve > 0: slow start, fast end; < 0: fast start, slow end
                const float t = shape >= 0.0f ? std::pow (frac, 1.0f + 3.0f * shape) : 1.0f - std::pow (1.0f - frac, 1.0f - 3.0f * shape);
                level = a + (b - a) * t;
            }
            const float target = 1.0f - depth * (1.0f - level);
            if (gainNow < 0.0f) gainNow = target;
            gainNow += (target - gainNow) * coef;
            l[i] *= gainNow;
            r[i] *= gainNow;
        }
    }

private:
    double sampleRate = 48000.0;
    float gainNow = -1.0f;
};

// Sidechain Ducker: External follows the sidechain input (peak follower with Attack / Release; full
// depth 12 dB above Threshold). Internal ducks at every Internal Rate division of the beat clock and
// recovers over Release (5 % of the dip left after it). Auto = External when the host feeds a sidechain, otherwise Internal;
// External without a sidechain passes the signal unchanged (an explicit bypass, SPEC §8).
class DuckerUnit final : public Unit
{
public:
    DuckerUnit() : Unit (fx::Type::sidechainDucker) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override { env = 0.0f; gainNow = 1.0f; }
    void process (float* l, float* r, int n, const float* v, const Context& c) noexcept override
    {
        const int source = std::clamp ((int) v[0], 0, 2);
        const float depth = std::clamp (v[1] * 0.01f, 0.0f, 1.0f);
        const double att = std::clamp ((double) v[2], 0.1, 100.0) * 0.001, rel = std::clamp ((double) v[3], 10.0, 2000.0) * 0.001;
        const float threshold = std::clamp (v[4], -60.0f, 0.0f);
        const bool haveSide = c.sideL != nullptr && c.sideR != nullptr;
        const bool external = source == 1 || (source == 0 && haveSide);
        const float smooth = onePole (0.0005, sampleRate);
        if (external && ! haveSide)
        {
            for (int i = 0; i < n; ++i) // no sidechain: return to unity and pass the signal
            {
                gainNow += (1.0f - gainNow) * smooth;
                l[i] *= gainNow;
                r[i] *= gainNow;
            }
            return;
        }
        const float up = onePole (att, sampleRate), down = onePole (rel, sampleRate);
        const double rateBeats = fx::duckRateBeats ((int) v[5]), secondsPerBeat = 60.0 / std::max (c.bpm, 20.0), dBeat = c.beatsPerSample();
        for (int i = 0; i < n; ++i)
        {
            float amount;
            if (external)
            {
                const float x = std::max (std::abs (c.sideL[i]), std::abs (c.sideR[i]));
                env += (x - env) * (x > env ? up : down);
                const float overDb = 20.0f * std::log10 (env + 1.0e-9f) - threshold;
                amount = std::clamp (overDb / 12.0f, 0.0f, 1.0f);
            }
            else
            {
                const double beat = c.beat0 + (double) i * dBeat; // may be negative (count-in, pre-roll)
                const double t = (beat - std::floor (beat / rateBeats) * rateBeats) * secondsPerBeat; // seconds since the division
                amount = t < att ? (float) (t / att) : (float) std::exp (-3.0 * (t - att) / rel); // 5 % left after Release
            }
            const float g = 1.0f - depth * amount;
            gainNow += (g - gainNow) * smooth;
            l[i] *= gainNow;
            r[i] *= gainNow;
        }
    }

private:
    double sampleRate = 48000.0;
    float env = 0.0f, gainNow = 1.0f;
};

// Envelope Filter: a peak follower of the input (+ Sensitivity) maps -40..0 dBFS to 0..1, which moves
// the cutoff by Range (100 % = +5 octaves; negative = downwards). Zero-delay-feedback state-variable
// filter (Low / Band / High Pass; Band Pass at 0 dB peak), coefficients every 8 samples.
class EnvelopeFilterUnit final : public Unit
{
public:
    EnvelopeFilterUnit() : Unit (fx::Type::envelopeFilter) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override
    {
        env = 0.0f;
        for (auto& s : ic) s = 0.0f;
        counter = 0;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const int mode = std::clamp ((int) v[0], 0, 2);
        const float base = std::clamp (v[1], 20.0f, 20000.0f), range = std::clamp (v[2] * 0.01f, -1.0f, 1.0f) * 5.0f;
        const float sens = dbToGain (std::clamp (v[3], -24.0f, 24.0f));
        const float k = 2.0f * (1.0f - 0.95f * std::clamp (v[4] * 0.01f, 0.0f, 1.0f)); // 1/Q: 2 .. 0.1
        const float up = onePole (std::clamp ((double) v[5], 1.0, 200.0) * 0.001, sampleRate);
        const float down = onePole (std::clamp ((double) v[6], 10.0, 2000.0) * 0.001, sampleRate);
        const float nyq = (float) (0.45 * sampleRate);
        float* io[2] = { l, r };
        for (int i = 0; i < n; ++i)
        {
            const float x = std::max (std::abs (l[i]), std::abs (r[i])) * sens;
            env += (x - env) * (x > env ? up : down);
            if (counter-- <= 0)
            {
                counter = 7;
                const float amount = std::clamp ((20.0f * std::log10 (env + 1.0e-9f) + 40.0f) / 40.0f, 0.0f, 1.0f);
                const float fc = std::clamp (base * std::exp2 (range * amount), 20.0f, nyq);
                const float g = std::tan (3.14159265f * fc / (float) sampleRate);
                a1 = 1.0f / (1.0f + g * (g + k));
                a2 = g * a1;
                a3 = g * a2;
            }
            for (int ch = 0; ch < 2; ++ch)
            {
                float& s1 = ic[(size_t) ch * 2];
                float& s2 = ic[(size_t) ch * 2 + 1];
                const float in = io[ch][i];
                const float v3 = in - s2;
                const float v1 = a1 * s1 + a2 * v3;
                const float v2 = s2 + a2 * s1 + a3 * v3;
                s1 = 2.0f * v1 - s1;
                s2 = 2.0f * v2 - s2;
                io[ch][i] = mode == 0 ? v2 : mode == 1 ? v1 * k : in - k * v1 - v2;
            }
        }
        if (! std::isfinite (ic[0] + ic[1] + ic[2] + ic[3])) reset();
    }

private:
    double sampleRate = 48000.0;
    float env = 0.0f, a1 = 1.0f, a2 = 0.0f, a3 = 0.0f;
    std::array<float, 4> ic {};
    int counter = 0;
};
// ============================================================================ Phase 5-6 EQ / spatial
// M = (L + R) / 2, S = (L - R) / 2; L = M + S, R = M - S. The spatial types change S only (and pass M
// through the matching all-pass where S is band-split), so the mono sum keeps its magnitude.

// Mid/Side EQ: low / high shelves on Mid and Side, Side low cut (off at 10 Hz) and Side level.
class MidSideEqUnit final : public Unit
{
public:
    MidSideEqUnit() : Unit (fx::Type::midSideEq) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override
    {
        for (auto& b : bq) b.reset();
        first = true;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float c = onePole (0.03, sampleRate / sub);
        for (int start = 0; start < n; start += sub)
        {
            for (int k = 0; k < 8; ++k) cur[k] = first ? v[k] : cur[k] + (v[k] - cur[k]) * c;
            first = false;
            bq[0].shelf (false, sampleRate, cur[0], cur[1]); // Mid low
            bq[1].shelf (true, sampleRate, cur[3], cur[4]);  // Mid high
            bq[2].shelf (false, sampleRate, cur[0], cur[2]); // Side low
            bq[3].shelf (true, sampleRate, cur[3], cur[5]);  // Side high
            bq[4].highPass (sampleRate, cur[6]);
            const bool lowCut = cur[6] > 10.5f;
            const float sideGain = dbToGain (cur[7]);
            const int end = std::min (n, start + sub);
            for (int i = start; i < end; ++i)
            {
                const float m = bq[1].process (bq[0].process (0.5f * (l[i] + r[i])));
                float s = bq[3].process (bq[2].process (0.5f * (l[i] - r[i])));
                if (lowCut) s = bq[4].process (s);
                s *= sideGain;
                l[i] = m + s;
                r[i] = m - s;
            }
        }
    }

private:
    static constexpr int sub = 32;
    double sampleRate = 48000.0;
    Biquad bq[5];
    float cur[8] {};
    bool first = true;
};

// Vocal Space: a peak cut of Amount at Center, Width in octaves, on All / Mid / Side.
class VocalSpaceUnit final : public Unit
{
public:
    VocalSpaceUnit() : Unit (fx::Type::vocalSpace) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override
    {
        for (auto& b : bq) b.reset();
        first = true;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float c = onePole (0.03, sampleRate / sub);
        const int focus = std::clamp ((int) v[3], 0, 2);
        for (int start = 0; start < n; start += sub)
        {
            for (int k = 0; k < 3; ++k) cur[k] = first ? v[k] : cur[k] + (v[k] - cur[k]) * c;
            first = false;
            const double octaves = std::clamp ((double) cur[2], 0.5, 3.0), span = std::pow (2.0, octaves);
            const double q = std::sqrt (span) / (span - 1.0); // bandwidth in octaves -> Q
            for (auto& b : bq) b.peak (sampleRate, cur[1], q, std::min (0.0f, cur[0]));
            const int end = std::min (n, start + sub);
            for (int i = start; i < end; ++i)
            {
                if (focus == 0)
                {
                    l[i] = bq[0].process (l[i]);
                    r[i] = bq[1].process (r[i]);
                    continue;
                }
                float m = 0.5f * (l[i] + r[i]), s = 0.5f * (l[i] - r[i]);
                if (focus == 1) m = bq[0].process (m); else s = bq[0].process (s);
                l[i] = m + s;
                r[i] = m - s;
            }
        }
    }

private:
    static constexpr int sub = 32;
    double sampleRate = 48000.0;
    Biquad bq[2];
    float cur[3] {};
    bool first = true;
};

// Bass Mono: Side split at Frequency (LR4, 24 dB/oct); the low part is scaled by Low Width (0 % = mono).
// Mid passes the split's all-pass, so at 100 % the unit is an all-pass (flat magnitude, same image).
class BassMonoUnit final : public Unit
{
public:
    BassMonoUnit() : Unit (fx::Type::bassMono) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override
    {
        split.reset();
        midAp.reset();
        freq = -1.0f;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float c = onePole (0.03, sampleRate / sub);
        const float width = std::clamp (v[1] * 0.01f, 0.0f, 1.0f);
        for (int start = 0; start < n; start += sub)
        {
            freq = freq < 0.0f ? v[0] : freq + (v[0] - freq) * c;
            split.set (freq, sampleRate);
            midAp.set (freq, sampleRate);
            widthNow = width; // a step in width is smooth enough on the low Side alone
            const int end = std::min (n, start + sub);
            for (int i = start; i < end; ++i)
            {
                const double m = midAp.tick (0.5 * ((double) l[i] + r[i]));
                double low, high;
                split.tick (0.5 * ((double) l[i] - r[i]), low, high);
                const double s = high + low * widthNow;
                l[i] = (float) (m + s);
                r[i] = (float) (m - s);
            }
        }
    }

private:
    static constexpr int sub = 32;
    double sampleRate = 48000.0;
    space::Lr4Split split;
    space::AllPass2 midAp;
    float freq = -1.0f, widthNow = 0.0f;
};

// Stereo Decorrelator: Mid above Low Cut (24 dB/oct) through a Schroeder all-pass chain (flat magnitude, smeared
// phase), added to Side by Amount. Tight: 1.3-8.9 ms stages; Wide: 2.5 x longer. Mono sum unchanged.
class DecorrelatorUnit final : public Unit
{
public:
    static constexpr int stages = 5;
    DecorrelatorUnit() : Unit (fx::Type::stereoDecorrelator) {}
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        static constexpr double ms[stages] = { 1.31, 2.97, 5.21, 7.37, 8.93 };
        for (int t = 0; t < 2; ++t)
            for (int s = 0; s < stages; ++s)
            {
                len[t][s] = std::max (1, (int) std::lround (ms[s] * (t == 0 ? 1.0 : 2.5) * 0.001 * sr));
                buf[t][s].assign ((size_t) len[t][s], 0.0f);
            }
        reset();
    }
    void reset() noexcept override
    {
        for (auto& t : buf) for (auto& b : t) std::fill (b.begin(), b.end(), 0.0f);
        for (auto& t : pos) for (auto& p : t) p = 0;
        hp.reset();
        hp2.reset();
        amountNow = -1.0f;
        lastCut = -1.0f;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float amount = std::clamp (v[0] * 0.01f, 0.0f, 1.0f);
        if (std::abs (v[1] - lastCut) > 0.5f) { lastCut = v[1]; hp.highPass (sampleRate, v[1]); hp2.highPass (sampleRate, v[1]); }
        const int t = std::clamp ((int) v[2], 0, 1);
        const float c = onePole (0.02, sampleRate);
        if (amountNow < 0.0f) amountNow = amount;
        for (int i = 0; i < n; ++i)
        {
            amountNow += (amount - amountNow) * c;
            const float m = 0.5f * (l[i] + r[i]), s = 0.5f * (l[i] - r[i]);
            float x = hp2.process (hp.process (m));
            for (int k = 0; k < stages; ++k)
            {
                auto& b = buf[t][k];
                const float delayed = b[(size_t) pos[t][k]];
                const float w = x - 0.5f * delayed;
                b[(size_t) pos[t][k]] = w;
                x = delayed + 0.5f * w;
                if (++pos[t][k] >= len[t][k]) pos[t][k] = 0;
            }
            const float side = s + amountNow * x;
            l[i] = m + side;
            r[i] = m - side;
        }
    }

private:
    double sampleRate = 48000.0;
    std::vector<float> buf[2][stages];
    int len[2][stages] {}, pos[2][stages] {};
    Biquad hp, hp2;
    float amountNow = -1.0f, lastCut = -1.0f;
};

// Depth Designer: Distance d in -1..1. Farther (d > 0): high shelf at 3.5 kHz down to -10 dB x Damping,
// direct sound down (-2.5 dB at d = 1), Side narrowed (to 60 %), early reflections (Size spaces them,
// Reflections sets their level) added; closer (d < 0): high shelf up to +3 dB, direct +2 dB, Side
// widened (to 120 %). d = 0 is transparent.
class DepthDesignerUnit final : public Unit
{
public:
    DepthDesignerUnit() : Unit (fx::Type::depthDesigner) {}
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        er.prepare (sr);
        reset();
    }
    void reset() noexcept override
    {
        er.reset();
        shelf.reset();
        first = true;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float c = onePole (0.03, sampleRate / sub);
        for (int start = 0; start < n; start += sub)
        {
            for (int k = 0; k < 4; ++k) cur[k] = first ? v[k] : cur[k] + (v[k] - cur[k]) * c;
            first = false;
            const float d = std::clamp (cur[0] * 0.01f, -1.0f, 1.0f), far = std::max (0.0f, d), near = std::max (0.0f, -d);
            const float damping = std::clamp (cur[2] * 0.01f, 0.0f, 1.0f);
            shelf.set (true, 3500.0, -10.0 * far * damping + 3.0 * near, sampleRate);
            const float direct = dbToGain (-2.5f * far + 2.0f * near), sideScale = 1.0f - 0.4f * far + 0.2f * near;
            const float erLevel = far * std::clamp (cur[3] * 0.01f, 0.0f, 1.0f) * 1.2f, scale = 0.5f + std::clamp (cur[1] * 0.01f, 0.0f, 1.0f);
            const int end = std::min (n, start + sub);
            for (int i = start; i < end; ++i)
            {
                const float dl = shelf.tick (0, l[i]), dr = shelf.tick (1, r[i]);
                float el = 0.0f, er2 = 0.0f;
                er.tick (0.5f * (dl + dr), scale, el, er2);
                const float m = 0.5f * (dl + dr) * direct, s = 0.5f * (dl - dr) * direct * sideScale;
                l[i] = m + s + el * erLevel;
                r[i] = m - s + er2 * erLevel;
            }
        }
    }
    double silentGapSeconds() const noexcept override { return 0.1; } // the last reflection (Size 100 %)

private:
    static constexpr int sub = 32;
    double sampleRate = 48000.0;
    space::EarlyReflections er;
    space::Shelf shelf;
    float cur[4] {};
    bool first = true;
};

// Multiband Stereo Imager: Mid and Side through the same four-band split (phase-aligned LR4, as in the
// Space Designer); each Side band is scaled by its width (0..200 %), Mid bands are summed unchanged.
// At 100 / 100 / 100 / 100 % the unit is an all-pass (flat magnitude, same image).
class MultibandImagerUnit final : public Unit
{
public:
    MultibandImagerUnit() : Unit (fx::Type::multibandImager) {}
    void prepare (double sr, int) override { sampleRate = sr; reset(); }
    void reset() noexcept override
    {
        mid.reset();
        side.reset();
        first = true;
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        const float c = onePole (0.03, sampleRate / sub);
        for (int start = 0; start < n; start += sub)
        {
            for (int k = 0; k < 7; ++k) cur[k] = first ? v[k] : cur[k] + (v[k] - cur[k]) * c;
            first = false;
            double hz[3];
            hz[0] = std::clamp ((double) cur[0], 30.0, 0.4 * sampleRate);
            hz[1] = std::max ((double) cur[1], hz[0] * 1.5); // keep the crossovers in order
            hz[2] = std::max ((double) cur[2], hz[1] * 1.5);
            mid.set (hz, sampleRate);
            side.set (hz, sampleRate);
            const int end = std::min (n, start + sub);
            for (int i = start; i < end; ++i)
            {
                double mb[4], sb[4];
                mid.tick (0.5 * ((double) l[i] + r[i]), mb);
                side.tick (0.5 * ((double) l[i] - r[i]), sb);
                const double m = mb[0] + mb[1] + mb[2] + mb[3];
                double s = 0.0;
                for (int b = 0; b < 4; ++b) s += sb[b] * std::clamp ((double) cur[3 + b] * 0.01, 0.0, 2.0);
                l[i] = (float) (m + s);
                r[i] = (float) (m - s);
            }
        }
    }

private:
    static constexpr int sub = 32;
    double sampleRate = 48000.0;
    space::FourBandSplit mid, side;
    float cur[7] {};
    bool first = true;
};
// ============================================================================ Phase 5-7 Spectral Blur
// Iterative radix-2 complex FFT (in place, forward e^{-i}, inverse unscaled). Tables sized in prepare().
struct ComplexFft
{
    int n = 0;
    std::vector<int> rev;
    std::vector<std::complex<float>> tw;
    void prepare (int size)
    {
        n = size;
        int bits = 0;
        while ((1 << bits) < n) ++bits;
        rev.assign ((size_t) n, 0);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b) r |= ((i >> b) & 1) << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
        tw.resize ((size_t) (n / 2));
        for (int k = 0; k < n / 2; ++k)
            tw[(size_t) k] = std::polar (1.0f, (float) (-2.0 * 3.141592653589793 * k / n));
    }
    void run (std::complex<float>* a, bool inverse) const noexcept
    {
        for (int i = 0; i < n; ++i)
            if (const int j = rev[(size_t) i]; i < j) std::swap (a[i], a[j]);
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const auto w = inverse ? std::conj (tw[(size_t) (j * step)]) : tw[(size_t) (j * step)];
                    const auto u = a[i + j], v = a[i + j + half] * w;
                    a[i + j] = u + v;
                    a[i + j + half] = u - v;
                }
        }
    }
};

// Spectral Blur: STFT with a periodic Hann window on analysis and synthesis, hop = N / 4 (the squared
// windows sum to 1.5, so the overlap-add is scaled by 1 / 1.5). Left and right share one complex FFT.
// Per bin: the power is smoothed across frequency (Blur: a forward-backward one-pole whose width grows
// with the bin, about constant-Q, at most about +-1 semitone: wider smoothing filled the gaps between
// harmonics with a roar) and over time (Time: one-pole per frame, time constant 4 x Time^2 s).
// The phase follows the input where the input explains the smoothed magnitude, and otherwise a running
// phase that advances by the frequency measured in the bin (the input's phase step between frames, as
// in a phase vocoder), so a held spectrum rings at its partials instead of buzzing or roaring. Diffuse turns each bin by a fixed phase offset
// that varies smoothly across frequency (different per side): the two sides decorrelate like an
// all-pass would, without the noise of phases that change every frame.
// The bass is left alone (below 100 Hz, fading in to 200 Hz): it only turned into a roar.
// Blur = Time = Diffuse = 0 reproduces the input exactly, delayed by the latency.
// The latency is the same for every FFT size (the largest frame that fits it); changing the size fades
// the wet signal out, switches, waits one latency for the new frames to cover the output and fades in.
// A slow power match (wet vs the input delayed by the latency, held through silence) keeps the level
// when phases decorrelate; with nothing shaped both powers are identical and the gain stays 1.
class SpectralBlurUnit final : public Unit
{
public:
    SpectralBlurUnit() : Unit (fx::Type::spectralBlur) {}
    void prepare (double sr, int) override
    {
        sampleRate = sr;
        look = std::max (64, fx::latencySamples (fx::Type::spectralBlur, sr));
        maxN = 1;
        while (maxN * 2 <= look) maxN *= 2;
        for (int s = 0; s < 3; ++s)
        {
            const int n = maxN >> (2 - s);
            ffts[s].prepare (n);
            windows[s].resize ((size_t) n);
            for (int j = 0; j < n; ++j) windows[s][(size_t) j] = 0.5f - 0.5f * (float) std::cos (2.0 * 3.141592653589793 * j / n);
        }
        inSize = 1;
        while (inSize < std::max (maxN, look + 1)) inSize <<= 1; // also the delayed input of the level match
        accSize = 1;
        while (accSize < look + maxN + 1) accSize <<= 1;
        for (int ch = 0; ch < 2; ++ch)
        {
            in[ch].assign ((size_t) inSize, 0.0f);
            acc[ch].assign ((size_t) accSize, 0.0f);
            dryDelay[ch].assign ((size_t) look, 0.0f);
            smoothed[ch].assign ((size_t) (maxN / 2 + 1), 0.0f);
            running[ch].assign ((size_t) (maxN / 2 + 1), {});
            frozen[ch].assign ((size_t) (maxN / 2 + 1), { 1.0f, 0.0f });
            steps[ch].assign ((size_t) (maxN / 2 + 1), { 1.0f, 0.0f });
            previous[ch].assign ((size_t) (maxN / 2 + 1), { 1.0f, 0.0f });
            spec[ch].assign ((size_t) (maxN / 2 + 1), {});
        }
        work.assign ((size_t) maxN, {});
        power.assign ((size_t) (maxN / 2 + 1), 0.0f);
        mags.assign ((size_t) (maxN / 2 + 1), 0.0f);
        for (int ch = 0; ch < 2; ++ch)
        {
            bandEnv[ch].assign ((size_t) (maxN / 2 + 1), 0.0f);
            tailMag[ch].assign ((size_t) (maxN / 2 + 1), 0.0f);
            bandSmooth[ch].assign ((size_t) (maxN / 2 + 1), 0.0f);
        }
        // the Diffuse curves: random values smoothed over about 1/3 octave, scaled to unit RMS, per side
        std::uint32_t seed = 12345u;
        const int minWidth = std::max (1, (int) std::lround (200.0 * maxN / sr));
        for (int ch = 0; ch < 2; ++ch)
        {
            const int bins = maxN / 2 + 1;
            std::vector<float> raw ((size_t) bins);
            for (auto& x : raw)
            {
                seed = seed * 1664525u + 1013904223u;
                x = (float) ((double) (seed >> 8) / 16777216.0 * 2.0 - 1.0);
            }
            phaseCurve[ch].assign ((size_t) bins, 0.0f);
            double sumSq = 1.0e-12;
            for (int k = 0; k < bins; ++k)
            {
                const int w = std::max (minWidth, k / 8); // about 1/3 octave, at least 200 Hz (short group delays)
                float s = 0.0f;
                int count = 0;
                for (int j = std::max (0, k - w); j <= std::min (bins - 1, k + w); ++j) { s += raw[(size_t) j]; ++count; }
                phaseCurve[ch][(size_t) k] = s / (float) count;
                sumSq += (double) phaseCurve[ch][(size_t) k] * phaseCurve[ch][(size_t) k];
            }
            const float rms = (float) std::sqrt (sumSq / bins);
            for (auto& x : phaseCurve[ch]) x /= rms; // unit RMS: the offsets spread over several turns at Diffuse 100 %
            offset[ch].assign ((size_t) bins, { 1.0f, 0.0f });
        }
        offsetDiffuse = -1.0f;
        offsetN = 0;
        reset();
    }
    void reset() noexcept override
    {
        for (int ch = 0; ch < 2; ++ch) std::fill (dryDelay[ch].begin(), dryDelay[ch].end(), 0.0f);
        dryPos = 0;
        resetWet();
    }
    void resetWet() noexcept override
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            std::fill (in[ch].begin(), in[ch].end(), 0.0f);
            std::fill (acc[ch].begin(), acc[ch].end(), 0.0f);
            std::fill (smoothed[ch].begin(), smoothed[ch].end(), 0.0f);
            std::fill (bandEnv[ch].begin(), bandEnv[ch].end(), 0.0f);
            std::fill (tailMag[ch].begin(), tailMag[ch].end(), 0.0f);
            std::fill (bandSmooth[ch].begin(), bandSmooth[ch].end(), 0.0f);
            std::fill (running[ch].begin(), running[ch].end(), std::complex<float> {});
            std::fill (frozen[ch].begin(), frozen[ch].end(), std::complex<float> { 1.0f, 0.0f });
            std::fill (steps[ch].begin(), steps[ch].end(), std::complex<float> { 1.0f, 0.0f });
            std::fill (previous[ch].begin(), previous[ch].end(), std::complex<float> { 1.0f, 0.0f });
        }
        t = 0;
        frames = 0;
        sizeIndex = -1;
        pending = -1;
        fade = 1.0f;
        muteLeft = 0;
        inPower = outPower = 0.0f;
        gain = 1.0f;
    }
    int latency() const noexcept override { return look; }
    void delayDry (float* l, float* r, int n) noexcept override
    {
        for (int i = 0; i < n; ++i)
        {
            const float ol = dryDelay[0][(size_t) dryPos], orr = dryDelay[1][(size_t) dryPos];
            dryDelay[0][(size_t) dryPos] = l[i];
            dryDelay[1][(size_t) dryPos] = r[i];
            dryPos = (dryPos + 1) % look;
            l[i] = ol;
            r[i] = orr;
        }
    }
    void process (float* l, float* r, int n, const float* v, const Context&) noexcept override
    {
        blur = std::clamp (v[0] * 0.01f, 0.0f, 1.0f);
        const float time = std::clamp (v[1] * 0.01f, 0.0f, 1.0f);
        diffuse = std::clamp (v[2] * 0.01f, 0.0f, 1.0f);
        const int want = std::clamp ((int) v[3], 0, 2);
        if (sizeIndex < 0) sizeIndex = want;
        else if (want != sizeIndex && pending < 0) pending = want;
        const int frameN = maxN >> (2 - sizeIndex);
        const double hopSeconds = (double) (frameN / 4) / sampleRate, tau = 4.0 * (double) time * time;
        timeCoef = tau > 1.0e-4 ? (float) (1.0 - std::exp (-hopSeconds / tau)) : 1.0f;
        bandCoef = (float) (1.0 - std::exp (-hopSeconds / 0.05));
        riseCoef = (float) (1.0 - std::exp (-hopSeconds / 0.25));
        const float powerCoef = onePole (0.3, sampleRate), gainCoef = onePole (1.0, sampleRate), fadeStep = 1.0f / 256.0f;
        const int inMask = inSize - 1, accMask = accSize - 1;
        for (int i = 0; i < n; ++i)
        {
            const float x[2] = { l[i], r[i] };
            in[0][(size_t) (t & inMask)] = x[0];
            in[1][(size_t) (t & inMask)] = x[1];
            float y[2];
            for (int ch = 0; ch < 2; ++ch)
            {
                auto& a = acc[ch][(size_t) ((t - look) & accMask)];
                y[ch] = a;
                a = 0.0f;
            }
            // FFT size change: fade out, switch, keep muted for one latency, fade in
            if (pending >= 0)
            {
                fade = std::max (0.0f, fade - fadeStep);
                if (fade <= 0.0f)
                {
                    sizeIndex = pending;
                    pending = -1;
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        std::fill (acc[ch].begin(), acc[ch].end(), 0.0f);
                        std::fill (smoothed[ch].begin(), smoothed[ch].end(), 0.0f);
                        std::fill (bandEnv[ch].begin(), bandEnv[ch].end(), 0.0f);
                        std::fill (tailMag[ch].begin(), tailMag[ch].end(), 0.0f);
                        std::fill (bandSmooth[ch].begin(), bandSmooth[ch].end(), 0.0f);
                        std::fill (previous[ch].begin(), previous[ch].end(), std::complex<float> { 1.0f, 0.0f });
                        std::fill (running[ch].begin(), running[ch].end(), std::complex<float> {});
                    }
                    muteLeft = look;
                }
            }
            else if (muteLeft > 0)
                --muteLeft;
            else
                fade = std::min (1.0f, fade + fadeStep);
            // level match: wet vs the input delayed by the latency (identical when nothing is shaped), held through silence
            const float d0 = in[0][(size_t) ((t - look) & inMask)], d1 = in[1][(size_t) ((t - look) & inMask)];
            inPower += (0.5f * (d0 * d0 + d1 * d1) - inPower) * powerCoef;
            outPower += (0.5f * (y[0] * y[0] + y[1] * y[1]) - outPower) * powerCoef;
            if (inPower > 1.0e-7f && outPower > 1.0e-9f)
                gain += (std::clamp (std::sqrt (inPower / outPower), 0.5f, 4.0f) - gain) * gainCoef;
            l[i] = y[0] * fade * gain;
            r[i] = y[1] * fade * gain;
            ++t;
            const int curN = maxN >> (2 - sizeIndex);
            if (t % (curN / 4) == 0) frame (curN);
        }
    }
    double silentGapSeconds() const noexcept override { return (double) look / sampleRate; } // the first output arrives one latency late

private:
    void frame (int frameN) noexcept
    {
        const int s = 2 - (int) std::lround (std::log2 ((double) maxN / frameN));
        const auto& w = windows[(size_t) s];
        const int inMask = inSize - 1, accMask = accSize - 1, half = frameN / 2;
        auto* z = work.data();
        for (int j = 0; j < frameN; ++j)
        {
            const auto idx = (size_t) ((t - frameN + j) & inMask);
            z[j] = { in[0][idx] * w[(size_t) j], in[1][idx] * w[(size_t) j] };
        }
        ffts[s].run (z, false);
        // split the shared spectrum into left and right (bins 0..N/2)
        for (int k = 0; k <= half; ++k)
        {
            const auto zk = z[k], zn = std::conj (z[(frameN - k) & (frameN - 1)]);
            spec[0][(size_t) k] = 0.5f * (zk + zn);
            spec[1][(size_t) k] = std::complex<float> (0.0f, -0.5f) * (zk - zn);
        }
        ++frames;
        if (std::abs (diffuse - offsetDiffuse) > 1.0e-4f || frameN != offsetN) updateOffsets (frameN);
        for (int ch = 0; ch < 2; ++ch) shape (ch, half);
        // back to one complex spectrum: Y = YL + i YR, Hermitian halves
        for (int k = 0; k <= half; ++k)
        {
            const auto yl = spec[0][(size_t) k], yr = spec[1][(size_t) k];
            z[k] = yl + std::complex<float> (0.0f, 1.0f) * yr;
            if (k > 0 && k < half) z[frameN - k] = std::conj (yl) + std::complex<float> (0.0f, 1.0f) * std::conj (yr);
        }
        ffts[s].run (z, true);
        const float scale = 1.0f / (1.5f * (float) frameN);
        for (int j = 0; j < frameN; ++j)
        {
            const auto idx = (size_t) ((t - frameN + j) & accMask);
            const float g = w[(size_t) j] * scale;
            acc[0][idx] += z[j].real() * g;
            acc[1][idx] += z[j].imag() * g;
        }
    }
    // fixed phase offset per bin: smooth random curve over frequency (RMS pi x Diffuse, from 300 Hz up to full
    // at 1.5 kHz), its own per side
    void updateOffsets (int frameN) noexcept
    {
        offsetDiffuse = diffuse;
        offsetN = frameN;
        const int half = frameN / 2, stride = maxN / frameN;
        const double binHz = sampleRate / frameN;
        for (int ch = 0; ch < 2; ++ch)
            for (int k = 0; k <= half; ++k)
            {
                // no spread in the bass and low mids: full from 1.5 kHz (mono-compatible lows, no rumble)
                const float ramp = (float) std::clamp ((k * binHz - 300.0) / 1200.0, 0.0, 1.0);
                offset[ch][(size_t) k] = std::polar (1.0f, diffuse * ramp * 3.14159265f * phaseCurve[ch][(size_t) (k * stride)]);
            }
    }
    // Time / Blur act on the tail only: what has faded from a bin since it was louder (an envelope per bin
    // that rises at once and decays with Time). The present sound passes untouched, so a held chord stays as
    // clean as the input; a chord change or a release leaves a decaying spectral tail. Holding or re-phasing
    // the whole signal instead turned the beating inside each bin (detuned voices) into a grainy floor
    // (-87 -> -49 dB on a held detuned chord). A bin's tail only builds while its +-100 Hz band (averaged over
    // 50 ms) has fallen clearly below its own envelope, and swells in over ~0.25 s, so chorus wobble, beating
    // and noisy parts leave no grains. Blur then spreads that tail across frequency.
    void shape (int ch, int half) noexcept
    {
        const float binHz = (float) (sampleRate / (2.0 * half));
        auto& X = spec[ch];
        auto& env = smoothed[ch];
        auto& tailPhase = running[ch];
        auto& held = frozen[ch];
        auto& step = steps[ch];
        auto& prevUnit = previous[ch];
        const float decay = 1.0f - timeCoef;
        auto& bandE = bandEnv[ch];
        auto& tm = tailMag[ch];
        const int w = std::max (1, (int) std::lround (100.0f / binHz)); // +-100 Hz
        constexpr float dropFactor = 6.0f; // the band must fall ~8 dB below its envelope
        for (int k = 0; k <= half; ++k)
        {
            const auto xk = X[(size_t) k];
            const float xa = std::abs (xk);
            mags[(size_t) k] = xa * xa;
            // the input's phase step since the last frame (phase vocoder), kept while the bin is silent
            if (xa > 1.0e-9f)
            {
                const auto u = xk / xa;
                step[(size_t) k] = u * std::conj (prevUnit[(size_t) k]);
                prevUnit[(size_t) k] = u;
            }
            float& e = env[(size_t) k];
            e = std::max (xa, e * decay);
            // while the bin is near its envelope the tail follows the input's phase and frequency; once it has
            // faded, the tail rings on at the frequency it last had (a decaying tone, coherent across the bins
            // of one partial)
            auto& ph = tailPhase[(size_t) k];
            if (xa >= 0.5f * e && xa > 1.0e-12f)
            {
                held[(size_t) k] = step[(size_t) k];
                const auto pulled = ph * held[(size_t) k] + xk / xa; // eased towards the input: no phase jumps
                const float pa = std::abs (pulled);
                ph = pa > 1.0e-6f ? pulled / pa : xk / xa;
            }
            else
                ph *= held[(size_t) k];
        }
        // a bin feeds the tail only when its neighbourhood (+-100 Hz) has faded too: a partial that wanders a
        // bin or two (chorus, vibrato, detune) or beats inside a bin does not; a chord change or release does
        float band = 0.0f;
        for (int j = 0; j <= std::min (w, half); ++j) band += mags[(size_t) j];
        for (int k = 0; k <= half; ++k)
        {
            if (k + w <= half && k > 0) band += mags[(size_t) (k + w)];
            if (k - w - 1 >= 0) band -= mags[(size_t) (k - w - 1)];
            // the band power averaged over a few frames, so the random dips of noisy parts do not count as fades
            float& bs = bandSmooth[ch][(size_t) k];
            bs += (std::max (0.0f, band) - bs) * bandCoef;
            const float bandA = std::sqrt (bs);
            float& be = bandE[(size_t) k];
            be = std::max (bandA, be * decay);
            const float gate = be > 1.0e-12f ? std::clamp (1.0f - dropFactor * bs / (be * be), 0.0f, 1.0f) : 0.0f;
            const float e = env[(size_t) k];
            const float target = std::sqrt (std::max (0.0f, e * e - mags[(size_t) k]) * gate);
            float& m = tm[(size_t) k];
            m += (target - m) * (target > m ? riseCoef : 1.0f); // swells in over ~0.25 s: short dips leave no grains
            power[(size_t) k] = m * m;
        }
        if (blur > 0.0f)
        {
            // Blur: the tail spreads across frequency (forward-backward one-pole across bins, width ~ 0.08 x bin
            // index at Blur 100 %, about constant-Q); energy is preserved
            float state = power[0];
            for (int k = 0; k <= half; ++k)
            {
                const float c = 1.0f / (1.0f + blur * 0.08f * (float) k);
                state += (power[(size_t) k] - state) * c;
                power[(size_t) k] = state;
            }
            state = power[(size_t) half];
            for (int k = half; k >= 0; --k)
            {
                const float c = 1.0f / (1.0f + blur * 0.08f * (float) k);
                state += (power[(size_t) k] - state) * c;
                power[(size_t) k] = state;
            }
        }
        for (int k = 0; k <= half; ++k)
        {
            const auto xk = X[(size_t) k];
            std::complex<float> y = xk + tailPhase[(size_t) k] * std::sqrt (power[(size_t) k]);
            if (diffuse > 0.0f && k > 0 && k < half) y *= offset[ch][(size_t) k];
            if (k == 0 || k == half) y = { y.real(), 0.0f }; // DC / Nyquist stay real
            // the bass stays untouched (below 100 Hz, fading in up to 200 Hz): reshaping the low bins broke
            // the cancelling leakage under the lowest partials and added a sub-bass roar (+15..23 dB at 30-60 Hz)
            const float hz = (float) k * binHz;
            if (hz < 200.0f)
            {
                const float a = std::clamp ((hz - 100.0f) / 100.0f, 0.0f, 1.0f);
                y = xk + (y - xk) * a;
            }
            X[(size_t) k] = y;
        }
    }

    double sampleRate = 48000.0;
    int look = 4096, maxN = 4096, inSize = 4096, accSize = 8192;
    ComplexFft ffts[3];
    std::vector<float> windows[3];
    std::vector<float> in[2], acc[2], dryDelay[2], smoothed[2];
    std::vector<std::complex<float>> running[2], frozen[2], steps[2], previous[2], spec[2], work;
    std::vector<float> power, mags, bandEnv[2], tailMag[2], bandSmooth[2];
    std::vector<float> phaseCurve[2];
    std::vector<std::complex<float>> offset[2];
    float offsetDiffuse = -1.0f;
    int offsetN = 0;
    std::int64_t t = 0, frames = 0;
    int dryPos = 0, sizeIndex = -1, pending = -1, muteLeft = 0;
    float fade = 1.0f, blur = 0.0f, diffuse = 0.0f, timeCoef = 1.0f, bandCoef = 0.2f, riseCoef = 0.04f, inPower = 0.0f, outPower = 0.0f, gain = 1.0f;
};
} // namespace sonoveil::dsp::fxunits
