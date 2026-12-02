#include "Presets/Explorer.h"

#include "Core/ParameterRegistry.h"
#include "DSP/Engine.h"
#include "Presets/Search.h"

#include <cmath>
#include <map>

namespace sonoveil::presets
{
namespace
{
// ---------------------------------------------------------------------------------------------- random
struct Rng
{
    std::uint64_t s;
    explicit Rng (std::uint64_t seed) : s (seed * 0x9E3779B97F4A7C15ULL + 0x632BE59BD9B4E019ULL) {}
    std::uint64_t next() noexcept
    {
        std::uint64_t z = (s += 0x9E3779B97F4A7C15ULL);
        z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
        z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
        return z ^ (z >> 31);
    }
    double uniform() noexcept { return (double) (next() >> 11) * (1.0 / 9007199254740992.0); }
    double range (double lo, double hi) noexcept { return lo + (hi - lo) * uniform(); }
    bool chance (double p) noexcept { return uniform() < p; }
    template <typename T> const T& pick (const std::vector<T>& v) noexcept { return v[(size_t) (uniform() * (double) v.size()) % v.size()]; }
};

std::uint64_t hashText (const juce::String& t)
{
    std::uint64_t h = 1469598103934665603ULL;
    for (auto c : t.toLowerCase()) { h ^= (std::uint64_t) c; h *= 1099511628211ULL; }
    return h;
}

// ---------------------------------------------------------------------------------------------- traits
struct Traits
{
    double bright = 0, warm = 0, glass = 0, air = 0, density = 0, motion = 0.3, width = 0.2, distance = 0, softness = 0.4, evolving = 0, rough = 0;
    bool pulse = false, still = false, featured = false;
};

Traits traitsFrom (const juce::StringArray& tags)
{
    // each tag nudges a few traits (summed, then clamped); unknown tags change nothing
    static const std::map<juce::String, std::vector<std::pair<int, double>>> table = [] {
        enum { B, W, G, A, D, M, Wi, Di, S, E, R };
        std::map<juce::String, std::vector<std::pair<int, double>>> t;
        t["bright"] = { { B, 1 } };                 t["dark"] = { { B, -1 }, { Di, 0.2 } };
        t["neutral"] = {};
        t["warm"] = { { W, 1 }, { B, -0.3 } };      t["cold"] = { { W, -1 }, { B, 0.2 }, { G, 0.4 } };
        t["soft"] = { { S, 0.7 }, { B, -0.2 } };    t["hard"] = { { S, -0.8 }, { R, 0.4 } };
        t["smooth"] = { { S, 0.5 }, { R, -0.5 } };  t["rough"] = { { R, 1 } };
        t["glassy"] = { { G, 1 }, { W, -0.3 } };    t["airy"] = { { A, 1 }, { B, 0.2 } };
        t["clear"] = { { B, 0.4 }, { G, 0.3 } };    t["hazy"] = { { A, 0.5 }, { B, -0.2 }, { M, 0.2 } };
        t["thin"] = { { D, -1 } };                  t["thick"] = { { D, 1 } };
        t["dense"] = { { D, 0.8 } };                t["sparse"] = { { D, -0.7 } };
        t["light"] = { { D, -0.6 }, { B, 0.2 } };   t["full"] = { { D, 0.7 } };
        t["rich"] = { { D, 0.7 }, { W, 0.2 } };
        t["happy"] = { { B, 0.3 } };                t["sad"] = { { B, -0.3 }, { S, 0.3 } };
        t["nostalgic"] = { { W, 0.3 }, { B, -0.2 } }; t["dreamy"] = { { M, 0.5 }, { Wi, 0.4 }, { S, 0.4 }, { A, 0.3 } };
        t["mysterious"] = { { B, -0.4 }, { E, 0.4 }, { Di, 0.3 } };
        t["calm"] = { { S, 0.5 }, { M, -0.2 } };    t["hopeful"] = { { B, 0.3 }, { Wi, 0.2 } };
        t["tender"] = { { S, 0.5 }, { W, 0.3 } };   t["peaceful"] = { { S, 0.6 }, { M, -0.1 } };
        t["bittersweet"] = { { W, 0.2 }, { B, -0.1 } }; t["melancholic"] = { { B, -0.4 }, { S, 0.3 } };
        t["fresh"] = { { B, 0.4 } };                t["innocent"] = { { G, 0.3 }, { B, 0.2 } };
        t["youthful"] = { { B, 0.3 } };             t["sparkling"] = { { G, 0.8 }, { B, 0.6 } };
        t["shimmering"] = { { G, 0.7 }, { B, 0.5 }, { M, 0.2 } }; t["glowing"] = { { B, 0.3 }, { W, 0.2 } };
        t["still"] = { { M, -1 } };                 t["flowing"] = { { M, 0.7 } };
        t["evolving"] = { { M, 0.8 }, { E, 0.7 } }; t["pulsing"] = { { M, 0.3 } };
        t["swirling"] = { { M, 0.9 }, { Wi, 0.3 } }; t["gentle"] = { { M, 0.3 }, { S, 0.3 } };
        t["wide"] = { { Wi, 1 } };                  t["narrow"] = { { Wi, -1 } };
        t["near"] = { { Di, -1 }, { Wi, -0.4 } };   t["distant"] = { { Di, 1 } };
        t["floating"] = { { Wi, 0.4 }, { A, 0.4 }, { Di, 0.3 } }; t["grounded"] = { { Di, -0.3 }, { D, 0.3 } };
        t["intimate"] = { { Di, -0.8 }, { Wi, -0.6 } }; t["deep"] = { { Di, 0.6 }, { B, -0.3 } };
        t["open"] = { { Wi, 0.6 }, { B, 0.2 } };
        t["organic"] = { { W, 0.4 } };              t["metallic"] = { { G, 0.8 }, { W, -0.4 } };
        t["digital"] = { { G, 0.5 }, { W, -0.4 } }; t["analog"] = { { W, 0.5 } };
        t["cinematic"] = { { E, 0.5 }, { Di, 0.4 }, { M, 0.5 } }; t["ethereal"] = { { A, 0.6 }, { Wi, 0.4 }, { G, 0.3 } };
        t["cosmic"] = { { E, 0.5 }, { M, 0.5 }, { Wi, 0.5 } };    t["fantasy"] = { { G, 0.4 }, { B, 0.2 } };
        t["verse"] = { { S, 0.2 } };                t["chorus"] = { { B, 0.2 }, { Wi, 0.3 } };
        t["bridge"] = { { S, 0.3 }, { B, -0.2 } };
        return t;
    }();
    Traits tr;
    double v[11] = { 0, 0, 0, 0, 0, 0.3, 0.2, 0, 0.4, 0, 0 };
    for (const auto& tag : tags)
    {
        const auto key = tag.toLowerCase();
        if (key == "pulsing") tr.pulse = true;
        if (key == "still") tr.still = true;
        if (key == "featured") tr.featured = true;
        if (auto it = table.find (key); it != table.end())
            for (const auto& [k, amount] : it->second) v[k] += amount;
    }
    auto c = [] (double x, double lo, double hi) { return std::clamp (x, lo, hi); };
    tr.bright = c (v[0], -1, 1); tr.warm = c (v[1], -1, 1); tr.glass = c (v[2], 0, 1); tr.air = c (v[3], 0, 1);
    tr.density = c (v[4], -1, 1); tr.motion = tr.still ? 0.0 : c (v[5], 0, 1); tr.width = c (v[6], -1, 1);
    tr.distance = c (v[7], -1, 1); tr.softness = c (v[8], 0, 1); tr.evolving = c (v[9], 0, 1); tr.rough = c (v[10], 0, 1);
    return tr;
}

// ---------------------------------------------------------------------------------------------- building
struct Builder
{
    std::map<std::string, double> p;
    std::vector<mod::Route> routes;
    void set (const std::string& id, double v)
    {
        if (const auto* d = params::find (id)) v = std::clamp (v, (double) d->minValue, (double) d->maxValue);
        p[id] = v;
    }
    void route (const std::string& src, const std::string& dest, float amount, const std::string& via = {})
    {
        mod::Route r;
        r.source = src;
        r.destination = dest;
        r.amount = amount;
        r.via = via;
        routes.push_back (r);
    }
};

double logLerp (double lo, double hi, double t) { return std::exp (std::log (lo) + (std::log (hi) - std::log (lo)) * std::clamp (t, 0.0, 1.0)); }
double round1 (double x, double step) { return std::round (x / step) * step; }

struct LayerPlan { bool on = false; int engine = 0; juce::String role; };

// The sound itself (layers A..D). Returns a short description of the structure.
juce::String buildLayers (const Traits& t, bool practical, Rng& rng, Builder& b, std::array<LayerPlan, 4>& plan)
{
    const bool background = practical && ! t.featured;
    const double soft = std::clamp (t.softness + (background ? 0.2 : 0.0), 0.0, 1.0);
    const double attack = round1 (0.12 + soft * rng.range (0.5, 1.0), 0.01);
    const double release = round1 (1.4 + (t.distance + 1.0) * 0.5 + rng.range (0.0, 0.8), 0.1);
    const double brightT = (t.bright + 1.0) * 0.5;

    // A: the VA body (always)
    plan[0] = { true, 0, "VA body" };
    {
        const std::string a = "layer.a.";
        b.set (a + "enabled", 1);
        b.set (a + "engine", 0);
        b.set (a + "level", round1 (rng.range (-8.0, -6.0), 0.5));
        const bool hollow = t.warm > 0.3 && rng.chance (0.4);
        b.set (a + "va.osc1.wave", t.softness > 0.8 && t.bright < -0.3 && rng.chance (0.5) ? 1 : 2); // triangle for very soft and dark
        b.set (a + "va.osc2.wave", hollow ? 3 : 2);
        if (hollow) b.set (a + "va.osc2.pw", round1 (rng.range (30, 45), 1));
        static const std::vector<double> semis { 0.0, 12.0, -12.0, 12.0, 7.0 };
        b.set (a + "va.osc2.semi", rng.pick (semis));
        b.set (a + "va.mix", round1 (rng.range (15, 40), 1));
        const int unison = (int) std::clamp (std::lround (2.0 + (t.density + 1.0) * 1.5 + (t.width + 1.0) + rng.range (-1.0, 1.0)), 1L, 7L);
        b.set (a + "va.unison", unison);
        b.set (a + "va.detune", round1 (6.0 + (t.width + 1.0) * 5.0 + rng.range (0.0, 4.0), 0.5));
        b.set (a + "va.spread", round1 (40.0 + (t.width + 1.0) * 30.0, 1));
        b.set (a + "va.drift", round1 (t.warm > 0.2 ? rng.range (12, 25) : rng.range (5, 12), 1));
        b.set (a + "filter.type", 1); // LP 24
        // background sounds stay below ~6 kHz; featured ones may open further
        const double cutoff = logLerp (700.0, background ? 6000.0 : 10000.0, brightT * 0.85 + rng.range (0.0, 0.15));
        b.set (a + "filter.cutoff", std::round (cutoff / 10.0) * 10.0);
        b.set (a + "filter.resonance", round1 (rng.range (0.0, 12.0), 1)); // never a whistling peak
        b.set (a + "filter.drive", round1 (t.rough * 30.0, 1));
        b.set (a + "filter.keytrack", round1 (rng.range (20, 40), 1));
        if (t.motion > 0.4 || rng.chance (0.3))
        {
            // a slow filter bloom
            b.set (a + "filter.envAmount", round1 (rng.range (0.4, 1.2), 0.1));
            b.set (a + "fenv.attack", round1 (attack + rng.range (0.4, 1.5), 0.1));
            b.set (a + "fenv.decay", round1 (rng.range (2.0, 4.0), 0.1));
            b.set (a + "fenv.sustain", round1 (rng.range (20, 50), 1));
            b.set (a + "fenv.release", release);
        }
        b.set (a + "amp.attack", attack);
        b.set (a + "amp.decay", 2.0);
        b.set (a + "amp.sustain", round1 (rng.range (82, 95), 1));
        b.set (a + "amp.release", release);
        b.set (a + "amp.velocity", round1 (rng.range (25, 45), 1));
    }

    // B: FM sparkle (glassy / bright / cold) or a warm FM body
    const bool sparkle = t.glass > 0.25 || (t.bright > 0.3 && rng.chance (0.6));
    const bool fmBody = ! sparkle && (t.warm > 0.2 || rng.chance (0.5));
    if (sparkle || fmBody)
    {
        plan[1] = { true, 1, sparkle ? "FM sparkle" : "FM body" };
        const std::string f = "layer.b.";
        b.set (f + "enabled", 1);
        b.set (f + "engine", 1);
        b.set (f + "fm.algorithm", 0); // 2>1: one modulator, gentle
        b.set (f + "fm.op1.ratio", 1);
        b.set (f + "fm.op1.level", 100);
        if (sparkle)
        {
            std::vector<double> ratios { 2.0, 3.0, 4.0, 3.0 };
            if (t.glass > 0.7 && ! background) ratios.push_back (5.0);
            const double ratio = rng.pick (ratios);
            b.set (f + "transpose", t.warm > 0.4 ? 0 : 12);
            b.set (f + "fm.op2.ratio", ratio);
            b.set (f + "fm.op2.index", round1 (0.5 + t.glass * rng.range (0.4, 0.9) * (background ? 0.8 : 1.0), 0.05));
            b.set (f + "fm.op2.attack", round1 (attack * rng.range (0.8, 1.6), 0.05));
            b.set (f + "fm.op2.decay", round1 (rng.range (2.0, 4.0), 0.1));
            b.set (f + "fm.op2.sustain", round1 (rng.range (40, 75), 1));
            b.set (f + "fm.op2.release", release);
            b.set (f + "fm.unison", (int) rng.range (2.0, 4.99));
            b.set (f + "fm.detune", round1 (rng.range (5, 12), 0.5));
            b.set (f + "fm.spread", round1 (rng.range (60, 90), 1));
            b.set (f + "level", round1 (rng.range (-15.0, -11.0) - (background ? 1.5 : 0.0), 0.5));
        }
        else
        {
            b.set (f + "fm.op2.ratio", 1);
            b.set (f + "fm.op2.index", round1 (rng.range (0.4, 0.8), 0.05));
            b.set (f + "fm.op2.decay", round1 (rng.range (1.5, 3.0), 0.1));
            b.set (f + "fm.op2.sustain", round1 (rng.range (50, 70), 1));
            b.set (f + "level", round1 (rng.range (-18.0, -14.0), 0.5));
        }
        b.set (f + "amp.attack", round1 (attack * rng.range (1.0, 1.5), 0.01));
        b.set (f + "amp.decay", 3.0);
        b.set (f + "amp.sustain", round1 (rng.range (70, 90), 1));
        b.set (f + "amp.release", release);
        b.set (f + "amp.velocity", 35);
    }

    // C: a slowly moving wavetable (evolving / cinematic / swirling)
    if (t.evolving > 0.35 || (t.motion > 0.6 && rng.chance (0.5)))
    {
        plan[2] = { true, 2, "Wavetable motion" };
        const std::string w = "layer.c.";
        b.set (w + "enabled", 1);
        b.set (w + "engine", 2);
        std::vector<double> tables { 0.0, 1.0, 2.0 }; // Soft Morph, Glass, Vocal
        if (t.warm > 0.3) tables.push_back (3.0);      // Organ
        b.set (w + "wt.table", rng.pick (tables));
        b.set (w + "wt.position", round1 (rng.range (20, 70), 1));
        b.set (w + "wt.unison", 2);
        b.set (w + "wt.detune", round1 (rng.range (6, 12), 0.5));
        b.set (w + "wt.spread", round1 (rng.range (60, 90), 1));
        b.set (w + "filter.type", 1);
        b.set (w + "filter.cutoff", std::round (logLerp (800.0, 5000.0, brightT) / 10.0) * 10.0);
        b.set (w + "level", round1 (rng.range (-18.0, -14.0), 0.5));
        b.set (w + "amp.attack", round1 (attack * rng.range (1.5, 2.5), 0.01));
        b.set (w + "amp.sustain", 85);
        b.set (w + "amp.release", release);
    }

    // D: noise air (airy / ethereal / hazy)
    if (t.air > 0.3)
    {
        plan[3] = { true, 3, "Noise air" };
        const std::string n = "layer.d.";
        b.set (n + "enabled", 1);
        b.set (n + "engine", 3);
        b.set (n + "noise.type", 1); // pink
        b.set (n + "noise.color", round1 (rng.range (10, 50), 1));
        b.set (n + "noise.resonance", round1 (rng.range (20, 50), 1)); // pitched breath, key-tracked band-pass
        b.set (n + "noise.decorrelation", 100);
        b.set (n + "filter.type", 1);
        b.set (n + "filter.cutoff", std::round (rng.range (3000.0, 9000.0) / 10.0) * 10.0);
        b.set (n + "level", round1 (rng.range (-30.0, -24.0) - (background ? 2.0 : 0.0), 0.5));
        b.set (n + "amp.attack", round1 (attack + rng.range (0.3, 1.0), 0.01));
        b.set (n + "amp.sustain", 80);
        b.set (n + "amp.release", release);
    }
    for (int l = 1; l < 4; ++l)
        if (! plan[(size_t) l].on) b.set (std::string ("layer.") + (char) ('a' + l) + ".enabled", 0);

    juce::StringArray parts;
    for (const auto& lp : plan)
        if (lp.on) parts.add (lp.role);
    return parts.joinIntoString (" + ");
}

// The standard Sound macro assignments (PRESET_DESIGN §4, as scripts/assign_factory_macros.py gives the
// factory sounds); Presence / Air also move the Send A level.
void addMacros (const std::array<LayerPlan, 4>& plan, Builder& b)
{
    bool fm = false;
    for (int l = 0; l < 4; ++l)
    {
        if (! plan[(size_t) l].on) continue;
        const std::string s = std::string ("layer.") + (char) ('a' + l) + ".";
        const int e = plan[(size_t) l].engine;
        b.route ("macro.sound.1", s + "filter.cutoff", 0.25f);
        b.route ("macro.sound.2", s + "amp.attack", 0.25f);
        b.route ("macro.sound.3", s + "amp.release", 0.25f);
        if (e == 0) b.route ("macro.sound.4", s + "va.detune", 0.3f);
        else if (e == 1) b.route ("macro.sound.4", s + "fm.op2.index", 0.15f);
        else if (e == 2) b.route ("macro.sound.4", s + "wt.position", 0.3f);
        else if (e == 3) b.route ("macro.sound.4", s + "noise.color", 0.3f);
        b.route ("macro.sound.5", s + "level", 0.08f);
        b.route ("macro.sound.5", s + "amp.attack", -0.12f);
        if (e == 1)
        {
            fm = true;
            b.route ("macro.sound.5", s + "fm.op2.index", 0.08f);
            b.route ("macro.sound.6", s + "level", 0.12f);
            b.route ("macro.sound.6", s + "fm.op2.index", 0.15f);
        }
    }
    if (! fm) b.route ("macro.sound.6", "layer.a.filter.cutoff", 0.12f);
    for (const char* l : { "A", "B", "C", "D" })
    {
        b.route ("macro.sound.5", std::string ("fx.sendA.from") + l, -0.12f);
        b.route ("macro.sound.8", std::string ("fx.sendA.from") + l, 0.25f);
    }
}

// The factory part (Motion / Space / FX) whose tags fit the request best: one of the three closest,
// chosen by the seed. `avoid`: tags a part may only have when they were asked for (e.g. Pulsing).
const Preset* pickPart (Kind kind, const juce::StringArray& tags, Rng& rng)
{
    const auto& list = factoryOf (kind);
    if (list.empty()) return nullptr;
    // synonyms between the browser vocabulary and the part presets' tags
    juce::StringArray asked (tags);
    if (asked.contains ("Pulsing", true)) asked.addArray ({ "Pulse", "Rhythmic" });
    if (asked.contains ("Nostalgic", true)) asked.add ("Lo-Fi");
    Preset wanted;
    for (const auto& t : asked) wanted.tags.push_back ({ t, 80 });
    std::vector<std::pair<float, const Preset*>> ranked;
    for (const auto& p : list)
    {
        float d = tags.isEmpty() ? 0.5f : tagDistance (wanted, p);
        // rhythmic or strongly coloured parts only when asked for
        for (const char* special : { "Pulsing", "Pulse", "Rhythmic", "Lo-Fi", "Nostalgic", "Chaos", "Storm" })
            if (p.tagWeight (special) >= 60 && ! asked.contains (special, true)) d += 0.5f;
        ranked.push_back ({ d, &p });
    }
    std::stable_sort (ranked.begin(), ranked.end(), [] (auto& a, auto& b) { return a.first < b.first; });
    const size_t top = std::min<size_t> (3, ranked.size());
    return ranked[(size_t) (rng.uniform() * (double) top) % top].second;
}

void mergePart (const Preset& part, Builder& b, Preset& out)
{
    for (const auto& e : part.parameters) b.p[e.id] = e.value;
    for (const auto& r : part.routes) b.routes.push_back (r);
    if (kindOwnsModData (part.kind) && part.hasModData) { out.modData = part.modData; out.hasModData = true; }
    if (part.kind == Kind::fx) out.fxData = part.fxData;
}

bool inRegion (const std::string& id, const std::vector<std::string>& prefixes)
{
    for (const auto& p : prefixes)
        if (id.rfind (p, 0) == 0) return true;
    return false;
}
} // namespace

double voiceLevelDb (const Preset& sound, const std::atomic<bool>* cancel)
{
    auto check = state::validate (state::currentStateVersion, sound.parameters);
    if (! check.ok) return -120.0;
    auto values = check.values;
    if (const auto i = params::indexOf ("fx.bypassAll")) values[*i] = 1.0f; // the voices only
    constexpr double sr = 48000.0;
    constexpr int block = 512;
    dsp::Engine engine;
    engine.prepare (sr, block);
    engine.setBaseValues (values);
    mod::CompiledGraph graph;
    if (mod::compile (sound.routes, graph).empty()) engine.setGraph (graph);
    if (sound.hasModData) engine.setModData (sound.modData);
    engine.buildFx (values);
    engine.reset();
    std::vector<float> l (block), r (block);
    const int total = (int) (1.8 * sr);
    double sum = 0.0;
    int count = 0;
    for (int pos = 0; pos < total; pos += block)
    {
        if (cancel != nullptr && cancel->load (std::memory_order_relaxed)) return -120.0;
        std::vector<dsp::MidiEvent> ev;
        if (pos == 0)
            for (const int n : { 60, 64, 67, 71 }) ev.push_back ({ 0, dsp::MidiEvent::Type::noteOn, n, 0.8f });
        engine.process (l.data(), r.data(), block, ev);
        if (pos >= (int) (1.2 * sr))
            for (int i = 0; i < block; ++i) { sum += 0.5 * ((double) l[(size_t) i] * l[(size_t) i] + (double) r[(size_t) i] * r[(size_t) i]); ++count; }
    }
    return 10.0 * std::log10 (sum / std::max (1, count) + 1.0e-12);
}

Preset exploreCandidate (const ExploreRequest& request, int index, const Preset* current, bool levelMatch, const std::atomic<bool>* cancel)
{
    std::uint64_t seed = request.seed * 1000003ULL + (std::uint64_t) index * 7919ULL + (request.practical ? 17ULL : 0ULL);
    for (const auto& t : request.tags) seed ^= hashText (t) + 0x9E37ULL + (seed << 6) + (seed >> 2);
    Rng rng (seed);
    const auto traits = traitsFrom (request.tags);

    Preset out;
    out.kind = Kind::fullSound;
    Builder b;
    std::array<LayerPlan, 4> plan {};
    const auto structure = buildLayers (traits, request.practical, rng, b, plan);
    addMacros (plan, b);

    juce::StringArray partNames;
    const bool lockAny = current != nullptr;
    auto part = [&] (Kind kind, bool locked, const char* label) {
        if (locked && lockAny) return;
        if (const auto* p = pickPart (kind, request.tags, rng))
        {
            mergePart (*p, b, out);
            partNames.add (juce::String (label) + " " + p->name);
        }
    };
    if (traits.still && ! request.lockMotion)
    {
        for (const auto& m : factoryOf (Kind::motion))
            if (m.name == "Still") { mergePart (m, b, out); partNames.add ("Motion Still"); }
    }
    else part (Kind::motion, request.lockMotion, "Motion");
    part (Kind::space, request.lockSpace, "Space");
    part (Kind::fx, request.lockFx, "FX");

    // locked parts come from the current sound
    if (lockAny)
    {
        std::vector<std::string> keep;
        for (int l = 0; l < 4; ++l)
            if (request.lockLayer[(size_t) l]) keep.push_back (std::string ("layer.") + (char) ('a' + l) + ".");
        if (request.lockMotion) keep.push_back ("mod.");
        if (request.lockSpace) keep.push_back ("space.");
        if (request.lockFx) keep.push_back ("fx.");
        if (! keep.empty())
        {
            for (auto it = b.p.begin(); it != b.p.end();)
                it = inRegion (it->first, keep) ? b.p.erase (it) : std::next (it);
            for (const auto& e : current->parameters)
                if (inRegion (e.id, keep)) b.p[e.id] = e.value;
            std::vector<mod::Route> routes;
            for (const auto& r : b.routes)
                if (! inRegion (r.destination, keep) && ! (request.lockMotion && mod::isModulator (mod::sourceFromId (r.source)))) routes.push_back (r);
            for (const auto& r : current->routes)
                if (inRegion (r.destination, keep) || (request.lockMotion && mod::isModulator (mod::sourceFromId (r.source)))) routes.push_back (r);
            b.routes = routes;
            if (request.lockMotion) { out.modData = current->modData; out.hasModData = current->hasModData; }
            if (request.lockFx) out.fxData = current->fxData;
        }
    }

    for (const auto& [id, v] : b.p) out.parameters.push_back ({ id, v });
    out.routes = b.routes;

    // level match: trim the unlocked layers together
    // (twice: modulated levels make the first estimate a little off)
    if (levelMatch)
        for (int pass = 0; pass < 2; ++pass)
        {
            const double trim = std::clamp (exploreTargetDb - voiceLevelDb (out, cancel), -12.0, 12.0);
            if (cancel != nullptr && cancel->load (std::memory_order_relaxed)) return out; // stopped: not a candidate
            for (auto& e : out.parameters)
            {
                const juce::String id (e.id);
                const int l = id.startsWith ("layer.") ? id[6] - 'a' : -1;
                if (l >= 0 && l < 4 && id.endsWith (".level") && ! request.lockLayer[(size_t) l]) e.value = std::clamp (e.value + trim, -60.0, 6.0);
            }
        }

    juce::StringArray nameTags;
    for (int i = 0; i < std::min (2, request.tags.size()); ++i) nameTags.add (request.tags[i]);
    out.name = (nameTags.isEmpty() ? juce::String ("Explore") : nameTags.joinIntoString (" ")) + " " + juce::String (request.seed) + "-" + juce::String (index + 1);
    {
        // deterministic id (same request, same candidate); saving gives it a fresh one
        juce::uint8 bytes[16];
        Rng idRng (seed ^ 0xA5A5A5A5ULL);
        for (auto& x : bytes) x = (juce::uint8) (idRng.next() & 0xff);
        out.uuid = juce::Uuid (bytes).toDashedString();
    }
    out.author = "Sound Explorer";
    out.status = "candidate";
    out.description = structure + (partNames.isEmpty() ? juce::String() : " | " + partNames.joinIntoString (" | "));
    for (const auto& t : request.tags) out.tags.push_back ({ t, 70 });
    if (request.practical && ! traits.featured && ! request.tags.contains ("Background", true) && ! request.tags.contains ("Support", true))
        out.tags.push_back ({ "Background", 60 });
    return out;
}
} // namespace sonoveil::presets
