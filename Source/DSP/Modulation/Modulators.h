// SONOVEIL — modulator DSP (SPEC §9, Phase 4B, D-041 / D-043). Pure functions over small state
// structs, evaluated once per control tick; the same code runs a Global modulator (one state) and a
// Poly one (one state per voice). No allocation, deterministic: random values come from a hash of
// (seed, index), so a fixed seed and the same events (or the same song position in Transport mode)
// give the same values.
#pragma once

#include "Core/ModData.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace sonoveil::dsp::modn
{
enum Mode { freeRun = 0, noteTrigger, transport, oneShot };

struct Clock
{
    double dt = 16.0 / 48000.0;      // seconds per control tick
    double bpm = 120.0;
    double songBeats = 0.0;          // host position (beats) when playing
    bool playing = false;
    double freeBeats = 0.0;          // beat clock when not playing (Phase 1 arp / gate clock)
    double barBeats = 4.0;           // beats per bar (time signature)
};

// LFO / MSEG / Random division list (registry lfoDivisionChoices), in beats.
inline double divisionBeats (int index, double barBeats) noexcept
{
    static constexpr double fixed[] = { 0.25, 0.5, 1.0, 2.0, -1, -2, -4, -8, 0.125, 1.0 / 6.0, 1.0 / 3.0, 2.0 / 3.0, 4.0 / 3.0,
                                        0.375, 0.75, 1.5, -16, -32, -64, -128 }; // negative: bars
    const double v = fixed[std::clamp (index, 0, (int) std::size (fixed) - 1)];
    return v > 0.0 ? v : -v * barBeats;
}

// Step sequencer rates (registry seqRateChoices), in beats.
inline double seqStepBeats (int index, double barBeats) noexcept
{
    static constexpr double fixed[] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0, 2.0, -1 };
    const double v = fixed[std::clamp (index, 0, (int) std::size (fixed) - 1)];
    return v > 0.0 ? v : barBeats;
}

// Uniform -1..1 from (seed, index): splitmix64.
inline float hashBipolar (std::uint64_t seed, std::int64_t index) noexcept
{
    std::uint64_t z = seed * 0x9E3779B97F4A7C15ULL + (std::uint64_t) index * 0xBF58476D1CE4E5B9ULL + 0x94D049BB133111EBULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    z ^= z >> 31;
    return (float) ((double) (z >> 11) * (1.0 / 9007199254740992.0)) * 2.0f - 1.0f;
}

inline double frac (double x) noexcept { return x - std::floor (x); }

// Delay / fade-in after the trigger, and output smoothing (shared by the LFO / Random).
inline float envelope (double age, float delay, float fade) noexcept
{
    if (age < (double) delay) return 0.0f;
    if (fade <= 0.0f) return 1.0f;
    return (float) std::min (1.0, (age - (double) delay) / (double) fade);
}
inline float smoothStep (float current, float target, float smoothing, double dt) noexcept
{
    if (smoothing <= 0.0f) return target;
    const double tau = 0.5 * (double) smoothing; // 100 % = 0.5 s
    return current + (target - current) * (float) (1.0 - std::exp (-dt / tau));
}

// ------------------------------------------------------------------------------------- LFO
struct LfoParams
{
    float rate = 0.5f;               // Hz
    int shape = 0;                   // Sine, Triangle, Saw, Square, S&H
    bool sync = false;
    int division = 4;
    float phase = 0.0f;              // 0..1 start / offset phase
    int mode = transport;
    float offset = 0.0f;             // -1..1
    float delay = 0.0f, fade = 0.0f; // seconds
    float smooth = 0.0f;             // 0..1
};

struct LfoState
{
    double phase = 0.0;
    std::int64_t cycle = 0;
    double age = 1.0e9;              // seconds since the trigger (large = long ago)
    float out = 0.0f;
    bool init = false, stopped = false;
    void trigger (bool resetPhase) noexcept
    {
        age = 0.0;
        stopped = false;
        if (resetPhase) { phase = 0.0; cycle = 0; }
    }
};

inline float lfoShape (int shape, double ph, float sh) noexcept
{
    switch (shape)
    {
        case 0: return (float) std::sin (6.283185307179586 * ph);
        case 1: return (float) (ph < 0.5 ? 4.0 * ph - 1.0 : 3.0 - 4.0 * ph);
        case 2: return (float) (2.0 * ph - 1.0);
        case 3: return ph < 0.5 ? 1.0f : -1.0f;
        default: return sh;
    }
}

