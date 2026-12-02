#include "Core/ParameterRegistry.h"
#include "Core/FxTypes.h"
#include "Core/ModRouting.h"

#include <algorithm>
#include <cmath>
#include <cctype>
#include <deque>
#include <limits>
#include <set>
#include <vector>

namespace sonoveil
{
// --------------------------------------------------------------------------- value mapping
float skewExponent (const ParameterDescriptor& d) noexcept
{
    if (! d.isSkewed() || d.kind != ParamKind::continuous) return 1.0f;
    const float proportion = (d.skewCentre - d.minValue) / (d.maxValue - d.minValue);
    if (! (proportion > 0.0f && proportion < 1.0f)) return 1.0f;
    return std::log (0.5f) / std::log (proportion);
}

static float snap (const ParameterDescriptor& d, float value) noexcept
{
    // The same arithmetic as the host parameter of each kind, so host values and Core values agree:
    // a value exactly between two steps must land on the same step in both.
    if (d.kind == ParamKind::toggle) return value >= 0.5f ? 1.0f : 0.0f; // as juce::AudioParameterBool
    // juce::AudioParameterChoice: roundToInt (ties to even)
    if (d.kind != ParamKind::continuous) return std::nearbyint (value);
    // juce::NormalisableRange::snapToLegalValue: floor (x + 0.5), a tie goes up. (Ties to even put
    // -51.75 dB at -51.8 with a 0.1 dB step where the host parameter says -51.7.)
    if (d.interval > 0.0f) return d.minValue + d.interval * std::floor ((value - d.minValue) / d.interval + 0.5f);
    return value;
}

float sanitise (const ParameterDescriptor& d, float value) noexcept
{
    if (! std::isfinite (value)) return d.defaultValue;
    return std::clamp (snap (d, std::clamp (value, d.minValue, d.maxValue)), d.minValue, d.maxValue);
}

float toNormalised (const ParameterDescriptor& d, float value) noexcept
{
    const float span = d.maxValue - d.minValue;
    if (span <= 0.0f) return 0.0f;
    const float proportion = std::clamp ((sanitise (d, value) - d.minValue) / span, 0.0f, 1.0f);
    const float skew = skewExponent (d);
    return skew == 1.0f ? proportion : std::pow (proportion, skew);
}

float fromNormalised (const ParameterDescriptor& d, float normalised) noexcept
{
    float proportion = std::isfinite (normalised) ? std::clamp (normalised, 0.0f, 1.0f) : toNormalised (d, d.defaultValue);
    const float skew = skewExponent (d);
    if (skew != 1.0f && proportion > 0.0f) proportion = std::exp (std::log (proportion) / skew);
    return sanitise (d, d.minValue + (d.maxValue - d.minValue) * proportion);
}

namespace params
{
namespace
{
// Ids are string literals (static storage) so descriptors can hold string_views.
constexpr std::array<std::string_view, numSoundMacros> soundIds {
    "macro.sound.1", "macro.sound.2", "macro.sound.3", "macro.sound.4",
    "macro.sound.5", "macro.sound.6", "macro.sound.7", "macro.sound.8"
};
constexpr std::array<std::string_view, numFxMacros> fxIds {
    "macro.fx.1", "macro.fx.2", "macro.fx.3", "macro.fx.4",
    "macro.fx.5", "macro.fx.6", "macro.fx.7", "macro.fx.8"
};
// Host-facing names are fixed ("Sound Macro N"): the per-preset display name lives in the preset
// (SPEC §6), so the host name never changes under an automation lane (same policy as FMLUME).
constexpr std::array<std::string_view, numSoundMacros> soundNames {
    "Sound Macro 1", "Sound Macro 2", "Sound Macro 3", "Sound Macro 4",
    "Sound Macro 5", "Sound Macro 6", "Sound Macro 7", "Sound Macro 8"
};
constexpr std::array<std::string_view, numFxMacros> fxNames {
    "FX Macro 1", "FX Macro 2", "FX Macro 3", "FX Macro 4",
    "FX Macro 5", "FX Macro 6", "FX Macro 7", "FX Macro 8"
};

ParameterDescriptor macro (std::string_view id, std::string_view name, std::string_view group)
{
    ParameterDescriptor d;
    d.id = id;
    d.name = name;
    d.group = group;
    d.kind = ParamKind::continuous;
    d.minValue = 0.0f;
    d.maxValue = 100.0f;
    d.defaultValue = 50.0f; // Init value; presets store their own macro positions
    d.unit = "%";
    d.smoothingMs = 20.0f;
    d.automatable = true;
    d.modulatable = true;   // SPEC §9.1: macros may be modulated
    return d;
}

// ---- generated ids need stable storage (descriptors hold string_views) ----
std::string_view keep (std::string text)
{
    static std::deque<std::string> storage; // only touched while the registry is built (once)
    storage.push_back (std::move (text));
    return storage.back();
}

constexpr std::string_view engineChoices[] = { "VA", "FM", "Wavetable", "Noise", "Additive" }; // grows at the end only
constexpr std::string_view filterChoices[] = { "LP 12", "LP 24", "HP 12", "HP 24", "BP 12", "Notch 12", "Notch 24" };
constexpr std::string_view vaWaveChoices[] = { "Sine", "Triangle", "Saw", "Pulse" };
constexpr std::string_view fmAlgorithmChoices[] = { "2>1", "3>2>1", "4>3>2>1", "2>1 + 4>3", "2+3>1" };
constexpr std::string_view polyphonyChoices[] = { "16", "32", "64" };
constexpr std::string_view wtTableChoices[] = { "Soft Morph", "Glass", "Vocal", "Organ", "Pulse Sweep" };
constexpr std::string_view wtWarpChoices[] = { "None", "Bend", "Mirror" };
constexpr std::string_view wtInterpChoices[] = { "Smooth", "Stepped" };
constexpr std::string_view noiseColorChoices[] = { "White", "Pink", "Brown" };
constexpr std::string_view arpModeChoices[] = { "Up", "Down", "Up-Down", "Random", "As Played", "Chord" };
constexpr std::string_view arpRateChoices[] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
constexpr std::string_view gateRateChoices[] = { "1/8", "1/16", "1/32" };
constexpr std::string_view seqRateChoices[] = { "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T", "1/2", "1 bar" }; // grows at the end only
constexpr std::string_view lfoShapeChoices[] = { "Sine", "Triangle", "Saw", "Square", "S&H" };
constexpr std::string_view lfoDivisionChoices[] = { "1/16", "1/8", "1/4", "1/2", "1 bar", "2 bars", "4 bars", "8 bars", // grows at the end only
                                                     "1/32", "1/16T", "1/8T", "1/4T", "1/2T", "1/16D", "1/8D", "1/4D",
                                                     "16 bars", "32 bars", "64 bars", "128 bars" };
// Math inputs: "None" + every modulation source in enum order (the enum only grows at the end).
std::span<const std::string_view> mathInputChoices()
{
    static const std::vector<std::string_view> list = [] {
        std::vector<std::string_view> v { "None" };
        for (int i = 0; i < mod::numSources; ++i) v.push_back (mod::sourceName (i));
        return v;
    }();
    return list;
}
constexpr std::string_view scopeChoices[] = { "Global", "Poly" };
constexpr std::string_view timeModeChoices[] = { "Free", "Note Trigger", "Transport", "One Shot" };
constexpr std::string_view randomTypeChoices[] = { "S&H", "Smooth", "Walk", "Organic" };
constexpr std::string_view followerInputChoices[] = { "Layer A", "Layer B", "Layer C", "Layer D", "Master (pre-FX)", "Sidechain" };
constexpr std::string_view mathOpChoices[] = { "Add", "Multiply", "Min", "Max", "Invert", "Quantize", "Slew", "Clamp", "S&H", "Lag", "Curve" };

struct Builder
{
    std::vector<ParameterDescriptor>& list;
    std::string_view group;

