// SONOVEIL — modulation shape data that is structure, not host parameters (SPEC §9, D-042):
// MSEG points (up to 128 per MSEG) and step sequencer steps (up to 64 per sequencer). Stored in the
// host state and in presets next to the routes; published to the audio thread as one fixed-size
// POD (no allocation). JUCE-free.
#pragma once

#include "Core/ModRouting.h"
#include "Core/StateValidation.h"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace sonoveil::mod
{
inline constexpr int maxMsegPoints = 128;
inline constexpr int maxSeqSteps = 64;

struct MsegPoint
{
    float time = 0.0f;    // 0..1 of the MSEG length, ascending; first point at 0, last at 1
    float value = 0.0f;   // 0..1
    float curve = 0.0f;   // -1..1 shape of the segment that ends at this point (0 = straight)
    bool step = false;    // jump to this value at `time` (no ramp)
};

enum class MsegLoop : std::uint8_t { off = 0, loop, pingPong };

struct Mseg
{
    std::array<MsegPoint, maxMsegPoints> points {};
    int count = 0;
    MsegLoop loop = MsegLoop::off;
    int loopStart = 0, loopEnd = 0;   // point indices, loopStart < loopEnd (used when loop != off)
    int sustain = -1;                 // point index held while the note is down (-1 = none)
};

struct SeqStep
{
    float value = 0.0f;   // -1..1
    int length = 1;       // 1..4 base steps
    bool glide = false;   // glide into this step
};

struct Seq
{
    std::array<SeqStep, maxSeqSteps> steps {};
};

struct ModData
{
    std::array<Mseg, numMsegs> msegs {};
    std::array<Seq, numSeqs> seqs {};
};

ModData defaultModData();           // MSEGs: 0 -> 1 at 10 % -> 0.6 sustain at 40 % -> 0 at 100 %; steps: 0
bool isDefault (const ModData& d);  // nothing to save
std::string validate (const ModData& d); // empty = valid (ascending times in 0..1, ranges, loop / sustain indices)
float evalMseg (const Mseg& m, double phase) noexcept;   // phase 0..1 -> value 0..1

// Phase 1-4A files stored the 16 steps of Step Seq 1 as parameters mod.seq1.step1..16 (-100..100 %):
// moves them into `data` and removes the entries (D-042). Returns true if anything moved.
bool migrateSeqSteps (std::vector<state::Entry>& entries, ModData& data);
} // namespace sonoveil::mod
