// In-song listening guide (Phase 7-2, PRESET_DESIGN.md §6 "楽曲内の人による試聴").
// A provisional backing made entirely here (no samples, no external material): a piano-like part, bass,
// drums and a vocal-like lead melody over the three fixture progressions joined as a short song:
//   Verse (bright) - Pre-chorus (develop) - Chorus (bright) - Bridge (sad) - final Cmaj7, 100 BPM, 4/4.
// The pad under test plays the same chords (full voicings) through the real processor.
// Everything is deterministic, so the guide is identical for every preset.
#pragma once

#include "Fixtures.h"

#include <juce_audio_basics/juce_audio_basics.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace sonoveil::song
{
struct Note
{
    double beat, length; // in quarter notes from the song start
    int midi;
    float velocity;      // 0..1
};

enum class Drum { kick, snare, hat };
struct Hit
{
    double beat;
    Drum drum;
    float velocity;
};

struct Song
{
    double bpm = 100.0;
    double beats = 0.0;                 // total length
    fixtures::Progression pad;          // the chords the pad plays
    std::vector<Note> melody, piano, bass;
    std::vector<Hit> drums;
    std::vector<std::pair<double, const char*>> sections; // start beat, name
};

inline Song make()
{
    Song s;
    s.bpm = 100.0;
    using fixtures::Chord;
    const auto prog = fixtures::all();
    auto find = [&] (const char* id) {
        for (const auto& p : prog)
            if (juce::String (p.id) == id) return p.chords;
        return std::vector<Chord> {};
    };
    const auto bright = find ("bright_100"), develop = find ("develop_100"), sad = find ("sad_100");
    enum Section { verse, pre, chorus, bridge, ending };
    struct Part { Section section; std::vector<Chord> chords; };
    const Chord finalC { bright.front().notes, 4.0 };
    const std::vector<Part> parts { { verse, bright }, { pre, develop }, { chorus, bright }, { bridge, sad }, { ending, { finalC } } };
    const char* names[] { "Verse", "Pre-chorus", "Chorus", "Bridge", "Ending" };

    s.pad.id = "song_100";
    s.pad.label = "Song: Verse - Pre-chorus - Chorus - Bridge - Cmaj7 (100 BPM)";
    s.pad.bpm = s.bpm;

    double beat = 0.0;
    for (const auto& part : parts)
    {
        s.sections.push_back ({ beat, names[(int) part.section] });
        for (const auto& chord : part.chords)
        {
            s.pad.chords.push_back (chord);
            const double len = chord.beats;
            // bass: the lowest chord note (slash chords already have it lowest), placed in E1..D#2
            int root = chord.notes.front();
            while (root > 39) root -= 12;
            while (root < 28) root += 12;
            // piano: the chord without its bass note, kept between E3 and E5
            std::vector<int> voicing;
            for (size_t i = 1; i < chord.notes.size(); ++i)
            {
                int n = chord.notes[i];
                while (n < 52) n += 12;
                while (n > 76) n -= 12;
                voicing.push_back (n);
            }
            std::sort (voicing.begin(), voicing.end());
            voicing.erase (std::unique (voicing.begin(), voicing.end()), voicing.end());

            auto pianoChord = [&] (double at, double l, float v) {
                for (int n : voicing) s.piano.push_back ({ beat + at, l, n, v });
            };
            switch (part.section)
            {
                case verse:
                    pianoChord (0.0, 2.0, 0.45f);
                    if (len > 2.0) pianoChord (2.0, len - 2.0, 0.38f);
                    s.bass.push_back ({ beat, len - 0.1, root, 0.7f });
                    break;
                case pre:
                    for (int k = 0; k < (int) (len * 2); ++k) // eighth-note broken chord
                        s.piano.push_back ({ beat + k * 0.5, 0.9, voicing[(size_t) k % voicing.size()], k % 2 == 0 ? 0.45f : 0.35f });
                    for (double b = 0.0; b < len; b += 2.0) s.bass.push_back ({ beat + b, 1.9, root, 0.75f });
                    break;
                case chorus:
                    pianoChord (0.0, 1.4, 0.55f);
                    pianoChord (1.5, 1.4, 0.45f);
                    pianoChord (3.0, 1.0, 0.5f);
                    for (double b = 0.0; b < len; b += 1.0) s.bass.push_back ({ beat + b, 0.85, root, b == 0.0 ? 0.85f : 0.7f });
                    break;
                case bridge:
                    for (int k = 0; k < (int) len; ++k) // quarter-note broken chord, soft
                        s.piano.push_back ({ beat + k, 1.8, voicing[(size_t) (k * 2) % voicing.size()], 0.35f });
                    s.bass.push_back ({ beat, len - 0.1, root, 0.6f });
                    break;
                case ending:
                    pianoChord (0.0, 4.0, 0.45f);
                    s.bass.push_back ({ beat, 4.0, root, 0.7f });
                    break;
            }
            // drums, per beat
            for (int b = 0; b < (int) len; ++b)
            {
                const double at = beat + b;
                const bool barStart = std::fmod (at, 4.0) < 1.0e-9;
                switch (part.section)
                {
                    case verse:
                        if (barStart) s.drums.push_back ({ at, Drum::kick, 0.7f });
                        s.drums.push_back ({ at, Drum::hat, 0.35f });
                        break;
                    case pre:
                        if (b % 2 == 0) s.drums.push_back ({ at, Drum::kick, 0.75f });
                        if (b % 2 == 1) s.drums.push_back ({ at, Drum::snare, 0.5f });
                        s.drums.push_back ({ at, Drum::hat, 0.4f });
                        s.drums.push_back ({ at + 0.5, Drum::hat, 0.25f });
                        break;
                    case chorus:
                        if (b % 2 == 0) s.drums.push_back ({ at, Drum::kick, 0.85f });
                        if (b == 1) s.drums.push_back ({ at + 0.5, Drum::kick, 0.6f });
                        if (b % 2 == 1) s.drums.push_back ({ at, Drum::snare, 0.7f });
                        s.drums.push_back ({ at, Drum::hat, 0.45f });
                        s.drums.push_back ({ at + 0.5, Drum::hat, 0.3f });
                        break;
                    case bridge:
                        if (barStart) s.drums.push_back ({ at, Drum::kick, 0.55f });
                        s.drums.push_back ({ at, Drum::hat, 0.25f });
                        break;
                    case ending:
                        if (b == 0) s.drums.push_back ({ at, Drum::kick, 0.7f });
                        break;
                }
            }
            beat += len;
        }
    }
    s.beats = beat;

    // Lead melody (vocal range C4..G5), one bar per row: { beat in bar (0-based), length, note }.
    const int C4 = 60, D4 = 62, E4 = 64, G4 = 67, A4 = 69, B4 = 71, C5 = 72, D5 = 74, E5 = 76;
    struct M { double at, len; int n; };
    const std::vector<std::vector<M>> bars {
        // Verse: Cmaj7 | G/B | Am7 | Fadd9
        { { 0, 1, E4 }, { 1, 1, G4 }, { 2, 0.5, G4 }, { 2.5, 0.5, A4 }, { 3, 1, G4 } },
        { { 0, 1.5, D4 }, { 1.5, 0.5, E4 }, { 2, 1.5, D4 } },
        { { 0, 1, C4 }, { 1, 1, E4 }, { 2, 1.5, A4 }, { 3.5, 0.5, G4 } },
        { { 0, 2, A4 }, { 2, 1.5, G4 } },
        // Pre-chorus: Fmaj7 | G | Em7 | Am7
        { { 0, 1, A4 }, { 1, 1, C5 }, { 2, 1, A4 }, { 3, 1, G4 } },
        { { 0, 1.5, B4 }, { 1.5, 0.5, D5 }, { 2, 1, B4 }, { 3, 1, G4 } },
        { { 0, 1, G4 }, { 1, 1, B4 }, { 2, 1, D5 }, { 3, 1, E5 } },
        { { 0, 2.5, E5 }, { 2.5, 1, C5 } },
        // Chorus: Cmaj7 | G/B | Am7 | Fadd9
        { { 0, 1.5, E5 }, { 1.5, 0.5, D5 }, { 2, 1, C5 }, { 3, 1, B4 } },
        { { 0, 2, D5 }, { 2, 1, G4 }, { 3, 1, B4 } },
        { { 0, 1, C5 }, { 1, 1, E5 }, { 2, 0.5, D5 }, { 2.5, 0.5, C5 }, { 3, 1, E5 } },
        { { 0, 2, C5 }, { 2, 1, A4 }, { 3, 1, G4 } },
        // Bridge: Am7 | Fmaj7 | C/E | Gsus4 - G
        { { 0, 2, C5 }, { 2, 1, B4 }, { 3, 1, A4 } },
        { { 0, 1.5, A4 }, { 1.5, 0.5, G4 }, { 2, 2, E4 } },
        { { 0, 1, E4 }, { 1, 1, G4 }, { 2, 2, C5 } },
        { { 0, 2, C5 }, { 2, 2, B4 } },
        // Ending: Cmaj7
        { { 0, 3, C5 } },
    };
    for (size_t b = 0; b < bars.size(); ++b)
        for (const auto& m : bars[b]) s.melody.push_back ({ (double) b * 4.0 + m.at, m.len, m.n, 0.8f });
    return s;
}

// ---- synthesis -------------------------------------------------------------------------------------
namespace detail
{
struct Rng // PCG32, fixed seed: the guide is identical on every run
{
    std::uint64_t state = 0x853c49e6748fea9bULL;
    float next() noexcept
    {
        const auto old = state;
        state = old * 6364136223846793005ULL + 1442695040888963407ULL;
        const auto x = (std::uint32_t) (((old >> 18u) ^ old) >> 27u);
        const auto rot = (std::uint32_t) (old >> 59u);
        const auto v = (x >> rot) | (x << ((-rot) & 31u));
        return (float) v / 2147483648.0f - 1.0f;
    }
};

inline double hz (double midi) { return 440.0 * std::pow (2.0, (midi - 69.0) / 12.0); }
constexpr double twoPi = 6.283185307179586;

inline void addPiano (juce::AudioBuffer<float>& out, double sr, double secondsPerBeat, const Note& n)
{
    const int start = (int) std::lround (n.beat * secondsPerBeat * sr);
    const double held = n.length * secondsPerBeat, release = 0.15;
    const int len = std::min (out.getNumSamples() - start, (int) ((held + release * 6.0) * sr));
    const double f = hz (n.midi);
    const double pan = juce::jlimit (0.0, 1.0, 0.35 + (n.midi - 60) * 0.012); // lower notes a little left
    const double gl = std::cos (pan * juce::MathConstants<double>::halfPi), gr = std::sin (pan * juce::MathConstants<double>::halfPi);
    for (int k = 1; k <= 12; ++k)
    {
        const double fk = k * f * std::sqrt (1.0 + 0.0004 * k * k);
        if (fk > 12000.0) break;
        const double amp = n.velocity * std::pow ((double) k, -1.3) * (k == 1 ? 1.0 : 0.6 + 0.4 * n.velocity);
        const double tau = 2.2 * std::pow (261.6 / f, 0.4) / (1.0 + 0.5 * (k - 1));
        for (int i = 0; i < len; ++i)
        {
            const double t = i / sr;
            double env = std::exp (-t / tau) * std::min (1.0, t / 0.002);
            if (t > held) env *= std::exp (-(t - held) / release);
            const double v = amp * env * std::sin (twoPi * fk * t);
            out.addSample (0, start + i, (float) (v * gl));
            out.addSample (1, start + i, (float) (v * gr));
        }
    }
}

inline void addBass (juce::AudioBuffer<float>& out, double sr, double secondsPerBeat, const Note& n)
{
    const int start = (int) std::lround (n.beat * secondsPerBeat * sr);
    const double held = n.length * secondsPerBeat;
    const int len = std::min (out.getNumSamples() - start, (int) ((held + 0.4) * sr));
    const double f = hz (n.midi);
    for (int i = 0; i < len; ++i)
    {
        const double t = i / sr;
        double env = std::min (1.0, t / 0.005) * (0.7 + 0.3 * std::exp (-t / 0.3));
        if (t > held) env *= std::exp (-(t - held) / 0.06);
        const double ph = twoPi * f * t;
        const double v = n.velocity * env * (std::sin (ph) + 0.35 * std::sin (2 * ph) + (0.25 * std::sin (3 * ph) + 0.12 * std::sin (4 * ph)) * std::exp (-t / 0.15));
        out.addSample (0, start + i, (float) v);
        out.addSample (1, start + i, (float) v);
    }
}

inline void addDrum (juce::AudioBuffer<float>& out, double sr, double secondsPerBeat, const Hit& h, Rng& rng)
{
    const int start = (int) std::lround (h.beat * secondsPerBeat * sr);
    const int len = std::min (out.getNumSamples() - start, (int) (0.6 * sr));
    double phase = 0.0, hp = 0.0, lastNoise = 0.0, bp = 0.0;
    const double gl = h.drum == Drum::hat ? 0.8 : 1.0, gr = 1.0; // hats a little right
    for (int i = 0; i < len; ++i)
    {
        const double t = i / sr;
        const double noise = rng.next();
        double v = 0.0;
        switch (h.drum)
        {
            case Drum::kick:
                phase += twoPi * (45.0 + 85.0 * std::exp (-t / 0.035)) / sr;
                v = std::sin (phase) * std::exp (-t / 0.28) + 0.15 * noise * std::exp (-t / 0.003);
                break;
            case Drum::snare:
                hp = noise - lastNoise; // first difference: bright noise
                lastNoise = noise;
                bp += 0.35 * (hp - bp);
                phase += twoPi * 185.0 / sr;
                v = 0.55 * bp * std::exp (-t / 0.11) + 0.5 * std::sin (phase) * std::exp (-t / 0.07);
                break;
            case Drum::hat: // high-passed noise, then a gentle low-pass so it does not hiss up to Nyquist
                hp = noise - lastNoise;
                lastNoise = noise;
                bp += 0.45 * (hp - bp);
                v = 0.5 * bp * std::exp (-t / 0.028);
                break;
        }
        v *= h.velocity;
        out.addSample (0, start + i, (float) (v * gl));
        out.addSample (1, start + i, (float) (v * gr));
    }
}

// A sung "ah": a band-limited sawtooth weighted by three vowel formants, legato glides between touching
// notes, delayed vibrato. One continuous voice.
inline void addMelody (juce::AudioBuffer<float>& out, double sr, double secondsPerBeat, const std::vector<Note>& notes)
{
    constexpr int partials = 40;
    double phases[partials] {};
    auto formant = [] (double f) {
        auto g = [f] (double c, double bw) { const double x = (f - c) / bw; return std::exp (-0.5 * x * x); };
        return 0.06 + g (700.0, 140.0) + 0.55 * g (1220.0, 160.0) + 0.3 * g (2600.0, 260.0);
    };
    double logF = std::log (hz (notes.front().midi)), amp = 0.0, sinceOn = 0.0;
    size_t current = 0;
    const int total = out.getNumSamples();
    for (int i = 0; i < total; ++i)
    {
        const double beat = i / sr / secondsPerBeat;
        while (current + 1 < notes.size() && beat >= notes[current + 1].beat) { ++current; sinceOn = 0.0; }
        const auto& n = notes[current];
        const bool gate = beat >= n.beat && beat < n.beat + n.length - 0.05;
        const double target = std::log (hz (n.midi));
        logF += (target - logF) * (1.0 - std::exp (-1.0 / (0.035 * sr)));
        amp += ((gate ? (double) n.velocity : 0.0) - amp) * (1.0 - std::exp (-1.0 / ((gate ? 0.04 : 0.09) * sr)));
        sinceOn += 1.0 / sr;
        const double vibDepth = 0.0144 * juce::jlimit (0.0, 1.0, (sinceOn - 0.25) / 0.4); // up to 25 cents (natural-log units)
        const double f = std::exp (logF + vibDepth * std::sin (twoPi * 5.4 * i / sr));
        if (amp < 1.0e-5) continue;
        double v = 0.0;
        for (int k = 1; k <= partials; ++k)
        {
            const double fk = k * f;
            if (fk > 7000.0) break;
            phases[k - 1] = std::fmod (phases[k - 1] + twoPi * fk / sr, twoPi);
            v += formant (fk) / k * std::sin (phases[k - 1]);
        }
        v *= amp;
        out.addSample (0, i, (float) v);
        out.addSample (1, i, (float) v);
    }
}

inline double rmsDb (const juce::AudioBuffer<float>& b)
{
    double sum = 0.0;
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i) sum += (double) b.getSample (ch, i) * b.getSample (ch, i);
    const double ms = sum / std::max (1, b.getNumChannels() * b.getNumSamples());
    return ms > 0.0 ? 10.0 * std::log10 (ms) : -200.0;
}
} // namespace detail

