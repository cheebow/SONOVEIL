// SONOVEIL — output meters for the SPACE page (SPEC §7): L/R peak, correlation, and decimated points for
// a vectorscope. The audio thread writes atomics and a single-producer / single-consumer ring; the UI
// reads them on a timer (decimated transfer, no locks, no allocation after prepare).
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <cstdint>

namespace sonoveil::dsp::space
{
// Correlation over an exponential window: sum(LR) / sqrt(sum(LL) sum(RR)). +1 mono, 0 unrelated, -1 anti-phase.
class Correlation
{
public:
    void prepare (double sr, double windowSeconds = 0.3) noexcept { a = (float) std::exp (-1.0 / (windowSeconds * sr)); reset(); }
    void reset() noexcept { lr = ll = rr = 0.0; }
    void process (const float* l, const float* r, int n) noexcept
    {
        for (int i = 0; i < n; ++i)
        {
            lr = lr * a + (double) l[i] * r[i];
            ll = ll * a + (double) l[i] * l[i];
            rr = rr * a + (double) r[i] * r[i];
        }
    }
    float value() const noexcept
    {
        const double den = std::sqrt (ll * rr);
        return den > 1.0e-12 ? (float) std::clamp (lr / den, -1.0, 1.0) : 1.0f; // silence reads as mono-safe
    }
    bool silent() const noexcept { return ll + rr < 1.0e-10; }

private:
    float a = 0.99f;
    double lr = 0, ll = 0, rr = 0;
};

class StereoMeter
{
public:
    static constexpr int ringSize = 2048; // vectorscope points (power of two)
    struct Point { float l, r; };

    void prepare (double sr) noexcept
    {
        corr.prepare (sr);
        decimate = std::max (1, (int) std::lround (sr / 6000.0)); // ~6000 points / s
        counter = 0;
    }
    void process (const float* l, const float* r, int n) noexcept
    {
        corr.process (l, r, n);
        float pl = 0, pr = 0;
        for (int i = 0; i < n; ++i)
        {
            pl = std::max (pl, std::abs (l[i]));
            pr = std::max (pr, std::abs (r[i]));
            if (++counter >= decimate)
            {
                counter = 0;
                const auto w = write.load (std::memory_order_relaxed);
                ring[(size_t) (w & (ringSize - 1))].store (pack (l[i], r[i]), std::memory_order_relaxed);
                write.store (w + 1, std::memory_order_release);
            }
        }
        // peaks: max-hold until the UI takes them
        float cur = peakL.load (std::memory_order_relaxed);
        while (pl > cur && ! peakL.compare_exchange_weak (cur, pl)) {}
        cur = peakR.load (std::memory_order_relaxed);
        while (pr > cur && ! peakR.compare_exchange_weak (cur, pr)) {}
        correlation.store (corr.value(), std::memory_order_relaxed);
        silent.store (corr.silent(), std::memory_order_relaxed);
    }
    // UI thread
    float takePeak (int ch) noexcept { return (ch == 0 ? peakL : peakR).exchange (0.0f); }
    float getCorrelation() const noexcept { return correlation.load (std::memory_order_relaxed); }
    bool isSilent() const noexcept { return silent.load (std::memory_order_relaxed); }
    // Copies up to maxPoints of the newest points into out; returns the count.
    int readPoints (Point* out, int maxPoints) noexcept
    {
        const auto w = write.load (std::memory_order_acquire);
        const auto available = (int) std::min<std::uint64_t> (w - readPos, (std::uint64_t) ringSize / 2);
        const int count = std::min (available, maxPoints);
        const auto start = w - (std::uint64_t) count;
        for (int i = 0; i < count; ++i)
        {
            const auto v = ring[(size_t) ((start + (std::uint64_t) i) & (ringSize - 1))].load (std::memory_order_relaxed);
            out[i] = { std::bit_cast<float> ((std::uint32_t) (v >> 32)), std::bit_cast<float> ((std::uint32_t) v) };
        }
        readPos = w;
        return count;
    }

private:
    Correlation corr;
    int decimate = 8, counter = 0;
    // each point packed in one atomic word, so a point overwritten while the UI reads is never torn
    static std::uint64_t pack (float l, float r) noexcept { return ((std::uint64_t) std::bit_cast<std::uint32_t> (l) << 32) | std::bit_cast<std::uint32_t> (r); }
    std::array<std::atomic<std::uint64_t>, ringSize> ring {};
    std::atomic<std::uint64_t> write { 0 };
    std::uint64_t readPos = 0;
    std::atomic<float> peakL { 0 }, peakR { 0 }, correlation { 1.0f };
    std::atomic<bool> silent { true };
};
} // namespace sonoveil::dsp::space
