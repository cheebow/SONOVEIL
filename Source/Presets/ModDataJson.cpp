#include "Presets/ModDataJson.h"

namespace sonoveil::presets
{
namespace
{
const char* loopName (mod::MsegLoop l) { return l == mod::MsegLoop::loop ? "loop" : l == mod::MsegLoop::pingPong ? "pingPong" : "off"; }

bool number (const juce::var& v) { return v.isInt() || v.isInt64() || v.isDouble() || v.isBool(); }
} // namespace

juce::var modDataToVar (const mod::ModData& d)
{
    const auto def = mod::defaultModData();
    juce::Array<juce::var> msegs, seqs;
    for (int i = 0; i < mod::numMsegs; ++i)
    {
        const auto& m = d.msegs[(size_t) i];
        mod::ModData probe = def;
        probe.msegs[(size_t) i] = m;
        if (mod::isDefault (probe)) continue;
        auto* o = new juce::DynamicObject();
        o->setProperty ("index", i + 1);
        juce::Array<juce::var> pts;
        for (int k = 0; k < m.count; ++k)
        {
            const auto& p = m.points[(size_t) k];
            pts.add (juce::Array<juce::var> { (double) p.time, (double) p.value, (double) p.curve, p.step ? 1 : 0 });
        }
        o->setProperty ("points", pts);
        o->setProperty ("loop", loopName (m.loop));
        o->setProperty ("loopStart", m.loopStart);
        o->setProperty ("loopEnd", m.loopEnd);
        o->setProperty ("sustain", m.sustain);
        msegs.add (juce::var (o));
    }
    for (int i = 0; i < mod::numSeqs; ++i)
    {
        const auto& s = d.seqs[(size_t) i];
        int last = -1;
        for (int k = 0; k < mod::maxSeqSteps; ++k)
            if (s.steps[(size_t) k].value != 0.0f || s.steps[(size_t) k].length != 1 || s.steps[(size_t) k].glide) last = k;
        if (last < 0) continue;
        auto* o = new juce::DynamicObject();
        o->setProperty ("index", i + 1);
        juce::Array<juce::var> steps;
        for (int k = 0; k <= last; ++k)
        {
            const auto& st = s.steps[(size_t) k];
            steps.add (juce::Array<juce::var> { (double) st.value, st.length, st.glide ? 1 : 0 });
        }
        o->setProperty ("steps", steps);
        seqs.add (juce::var (o));
    }
    if (msegs.isEmpty() && seqs.isEmpty()) return {};
    auto* root = new juce::DynamicObject();
    if (! msegs.isEmpty()) root->setProperty ("msegs", msegs);
    if (! seqs.isEmpty()) root->setProperty ("seqs", seqs);
    return juce::var (root);
}

juce::String modDataFromVar (const juce::var& v, mod::ModData& out)
{
    auto d = mod::defaultModData();
    if (v.isVoid())
    {
        out = d;
        return {};
    }
    if (v.getDynamicObject() == nullptr) return "modData must be an object"; // (an array also answers isObject)
    if (const auto msegs = v["msegs"]; ! msegs.isVoid())
    {
        if (! msegs.isArray()) return "modData.msegs must be an array";
        for (const auto& m : *msegs.getArray())
        {
            const int index = (int) m["index"];
            if (index < 1 || index > mod::numMsegs) return "MSEG index out of range";
            auto& target = d.msegs[(size_t) index - 1];
            const auto pts = m["points"];
            if (! pts.isArray() || pts.size() < 2 || pts.size() > mod::maxMsegPoints) return "MSEG points: 2.." + juce::String (mod::maxMsegPoints);
            target.count = pts.size();
            for (int k = 0; k < pts.size(); ++k)
            {
                const auto p = pts[k];
                if (! p.isArray() || p.size() < 3 || ! number (p[0]) || ! number (p[1]) || ! number (p[2])) return "MSEG point must be [time, value, curve, step]";
                target.points[(size_t) k] = { (float) (double) p[0], (float) (double) p[1], (float) (double) p[2], p.size() > 3 && (int) p[3] != 0 };
            }
            const auto loop = m["loop"].toString();
            target.loop = loop == "loop" ? mod::MsegLoop::loop : loop == "pingPong" ? mod::MsegLoop::pingPong : mod::MsegLoop::off;
            if (loop.isNotEmpty() && loop != "loop" && loop != "pingPong" && loop != "off") return "unknown MSEG loop mode " + loop;
            target.loopStart = (int) m.getProperty ("loopStart", 0);
            target.loopEnd = (int) m.getProperty ("loopEnd", 0);
            target.sustain = (int) m.getProperty ("sustain", -1);
        }
    }
    if (const auto seqs = v["seqs"]; ! seqs.isVoid())
    {
        if (! seqs.isArray()) return "modData.seqs must be an array";
        for (const auto& s : *seqs.getArray())
        {
            const int index = (int) s["index"];
            if (index < 1 || index > mod::numSeqs) return "step sequencer index out of range";
            const auto steps = s["steps"];
            if (! steps.isArray() || steps.size() > mod::maxSeqSteps) return "steps: at most " + juce::String (mod::maxSeqSteps);
            for (int k = 0; k < steps.size(); ++k)
            {
                const auto st = steps[k];
                if (! st.isArray() || st.size() < 1 || ! number (st[0])) return "step must be [value, length, glide]";
                auto& t = d.seqs[(size_t) index - 1].steps[(size_t) k];
                t.value = (float) (double) st[0];
                t.length = st.size() > 1 ? (int) st[1] : 1;
                t.glide = st.size() > 2 && (int) st[2] != 0;
            }
        }
    }
    if (const auto error = mod::validate (d); ! error.empty()) return juce::String (error);
    out = d;
    return {};
}
} // namespace sonoveil::presets