// extraPhase: Poly voice phase spread (0..1). Returns -1..1.
inline float lfoTick (LfoState& s, const LfoParams& p, const Clock& c, double extraPhase, std::uint64_t seed) noexcept
{
    const double beats = divisionBeats (p.division, c.barBeats);
    const double hz = p.sync ? c.bpm / 60.0 / beats : (double) p.rate;
    if (p.mode == transport && p.sync && c.playing)
    {
        const double pos = std::max (0.0, c.songBeats) / beats; // deterministic from the song position
        s.phase = frac (pos);
        s.cycle = (std::int64_t) std::floor (pos);
    }
    else if (! s.stopped)
    {
        s.phase += hz * c.dt;
        if (s.phase >= 1.0)
        {
            if (p.mode == oneShot) { s.phase = 1.0; s.stopped = true; }
            else { s.cycle += (std::int64_t) std::floor (s.phase); s.phase = frac (s.phase); }
        }
    }
    s.age += c.dt;
    const double ph = s.stopped ? frac (0.999999 + p.phase + extraPhase) : frac (s.phase + p.phase + extraPhase);
    float v = lfoShape (p.shape, ph, hashBipolar (seed, s.cycle));
    v = std::clamp (v + p.offset, -1.0f, 1.0f) * envelope (s.age, p.delay, p.fade);
    if (! s.init) { s.out = v; s.init = true; }
    else s.out = smoothStep (s.out, v, p.smooth, c.dt);
    return s.out;
}

// ------------------------------------------------------------------------------------- MSEG
struct MsegParams
{
    int mode = noteTrigger;
    float time = 2.0f;               // seconds per pass (free time)
    bool sync = false;
    int division = 4;
};

struct MsegState
{
    double phase = 0.0;
    int dir = 1;
    bool released = false, done = false, init = false;
    float releaseFrom = 0.0f, releaseBase = 0.0f, out = 0.0f;
    double releaseStart = 0.0;
    void trigger() noexcept { phase = 0.0; dir = 1; released = done = false; }
};

// gate: the note (Poly) or any key (Global) is held. Returns 0..1.
inline float msegTick (MsegState& s, const MsegParams& p, const mod::Mseg& m, const Clock& c, bool gate) noexcept
{
    const double beats = divisionBeats (p.division, c.barBeats);
    const double length = std::max (1.0e-3, p.sync ? beats * 60.0 / c.bpm : (double) p.time);
    const double step = c.dt / length;
    float value = 0.0f;
    if (p.mode == freeRun || p.mode == transport)
    {
        if (p.mode == transport && p.sync && c.playing) s.phase = frac (std::max (0.0, c.songBeats) / beats);
        else s.phase = frac (s.phase + step);
        value = mod::evalMseg (m, s.phase);
    }
    else if (p.mode == oneShot)
    {
        s.phase = std::min (1.0, s.phase + step);
        value = mod::evalMseg (m, s.phase);
    }
    else // note trigger: loop / sustain while the gate is held, release on gate off
    {
        const bool looping = m.loop != mod::MsegLoop::off;
        const double ls = looping ? m.points[(size_t) m.loopStart].time : 0.0, le = looping ? m.points[(size_t) m.loopEnd].time : 1.0;
        const double sus = m.sustain >= 0 ? m.points[(size_t) m.sustain].time : -1.0;
        if (! s.released && ! gate)
        {
            // note off: continue from the current value into the release section
            s.released = true;
            // jump forward to the release section (after the sustain point / loop end), never backwards
            const double from = sus >= 0.0 ? sus : (looping ? le : s.phase);
            s.releaseFrom = s.out;
            s.dir = 1;
            s.phase = std::max (s.phase, from);
            s.releaseBase = mod::evalMseg (m, s.phase);
            s.releaseStart = s.phase;
        }
        if (! s.released)
        {
            double next = s.phase + step * s.dir;
            if (looping && s.phase <= le + 1.0e-9 && s.phase >= ls - 1.0e-9)
            {
                if (s.dir > 0 && next >= le)
                {
                    if (m.loop == mod::MsegLoop::loop) next = ls + std::fmod (next - le, std::max (1.0e-6, le - ls));
                    else { s.dir = -1; next = le - (next - le); }
                }
                else if (s.dir < 0 && next <= ls) { s.dir = 1; next = ls + (ls - next); }
            }
            else if (sus >= 0.0 && s.phase <= sus && next >= sus)
                next = sus; // hold at the sustain point
            s.phase = std::clamp (next, 0.0, 1.0);
            value = mod::evalMseg (m, s.phase);
        }
        else
        {
            if (! s.done) s.phase += step;
            if (s.phase >= 1.0) { s.phase = 1.0; s.done = true; }
            const double span = std::max (1.0e-6, 1.0 - s.releaseStart);
            const float blend = (float) std::clamp ((s.phase - s.releaseStart) / span, 0.0, 1.0);
            value = mod::evalMseg (m, s.phase) + (s.releaseFrom - s.releaseBase) * (1.0f - blend);
        }
    }
    s.out = std::clamp (value, 0.0f, 1.0f);
    s.init = true;
    return s.out;
}

