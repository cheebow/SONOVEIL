// Fixed MIDI fixtures for listening and measurement (PRESET_DESIGN.md §6). Voicings centre on
// C3..E5 with 4-6 notes; "rootless" variants drop the low root for use with a bass part.
#pragma once

#include <vector>

namespace sonoveil::fixtures
{
struct Chord
{
    std::vector<int> notes; // MIDI note numbers (C4 = 60)
    double beats = 4.0;     // length in quarter notes (no notes = a rest)
};

struct Progression
{
    const char* id;
    const char* label;
    double bpm;
    std::vector<Chord> chords;
};

inline std::vector<Progression> all()
{
    const Chord cmaj7 { { 48, 55, 59, 64, 67 } }, gOverB { { 47, 55, 59, 62, 67 } }, am7 { { 45, 52, 55, 60, 64 } },
        fadd9 { { 41, 48, 55, 57, 60, 67 } }, fmaj7 { { 41, 48, 52, 57, 64 } }, cOverE { { 40, 48, 52, 55, 60 } },
        gsus4 { { 43, 50, 55, 60, 62 }, 2.0 }, g2 { { 43, 50, 55, 59, 62 }, 2.0 }, g { { 43, 50, 55, 59, 62 } },
        em7 { { 40, 47, 55, 59, 62 } };
    // rootless (bass plays the root): drop the lowest note
    auto rootless = [] (Chord c) { c.notes.erase (c.notes.begin()); return c; };
    return {
        { "bright_100", "Bright: Cmaj7 - G/B - Am7 - Fadd9 (100 BPM)", 100.0, { cmaj7, gOverB, am7, fadd9 } },
        { "bright_180", "Bright at 180 BPM", 180.0, { cmaj7, gOverB, am7, fadd9 } },
        { "bright_rootless_130", "Bright, rootless voicings (130 BPM)", 130.0, { rootless (cmaj7), rootless (gOverB), rootless (am7), rootless (fadd9) } },
        { "sad_100", "Sad: Am7 - Fmaj7 - C/E - Gsus4-G (100 BPM)", 100.0, { am7, fmaj7, cOverE, gsus4, g2 } },
        { "develop_100", "Develop: Fmaj7 - G - Em7 - Am7 (100 BPM)", 100.0, { fmaj7, g, em7, am7 } },
        { "single_c4_long", "Single note C4, 8 s", 60.0, { Chord { { 60 }, 8.0 } } },
        // short stabs with rests: exposes the FX tails (Phase 5 reverb/delay reviews)
        { "stabs_100", "Stabs: Cmaj7 - Am7 - Fmaj7 - G, 1 beat on / 3 beats rest (100 BPM)", 100.0,
          { Chord { cmaj7.notes, 1.0 }, Chord { {}, 3.0 }, Chord { am7.notes, 1.0 }, Chord { {}, 3.0 },
            Chord { fmaj7.notes, 1.0 }, Chord { {}, 3.0 }, Chord { g.notes, 1.0 }, Chord { {}, 3.0 } } },
        { "low_high", "Low (C2) and high (C6) registers", 100.0, { Chord { { 36, 43, 48 } }, Chord { { 84, 88, 91, 96 } } } },
    };
}
} // namespace sonoveil::fixtures
