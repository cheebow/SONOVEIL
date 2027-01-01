// Are two MSEG / step / pattern sets the same, bit for bit? Member by member: std::memcmp over the whole struct would also compare
// the padding bytes after a bool or a small enum, which have no value of their own and which a copy need not carry over (MSVC's does
// not always).
#pragma once

#include "Core/FxData.h"
#include "Core/ModData.h"

#include <cstring>

namespace testdata
{
inline bool sameBits (float a, float b) noexcept { return std::memcmp (&a, &b, sizeof a) == 0; }

inline bool same (const sonoveil::mod::ModData& a, const sonoveil::mod::ModData& b) noexcept
{
    for (size_t m = 0; m < a.msegs.size(); ++m)
    {
        const auto& x = a.msegs[m];
        const auto& y = b.msegs[m];
        if (x.count != y.count || x.loop != y.loop || x.loopStart != y.loopStart || x.loopEnd != y.loopEnd || x.sustain != y.sustain) return false;
        for (size_t i = 0; i < x.points.size(); ++i) // all of them, the unused ones too
        {
            const auto& p = x.points[i];
            const auto& q = y.points[i];
            if (! sameBits (p.time, q.time) || ! sameBits (p.value, q.value) || ! sameBits (p.curve, q.curve) || p.step != q.step) return false;
        }
    }
    for (size_t s = 0; s < a.seqs.size(); ++s)
        for (size_t i = 0; i < a.seqs[s].steps.size(); ++i)
        {
            const auto& p = a.seqs[s].steps[i];
            const auto& q = b.seqs[s].steps[i];
            if (! sameBits (p.value, q.value) || p.length != q.length || p.glide != q.glide) return false;
        }
    return true;
}

inline bool same (const sonoveil::fx::FxData& a, const sonoveil::fx::FxData& b) noexcept
{
    for (size_t s = 0; s < a.slots.size(); ++s)
    {
        if (a.slots[s].custom != b.slots[s].custom) return false;
        for (size_t i = 0; i < a.slots[s].steps.size(); ++i)
            if (! sameBits (a.slots[s].steps[i], b.slots[s].steps[i])) return false;
    }
    return true;
}
} // namespace testdata