    ParameterDescriptor& add (std::string id, std::string name, float lo, float hi, float def, std::string_view unit,
                              float skewCentre = std::numeric_limits<float>::quiet_NaN(), float interval = 0.0f,
                              float smoothingMs = 20.0f, bool modulatable = true)
    {
        ParameterDescriptor d;
        d.id = keep (std::move (id));
        d.name = keep (std::move (name));
        d.group = group;
        d.minValue = lo;
        d.maxValue = hi;
        d.defaultValue = def;
        d.skewCentre = skewCentre;
        d.interval = interval;
        d.unit = unit;
        d.smoothingMs = smoothingMs;
        d.modulatable = modulatable;
        list.push_back (d);
        return list.back();
    }
    // Integer-stepped, not smoothed, not modulated (structural, e.g. unison count, transpose).
    ParameterDescriptor& integer (std::string id, std::string name, float lo, float hi, float def, std::string_view unit, bool automatable = true)
    {
        auto& d = add (std::move (id), std::move (name), lo, hi, def, unit, std::numeric_limits<float>::quiet_NaN(), 1.0f, 0.0f, false);
        d.automatable = automatable;
        return d;
    }
    ParameterDescriptor& toggle (std::string id, std::string name, bool def, bool automatable = true)
    {
        auto& d = add (std::move (id), std::move (name), 0.0f, 1.0f, def ? 1.0f : 0.0f, "", std::numeric_limits<float>::quiet_NaN(), 1.0f, 0.0f, false);
        d.kind = ParamKind::toggle;
        d.automatable = automatable;
        return d;
    }
    ParameterDescriptor& choice (std::string id, std::string name, std::span<const std::string_view> items, int def, bool automatable)
    {
        auto& d = add (std::move (id), std::move (name), 0.0f, (float) (items.size() - 1), (float) def, "", std::numeric_limits<float>::quiet_NaN(), 1.0f, 0.0f, false);
        d.kind = ParamKind::choice;
        d.choices = items;
        d.automatable = automatable;
        return d;
    }
    // Envelope time: 1 ms .. 120 s, log-like (SPEC §4: attack / decay / release 1 ms - 120 s).
    ParameterDescriptor& time (std::string id, std::string name, float def)
    {
        return add (std::move (id), std::move (name), 0.001f, 120.0f, def, "s", 1.0f, 0.0f, 0.0f, true);
    }
};

void addLayer (std::vector<ParameterDescriptor>& list, char slot, bool enabledByDefault, int defaultEngine)
{
    const std::string p = std::string ("layer.") + slot + ".";
    const std::string n = std::string ("Layer ") + (char) std::toupper (slot) + " ";
    Builder b { list, keep (std::string ("Layer ") + (char) std::toupper (slot)) };

    // common (SPEC §4)
    b.toggle (p + "enabled", n + "Enabled", enabledByDefault, false);
    b.choice (p + "engine", n + "Engine", engineChoices, defaultEngine, false);
    b.add (p + "level", n + "Level", -60.0f, 6.0f, 0.0f, "dB", -12.0f);
    b.add (p + "pan", n + "Pan", -100.0f, 100.0f, 0.0f, "%");
    b.add (p + "width", n + "Width", 0.0f, 200.0f, 100.0f, "%");
    b.integer (p + "transpose", n + "Transpose", -24.0f, 24.0f, 0.0f, "st");
    b.add (p + "fine", n + "Fine", -100.0f, 100.0f, 0.0f, "ct");
    b.integer (p + "keyLow", n + "Key Low", 0.0f, 127.0f, 0.0f, "", false);
    b.integer (p + "keyHigh", n + "Key High", 0.0f, 127.0f, 127.0f, "", false);
    b.integer (p + "velLow", n + "Velocity Low", 1.0f, 127.0f, 1.0f, "", false);
    b.integer (p + "velHigh", n + "Velocity High", 1.0f, 127.0f, 127.0f, "", false);
    // amp envelope
    b.time (p + "amp.attack", n + "Amp Attack", 0.01f);
    b.add (p + "amp.attackCurve", n + "Amp Attack Curve", -100.0f, 100.0f, 0.0f, "%"); // 0 = linear, + = fast start, - = slow start
    b.time (p + "amp.decay", n + "Amp Decay", 1.0f);
    b.add (p + "amp.sustain", n + "Amp Sustain", 0.0f, 100.0f, 100.0f, "%");
    b.time (p + "amp.release", n + "Amp Release", 0.5f);
    b.add (p + "amp.velocity", n + "Amp Velocity", 0.0f, 100.0f, 50.0f, "%");
    // filter (SPEC §4: LP/HP/BP/Notch, 12/24 dB, cutoff, resonance, drive, key tracking)
    b.choice (p + "filter.type", n + "Filter Type", filterChoices, 0, false);
    b.add (p + "filter.cutoff", n + "Filter Cutoff", 20.0f, 20000.0f, 20000.0f, "Hz", 1000.0f);
    b.add (p + "filter.resonance", n + "Filter Resonance", 0.0f, 100.0f, 0.0f, "%");
    b.add (p + "filter.drive", n + "Filter Drive", 0.0f, 100.0f, 0.0f, "%");
    b.add (p + "filter.keytrack", n + "Filter Keytrack", 0.0f, 100.0f, 0.0f, "%");
    b.add (p + "filter.envAmount", n + "Filter Env Amount", -5.0f, 5.0f, 0.0f, "oct");
    b.time (p + "fenv.attack", n + "Filter Env Attack", 0.01f);
    b.add (p + "fenv.attackCurve", n + "Filter Env Attack Curve", -100.0f, 100.0f, 0.0f, "%");
    b.time (p + "fenv.decay", n + "Filter Env Decay", 1.0f);
    b.add (p + "fenv.sustain", n + "Filter Env Sustain", 0.0f, 100.0f, 100.0f, "%");
    b.time (p + "fenv.release", n + "Filter Env Release", 0.5f);

    // VA engine (SPEC §4: 2 oscillators, Sine/Triangle/Saw/Pulse, pulse width, mix, unison, detune, drift)
    const std::string va = p + "va.";
    b.choice (va + "osc1.wave", n + "VA Osc1 Wave", vaWaveChoices, 2, false);
    b.add (va + "osc1.pw", n + "VA Osc1 Pulse Width", 5.0f, 95.0f, 50.0f, "%");
    b.choice (va + "osc2.wave", n + "VA Osc2 Wave", vaWaveChoices, 2, false);
    b.add (va + "osc2.pw", n + "VA Osc2 Pulse Width", 5.0f, 95.0f, 50.0f, "%");
    b.integer (va + "osc2.semi", n + "VA Osc2 Semi", -24.0f, 24.0f, 0.0f, "st");
    b.add (va + "osc2.fine", n + "VA Osc2 Fine", -100.0f, 100.0f, 0.0f, "ct");
    b.add (va + "mix", n + "VA Osc Mix", 0.0f, 100.0f, 0.0f, "%");
    b.integer (va + "unison", n + "VA Unison", 1.0f, 8.0f, 1.0f, "");
    b.add (va + "detune", n + "VA Detune", 0.0f, 100.0f, 10.0f, "ct");
    b.add (va + "spread", n + "VA Stereo Spread", 0.0f, 100.0f, 50.0f, "%");
    b.add (va + "drift", n + "VA Drift", 0.0f, 100.0f, 10.0f, "%");

    // FM / PM engine (SPEC §4.1: 2-4 ops, fixed algorithms, ratio 0.125-16 (init 1), index 0-8 rad (init 0))
    const std::string fm = p + "fm.";
    b.choice (fm + "algorithm", n + "FM Algorithm", fmAlgorithmChoices, 0, false);
    b.add (fm + "feedback", n + "FM Feedback", 0.0f, 100.0f, 0.0f, "%");
    b.integer (fm + "unison", n + "FM Unison", 1.0f, 8.0f, 1.0f, "");
    b.add (fm + "detune", n + "FM Detune", 0.0f, 50.0f, 5.0f, "ct");
    b.add (fm + "spread", n + "FM Stereo Spread", 0.0f, 100.0f, 50.0f, "%");
    for (int op = 1; op <= 4; ++op)
    {
        const std::string o = fm + "op" + std::to_string (op) + ".";
        const std::string on = n + "FM Op" + std::to_string (op) + " ";
        b.add (o + "ratio", on + "Ratio", 0.125f, 16.0f, 1.0f, "", 2.0f);
        b.add (o + "detune", on + "Detune", -50.0f, 50.0f, 0.0f, "ct");
        b.add (o + "level", on + "Level", 0.0f, 100.0f, 100.0f, "%");
        b.add (o + "index", on + "Index", 0.0f, 8.0f, 0.0f, "rad");
        b.time (o + "attack", on + "Attack", 0.01f);
        b.time (o + "decay", on + "Decay", 1.0f);
        b.add (o + "sustain", on + "Sustain", 0.0f, 100.0f, 100.0f, "%");
        b.time (o + "release", on + "Release", 0.5f);
    }

    // Wavetable engine (SPEC §4: position, interpolation, warp, unison, detune, built-in tables)
    const std::string wt = p + "wt.";
    b.choice (wt + "table", n + "WT Table", wtTableChoices, 0, false);
    b.add (wt + "position", n + "WT Position", 0.0f, 100.0f, 0.0f, "%");
    b.choice (wt + "interpolation", n + "WT Interpolation", wtInterpChoices, 0, false);
    b.choice (wt + "warp", n + "WT Warp", wtWarpChoices, 0, false);
    b.add (wt + "warpAmount", n + "WT Warp Amount", 0.0f, 100.0f, 0.0f, "%");
    b.integer (wt + "unison", n + "WT Unison", 1.0f, 8.0f, 1.0f, "");
    b.add (wt + "detune", n + "WT Detune", 0.0f, 100.0f, 10.0f, "ct");
    b.add (wt + "spread", n + "WT Stereo Spread", 0.0f, 100.0f, 50.0f, "%");

    // Noise engine (SPEC §4: white/pink/brown, color, resonance, stereo decorrelation, slow amplitude variation)
    const std::string nz = p + "noise.";
    b.choice (nz + "type", n + "Noise Type", noiseColorChoices, 1, false);
    b.add (nz + "color", n + "Noise Color", -100.0f, 100.0f, 0.0f, "%");          // tilt: - darker, + brighter
    b.add (nz + "resonance", n + "Noise Resonance", 0.0f, 100.0f, 0.0f, "%");     // pitched (key-tracked) band-pass mix
    b.add (nz + "decorrelation", n + "Noise Stereo", 0.0f, 100.0f, 100.0f, "%");  // 0 = mono, 100 = independent L/R
    b.add (nz + "variation", n + "Noise Variation", 0.0f, 100.0f, 0.0f, "%");     // slow random amplitude movement
    b.add (nz + "variationRate", n + "Noise Variation Rate", 0.02f, 4.0f, 0.3f, "Hz", 0.3f);

    // Additive engine (SPEC §4: 16-32 partials, spectral tilt, odd/even, inharmonicity, octave mix)
    const std::string ad = p + "add.";
    b.integer (ad + "partials", n + "Additive Partials", 16.0f, 32.0f, 24.0f, "");
    b.add (ad + "tilt", n + "Additive Tilt", -12.0f, 6.0f, -6.0f, "dB/oct");
    b.add (ad + "oddEven", n + "Additive Odd/Even", -100.0f, 100.0f, 0.0f, "%"); // - odd only, + even boosted
    b.add (ad + "inharmonicity", n + "Additive Inharmonicity", 0.0f, 100.0f, 0.0f, "%");
    b.add (ad + "octaveMix", n + "Additive Octave Mix", 0.0f, 100.0f, 0.0f, "%");  // emphasis on octave partials (1,2,4,8,16)
    b.integer (ad + "unison", n + "Additive Unison", 1.0f, 4.0f, 1.0f, "");
    b.add (ad + "detune", n + "Additive Detune", 0.0f, 50.0f, 6.0f, "ct");
    b.add (ad + "spread", n + "Additive Stereo Spread", 0.0f, 100.0f, 50.0f, "%");

    // Layer arpeggiator (D-028): this layer plays the held chord as a tempo-synced arpeggio
    const std::string ar = p + "arp.";
    b.toggle (ar + "enabled", n + "Arp On", false, false);
    b.choice (ar + "mode", n + "Arp Mode", arpModeChoices, 0, false);
    b.choice (ar + "rate", n + "Arp Rate", arpRateChoices, 3, false);
    b.integer (ar + "octaves", n + "Arp Octaves", 1.0f, 4.0f, 1.0f, "", false);
    b.add (ar + "gate", n + "Arp Gate", 5.0f, 100.0f, 50.0f, "%");
    b.add (ar + "swing", n + "Arp Swing", 0.0f, 75.0f, 0.0f, "%");

    // Layer rhythm gate (D-028): 16-step on/off pattern on the layer level
    const std::string gt = p + "gate.";
    b.toggle (gt + "enabled", n + "Gate On", false, false);
    b.integer (gt + "pattern", n + "Gate Pattern", 0.0f, 65535.0f, 43690.0f, "", false); // bit i = step i (1 = open); default x.x.x.x...
    b.integer (gt + "length", n + "Gate Length", 1.0f, 16.0f, 16.0f, "", false);
    b.choice (gt + "rate", n + "Gate Rate", gateRateChoices, 1, false);
    b.add (gt + "depth", n + "Gate Depth", 0.0f, 100.0f, 100.0f, "%");
    b.add (gt + "smooth", n + "Gate Smooth", 0.0f, 100.0f, 20.0f, "%");
}

std::vector<ParameterDescriptor> build()
{
    std::vector<ParameterDescriptor> list;

    ParameterDescriptor gain;
    gain.id = masterOutputGain;
    gain.name = "Output Gain";
    gain.group = "Master";
    gain.minValue = -60.0f;
    gain.maxValue = 12.0f;     // series range: POLYBRISK / FMLUME use -60..+12 dB
    gain.defaultValue = 0.0f;
    gain.skewCentre = 0.0f;    // 0 dB in the middle, as in the series
    gain.unit = "dB";
    gain.smoothingMs = 20.0f;
    gain.modulatable = false; // output safety stage is not a modulation destination
    list.push_back (gain);

    for (int i = 0; i < numSoundMacros; ++i)
        list.push_back (macro (soundIds[(std::size_t) i], soundNames[(std::size_t) i], "Sound Macros"));
    for (int i = 0; i < numFxMacros; ++i)
        list.push_back (macro (fxIds[(std::size_t) i], fxNames[(std::size_t) i], "FX Macros"));

    Builder voice { list, "Voice" };
    voice.choice ("voice.polyphony", "Polyphony", polyphonyChoices, 1, false); // SPEC §4: 16/32/64, init 32
    voice.integer ("voice.bendRange", "Pitch Bend Range", 0.0f, 24.0f, 2.0f, "st", false);

    addLayer (list, 'a', true, 0);  // SPEC §4 initial assignment: A = VA, B = FM, C = Wavetable, D = Noise
    addLayer (list, 'b', false, 1);
    addLayer (list, 'c', false, 2);
    addLayer (list, 'd', false, 3);

    // Global LFOs (SPEC §9: up to 8; Phase 1 registers 2, more are appended later)
    for (int i = 1; i <= 2; ++i)
    {
        Builder lfo { list, "Modulation" };
        const std::string p = "mod.lfo" + std::to_string (i) + ".";
        const std::string n = "LFO " + std::to_string (i) + " ";
        lfo.add (p + "rate", n + "Rate", 0.001f, 20.0f, 0.5f, "Hz", 1.0f); // SPEC §9: 0.001..20 Hz (Phase 4B, was 0.01)
        lfo.choice (p + "shape", n + "Shape", lfoShapeChoices, 0, false);
        lfo.toggle (p + "sync", n + "Tempo Sync", false, false);
        lfo.choice (p + "division", n + "Sync Division", lfoDivisionChoices, 4, false);
        lfo.add (p + "phase", n + "Phase", 0.0f, 100.0f, 0.0f, "%", std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f, false);
    }

    // XY pads (SPEC §6: 2 pads / 4 axes; host-automatable, modulation sources "xy1x" ... "xy2y")
    {
        Builder xy { list, "XY" };
        for (int pad = 1; pad <= 2; ++pad)
            for (const char* axis : { "x", "y" })
                xy.add ("xy." + std::to_string (pad) + "." + axis, "XY " + std::to_string (pad) + " " + (char) std::toupper (axis[0]), 0.0f, 100.0f, 50.0f, "%");
    }

    // Step sequencer 1 (SPEC §9 Step Sequencer, pulled forward by D-028): a modulation source "seq1"
    {
        Builder seq { list, "Modulation" };
        seq.choice ("mod.seq1.rate", "Step Seq Rate", seqRateChoices, 1, false);
        seq.integer ("mod.seq1.length", "Step Seq Length", 1.0f, 64.0f, 8.0f, "", false); // 64 steps from Phase 4B
        seq.add ("mod.seq1.glide", "Step Seq Glide", 0.0f, 100.0f, 0.0f, "%");
        // the step values moved to the modulation data in Phase 4B (mod.seq1.step1..16 are migrated, D-042)
    }

    // The Phase 1 prototype FX ids (proto.*) were removed in Phase 4A and are migrated on load
    // (Core/FxMigration, docs/DECISIONS.md D-016, D-038).

    // Space Designer (SPEC §7, Phase 3). Appended after the Phase 1/2 ids so their order is unchanged.
    // Neutral values (all defaults) are transparent apart from the flat all-pass phase of the band split.
    {
        Builder sp { list, "Space" };
        for (char slot : { 'a', 'b', 'c', 'd' })
        {
            const std::string p = std::string ("layer.") + slot + ".";
            const std::string n = std::string ("Layer ") + (char) std::toupper (slot) + " ";
            sp.add (p + "depth", n + "Depth", 0.0f, 100.0f, 0.0f, "%");
            sp.add (p + "elevation", n + "Elevation", -100.0f, 100.0f, 0.0f, "%");
            sp.add (p + "diffusion", n + "Diffusion", 0.0f, 100.0f, 0.0f, "%");
        }
        sp.add ("space.pan", "Space Pan", -100.0f, 100.0f, 0.0f, "%");
        sp.add ("space.width", "Space Width", 0.0f, 200.0f, 100.0f, "%");
        sp.add ("space.depth", "Space Depth", -100.0f, 100.0f, 0.0f, "%");
        sp.add ("space.elevation", "Space Elevation", -100.0f, 100.0f, 0.0f, "%");
        sp.add ("space.diffusion", "Space Diffusion", 0.0f, 100.0f, 0.0f, "%");
        sp.add ("space.size", "Space Size", 0.0f, 100.0f, 50.0f, "%");
        sp.add ("space.motion", "Space Motion", 0.0f, 100.0f, 0.0f, "%");
        sp.add ("space.lowMono", "Space Low Mono", 0.0f, 100.0f, 0.0f, "%");
        sp.add ("space.xover1", "Space Crossover 1", 40.0f, 500.0f, 120.0f, "Hz", 120.0f);
        sp.add ("space.xover2", "Space Crossover 2", 150.0f, 4000.0f, 600.0f, "Hz", 600.0f);
        sp.add ("space.xover3", "Space Crossover 3", 800.0f, 16000.0f, 3000.0f, "Hz", 3000.0f);
        for (int band = 1; band <= 4; ++band)
        {
            const std::string p = "space.band" + std::to_string (band) + ".";
            const std::string n = "Space Band " + std::to_string (band) + " ";
            sp.add (p + "width", n + "Width", 0.0f, 200.0f, 100.0f, "%");
            sp.add (p + "gain", n + "Gain", -24.0f, 12.0f, 0.0f, "dB");
            sp.toggle (p + "mono", n + "Mono", false);
            sp.toggle (p + "solo", n + "Solo", false, false); // monitoring aid: not automatable
        }
    }

    // Modulators (SPEC §9, Phase 4B, D-041). Appended at the end; LFO 1-2 and Step Seq 1 keep their
    // earlier ids and only receive the new settings here.
    {
        Builder m { list, "Modulation" };
        auto scopeMode = [&] (const std::string& p, const std::string& n, int defMode) {
            m.choice (p + "scope", n + "Scope", scopeChoices, 0, false);
            m.choice (p + "mode", n + "Time Mode", timeModeChoices, defMode, false);
        };
        for (int i = 1; i <= mod::numLfos; ++i)
        {
            const std::string p = "mod.lfo" + std::to_string (i) + ".", n = "LFO " + std::to_string (i) + " ";
            if (i > 2)
            {
                m.add (p + "rate", n + "Rate", 0.001f, 20.0f, 0.5f, "Hz", 1.0f);
                m.choice (p + "shape", n + "Shape", lfoShapeChoices, 0, false);
                m.toggle (p + "sync", n + "Tempo Sync", false, false);
                m.choice (p + "division", n + "Sync Division", lfoDivisionChoices, 4, false);
                m.add (p + "phase", n + "Phase", 0.0f, 100.0f, 0.0f, "%", std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f, false);
            }
            scopeMode (p, n, 2); // Transport: free-running, locked to the song position while synced and playing (as in Phase 1-4A)
            m.add (p + "offset", n + "Offset", -100.0f, 100.0f, 0.0f, "%");
            m.add (p + "delay", n + "Delay", 0.0f, 10.0f, 0.0f, "s", 1.0f, 0.0f, 0.0f, false);
            m.add (p + "fade", n + "Fade In", 0.0f, 10.0f, 0.0f, "s", 1.0f, 0.0f, 0.0f, false);
            m.add (p + "smooth", n + "Smoothing", 0.0f, 100.0f, 0.0f, "%", std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f, false);
            m.add (p + "voicePhase", n + "Voice Phase", 0.0f, 100.0f, 0.0f, "%", std::numeric_limits<float>::quiet_NaN(), 0.0f, 0.0f, false);
        }
        for (int i = 1; i <= mod::numMsegs; ++i)
        {
            const std::string p = "mod.mseg" + std::to_string (i) + ".", n = "MSEG " + std::to_string (i) + " ";
            scopeMode (p, n, 1);
            m.add (p + "time", n + "Time", 0.01f, 60.0f, 2.0f, "s", 2.0f);
            m.toggle (p + "sync", n + "Tempo Sync", false, false);
            m.choice (p + "division", n + "Sync Length", lfoDivisionChoices, 4, false);
        }
        for (int i = 1; i <= mod::numRandoms; ++i)
        {
            const std::string p = "mod.random" + std::to_string (i) + ".", n = "Random " + std::to_string (i) + " ";
            scopeMode (p, n, 0);
            m.choice (p + "type", n + "Type", randomTypeChoices, 1, false);
            m.add (p + "rate", n + "Rate", 0.01f, 50.0f, 1.0f, "Hz", 2.0f);
            m.toggle (p + "sync", n + "Tempo Sync", false, false);
            m.choice (p + "division", n + "Sync Division", lfoDivisionChoices, 2, false);
            m.add (p + "smooth", n + "Smoothing", 0.0f, 100.0f, 0.0f, "%");
            m.integer (p + "seed", n + "Seed", 0.0f, 9999.0f, (float) (i * 1000 + 7), "", false);
        }
        for (int i = 1; i <= mod::numSeqs; ++i)
        {
            const std::string p = "mod.seq" + std::to_string (i) + ".", n = "Step Seq " + std::to_string (i) + " ";
            if (i > 1)
            {
                m.choice (p + "rate", n + "Rate", seqRateChoices, 1, false);
                m.integer (p + "length", n + "Length", 1.0f, 64.0f, 8.0f, "", false);
                m.add (p + "glide", n + "Glide", 0.0f, 100.0f, 0.0f, "%");
            }
            scopeMode (p, n, 2);
        }
        for (int i = 1; i <= mod::numFollowers; ++i)
        {
            const std::string p = "mod.follower" + std::to_string (i) + ".", n = "Follower " + std::to_string (i) + " ";
            m.choice (p + "input", n + "Input", followerInputChoices, 4, false);
            m.add (p + "attack", n + "Attack", 1.0f, 1000.0f, 20.0f, "ms", 30.0f);
            m.add (p + "release", n + "Release", 10.0f, 5000.0f, 300.0f, "ms", 300.0f);
            m.add (p + "gain", n + "Sensitivity", -24.0f, 24.0f, 0.0f, "dB");
        }
        // Motion Speed (SPEC 9.2): time scale of the free-running modulators (tempo-synced ones keep the tempo)
        m.add ("mod.speed", "Motion Speed", 25.0f, 400.0f, 100.0f, "%", 100.0f);
        for (int i = 1; i <= mod::numMaths; ++i)
        {
            const std::string p = "mod.math" + std::to_string (i) + ".", n = "Math " + std::to_string (i) + " ";
            m.choice (p + "op", n + "Operation", mathOpChoices, 0, false);
            m.choice (p + "inA", n + "Input A", mathInputChoices(), 0, false);
            m.choice (p + "inB", n + "Input B", mathInputChoices(), 0, false);
            m.add (p + "amount", n + "Amount", 0.0f, 100.0f, 50.0f, "%");
        }
    }

    // FX system (SPEC §8, Phase 4A, D-037). Appended at the end.
    {
        Builder fxb { list, "FX" };
        fxb.toggle ("fx.bypassAll", "FX Bypass All", false);
        fxb.toggle ("fx.spillover", "FX Tail Spillover", true, false);
        for (int send = 0; send < 2; ++send)
        {
            const std::string sn = send == 0 ? "Send A" : "Send B";
            for (int layer = 0; layer < 4; ++layer)
                fxb.add (fx::sendParamId (send, layer), sn + " from Layer " + (char) ('A' + layer), 0.0f, 100.0f, 0.0f, "%");
            fxb.add (fx::busParamId (fx::busSendA + send, "return"), sn + " Return", -60.0f, 6.0f, 0.0f, "dB", -12.0f);
        }
        for (int bus = 0; bus < fx::numBuses; ++bus)
        {
            const std::string bn = "FX " + std::string (fx::busName (bus));
            fxb.toggle (fx::busParamId (bus, "bypass"), bn + " Bypass", false);
            fxb.integer (fx::busParamId (bus, "order"), bn + " Order", 0.0f, (float) fx::maxOrderCode (fx::slotsPerBus[(size_t) bus]), 0.0f, "", false);
        }
        for (int slot = 0; slot < fx::numSlots; ++slot)
        {
            const int bus = fx::busOfSlot (slot);
            const std::string sn = "FX " + std::string (fx::busName (bus)) + " " + std::to_string (slot - fx::firstSlot[(size_t) bus] + 1) + " ";
            // Send A slot 1 defaults to a Hall, so layer Depth (which sends to Send A) is heard out of the box (D-031, D-038)
            const auto defType = slot == fx::firstSlot[fx::busSendA] ? fx::Type::hall : fx::Type::off;
            fxb.choice (fx::slotParamId (slot, "type"), sn + "Type", fx::typeNames(), (int) defType, false);
            fxb.toggle (fx::slotParamId (slot, "on"), sn + "On", true);
            fxb.add (fx::slotParamId (slot, "mix"), sn + "Mix", 0.0f, 100.0f, 100.0f, "%");
            fxb.add (fx::slotParamId (slot, "in"), sn + "Input", -24.0f, 12.0f, 0.0f, "dB");
            fxb.add (fx::slotParamId (slot, "out"), sn + "Output", -24.0f, 12.0f, 0.0f, "dB");
            const auto& ti = fx::info (defType);
            for (int k = 1; k <= fx::numSlotParams; ++k)
            {
                const float def = k <= ti.numParams ? fx::normalised (defType, k - 1, ti.params[(size_t) k - 1].defaultValue) : 0.5f;
                fxb.add (fx::slotParamId (slot, "p" + std::to_string (k)), sn + "P" + std::to_string (k), 0.0f, 1.0f, def, "");
            }
        }
    }

    // Chord Smoothing (SPEC §4, Phase 6-1). Appended at the end (host parameter order is kept).
    {
        Builder cs { list, "Voice" };
        cs.toggle ("voice.chordSmooth", "Chord Smoothing", false);
        cs.add ("voice.chordSmoothTime", "Chord Smoothing Time", 30.0f, 2000.0f, 300.0f, "ms", 300.0f, 0.0f, 0.0f, false);
    }
    return list;
}

const std::vector<ParameterDescriptor>& registry()
{
    static const std::vector<ParameterDescriptor> list = build();
    return list;
}

bool wellFormedId (std::string_view id)
{
    if (id.empty() || id.front() == '.' || id.back() == '.') return false;
    return std::all_of (id.begin(), id.end(), [] (char c) {
        return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.';
    });
}
} // namespace

std::string soundMacroId (int oneBasedIndex) { return "macro.sound." + std::to_string (oneBasedIndex); }
std::string fxMacroId (int oneBasedIndex) { return "macro.fx." + std::to_string (oneBasedIndex); }

std::span<const ParameterDescriptor> all() noexcept { return registry(); }

std::optional<std::size_t> indexOf (std::string_view id) noexcept
{
    const auto& list = registry();
    for (std::size_t i = 0; i < list.size(); ++i)
        if (list[i].id == id) return i;
    return std::nullopt;
}

const ParameterDescriptor* find (std::string_view id) noexcept
{
    const auto i = indexOf (id);
    return i ? &registry()[*i] : nullptr;
}

std::string validateRegistry()
{
    std::set<std::string_view> seen;
    for (const auto& d : registry())
    {
        const std::string id (d.id);
        if (! wellFormedId (d.id)) return "malformed id: '" + id + "'";
        if (! seen.insert (d.id).second) return "duplicate id: " + id;
        if (d.name.empty()) return "empty name: " + id;
        if (! (d.minValue < d.maxValue)) return "empty range: " + id;
        if (! (d.defaultValue >= d.minValue && d.defaultValue <= d.maxValue)) return "default outside range: " + id;
        if (d.isSkewed() && ! (d.skewCentre > d.minValue && d.skewCentre < d.maxValue)) return "skew centre outside range: " + id;
        if (d.kind == ParamKind::toggle && (d.minValue != 0.0f || d.maxValue != 1.0f)) return "toggle range must be 0..1: " + id;
        if (d.kind == ParamKind::choice && (d.choices.empty() || d.minValue != 0.0f || d.maxValue != (float) (d.choices.size() - 1)))
            return "choice range must match choices: " + id;
        if (d.smoothingMs < 0.0f) return "negative smoothing: " + id;
        if (d.versionHint < 1) return "versionHint must be >= 1: " + id;
    }
    return {};
}
} // namespace params
} // namespace sonoveil
