#include "Core/ModData.h"

#include <algorithm>
#include <cmath>

namespace sonoveil::mod
{
ModData defaultModData()
{
    ModData d;
    for (auto& m : d.msegs)
    {
        m.count = 4;
        m.points[0] = { 0.0f, 0.0f, 0.0f, false };
        m.points[1] = { 0.1f, 1.0f, 0.0f, false };
        m.points[2] = { 0.4f, 0.6f, 0.0f, false };
        m.points[3] = { 1.0f, 0.0f, 0.0f, false };
        m.sustain = 2;
    }
    return d;
}

bool isDefault (const ModData& d)
{
    const auto def = defaultModData();
    for (int i = 0; i < numMsegs; ++i)
    {
        const auto& a = d.msegs[(size_t) i];
        const auto& b = def.msegs[(size_t) i];
        if (a.count != b.count || a.loop != b.loop || a.loopStart != b.loopStart || a.loopEnd != b.loopEnd || a.sustain != b.sustain) return false;
        for (int k = 0; k < a.count; ++k)
        {
            const auto& p = a.points[(size_t) k];
            const auto& q = b.points[(size_t) k];
            if (p.time != q.time || p.value != q.value || p.curve != q.curve || p.step != q.step) return false;
        }
    }
    for (const auto& s : d.seqs)
        for (const auto& st : s.steps)
            if (st.value != 0.0f || st.length != 1 || st.glide) return false;
    return true;
}

std::string validate (const ModData& d)
{
    for (int i = 0; i < numMsegs; ++i)
    {
        const auto& m = d.msegs[(size_t) i];
        const std::string n = "MSEG " + std::to_string (i + 1) + ": ";
        if (m.count < 2 || m.count > maxMsegPoints) return n + "needs 2.." + std::to_string (maxMsegPoints) + " points";
        for (int k = 0; k < m.count; ++k)
        {
            const auto& p = m.points[(size_t) k];
            if (! std::isfinite (p.time) || ! std::isfinite (p.value) || ! std::isfinite (p.curve)) return n + "non-finite point";
            if (p.time < 0.0f || p.time > 1.0f || p.value < 0.0f || p.value > 1.0f || p.curve < -1.0f || p.curve > 1.0f) return n + "point out of range";
            if (k > 0 && p.time < m.points[(size_t) k - 1].time) return n + "point times must ascend";
        }
        if (m.points[0].time != 0.0f || m.points[(size_t) m.count - 1].time != 1.0f) return n + "first point at 0, last at 1";
        if (m.loop != MsegLoop::off && (m.loopStart < 0 || m.loopEnd >= m.count || m.loopStart >= m.loopEnd)) return n + "invalid loop";
        if (m.loop != MsegLoop::off && m.points[(size_t) m.loopEnd].time <= m.points[(size_t) m.loopStart].time) return n + "loop length must be positive";
        if (m.sustain < -1 || m.sustain >= m.count) return n + "invalid sustain point";
    }
    for (int i = 0; i < numSeqs; ++i)
        for (const auto& st : d.seqs[(size_t) i].steps)
            if (! std::isfinite (st.value) || st.value < -1.0f || st.value > 1.0f || st.length < 1 || st.length > 4)
                return "Step Seq " + std::to_string (i + 1) + ": step out of range";
    return {};
}

float evalMseg (const Mseg& m, double phase) noexcept
{
    if (m.count < 2) return 0.0f;
    const float t = (float) std::clamp (phase, 0.0, 1.0);
    int k = 1;
    while (k < m.count - 1 && m.points[(size_t) k].time < t) ++k;
    const auto& a = m.points[(size_t) k - 1];
    const auto& b = m.points[(size_t) k];
    if (b.step) return t >= b.time ? b.value : a.value;
    const float span = b.time - a.time;
    float x = span > 0.0f ? std::clamp ((t - a.time) / span, 0.0f, 1.0f) : 1.0f;
    if (b.curve != 0.0f)
    {
        // power curve: + = slow start (exponential-like), - = fast start
        const float e = std::pow (4.0f, b.curve);
        x = std::pow (x, e);
    }
    return a.value + (b.value - a.value) * x;
}

bool migrateSeqSteps (std::vector<state::Entry>& entries, ModData& data)
{
    bool moved = false;
    for (auto it = entries.begin(); it != entries.end();)
    {
        const std::string prefix = "mod.seq1.step";
        if (it->id.rfind (prefix, 0) == 0)
        {
            const int n = std::atoi (it->id.c_str() + prefix.size());
            if (n >= 1 && n <= 16 && std::isfinite (it->value))
                data.seqs[0].steps[(size_t) n - 1].value = (float) std::clamp (it->value * 0.01, -1.0, 1.0);
            it = entries.erase (it);
            moved = true;
        }
        else
            ++it;
    }
    return moved;
}
} // namespace sonoveil::mod