// ------------------------------------------------------------------------------------- Random
enum RandomType { rndSampleHold = 0, rndSmooth, rndWalk, rndOrganic };

struct RandomParams
{
    int type = rndSmooth;
    float rate = 1.0f;
    bool sync = false;
    int division = 2;
    float smooth = 0.0f;
    std::uint64_t seed = 1;
    int mode = freeRun;
};

struct RandomState
{
    double phase[3] {};
    std::int64_t index[3] {};
    float walk = 0.0f, out = 0.0f;
    std::int64_t ticks = 0;
    bool init = false;
    void trigger() noexcept
    {
        for (int k = 0; k < 3; ++k) { phase[k] = 0.0; index[k] = 0; }
        walk = 0.0f;
        ticks = 0;
    }
};

inline float randomTick (RandomState& s, const RandomParams& p, const Clock& c) noexcept
{
    const double beats = divisionBeats (p.division, c.barBeats);
    const double hz = p.sync ? c.bpm / 60.0 / beats : (double) p.rate;
    const bool fromPosition = p.mode == transport && p.sync && c.playing;
    auto advance = [&] (int k, double rateScale) {
        if (fromPosition)
        {
            const double pos = std::max (0.0, c.songBeats) / beats * rateScale;
            s.index[k] = (std::int64_t) std::floor (pos);
            s.phase[k] = frac (pos);
        }
        else
        {
            s.phase[k] += hz * rateScale * c.dt;
            if (s.phase[k] >= 1.0) { s.index[k] += (std::int64_t) std::floor (s.phase[k]); s.phase[k] = frac (s.phase[k]); }
        }
    };
    auto smoothNoise = [&] (int k) {
        const float a = hashBipolar (p.seed + (std::uint64_t) k * 7919u, s.index[k]);
        const float b = hashBipolar (p.seed + (std::uint64_t) k * 7919u, s.index[k] + 1);
        const float t = (float) (0.5 - 0.5 * std::cos (3.141592653589793 * s.phase[k]));
        return a + (b - a) * t;
    };
    float v = 0.0f;
    switch (p.type)
    {
        case rndSampleHold: advance (0, 1.0); v = hashBipolar (p.seed, s.index[0]); break;
        case rndWalk:
        {
            if (fromPosition)
            {
                // Synced to a playing transport the value depends on the song position alone (D-043):
                // a walk cannot (it is a sum over its past), so its character is built from smooth noise
                // at 1, 2, 4 ... 32 periods, each slower one larger by sqrt(2) as in a random walk.
                const double pos = std::max (0.0, c.songBeats) / beats;
                float sum = 0.0f, power = 0.0f, weight = 1.0f;
                double scale = 1.0;
                for (int k = 0; k < 6; ++k)
                {
                    const double q = pos * scale;
                    const auto i = (std::int64_t) std::floor (q);
                    const auto salt = p.seed + (std::uint64_t) (k + 11) * 7919u;
                    const float a = hashBipolar (salt, i), b = hashBipolar (salt, i + 1);
                    const float t = (float) (0.5 - 0.5 * std::cos (3.141592653589793 * frac (q)));
                    sum += weight * (a + (b - a) * t);
                    power += weight * weight;
                    weight *= 1.41421356f;
                    scale *= 0.5;
                }
                v = s.walk = std::clamp (1.6f * sum / std::sqrt (power), -1.0f, 1.0f); // the free walk goes on from here when the transport stops
                break;
            }
            // bounded random walk: steps scaled so the spread per period is about +-0.5, reflected at +-1
            const float stepSize = (float) std::sqrt (std::max (1.0e-9, hz * c.dt)) * 0.5f;
            s.walk += hashBipolar (p.seed, s.ticks++) * stepSize;
            if (s.walk > 1.0f) s.walk = 2.0f - s.walk;
            if (s.walk < -1.0f) s.walk = -2.0f - s.walk;
            v = s.walk;
            break;
        }
        case rndOrganic:
            advance (0, 1.0); advance (1, 0.371); advance (2, 2.317);
            v = std::clamp (0.6f * smoothNoise (0) + 0.3f * smoothNoise (1) + 0.15f * smoothNoise (2), -1.0f, 1.0f);
            break;
        case rndSmooth:
        default: advance (0, 1.0); v = smoothNoise (0); break;
    }
    if (! s.init) { s.out = v; s.init = true; }
    else s.out = smoothStep (s.out, v, p.smooth, c.dt);
    return s.out;
}

