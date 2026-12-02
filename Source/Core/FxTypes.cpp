#include "Core/FxTypes.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>

namespace sonoveil::fx
{
namespace
{
constexpr float noSkew = std::numeric_limits<float>::quiet_NaN();

ParameterDescriptor p (std::string_view key, std::string_view label, float lo, float hi, float def, std::string_view unit,
                       float skewCentre = noSkew)
{
    ParameterDescriptor d;
    d.id = key;
    d.name = label;
    d.minValue = lo;
    d.maxValue = hi;
    d.defaultValue = def;
    d.skewCentre = skewCentre;
    d.unit = unit;
    return d;
}

ParameterDescriptor choiceParam (std::string_view key, std::string_view label, std::span<const std::string_view> items, int def)
{
    ParameterDescriptor d;
    d.id = key;
    d.name = label;
    d.kind = ParamKind::choice;
    d.minValue = 0.0f;
    d.maxValue = (float) items.size() - 1.0f;
    d.defaultValue = (float) def;
    d.interval = 1.0f;
    d.choices = items;
    return d;
}

constexpr std::string_view typeNameList[] = { "Off", "Hall", "Room", "Plate", "Stereo Delay", "Ping Pong Delay", "Chorus", "Ensemble",
                                              "Parametric EQ", "Tilt EQ", "Compressor", "Limiter", "Stereo Imager",
                                              "Chamber", "Cathedral", "Dark Reverb", "Shimmer", "Cloud", "Reverse Reverb", "Freeze",
                                              "Tape Delay", "Diffusion Delay", "Reverse Delay", "Modulated Delay", "Multi Tap Delay",
                                              "Dimension", "Flanger", "Phaser", "Tremolo", "Auto Pan", "Vibrato", "Rotary", "Micro Pitch",
                                              "Frequency Shifter", "Tube Saturation", "Tape Saturation", "Soft Clip", "Exciter", "Bit Crusher",
                                              "Lo-Fi", "Wave Shaper", "Resonator", "Comb Filter", "Formant Filter",
                                              "Transient Shaper", "Trance Gate", "Volume Shaper", "Sidechain Ducker", "Envelope Filter",
                                              "Mid/Side EQ", "Vocal Space", "Bass Mono", "Stereo Decorrelator", "Depth Designer",
                                              "Multiband Stereo Imager", "Spectral Blur" };
static_assert (std::size (typeNameList) == (size_t) numTypes);

constexpr std::string_view syncList[] = { "Off", "1/32", "1/16T", "1/16", "1/16D", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2", "1 bar" };
constexpr double syncBeatList[] = { 0.0, 0.125, 1.0 / 6.0, 0.25, 0.375, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0, 4.0 };
constexpr std::string_view offOn[] = { "Off", "On" };
constexpr std::string_view shimmerIntervalList[] = { "+12", "+7", "+5", "+19", "+24", "-12" };
constexpr float shimmerSemitoneList[] = { 12.0f, 7.0f, 5.0f, 19.0f, 24.0f, -12.0f };
constexpr std::string_view dimensionModeList[] = { "1", "2", "3", "4" };
constexpr std::string_view phaserStageList[] = { "4", "6", "8", "12" };
constexpr std::string_view lfoShapeList[] = { "Sine", "Triangle", "Square" };
constexpr std::string_view rotarySpeedList[] = { "Slow", "Fast" };
constexpr std::string_view upDownList[] = { "Up", "Down" };
constexpr std::string_view stereoShiftList[] = { "Same", "Mirror" };
constexpr std::string_view exciterModeList[] = { "Even", "Odd" };
constexpr std::string_view shaperList[] = { "Soft", "Fold", "Hard", "Asymmetric" };
constexpr std::string_view noteList[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
constexpr std::string_view octaveList[] = { "1", "2", "3", "4", "5", "6" };
constexpr std::string_view resonatorStructureList[] = { "Harmonic", "Octaves", "Fifths" };
constexpr std::string_view patternRateList[] = { "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/4" };
constexpr double patternRateBeats[] = { 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.5, 1.0 };
constexpr std::string_view duckRateList[] = { "1/8", "1/4", "1/2", "1 bar" };
constexpr double duckRateBeatList[] = { 0.5, 1.0, 2.0, 4.0 };
constexpr std::string_view duckSourceList[] = { "Auto", "External", "Internal" };
constexpr std::string_view envFilterTypeList[] = { "Low Pass", "Band Pass", "High Pass" };
constexpr std::string_view focusList[] = { "All", "Mid", "Side" };
constexpr std::string_view decorrelatorTimeList[] = { "Tight", "Wide" };
constexpr std::string_view fftSizeList[] = { "Small", "Medium", "Large" };
constexpr std::string_view categoryOrder[] = { "Reverb", "Delay", "Modulation", "Texture", "Dynamics", "EQ", "Spatial", "Spectral" };

// Reverbs share one parameter layout. Size / Decay / Pre-Delay / Tone keep the ranges of the
// Phase 1 prototype Hall (proto.hall.*) so migrated presets map 1:1 (D-038).
TypeInfo reverb (std::string_view id, std::string_view name, float size, float decay, float pre, float tone, float mix)
{
    TypeInfo t;
    t.id = id;
    t.name = name;
    t.category = "Reverb";
    t.numParams = 7;
    t.params = { p ("size", "Size", 0.0f, 100.0f, size, "%"),
                 p ("decay", "Decay", 0.5f, 15.0f, decay, "s", 3.0f),
                 p ("predelay", "Pre-Delay", 0.0f, 200.0f, pre, "ms"),
                 p ("tone", "Tone", 0.0f, 100.0f, tone, "%"),
                 p ("diffusion", "Diffusion", 0.0f, 100.0f, 50.0f, "%"),
                 p ("modRate", "Mod Rate", 0.05f, 2.0f, 0.37f, "Hz", 0.37f),
                 p ("modDepth", "Mod Depth", 0.0f, 200.0f, 100.0f, "%") };
    t.hasTail = true;
    t.defaultMix = mix;
    return t;
}

// Every delay but Multi Tap starts with Time L, Time R, Sync, Feedback (the processor's tail estimate relies on it).
TypeInfo delay (std::string_view id, std::string_view name)
{
    TypeInfo t;
    t.id = id;
    t.name = name;
    t.category = "Delay";
    t.numParams = 8;
    t.params = { p ("timeL", "Time L", 1.0f, 2000.0f, 375.0f, "ms", 300.0f),
                 p ("timeR", "Time R", 1.0f, 2000.0f, 500.0f, "ms", 300.0f),
                 choiceParam ("sync", "Sync", syncList, 0),
                 p ("feedback", "Feedback", 0.0f, 95.0f, 35.0f, "%"),
                 p ("lowCut", "Low Cut", 20.0f, 2000.0f, 150.0f, "Hz", 200.0f),
                 p ("highCut", "High Cut", 1000.0f, 20000.0f, 7000.0f, "Hz", 5000.0f),
                 p ("modRate", "Mod Rate", 0.05f, 5.0f, 0.5f, "Hz", 0.5f),
                 p ("modDepth", "Mod Depth", 0.0f, 100.0f, 10.0f, "%") };
    t.hasTail = true;
    t.defaultMix = 0.25f;
    return t;
}

std::array<TypeInfo, numTypes> build()
{
    std::array<TypeInfo, numTypes> a {};
    a[(size_t) Type::off].id = "off";
    a[(size_t) Type::off].name = "Off";
    a[(size_t) Type::off].category = "";
    a[(size_t) Type::hall] = reverb ("reverb.hall", "Hall", 60.0f, 4.0f, 20.0f, 50.0f, 0.3f);
    a[(size_t) Type::room] = reverb ("reverb.room", "Room", 40.0f, 1.2f, 5.0f, 55.0f, 0.25f);
    a[(size_t) Type::plate] = reverb ("reverb.plate", "Plate", 50.0f, 2.5f, 10.0f, 60.0f, 0.25f);
    a[(size_t) Type::stereoDelay] = delay ("delay.stereo", "Stereo Delay");
    a[(size_t) Type::pingPongDelay] = delay ("delay.pingPong", "Ping Pong Delay");
    {
        // Chorus: one tap per side. Ensemble: three taps per side (the prototype "Ensemble", whose
        // rate range 0.05..2 Hz with skew 0.4 is kept for migration).
        TypeInfo c;
        c.id = "mod.chorus";
        c.name = "Chorus";
        c.category = "Modulation";
        c.numParams = 3;
        c.params = { p ("rate", "Rate", 0.05f, 8.0f, 0.8f, "Hz", 0.8f), p ("depth", "Depth", 0.0f, 100.0f, 50.0f, "%"),
                     p ("width", "Width", 0.0f, 100.0f, 100.0f, "%") };
        c.defaultMix = 0.5f;
        a[(size_t) Type::chorus] = c;
        c.id = "mod.ensemble";
        c.name = "Ensemble";
        c.params[0] = p ("rate", "Rate", 0.05f, 2.0f, 0.4f, "Hz", 0.4f);
        c.defaultMix = 0.4f;
        a[(size_t) Type::ensemble] = c;
    }
    {
        TypeInfo e;
        e.id = "eq.parametric";
        e.name = "Parametric EQ";
        e.category = "EQ";
        e.numParams = 8;
        e.params = { p ("lowFreq", "Low Freq", 20.0f, 1000.0f, 120.0f, "Hz", 120.0f),
                     p ("lowGain", "Low Gain", -18.0f, 18.0f, 0.0f, "dB"),
                     p ("midFreq", "Mid Freq", 100.0f, 10000.0f, 1000.0f, "Hz", 1000.0f),
                     p ("midGain", "Mid Gain", -18.0f, 18.0f, 0.0f, "dB"),
                     p ("midQ", "Mid Q", 0.3f, 8.0f, 0.9f, "", 1.0f),
                     p ("highFreq", "High Freq", 1000.0f, 20000.0f, 6000.0f, "Hz", 6000.0f),
                     p ("highGain", "High Gain", -18.0f, 18.0f, 0.0f, "dB"),
                     p ("lowCut", "Low Cut", 10.0f, 1000.0f, 10.0f, "Hz", 80.0f) };
        a[(size_t) Type::parametricEq] = e;
        TypeInfo t;
        t.id = "eq.tilt";
        t.name = "Tilt EQ";
        t.category = "EQ";
        t.numParams = 2;
        t.params = { p ("tilt", "Tilt", -12.0f, 12.0f, 0.0f, "dB"), p ("pivot", "Pivot", 200.0f, 5000.0f, 1000.0f, "Hz", 1000.0f) };
        a[(size_t) Type::tiltEq] = t;
    }
    {
        TypeInfo c;
        c.id = "dyn.compressor";
        c.name = "Compressor";
        c.category = "Dynamics";
        c.numParams = 6;
        c.params = { p ("threshold", "Threshold", -60.0f, 0.0f, -18.0f, "dB"),
                     p ("ratio", "Ratio", 1.0f, 20.0f, 3.0f, ":1", 4.0f),
                     p ("attack", "Attack", 0.1f, 200.0f, 10.0f, "ms", 10.0f),
                     p ("release", "Release", 10.0f, 2000.0f, 150.0f, "ms", 150.0f),
                     p ("knee", "Knee", 0.0f, 24.0f, 6.0f, "dB"),
                     p ("makeup", "Makeup", -12.0f, 24.0f, 0.0f, "dB") };
        a[(size_t) Type::compressor] = c;
        TypeInfo l;
        l.id = "dyn.limiter";
        l.name = "Limiter";
        l.category = "Dynamics";
        l.numParams = 2;
        l.params = { p ("ceiling", "Ceiling", -24.0f, 0.0f, -1.0f, "dB"), p ("release", "Release", 1.0f, 1000.0f, 60.0f, "ms", 60.0f) };
        l.latencySeconds = 0.0015;  // look-ahead (compensated on parallel paths, reported to the host)
        a[(size_t) Type::limiter] = l;
    }
    {
        // Stereo Imager: the prototype Imager (proto.imager.*): width 0..200 % linear, mono bass at 150 Hz
        TypeInfo s;
        s.id = "spatial.imager";
        s.name = "Stereo Imager";
        s.category = "Spatial";
        s.numParams = 2;
        s.params = { p ("width", "Width", 0.0f, 200.0f, 100.0f, "%"), choiceParam ("monoBass", "Mono Bass", offOn, 0) };
        a[(size_t) Type::stereoImager] = s;
    }
    // ---- Phase 5-1 reverbs (SPEC §8). Chamber / Cathedral / Dark share the FDN of Hall / Room / Plate.
    a[(size_t) Type::chamber] = reverb ("reverb.chamber", "Chamber", 50.0f, 1.8f, 8.0f, 55.0f, 0.25f);
    a[(size_t) Type::cathedral] = reverb ("reverb.cathedral", "Cathedral", 80.0f, 8.0f, 40.0f, 45.0f, 0.3f);
    a[(size_t) Type::darkReverb] = reverb ("reverb.dark", "Dark Reverb", 60.0f, 5.0f, 20.0f, 30.0f, 0.3f);
    {
        // Shimmer: a hall whose tail is pitch-shifted and fed back into its input. Shimmer = feedback
        // amount (the loop is level-controlled, so it never runs away), Interval = the shift.
        auto s = reverb ("reverb.shimmer", "Shimmer", 70.0f, 6.0f, 20.0f, 55.0f, 0.3f);
        s.params[4] = p ("shimmer", "Shimmer", 0.0f, 100.0f, 40.0f, "%");
        s.params[5] = choiceParam ("interval", "Interval", shimmerIntervalList, 0);
        s.params[6] = p ("modDepth", "Mod Depth", 0.0f, 200.0f, 100.0f, "%");
        a[(size_t) Type::shimmer] = s;
        // Cloud: a long chain of all-pass diffusers before a hall (dense, soft onset)
        auto c = reverb ("reverb.cloud", "Cloud", 70.0f, 6.0f, 10.0f, 50.0f, 0.35f);
        c.params[4] = p ("density", "Density", 0.0f, 100.0f, 75.0f, "%");
        a[(size_t) Type::cloud] = c;
        // Reverse Reverb: the hall's tail played backwards in windows of Length (causal, no look-ahead)
        TypeInfo r;
        r.id = "reverb.reverse";
        r.name = "Reverse Reverb";
        r.category = "Reverb";
        r.numParams = 4;
        r.params = { p ("size", "Size", 0.0f, 100.0f, 60.0f, "%"),
                     p ("decay", "Decay", 0.5f, 15.0f, 3.0f, "s", 3.0f),
                     p ("length", "Length", 100.0f, 2000.0f, 700.0f, "ms", 600.0f),
                     p ("tone", "Tone", 0.0f, 100.0f, 50.0f, "%") };
        r.hasTail = true;
        r.defaultMix = 0.3f;
        a[(size_t) Type::reverseReverb] = r;
        // Freeze / Infinite: very long decays; Freeze On holds the tail and stops the input (released
        // by Freeze Off or Panic)
        TypeInfo f;
        f.id = "reverb.freeze";
        f.name = "Freeze";
        f.category = "Reverb";
        f.numParams = 5;
        f.params = { p ("size", "Size", 0.0f, 100.0f, 70.0f, "%"),
                     p ("decay", "Decay", 0.5f, 60.0f, 12.0f, "s", 6.0f),
                     p ("tone", "Tone", 0.0f, 100.0f, 50.0f, "%"),
                     choiceParam ("freeze", "Freeze", offOn, 0),
                     p ("modDepth", "Mod Depth", 0.0f, 200.0f, 100.0f, "%") };
        f.hasTail = true;
        f.defaultMix = 0.35f;
        a[(size_t) Type::freezeReverb] = f;
    }
    // ---- Phase 5-2 delays (SPEC §8): P1..P4 = Time L, Time R, Sync, Feedback as in Stereo Delay.
    {
        // Tape: one tape loop per side; wow / flutter move the read head, the record head saturates,
        // and every repeat (the first one too) goes through the tape's tone.
        auto t = delay ("delay.tape", "Tape Delay");
        t.params[3] = p ("feedback", "Feedback", 0.0f, 95.0f, 40.0f, "%");
        t.params[4] = p ("tone", "Tone", 1000.0f, 12000.0f, 4000.0f, "Hz", 3500.0f);
        t.params[5] = p ("wow", "Wow", 0.0f, 100.0f, 30.0f, "%");
        t.params[6] = p ("flutter", "Flutter", 0.0f, 100.0f, 20.0f, "%");
        t.params[7] = p ("saturation", "Saturation", 0.0f, 100.0f, 30.0f, "%");
        a[(size_t) Type::tapeDelay] = t;
        // Diffusion: all-pass diffusers on the record path smear each repeat into a wash
        auto d = delay ("delay.diffusion", "Diffusion Delay");
        d.params[3] = p ("feedback", "Feedback", 0.0f, 95.0f, 50.0f, "%");
        d.params[4] = p ("diffusion", "Diffusion", 0.0f, 100.0f, 70.0f, "%");
        d.params[5] = p ("lowCut", "Low Cut", 20.0f, 2000.0f, 150.0f, "Hz", 200.0f);
        d.params[6] = p ("highCut", "High Cut", 1000.0f, 20000.0f, 6000.0f, "Hz", 5000.0f);
        d.params[7] = p ("modDepth", "Mod Depth", 0.0f, 100.0f, 20.0f, "%");
        a[(size_t) Type::diffusionDelay] = d;
        // Reverse: each repeat is the last Time of signal played backwards (causal windows)
        auto r = delay ("delay.reverse", "Reverse Delay");
        r.numParams = 6;
        r.params[0] = p ("timeL", "Time L", 50.0f, 2000.0f, 500.0f, "ms", 400.0f);
        r.params[1] = p ("timeR", "Time R", 50.0f, 2000.0f, 750.0f, "ms", 400.0f);
        r.params[3] = p ("feedback", "Feedback", 0.0f, 90.0f, 30.0f, "%");
        r.params[4] = p ("lowCut", "Low Cut", 20.0f, 2000.0f, 150.0f, "Hz", 200.0f);
        r.params[5] = p ("highCut", "High Cut", 1000.0f, 20000.0f, 8000.0f, "Hz", 5000.0f);
        r.params[6] = r.params[7] = ParameterDescriptor {};
        a[(size_t) Type::reverseDelay] = r;
        // Modulated: deep, slow time modulation in quadrature on the two sides (a chorused echo)
        auto m = delay ("delay.modulated", "Modulated Delay");
        m.params[0] = p ("timeL", "Time L", 1.0f, 2000.0f, 400.0f, "ms", 300.0f);
        m.params[1] = p ("timeR", "Time R", 1.0f, 2000.0f, 550.0f, "ms", 300.0f);
        m.params[3] = p ("feedback", "Feedback", 0.0f, 95.0f, 45.0f, "%");
        m.params[4] = p ("modRate", "Mod Rate", 0.05f, 5.0f, 0.3f, "Hz", 0.5f);
        m.params[5] = p ("modDepth", "Mod Depth", 0.0f, 100.0f, 40.0f, "%");
        m.params[6] = p ("lowCut", "Low Cut", 20.0f, 2000.0f, 150.0f, "Hz", 200.0f);
        m.params[7] = p ("highCut", "High Cut", 1000.0f, 20000.0f, 5000.0f, "Hz", 5000.0f);
        a[(size_t) Type::modulatedDelay] = m;
        // Multi Tap: two taps with their own time, level and pan (D-048: 3 x 3 settings do not fit in
        // P1..P8). It is the one delay without Time L / Time R / Sync / Feedback in P1..P4.
        TypeInfo mt;
        mt.id = "delay.multiTap";
        mt.name = "Multi Tap Delay";
        mt.category = "Delay";
        mt.numParams = 8;
        mt.params = { p ("tap1Time", "Tap 1 Time", 1.0f, 2000.0f, 250.0f, "ms", 300.0f),
                      p ("tap1Level", "Tap 1 Level", 0.0f, 100.0f, 70.0f, "%"),
                      p ("tap1Pan", "Tap 1 Pan", -100.0f, 100.0f, -60.0f, ""),
                      p ("tap2Time", "Tap 2 Time", 1.0f, 2000.0f, 500.0f, "ms", 300.0f),
                      p ("tap2Level", "Tap 2 Level", 0.0f, 100.0f, 50.0f, "%"),
                      p ("tap2Pan", "Tap 2 Pan", -100.0f, 100.0f, 60.0f, ""),
                      p ("feedback", "Feedback", 0.0f, 90.0f, 30.0f, "%"),
                      p ("highCut", "High Cut", 1000.0f, 20000.0f, 6000.0f, "Hz", 5000.0f) };
        mt.hasTail = true;
        mt.defaultMix = 0.25f;
        a[(size_t) Type::multiTapDelay] = mt;
    }
    // ---- Phase 5-3 modulation (SPEC §8: Rate / Sync, Depth, Feedback where it applies, Stereo Phase, Mix)
    {
        auto make = [] (std::string_view id, std::string_view name, float mix) {
            TypeInfo t;
            t.id = id;
            t.name = name;
            t.category = "Modulation";
            t.defaultMix = mix;
            return t;
        };
        // Dimension: two short delays swept in opposite directions (modes 1..4 = depth; 4 chosen by listening)
        auto d = make ("mod.dimension", "Dimension", 1.0f);
        d.numParams = 2;
        d.params = { choiceParam ("mode", "Mode", dimensionModeList, 3), p ("width", "Width", 0.0f, 100.0f, 100.0f, "%") };
        a[(size_t) Type::dimension] = d;
        // Flanger: 0.05..40 ms swept exponentially around Delay; wet only (the slot's 50 % Mix makes the notches)
        auto f = make ("mod.flanger", "Flanger", 0.5f);
        f.numParams = 6;
        f.params = { p ("rate", "Rate", 0.02f, 5.0f, 0.15f, "Hz", 0.5f), choiceParam ("sync", "Sync", syncList, 0),
                     p ("depth", "Depth", 0.0f, 100.0f, 60.0f, "%"), p ("feedback", "Feedback", -95.0f, 95.0f, 40.0f, "%"),
                     p ("delay", "Delay", 0.5f, 10.0f, 2.0f, "ms", 2.5f), p ("stereo", "Stereo Phase", 0.0f, 180.0f, 90.0f, "deg") };
        f.hasTail = true; // with Feedback the comb rings on for seconds
        a[(size_t) Type::flanger] = f;
        // Phaser: first-order all-pass stages swept around Center; wet only
        auto ph = make ("mod.phaser", "Phaser", 0.5f);
        ph.numParams = 7;
        ph.params = { p ("rate", "Rate", 0.02f, 5.0f, 0.3f, "Hz", 0.5f), choiceParam ("sync", "Sync", syncList, 0),
                      p ("depth", "Depth", 0.0f, 100.0f, 70.0f, "%"), p ("feedback", "Feedback", 0.0f, 90.0f, 40.0f, "%"),
                      choiceParam ("stages", "Stages", phaserStageList, 1), p ("center", "Center", 200.0f, 4000.0f, 800.0f, "Hz", 800.0f),
                      p ("stereo", "Stereo Phase", 0.0f, 180.0f, 90.0f, "deg") };
        a[(size_t) Type::phaser] = ph;
        // Tremolo: gain between 1 - Depth and 1 (defaults 2.5 Hz / 30 % and Vibrato 30 ct chosen by listening)
        auto tr = make ("mod.tremolo", "Tremolo", 1.0f);
        tr.numParams = 5;
        tr.params = { p ("rate", "Rate", 0.1f, 20.0f, 2.5f, "Hz", 3.0f), choiceParam ("sync", "Sync", syncList, 0),
                      p ("depth", "Depth", 0.0f, 100.0f, 30.0f, "%"), choiceParam ("shape", "Shape", lfoShapeList, 0),
                      p ("stereo", "Stereo Phase", 0.0f, 180.0f, 0.0f, "deg") };
        a[(size_t) Type::tremolo] = tr;
        // Auto Pan: equal-power pan swing (unity in the centre)
        auto ap = make ("mod.autoPan", "Auto Pan", 1.0f);
        ap.numParams = 4;
        ap.params = { p ("rate", "Rate", 0.05f, 10.0f, 0.5f, "Hz", 1.0f), choiceParam ("sync", "Sync", syncList, 0),
                      p ("depth", "Depth", 0.0f, 100.0f, 50.0f, "%"), choiceParam ("shape", "Shape", lfoShapeList, 0) };
        a[(size_t) Type::autoPan] = ap;
        // Vibrato: delay modulation whose depth is set in cents (limited at slow rates by the 12 ms swing)
        auto vb = make ("mod.vibrato", "Vibrato", 1.0f);
        vb.numParams = 4;
        vb.params = { p ("rate", "Rate", 0.1f, 12.0f, 5.0f, "Hz", 3.0f), choiceParam ("sync", "Sync", syncList, 0),
                      p ("depth", "Depth", 0.0f, 100.0f, 30.0f, "ct"), p ("stereo", "Stereo Phase", 0.0f, 180.0f, 0.0f, "deg") };
        a[(size_t) Type::vibrato] = vb;
        // Rotary: horn (high) and drum (low) rotors with Doppler and amplitude change, two virtual mics
        auto ro = make ("mod.rotary", "Rotary", 1.0f);
        ro.numParams = 4;
        ro.params = { choiceParam ("speed", "Speed", rotarySpeedList, 0), p ("accel", "Acceleration", 0.2f, 5.0f, 1.2f, "s", 1.2f),
                      p ("balance", "Horn / Drum", 0.0f, 100.0f, 50.0f, "%"), p ("width", "Width", 0.0f, 100.0f, 80.0f, "%") };
        a[(size_t) Type::rotary] = ro;
        // Micro Pitch: left up / right down by Detune cents after Delay (doubling); 50 % Mix. Defaults of
        // Micro Pitch (20 ct / 15 ms) and Frequency Shifter (0.5 Hz, Mix 30 %) chosen by listening
        auto mp = make ("mod.microPitch", "Micro Pitch", 0.5f);
        mp.numParams = 3;
        mp.params = { p ("detune", "Detune", 0.0f, 50.0f, 20.0f, "ct"), p ("delay", "Delay", 0.0f, 50.0f, 15.0f, "ms"),
                      p ("width", "Width", 0.0f, 100.0f, 100.0f, "%") };
        a[(size_t) Type::microPitch] = mp;
        // Frequency Shifter: every partial moves by Shift Hz (not a pitch shift); Mirror shifts the right side the other way
        auto fs = make ("mod.freqShifter", "Frequency Shifter", 0.3f);
        fs.numParams = 4;
        fs.params = { p ("shift", "Shift", 0.0f, 2000.0f, 0.5f, "Hz", 50.0f), choiceParam ("direction", "Direction", upDownList, 0),
                      choiceParam ("stereo", "Stereo", stereoShiftList, 1), p ("feedback", "Feedback", 0.0f, 90.0f, 0.0f, "%") };
        a[(size_t) Type::freqShifter] = fs;
    }
    // ---- Phase 5-4 texture (SPEC §8: Drive / Amount, Tone, Mix; oversampling where it is needed)
    {
        auto make = [] (std::string_view id, std::string_view name, float mix) {
            TypeInfo t;
            t.id = id;
            t.name = name;
            t.category = "Texture";
            t.defaultMix = mix;
            return t;
        };
        // Tube: asymmetric tanh (Bias adds even harmonics), level-matched for small signals, 2x oversampled
        auto tu = make ("tex.tube", "Tube Saturation", 1.0f);
        tu.numParams = 3;
        tu.params = { p ("drive", "Drive", 0.0f, 24.0f, 12.0f, "dB"), p ("bias", "Bias", 0.0f, 100.0f, 20.0f, "%"),
                      p ("tone", "Tone", 1000.0f, 20000.0f, 12000.0f, "Hz", 6000.0f) };
        a[(size_t) Type::tubeSaturation] = tu;
        // Tape: soft symmetric curve, head bump (low shelf at 90 Hz) and a gentle top roll-off
        auto ta = make ("tex.tape", "Tape Saturation", 1.0f);
        ta.numParams = 3;
        ta.params = { p ("drive", "Drive", 0.0f, 24.0f, 12.0f, "dB"), p ("tone", "Tone", 1000.0f, 20000.0f, 14000.0f, "Hz", 6000.0f),
                      p ("bump", "Head Bump", 0.0f, 6.0f, 1.5f, "dB") };
        a[(size_t) Type::tapeSaturation] = ta;
        // Soft Clip: a cubic knee up to Ceiling (adds gain with Drive, never exceeds Ceiling)
        auto sc = make ("tex.softClip", "Soft Clip", 1.0f);
        sc.numParams = 2;
        sc.params = { p ("drive", "Drive", 0.0f, 24.0f, 0.0f, "dB"), p ("ceiling", "Ceiling", -12.0f, 0.0f, -1.0f, "dB") };
        a[(size_t) Type::softClip] = sc;
        // Exciter: harmonics generated from the band above Frequency only, added to the signal
        auto ex = make ("tex.exciter", "Exciter", 1.0f);
        ex.numParams = 3;
        ex.params = { p ("frequency", "Frequency", 1000.0f, 10000.0f, 3000.0f, "Hz", 3000.0f), p ("amount", "Amount", 0.0f, 100.0f, 30.0f, "%"),
                      choiceParam ("mode", "Harmonics", exciterModeList, 0) };
        a[(size_t) Type::exciter] = ex;
        // Bit Crusher: sample-and-hold by Downsample, quantised to Bits (aliasing is the point), then Tone
        auto bc = make ("tex.bitCrusher", "Bit Crusher", 1.0f);
        bc.numParams = 3;
        bc.params = { p ("bits", "Bits", 1.0f, 24.0f, 8.0f, "bit"), p ("downsample", "Downsample", 1.0f, 32.0f, 2.0f, "x", 4.0f),
                      p ("tone", "Tone", 1000.0f, 20000.0f, 20000.0f, "Hz", 6000.0f) };
        a[(size_t) Type::bitCrusher] = bc;
        // Lo-Fi: narrow band, wobble, and hiss / crackle that follow the input level (silence stays silent)
        auto lf = make ("tex.lofi", "Lo-Fi", 1.0f);
        lf.numParams = 4;
        lf.params = { p ("tone", "Tone", 2000.0f, 20000.0f, 6000.0f, "Hz", 6000.0f), p ("wobble", "Wobble", 0.0f, 100.0f, 25.0f, "%"),
                      p ("noise", "Noise", 0.0f, 100.0f, 15.0f, "%"), p ("crackle", "Crackle", 0.0f, 100.0f, 10.0f, "%") };
        a[(size_t) Type::lofi] = lf;
        // Wave Shaper: Soft (tanh) / Fold (sine fold) / Hard / Asymmetric, 2x oversampled
        auto ws = make ("tex.waveShaper", "Wave Shaper", 1.0f);
        ws.numParams = 3;
        ws.params = { p ("drive", "Drive", 0.0f, 36.0f, 12.0f, "dB"), choiceParam ("shape", "Shape", shaperList, 0),
                      p ("tone", "Tone", 1000.0f, 20000.0f, 12000.0f, "Hz", 6000.0f) };
        a[(size_t) Type::waveShaper] = ws;
        // Resonator: four tuned band-pass resonators on a note (Harmonic 1-4, Octaves 1-8, Fifths 1 / 1.5 / 2 / 3)
        auto rs = make ("tex.resonator", "Resonator", 0.5f);
        rs.numParams = 5;
        rs.params = { choiceParam ("note", "Note", noteList, 0), choiceParam ("octave", "Octave", octaveList, 2),
                      p ("decay", "Decay", 0.05f, 5.0f, 0.8f, "s", 0.8f), p ("brightness", "Brightness", 0.0f, 100.0f, 50.0f, "%"),
                      choiceParam ("structure", "Structure", resonatorStructureList, 0) };
        rs.hasTail = true;
        a[(size_t) Type::resonator] = rs;
        // Comb Filter: feedback comb tuned to Frequency (wet only; the slot's Mix sets the colour)
        auto cf = make ("tex.comb", "Comb Filter", 0.5f);
        cf.numParams = 4;
        cf.params = { p ("frequency", "Frequency", 20.0f, 5000.0f, 220.0f, "Hz", 300.0f), p ("feedback", "Feedback", -95.0f, 95.0f, 60.0f, "%"),
                      p ("damping", "Damping", 0.0f, 100.0f, 30.0f, "%"), p ("spread", "Stereo Spread", 0.0f, 100.0f, 20.0f, "%") };
        cf.hasTail = true;
        a[(size_t) Type::combFilter] = cf;
        // Formant Filter: three vowel formants (A - E - I - O - U morph), shifted by semitones
        auto ff = make ("tex.formant", "Formant Filter", 0.7f);
        ff.numParams = 3;
        ff.params = { p ("vowel", "Vowel", 0.0f, 100.0f, 0.0f, "%"), p ("shift", "Shift", -12.0f, 12.0f, 0.0f, "st"),
                      p ("resonance", "Resonance", 0.0f, 100.0f, 50.0f, "%") };
        a[(size_t) Type::formantFilter] = ff;
    }
    // ---- Phase 5-5 dynamics / rhythm (SPEC §8: Gate / Shaper tempo-synced with up to 64 editable
    // steps / curve and smoothing; Sidechain: external input, or an internal tempo-synced mode)
    {
        auto make = [] (std::string_view id, std::string_view name) {
            TypeInfo t;
            t.id = id;
            t.name = name;
            t.category = "Dynamics";
            return t;
        };
        auto steps = [] (float def) {
            auto d = p ("steps", "Steps", 1.0f, 64.0f, def, "");
            d.interval = 1.0f;
            return d;
        };
        // Transient Shaper: level-independent (envelope ratios), Attack / Sustain in +-100 %
        auto ts = make ("dyn.transient", "Transient Shaper");
        ts.numParams = 3;
        ts.params = { p ("attack", "Attack", -100.0f, 100.0f, 30.0f, "%"), p ("sustain", "Sustain", -100.0f, 100.0f, 0.0f, "%"),
                      p ("speed", "Speed", 5.0f, 100.0f, 25.0f, "ms", 25.0f) };
        a[(size_t) Type::transientShaper] = ts;
        // Trance Gate: the slot's pattern as step levels (FxData), synced to the beat clock
        auto tg = make ("dyn.tranceGate", "Trance Gate");
        tg.numParams = 5;
        tg.params = { choiceParam ("rate", "Rate", patternRateList, 2), steps (16.0f), p ("depth", "Depth", 0.0f, 100.0f, 70.0f, "%"),
                      p ("gate", "Gate Length", 10.0f, 100.0f, 80.0f, "%"), p ("smooth", "Smoothing", 0.0f, 100.0f, 20.0f, "%") };
        a[(size_t) Type::tranceGate] = tg;
        // Volume Shaper: the slot's pattern as curve points (one per step), synced to the beat clock
        auto vs = make ("dyn.volumeShaper", "Volume Shaper");
        vs.numParams = 5;
        vs.params = { choiceParam ("rate", "Rate", patternRateList, 2), steps (4.0f), p ("depth", "Depth", 0.0f, 100.0f, 50.0f, "%"),
                      p ("curve", "Curve", -100.0f, 100.0f, 0.0f, "%"), p ("smooth", "Smoothing", 0.0f, 100.0f, 10.0f, "%") };
        a[(size_t) Type::volumeShaper] = vs;
        // Sidechain Ducker: ducks on the external sidechain, or on the beat when there is none (Auto)
        auto dk = make ("dyn.ducker", "Sidechain Ducker");
        dk.numParams = 6;
        dk.params = { choiceParam ("source", "Source", duckSourceList, 0), p ("depth", "Depth", 0.0f, 100.0f, 50.0f, "%"),
                      p ("attack", "Attack", 0.1f, 100.0f, 5.0f, "ms", 10.0f), p ("release", "Release", 10.0f, 2000.0f, 250.0f, "ms", 250.0f),
                      p ("threshold", "Threshold", -60.0f, 0.0f, -30.0f, "dB"), choiceParam ("rate", "Internal Rate", duckRateList, 1) };
        a[(size_t) Type::sidechainDucker] = dk;
        // Envelope Filter: the input's envelope moves a state-variable filter
        auto ef = make ("dyn.envFilter", "Envelope Filter");
        ef.numParams = 7;
        ef.params = { choiceParam ("type", "Type", envFilterTypeList, 0), p ("cutoff", "Cutoff", 40.0f, 8000.0f, 400.0f, "Hz", 800.0f),
                      p ("range", "Range", -100.0f, 100.0f, 50.0f, "%"), p ("sensitivity", "Sensitivity", -24.0f, 24.0f, 0.0f, "dB"),
                      p ("resonance", "Resonance", 0.0f, 100.0f, 30.0f, "%"), p ("attack", "Attack", 1.0f, 200.0f, 15.0f, "ms", 20.0f),
                      p ("release", "Release", 10.0f, 2000.0f, 250.0f, "ms", 250.0f) };
        a[(size_t) Type::envelopeFilter] = ef;
    }
    // ---- Phase 5-6 EQ / spatial (SPEC §8: frequency, gain, Q, filter type; Vocal Space = a variable dip
    // around 1-4 kHz, no vocal detection). The spatial types change Side only, so the mono sum stays.
    {
        auto make = [] (std::string_view id, std::string_view name, std::string_view category) {
            TypeInfo t;
            t.id = id;
            t.name = name;
            t.category = category;
            return t;
        };
        // Mid/Side EQ: shelves on Mid and on Side (shared corner frequencies), Side low cut and level
        auto ms = make ("eq.midSide", "Mid/Side EQ", "EQ");
        ms.numParams = 8;
        ms.params = { p ("lowFreq", "Low Freq", 40.0f, 1000.0f, 200.0f, "Hz", 200.0f), p ("midLow", "Mid Low", -12.0f, 12.0f, 0.0f, "dB"),
                      p ("sideLow", "Side Low", -12.0f, 12.0f, 0.0f, "dB"), p ("highFreq", "High Freq", 1000.0f, 16000.0f, 5000.0f, "Hz", 5000.0f),
                      p ("midHigh", "Mid High", -12.0f, 12.0f, 0.0f, "dB"), p ("sideHigh", "Side High", -12.0f, 12.0f, 0.0f, "dB"),
                      p ("sideLowCut", "Side Low Cut", 10.0f, 1000.0f, 10.0f, "Hz", 100.0f), p ("sideGain", "Side Gain", -12.0f, 6.0f, 0.0f, "dB") };
        a[(size_t) Type::midSideEq] = ms;
        // Vocal Space: a dip (peak filter) that leaves room for a vocal; on All, Mid (centre) or Side
        auto vs = make ("eq.vocalSpace", "Vocal Space", "EQ");
        vs.numParams = 4;
        vs.params = { p ("amount", "Amount", -12.0f, 0.0f, -4.0f, "dB"), p ("center", "Center", 800.0f, 5000.0f, 2500.0f, "Hz", 2000.0f),
                      p ("width", "Width", 0.5f, 3.0f, 1.5f, "oct"), choiceParam ("focus", "Focus", focusList, 1) };
        a[(size_t) Type::vocalSpace] = vs;
        // Bass Mono: Side below Frequency (LR4) scaled by Low Width (0 = mono); Mid gets the same all-pass
        auto bm = make ("spatial.bassMono", "Bass Mono", "Spatial");
        bm.numParams = 2;
        bm.params = { p ("frequency", "Frequency", 40.0f, 500.0f, 150.0f, "Hz", 150.0f), p ("lowWidth", "Low Width", 0.0f, 100.0f, 0.0f, "%") };
        a[(size_t) Type::bassMono] = bm;
        // Stereo Decorrelator: an all-pass copy of Mid (above Low Cut) added to Side
        auto dc = make ("spatial.decorrelator", "Stereo Decorrelator", "Spatial");
        dc.numParams = 3;
        dc.params = { p ("amount", "Amount", 0.0f, 100.0f, 50.0f, "%"), p ("lowCut", "Low Cut", 50.0f, 2000.0f, 200.0f, "Hz", 300.0f),
                      choiceParam ("time", "Time", decorrelatorTimeList, 0) };
        a[(size_t) Type::stereoDecorrelator] = dc;
        // Depth Designer: Distance + = farther (high damping, less direct, narrower, early reflections),
        // - = closer (a little brighter and louder, wider); 0 = transparent
        auto dd = make ("spatial.depth", "Depth Designer", "Spatial");
        dd.numParams = 4;
        dd.params = { p ("distance", "Distance", -100.0f, 100.0f, 40.0f, "%"), p ("size", "Size", 0.0f, 100.0f, 50.0f, "%"),
                      p ("damping", "Damping", 0.0f, 100.0f, 60.0f, "%"), p ("reflections", "Reflections", 0.0f, 100.0f, 50.0f, "%") };
        a[(size_t) Type::depthDesigner] = dd;
        // Multiband Stereo Imager: four bands (phase-aligned LR4, like the Space Designer), width per band
        auto mb = make ("spatial.multiband", "Multiband Stereo Imager", "Spatial");
        mb.numParams = 7;
        mb.params = { p ("xover1", "Crossover 1", 40.0f, 500.0f, 150.0f, "Hz", 120.0f), p ("xover2", "Crossover 2", 150.0f, 4000.0f, 800.0f, "Hz", 600.0f),
                      p ("xover3", "Crossover 3", 800.0f, 16000.0f, 4000.0f, "Hz", 3000.0f), p ("width1", "Low Width", 0.0f, 200.0f, 60.0f, "%"),
                      p ("width2", "Low Mid Width", 0.0f, 200.0f, 100.0f, "%"), p ("width3", "High Mid Width", 0.0f, 200.0f, 110.0f, "%"),
                      p ("width4", "High Width", 0.0f, 200.0f, 125.0f, "%") };
        a[(size_t) Type::multibandImager] = mb;
    }
    // ---- Phase 5-7 Spectral Blur (SPEC §8: STFT overlap-add spectral smoothing; latency reported and
    // compensated on the parallel paths; FFT size changes applied safely while playing)
    {
        TypeInfo sb;
        sb.id = "tex.spectralBlur";
        sb.name = "Spectral Blur";
        sb.category = "Texture";
        sb.numParams = 4;
        sb.params = { p ("blur", "Blur", 0.0f, 100.0f, 50.0f, "%"), p ("time", "Time", 0.0f, 100.0f, 30.0f, "%"),
                      p ("diffuse", "Diffuse", 0.0f, 100.0f, 70.0f, "%"), choiceParam ("size", "FFT Size", fftSizeList, 1) };
        sb.hasTail = true;
        sb.defaultMix = 0.5f; // Diffuse 70 % keeps the wet mostly decorrelated, so Mix 50 % adds about +1 dB (not +3)
        // constant for every FFT size: the largest frame (4096 samples at 44.1 kHz; the frame is the
        // largest power of two that fits, so 4096 at 48 kHz and 8192 at 88.2 / 96 kHz)
        sb.latencySeconds = 4096.0 / 44100.0;
        a[(size_t) Type::spectralBlur] = sb;
    }
    return a;
}

const std::array<TypeInfo, numTypes>& table()
{
    static const auto t = build();
    return t;
}

std::string number (float v, int decimals)
{
    char buf[48];
    std::snprintf (buf, sizeof (buf), "%.*f", decimals, (double) v);
    return buf;
}
} // namespace

std::string_view busId (int bus)
{
    static constexpr std::string_view ids[] = { "a", "b", "c", "d", "sendA", "sendB", "master" };
    return ids[std::clamp (bus, 0, numBuses - 1)];
}

std::string_view busName (int bus)
{
    static constexpr std::string_view names[] = { "Layer A", "Layer B", "Layer C", "Layer D", "Send A", "Send B", "Master" };
    return names[std::clamp (bus, 0, numBuses - 1)];
}

const TypeInfo& info (Type t) noexcept { return table()[(size_t) std::min ((int) t, numTypes - 1)]; }

std::span<const std::string_view> typeNames() { return typeNameList; }

std::span<const int> menuOrder()
{
    static const auto order = [] {
        std::array<int, numTypes - 1> o {};
        size_t n = 0;
        for (const auto cat : categoryOrder)
            for (int t = 1; t < numTypes; ++t)
                if (table()[(size_t) t].category == cat) o[n++] = t;
        for (int t = 1; t < numTypes; ++t) // any category not listed above keeps its place at the end
            if (std::find (std::begin (categoryOrder), std::end (categoryOrder), table()[(size_t) t].category) == std::end (categoryOrder)) o[n++] = t;
        return o;
    }();
    return order;
}

std::span<const std::string_view> shimmerIntervals() { return shimmerIntervalList; }
float shimmerSemitones (int index) noexcept { return shimmerSemitoneList[(size_t) std::clamp (index, 0, (int) std::size (shimmerSemitoneList) - 1)]; }

int typeFromId (std::string_view id)
{
    for (int i = 0; i < numTypes; ++i)
        if (table()[(size_t) i].id == id) return i;
    return -1;
}

int latencySamples (Type t, double sampleRate) noexcept { return (int) std::lround (info (t).latencySeconds * sampleRate); }

float physical (Type t, int k, float n) noexcept
{
    const auto& ti = info (t);
    if (k < 0 || k >= ti.numParams) return 0.0f;
    return sanitise (ti.params[(size_t) k], fromNormalised (ti.params[(size_t) k], std::clamp (n, 0.0f, 1.0f)));
}

float normalised (Type t, int k, float value) noexcept
{
    const auto& ti = info (t);
    if (k < 0 || k >= ti.numParams) return 0.5f;
    return toNormalised (ti.params[(size_t) k], value);
}

std::string formatParam (Type t, int k, float n)
{
    const auto& ti = info (t);
    if (k < 0 || k >= ti.numParams) return "-";
    const auto& d = ti.params[(size_t) k];
    const float v = physical (t, k, n);
    if (d.kind == ParamKind::choice) return std::string (d.choices[(size_t) std::clamp ((int) v, 0, (int) d.choices.size() - 1)]);
    const std::string unit (d.unit);
    if (d.interval >= 1.0f && unit.empty()) return number (std::round (v), 0); // whole numbers (Steps)
    if (unit == "Hz") return v >= 1000.0f ? number (v * 0.001f, v >= 10000.0f ? 1 : 2) + " kHz" : number (v, v < 10.0f ? 2 : 0) + " Hz";
    if (unit == "ms") return number (v, v < 10.0f ? 1 : 0) + " ms";
    if (unit == "s") return number (v, 1) + " s";
    if (unit == "dB") return number (v, 1) + " dB";
    if (unit == "%") return number (v, 0) + " %";
    if (unit == ":1") return number (v, 1) + ":1";
    if (unit == "oct") return number (v, 1) + " oct";
    return number (v, 2);
}

std::span<const std::string_view> syncNames() { return syncList; }
double patternStepBeats (int index) noexcept { return patternRateBeats[std::clamp (index, 0, (int) std::size (patternRateBeats) - 1)]; }
double duckRateBeats (int index) noexcept { return duckRateBeatList[std::clamp (index, 0, (int) std::size (duckRateBeatList) - 1)]; }
double syncBeats (int index) noexcept { return syncBeatList[(size_t) std::clamp (index, 0, (int) std::size (syncBeatList) - 1)]; }

int maxOrderCode (int count) noexcept
{
    int f = 1;
    for (int i = 2; i <= count; ++i) f *= i;
    return f - 1;
}

void decodeOrder (int code, int count, int* order) noexcept
{
    // Lehmer code: digit i (base count - i) picks the i-th element among those not yet used.
    int pool[maxSlotsPerBus];
    for (int i = 0; i < count; ++i) pool[i] = i;
    code = std::clamp (code, 0, maxOrderCode (count));
    int radix = maxOrderCode (count) + 1;
    for (int i = 0; i < count; ++i)
    {
        radix /= (count - i);
        const int pick = code / radix;
        code %= radix;
        order[i] = pool[pick];
        for (int j = pick; j < count - i - 1; ++j) pool[j] = pool[j + 1];
    }
}

int encodeOrder (const int* order, int count) noexcept
{
    int code = 0;
    for (int i = 0; i < count; ++i)
    {
        int smaller = 0;
        for (int j = i + 1; j < count; ++j)
            if (order[j] < order[i]) ++smaller;
        code = code * (count - i) + smaller;
    }
    return code;
}

std::string slotParamId (int slot, std::string_view key)
{
    const int bus = busOfSlot (slot);
    return "fx." + std::string (busId (bus)) + "." + std::to_string (slot - firstSlot[(size_t) bus] + 1) + "." + std::string (key);
}

std::string busParamId (int bus, std::string_view key) { return "fx." + std::string (busId (bus)) + "." + std::string (key); }

std::string sendParamId (int send, int layer)
{
    static constexpr const char* layers[] = { "A", "B", "C", "D" };
    return std::string ("fx.") + (send == 0 ? "sendA" : "sendB") + ".from" + layers[std::clamp (layer, 0, 3)];
}
} // namespace sonoveil::fx
