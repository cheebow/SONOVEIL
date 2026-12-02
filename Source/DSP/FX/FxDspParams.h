// Parameter PODs for the prototype FX. Adapted from POLYBRISK src/fx/FxParams.h (commit 886c51a2).
#pragma once

namespace sonoveil::fxdsp
{
enum class ChorusType { classic, wide };
enum class ReverbType { room, plate, hall, chamber, cathedral, dark }; // Phase 5-1 appended the last three

struct ChorusParams
{
    bool enabled = false;
    ChorusType type = ChorusType::classic;
    float rateHz = 0.8f;        // 0.05..8
    float depth = 0.5f;         // 0..1
    float width = 1.0f;         // 0..1
    float mix = 0.5f;           // 0..1
};

struct ImagerParams
{
    bool enabled = false;
    float width = 1.0f;         // 0..2 (1 = 元の幅, 0 = モノ)
    bool monoBass = false;      // 150 Hz 未満の Side を取り除く
};

struct ReverbParams
{
    bool enabled = false;
    ReverbType type = ReverbType::plate;
    float size = 0.5f;          // 0..1
    float decaySeconds = 1.8f;  // 0.2..15
    float preDelaySeconds = 0.01f; // 0..0.2
    float tone = 0.6f;          // 0..1
    float mix = 0.2f;           // 0..1
    // Phase 4A additions (defaults = the prototype's fixed per-type values)
    float diffusionScale = 1.0f; // x the type's input diffusion (0..2, capped at 0.85)
    float modRateHz = 0.37f;     // FDN line modulation rate
    float modDepthScale = 1.0f;  // x the type's modulation depth (0..2)
    // Phase 5-1: Freeze holds the tail (lossless loop, level kept constant) and mutes the input
    bool freeze = false;
    bool integerLengths = false; // Freeze type: whole-sample line lengths, so the held loop loses nothing
};

} // namespace sonoveil::fxdsp
