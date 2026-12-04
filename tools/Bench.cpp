// sonoveil_bench — SPEC §14 reference load: 48 kHz / 256 samples, 8-note chord, 4 layers, 8 FX,
// FX on, 32 modulation routes. Reports per-block processing time percentiles as % of the block period.
// Not a host measurement (no Cubase overhead); run the Release build on an idle machine.
#include "PluginProcessor.h"
#include "Core/FxTypes.h"

#include <chrono>

namespace
{
void set (SonoveilAudioProcessor& p, const juce::String& id, float v)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (v));
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const double seconds = argc > 1 ? juce::String (argv[1]).getDoubleValue() : 30.0;
    constexpr double sr = 48000.0;
    constexpr int block = 256;
    SonoveilAudioProcessor p;
    p.setPlayConfigDetails (0, 2, sr, block);
    const int engines[] = { 0, 1, 2, 3 };
    for (int l = 0; l < 4; ++l)
    {
        const juce::String s = juce::String ("layer.") + (char) ('a' + l) + ".";
        const int mask = argc > 2 ? juce::String (argv[2]).getIntValue() : 15;
        set (p, s + "enabled", (mask >> l) & 1 ? 1.0f : 0.0f);
        set (p, s + "engine", (float) engines[l]);
        set (p, s + "level", -12.0f);
        set (p, s + "filter.type", 1.0f);
        set (p, s + "filter.cutoff", 3000.0f);
        set (p, s + "amp.release", 3.0f);
    }
    set (p, "layer.a.va.unison", 4.0f);
    set (p, "layer.a.va.mix", 50.0f);
    set (p, "layer.b.fm.unison", 2.0f);
    set (p, "layer.b.fm.algorithm", 2.0f);
    set (p, "layer.b.fm.op2.index", 1.0f);
    set (p, "layer.c.wt.unison", 2.0f);
    set (p, "layer.c.wt.position", 50.0f);
    // FX (Phase 4A): 8 active effects (SPEC §14 reference patch): the migrated prototype chain (Hall on
    // Send A, Ensemble + Imager on Master) plus EQ / Compressor inserts, a Ping Pong delay on Send B,
    // Tilt EQ and Limiter on Master.
    const bool noFx = argc > 3 && juce::String (argv[3]) == "nofx";
    auto slot = [&] (const char* bus, int n, sonoveil::fx::Type t, float mix) {
        const std::string base = std::string ("fx.") + bus + "." + std::to_string (n) + ".";
        set (p, base + "type", noFx ? 0.0f : (float) t);
        set (p, base + "mix", mix);
        const auto& ti = sonoveil::fx::info (t);
        for (int k = 0; k < ti.numParams; ++k)
            set (p, base + "p" + std::to_string (k + 1), sonoveil::fx::normalised (t, k, ti.params[(size_t) k].defaultValue));
        return base;
    };
    slot ("sendA", 1, sonoveil::fx::Type::hall, 100.0f);
    slot ("master", 1, sonoveil::fx::Type::ensemble, 40.0f);
    const auto imager = slot ("master", 2, sonoveil::fx::Type::stereoImager, 100.0f);
    set (p, imager + "p1", sonoveil::fx::normalised (sonoveil::fx::Type::stereoImager, 0, 120.0f));
    const auto eq = slot ("a", 1, sonoveil::fx::Type::parametricEq, 100.0f);
    set (p, eq + "p4", sonoveil::fx::normalised (sonoveil::fx::Type::parametricEq, 3, 3.0f));
    slot ("b", 1, sonoveil::fx::Type::compressor, 100.0f);
    slot ("sendB", 1, sonoveil::fx::Type::pingPongDelay, 100.0f);
    const auto tilt = slot ("master", 3, sonoveil::fx::Type::tiltEq, 100.0f);
    set (p, tilt + "p1", sonoveil::fx::normalised (sonoveil::fx::Type::tiltEq, 0, -2.0f));
    slot ("master", 4, sonoveil::fx::Type::limiter, 100.0f);
    // argv[3] = "heavy" (Phase 5-9): the heaviest types instead (Shimmer, Hall, Reverse Reverb, Cloud, Freeze,
    // Ensemble, Exciter; Spectral Blur, the heaviest of all, was removed before the first release - D-076)
    if (argc > 3 && juce::String (argv[3]) == "heavy")
    {
        using T = sonoveil::fx::Type;
        for (const char* b : { "a", "b" }) slot (b, 1, T::off, 100.0f);
        slot ("sendA", 1, T::shimmer, 100.0f);
        slot ("sendB", 1, T::cloud, 100.0f);
        slot ("master", 1, T::off, 100.0f);
        slot ("master", 2, T::hall, 25.0f);
        slot ("master", 3, T::reverseReverb, 20.0f);
        slot ("master", 4, T::freezeReverb, 20.0f);
        slot ("master", 5, T::ensemble, 40.0f);
        slot ("master", 6, T::exciter, 100.0f);
    }
    for (const char* l : { "A", "B", "C", "D" })
    {
        set (p, std::string ("fx.sendA.from") + l, noFx ? 0.0f : 30.0f);
        set (p, std::string ("fx.sendB.from") + l, noFx ? 0.0f : 15.0f);
    }
    // Space Designer fully active (Phase 3): every layer stage and the global stage non-neutral
    for (const char* l : { "a", "b", "c", "d" })
    {
        set (p, ("layer." + std::string (l) + ".depth").c_str(), 40.0f);
        set (p, ("layer." + std::string (l) + ".elevation").c_str(), 30.0f);
        set (p, ("layer." + std::string (l) + ".diffusion").c_str(), 50.0f);
    }
    for (const char* id : { "space.depth", "space.elevation", "space.diffusion", "space.motion", "space.lowMono" }) set (p, id, 50.0f);
    set (p, "space.width", 140.0f);
    set (p, "mod.lfo3.scope", 1.0f); // Poly
    set (p, "mod.lfo3.mode", 1.0f);  // Note Trigger
    set (p, "mod.lfo3.voicePhase", 100.0f);
    // 32 routes from LFOs, the macros and velocity to continuous destinations of all layers
    std::vector<sonoveil::mod::Route> routes;
    const char* dests[] = { "filter.cutoff", "level", "pan", "width", "filter.resonance", "amp.sustain", "fine", "filter.envAmount" };
    for (int l = 0; l < 4; ++l)
        for (int k = 0; k < 8; ++k)
        {
            sonoveil::mod::Route r;
            // Phase 4B: per layer, cutoff from velocity and pan / fine from a Poly LFO (12 Poly routes in all)
            r.source = (k % 2 == 0) ? "lfo1" : (k % 3 == 0 ? "macro.sound.1" : "lfo2");
            // argv[4]: "poly" = 12 of the 32 routes Poly (velocity -> cutoff, Poly LFO 3 -> pan / fine);
            // default = the SPEC §14 reference patch (Global routes only)
            const juce::String variant = argc > 4 ? juce::String (argv[4]) : juce::String ("global");
            if (k == 0 && (variant == "poly" || variant == "velonly")) r.source = "velocity";
            if ((k == 2 || k == 6) && (variant == "poly" || variant == "lfoonly")) r.source = "lfo3";
            r.destination = std::string ("layer.") + (char) ('a' + l) + "." + dests[k];
            r.amount = 0.1f;
            routes.push_back (r);
        }
    const auto error = p.setModRoutes (routes);
    if (error.isNotEmpty()) { std::fprintf (stderr, "routes: %s\n", error.toRawUTF8()); return 1; }

    p.prepareToPlay (sr, block);
    juce::AudioBuffer<float> buffer (2, block);
    const int blocks = (int) (seconds * sr / block);
    std::vector<double> times;
    times.reserve ((size_t) blocks);
    const int chord[] = { 48, 52, 55, 59, 62, 64, 67, 71 };
    for (int k = 0; k < blocks; ++k)
    {
        juce::MidiBuffer midi;
        if (k % 375 == 0) // re-trigger the chord every 2 s (attack and release phases included)
            for (int n : chord) { midi.addEvent (juce::MidiMessage::noteOff (1, n), 0); midi.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 90), 1); }
        buffer.clear();
        const auto t0 = std::chrono::steady_clock::now();
        p.processBlock (buffer, midi);
        times.push_back (std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
    }
    std::sort (times.begin(), times.end());
    const double period = block / sr;
    auto pct = [&] (double q) { return times[(size_t) std::min ((double) times.size() - 1, q * (double) times.size())] / period * 100.0; };
    std::printf ("SONOVEIL bench: %d blocks of %d @ %.0f Hz, 8 voices x 4 layers (VA u4, FM u2 4-op, WT u2, Noise), 32 routes (argv[4] = poly: 12 Poly), 8 FX (Hall, Ensemble, Imager, EQ, Compressor, Ping Pong, Tilt EQ, Limiter; argv[3] = heavy: the 8 heaviest), Space Designer on (all stages)\n", blocks, block, sr);
    std::printf ("block time %% of period: p50 %.1f  p90 %.1f  p99 %.1f  max %.1f  (target p99 < 50)\n", pct (0.5), pct (0.9), pct (0.99), times.back() / period * 100.0);
    return 0;
}
