// SONOVEIL — built-in wavetables (SPEC §4: self-made or licensed material only). All tables are
// generated in code from harmonic spectra, so no external material is involved.
// Each table has `frames` frames; each frame is stored at `levels` band-limited mip levels
// (level L holds harmonics 1 .. 2^(L+1)), selected per note so nothing folds above Nyquist.
#pragma once

#include <array>
#include <vector>

namespace sonoveil::dsp
{
class WavetableBank
{
public:
    static constexpr int numTables = 5;   // order = layer.x.wt.table choices
    static constexpr int frames = 8;
    static constexpr int size = 2048;     // samples per cycle (power of two)
    static constexpr int levels = 9;      // up to 512 harmonics

    // Built once on first use (call from prepare(), never from the audio thread first).
    static const WavetableBank& get();

    // Table data (size + 1 samples, the last repeats the first for interpolation).
    const float* frame (int table, int frameIndex, int level) const noexcept
    {
        return data.data() + ((size_t) ((table * frames + frameIndex) * levels + level)) * (size_t) (size + 1);
    }
    // Mip level whose highest harmonic stays below `maxHarmonics`.
    static int levelFor (double maxHarmonics) noexcept
    {
        int level = 0;
        while (level + 1 < levels && (double) (2 << (level + 1)) <= maxHarmonics) ++level;
        return level;
    }

private:
    WavetableBank();
    std::vector<float> data;
};
} // namespace sonoveil::dsp
