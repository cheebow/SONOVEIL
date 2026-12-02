#include "DSP/Voice/Wavetables.h"

#include <algorithm>
#include <cmath>

namespace sonoveil::dsp
{
namespace
{
constexpr double pi = 3.14159265358979323846;
constexpr int maxHarm = 2 << (WavetableBank::levels - 1); // 512

double gauss (double x, double centre, double width) { return std::exp (-((x - centre) / width) * ((x - centre) / width)); }

// Harmonic amplitude of harmonic h (1-based) for table `t` at morph position `pos` (0..1).
double amplitude (int table, double pos, int h)
{
    const double hd = (double) h;
    switch (table)
    {
        case 0: // Soft Morph: sine -> soft triangle-ish -> bright, saw-like
            return h == 1 ? 1.0 : std::pow (pos, 1.5) / std::pow (hd, 2.2 - 1.0 * pos);
        case 1: // Glass: sine with a narrow, rising band of overtones
        {
            if (h == 1) return 1.0;
            const double centre = 3.0 + 13.0 * pos;
            return 0.55 * gauss (hd, centre, 1.2 + 2.0 * pos) / std::sqrt (hd) * (0.3 + 0.7 * pos) + 0.02 / (hd * hd);
        }
        case 2: // Vocal: vowel-like formants U -> O -> A -> E -> I (positions in harmonic numbers, ~C3)
        {
            static const double f1[] = { 2.3, 4.4, 5.6, 4.1, 2.1 };
            static const double f2[] = { 6.7, 6.5, 8.4, 14.2, 17.6 };
            const double x = pos * 4.0;
            const int i = std::min (3, (int) x);
            const double fr = x - (double) i;
            const double a1 = f1[i] + (f1[i + 1] - f1[i]) * fr, a2 = f2[i] + (f2[i + 1] - f2[i]) * fr;
            return (0.12 + gauss (hd, a1, 1.4) + 0.6 * gauss (hd, a2, 2.6)) / std::pow (hd, 0.6);
        }
        case 3: // Organ: drawbar-like footages added one by one
        {
            static const int bars[] = { 1, 2, 3, 4, 6, 8, 10, 12, 16 };
            const double active = 1.0 + pos * 8.0;
            for (int i = 0; i < 9; ++i)
                if (bars[i] == h) return std::clamp (active - (double) i, 0.0, 1.0) * (i == 0 ? 1.0 : 0.7 / std::sqrt ((double) i));
            return 0.0;
        }
        case 4: // Pulse Sweep: pulse width 50 % -> 8 %
        default:
        {
            const double w = 0.5 - 0.42 * pos;
            return std::sin (pi * hd * w) / hd;
        }
    }
}
} // namespace

const WavetableBank& WavetableBank::get()
{
    static const WavetableBank bank;
    return bank;
}

WavetableBank::WavetableBank()
{
    data.assign ((size_t) numTables * frames * levels * (size + 1), 0.0f);
    // integer-index sine table so sin(2 pi h n / size) is exact and cheap
    std::vector<double> sine ((size_t) size);
    for (int n = 0; n < size; ++n) sine[(size_t) n] = std::sin (2.0 * pi * (double) n / (double) size);

    std::vector<double> amp ((size_t) maxHarm + 1), wave ((size_t) size);
    for (int t = 0; t < numTables; ++t)
        for (int f = 0; f < frames; ++f)
        {
            const double pos = (double) f / (double) (frames - 1);
            for (int h = 1; h <= maxHarm; ++h) amp[(size_t) h] = amplitude (t, pos, h);
            // normalise every level with the full-band peak so levels match in loudness
            double scale = 1.0;
            for (int level = levels - 1; level >= 0; --level)
            {
                const int harmonics = 2 << level;
                std::fill (wave.begin(), wave.end(), 0.0);
                for (int h = 1; h <= harmonics; ++h)
                {
                    const double a = amp[(size_t) h];
                    if (std::abs (a) < 1.0e-7) continue;
                    for (int n = 0; n < size; ++n) wave[(size_t) n] += a * sine[(size_t) ((h * n) & (size - 1))];
                }
                if (level == levels - 1)
                {
                    double peak = 0.0;
                    for (double v : wave) peak = std::max (peak, std::abs (v));
                    scale = peak > 1.0e-9 ? 0.9 / peak : 1.0;
                }
                float* dst = data.data() + ((size_t) ((t * frames + f) * levels + level)) * (size_t) (size + 1);
                for (int n = 0; n < size; ++n) dst[n] = (float) (wave[(size_t) n] * scale);
                dst[size] = dst[0];
            }
        }
}
} // namespace sonoveil::dsp