// Loudness of the finished guide (RMS over the whole song) and of each part within it.
inline constexpr double guideRmsDb = -20.0;

// Renders the four guide parts, balanced (lead on top like a vocal, bass and drums under it), and the sum
// scaled to guideRmsDb. `totalSamples` includes the tail after the last bar.
inline juce::AudioBuffer<float> renderGuide (const Song& s, double sr, int totalSamples)
{
    const double spb = 60.0 / s.bpm;
    juce::AudioBuffer<float> piano (2, totalSamples), bass (2, totalSamples), drums (2, totalSamples), lead (2, totalSamples);
    for (auto* b : { &piano, &bass, &drums, &lead }) b->clear();
    for (const auto& n : s.piano) detail::addPiano (piano, sr, spb, n);
    for (const auto& n : s.bass) detail::addBass (bass, sr, spb, n);
    detail::Rng rng;
    for (const auto& h : s.drums) detail::addDrum (drums, sr, spb, h, rng);
    detail::addMelody (lead, sr, spb, s.melody);

    juce::AudioBuffer<float> mix (2, totalSamples);
    mix.clear();
    // relative levels (dB RMS over the song): lead 0, piano -5, bass -5, drums -7
    const std::pair<juce::AudioBuffer<float>*, double> parts[] { { &lead, 0.0 }, { &piano, -5.0 }, { &bass, -5.0 }, { &drums, -7.0 } };
    for (const auto& [buffer, level] : parts)
    {
        const double gain = std::pow (10.0, (level - detail::rmsDb (*buffer)) / 20.0);
        for (int ch = 0; ch < 2; ++ch) mix.addFrom (ch, 0, *buffer, ch, 0, totalSamples, (float) gain);
    }
    mix.applyGain ((float) std::pow (10.0, (guideRmsDb - detail::rmsDb (mix)) / 20.0));
    return mix;
}
} // namespace sonoveil::song
