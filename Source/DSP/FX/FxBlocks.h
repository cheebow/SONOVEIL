// SONOVEIL — small DSP building blocks for the Phase 5 FX units (SPEC §8). Allocation happens in
// prepare() only; every per-sample function is allocation- and lock-free. All of them work sample by
// sample on their own history, so a unit built from them gives the same output for any block size.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace sonoveil::dsp::fxblocks
{
inline int nextPow2 (int n) noexcept
{
    int p = 1;
    while (p < n) p <<= 1;
    return p;
}

// A circular history of one channel with fractional (cubic) reads `delay` samples back.
struct History
{
    std::vector<float> buf;
    int mask = 0, write = 0;
    void prepare (int maxDelay)
    {
        buf.assign ((size_t) nextPow2 (maxDelay + 8), 0.0f);
        mask = (int) buf.size() - 1;
        write = 0;
    }
    void reset() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); write = 0; }
    void push (float x) noexcept { buf[(size_t) write] = x; write = (write + 1) & mask; }
    // sample written `delay` pushes ago (delay >= 1 = the last pushed sample)
    float read (float delay) const noexcept
    {
        const float pos = (float) write - std::clamp (delay, 1.0f, (float) (mask - 4));
        const float fl = std::floor (pos);
        const float t = pos - fl;
        const int i1 = (int) fl & mask;
        const float y0 = buf[(size_t) ((i1 - 1) & mask)], y1 = buf[(size_t) i1], y2 = buf[(size_t) ((i1 + 1) & mask)], y3 = buf[(size_t) ((i1 + 2) & mask)];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * t + c2) * t + c1) * t + y1;
    }
    float at (int delay) const noexcept { return buf[(size_t) ((write - delay) & mask)]; }
};

// Delay-line pitch shifter: two taps sweep through a window of `window` samples at the speed that
// gives the ratio, crossfaded with sin^2 windows (they sum to 1). Every tap stays at least
// `minDelay` samples behind, so it can read a history that is only filled up to the block start.
struct PitchShifter
{
    float minDelay = 64.0f, window = 4096.0f, phase = 0.0f;
    void setup (float minDelaySamples, float windowSamples) noexcept { minDelay = minDelaySamples; window = std::max (64.0f, windowSamples); }
    void reset() noexcept { phase = 0.0f; }
    // ratio = 2^(semitones / 12). `pending` = samples of the current block not pushed to `h` yet
    // (the delays count from "now", so the result does not depend on how the block is split).
    float process (const History& h, float ratio, int pending = 0) noexcept
    {
        const float speed = std::abs (ratio - 1.0f) / window;
        phase += speed;
        if (phase >= 1.0f) phase -= 1.0f;
        float y = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            float ph = phase + 0.5f * (float) k;
            if (ph >= 1.0f) ph -= 1.0f;
            // up: the delay shrinks (the tap catches up); down: it grows
            const float d = minDelay + window * (ratio >= 1.0f ? 1.0f - ph : ph);
            const float w = std::sin (3.14159265f * ph);
            y += w * w * h.read (d - (float) pending);
        }
        return y;
    }
};

// Schroeder all-pass with a fixed integer delay.
struct Allpass
{
    std::vector<float> buf;
    int size = 1, index = 0, delay = 1;
    void prepare (int maxDelay) { size = maxDelay + 1; buf.assign ((size_t) size, 0.0f); index = 0; }
    void reset() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); index = 0; }
    void setDelay (int d) noexcept { delay = std::clamp (d, 1, size - 1); }
    float process (float x, float g) noexcept
    {
        int r = index - delay;
        if (r < 0) r += size;
        const float delayed = buf[(size_t) r];
        const float v = x - g * delayed;
        buf[(size_t) index] = v;
        index = index + 1 == size ? 0 : index + 1;
        return delayed + g * v;
    }
};

// Causal "reverse" playback: two readers play the history backwards in windows of `length` samples,
// half a window apart, with sin^2 envelopes (they sum to 1). Each window replays the `length` samples
// that came before it, newest first, so the output never reads the future.
struct ReverseWindows
{
    int length = 4800, counter = 0;
    void reset() noexcept { counter = 0; }
    float process (const History& h, int newLength) noexcept
    {
        if (counter == 0) length = std::max (64, newLength); // a new length takes effect at a window start
        const int half = std::max (1, length / 2);
        float y = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            const int j = (counter + k * half) % length;          // position inside this reader's window
            const float ph = (float) j / (float) length;
            const float w = std::sin (3.14159265f * ph);
            // started j samples ago at the then-newest sample, moving backwards: 2j + 1 samples back now
            y += w * w * h.at (2 * j + 1);
        }
        if (++counter >= length) counter = 0;
        return y;
    }
};
} // namespace sonoveil::dsp::fxblocks