// ------------------------------------------------------------------------------------- Step sequencer
struct SeqParams
{
    int rate = 1;
    int length = 8;
    float glide = 0.0f;              // 0..1
    int mode = transport;
};

struct SeqState
{
    float value = 0.0f;
    bool init = false;
    double startBeats = 0.0;         // beat clock at the trigger (note trigger / one shot)
    void trigger (double nowBeats) noexcept { startBeats = nowBeats; }
};

// beatsNow: Transport -> song / free clock; otherwise the caller's running beat count.
inline float seqTick (SeqState& s, const SeqParams& p, const mod::Seq& data, const Clock& c, double beatsNow) noexcept
{
    const double stepBeats = seqStepBeats (p.rate, c.barBeats);
    const int length = std::clamp (p.length, 1, mod::maxSeqSteps);
    double total = 0.0;
    for (int i = 0; i < length; ++i) total += stepBeats * std::clamp (data.steps[(size_t) i].length, 1, 4);
    double beat = p.mode == transport ? beatsNow : beatsNow - s.startBeats;
    beat = std::max (0.0, beat);
    if (p.mode == oneShot) beat = std::min (beat, total - 1.0e-9);
    double pos = std::fmod (beat, total);
    int step = 0;
    double stepLen = stepBeats * std::clamp (data.steps[0].length, 1, 4);
    while (step < length - 1 && pos >= stepLen)
    {
        pos -= stepLen;
        ++step;
        stepLen = stepBeats * std::clamp (data.steps[(size_t) step].length, 1, 4);
    }
    const auto& st = data.steps[(size_t) step];
    const float target = std::clamp (st.value, -1.0f, 1.0f);
    const float glide = std::max (std::clamp (p.glide, 0.0f, 1.0f), st.glide ? 0.3f : 0.0f);
    if (! s.init || glide <= 0.0f) s.value = target;
    else
    {
        // glide time up to one step (as the Phase 2 Step Seq 1)
        const double ticksPerStep = stepLen * 60.0 / c.bpm / c.dt;
        const float k1 = (float) (1.0 - std::exp (-1.0 / std::max (1.0, (double) glide * ticksPerStep * 0.5)));
        s.value += (target - s.value) * k1;
    }
    s.init = true;
    return s.value;
}

// ------------------------------------------------------------------------------------- Math
enum MathOp { add = 0, multiply, minOp, maxOp, invert, quantize, slew, clampOp, sampleHoldOp, lag, curve };

struct MathState
{
    float value = 0.0f, held = 0.0f;
    bool lastHigh = false, init = false;
};

// a / b: input values in their natural range; aBipolar: range of input A. amount 0..1. Output -1..1.
inline float mathTick (MathState& s, int op, float a, float b, bool aBipolar, float amount, double dt) noexcept
{
    float v = 0.0f;
    switch (op)
    {
        case add: v = a + b; break;
        case multiply: v = a * b; break;
        case minOp: v = std::min (a, b); break;
        case maxOp: v = std::max (a, b); break;
        case invert: v = aBipolar ? -a : 1.0f - a; break;
        case quantize:
        {
            const float steps = 2.0f + std::round (amount * 30.0f);
            v = std::round (a * steps) / steps;
            break;
        }
        case slew:
        {
            // rate limit: full range in amount x 2 s
            const float maxStep = (float) (dt / std::max (1.0e-3, (double) amount * 2.0)) * 2.0f;
            v = s.init ? s.value + std::clamp (a - s.value, -maxStep, maxStep) : a;
            break;
        }
        case clampOp: v = aBipolar ? std::clamp (a, -amount, amount) : std::clamp (a, 0.0f, amount); break;
        case sampleHoldOp:
        {
            const bool high = b > 0.5f;
            if (high && ! s.lastHigh) s.held = a;
            s.lastHigh = high;
            v = s.init ? s.held : (s.held = a);
            break;
        }
        case lag: v = s.init ? s.value + (a - s.value) * (float) (1.0 - std::exp (-dt / std::max (1.0e-3, (double) amount * 2.0))) : a; break;
        case curve:
        {
            const float e = std::pow (4.0f, 2.0f * amount - 1.0f); // 0 -> 1/4 (log-like), 0.5 -> linear, 1 -> 4 (exp-like)
            v = (a < 0.0f ? -1.0f : 1.0f) * std::pow (std::min (1.0f, std::abs (a)), e);
            break;
        }
        default: v = a; break;
    }
    if (! std::isfinite (v)) v = 0.0f;
    s.value = std::clamp (v, -1.0f, 1.0f);
    s.init = true;
    return s.value;
}
} // namespace sonoveil::dsp::modn
