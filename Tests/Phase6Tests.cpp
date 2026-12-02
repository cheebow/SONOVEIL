// Phase 6 tests. 6-1 Chord Smoothing (SPEC §4): notes starting within 30 ms form a chord; when the window
// closes, released notes whose pitch class the new chord lacks fade out over the Chord Smoothing Time.
// Held keys, the sustain pedal, common tones and the new notes' timing are untouched; off by default.
#include "PluginProcessor.h"
#include "Presets/Explorer.h"
#include "Presets/PresetLibrary.h"

#include <juce_core/juce_core.h>

#include <cmath>

namespace
{
constexpr double rate = 48000.0;

struct Ev
{
    double t;
    int note;      // -1: sustain pedal
    bool on;
};

void setP (SonoveilAudioProcessor& p, const char* id, float physical)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (physical));
}

std::vector<float> render (bool smooth, const std::vector<Ev>& events, double seconds, int block = 256, float timeMs = 300.0f)
{
    SonoveilAudioProcessor p;
    p.setPlayConfigDetails (0, 2, rate, block);
    setP (p, "layer.a.amp.release", 4.0f); // a long pad release, the case Chord Smoothing is for
    setP (p, "fx.sendA.1.type", 0.0f);       // no reverb: measure the voices only
    setP (p, "voice.chordSmooth", smooth ? 1.0f : 0.0f);
    setP (p, "voice.chordSmoothTime", timeMs);
    p.prepareToPlay (rate, block);
    const int total = (int) (seconds * rate);
    std::vector<float> out ((size_t) total);
    juce::AudioBuffer<float> buffer (2, block);
    for (int pos = 0; pos < total; pos += block)
    {
        const int n = std::min (block, total - pos);
        juce::MidiBuffer midi;
        for (const auto& e : events)
        {
            const int s = (int) std::lround (e.t * rate);
            if (s < pos || s >= pos + n) continue;
            if (e.note < 0) midi.addEvent (juce::MidiMessage::controllerEvent (1, 64, e.on ? 127 : 0), s - pos);
            else midi.addEvent (e.on ? juce::MidiMessage::noteOn (1, e.note, (juce::uint8) 100) : juce::MidiMessage::noteOff (1, e.note), s - pos);
        }
        buffer.setSize (2, n, false, false, true);
        buffer.clear();
        p.processBlock (buffer, midi);
        for (int i = 0; i < n; ++i) out[(size_t) (pos + i)] = 0.5f * (buffer.getSample (0, i) + buffer.getSample (1, i));
    }
    return out;
}

double hz (int note) { return 440.0 * std::pow (2.0, (note - 69) / 12.0); }

double toneDb (const std::vector<float>& x, double f, double from, double to)
{
    const size_t a = (size_t) (from * rate), b = std::min (x.size(), (size_t) (to * rate));
    const double w = 2.0 * 3.141592653589793 * f / rate, c = 2.0 * std::cos (w);
    double s1 = 0.0, s2 = 0.0;
    for (size_t i = a; i < b; ++i)
    {
        const double win = 0.5 - 0.5 * std::cos (2.0 * 3.141592653589793 * (double) (i - a) / (double) (b - a));
        const double s0 = x[i] * win + c * s1 - s2;
        s2 = s1;
        s1 = s0;
    }
    return 10.0 * std::log10 ((s1 * s1 + s2 * s2 - c * s1 * s2) / (double) ((b - a) * (b - a)) + 1.0e-30);
}

class Phase6Tests final : public juce::UnitTest
{
public:
    Phase6Tests() : juce::UnitTest ("Phase 6", "SONOVEIL") {}

    void runTest() override
    {
        // C major (C4 E4 G4) released at 1.0 s, then F major (F4 A4 C5) at 1.0 s: E4 and G4 are not in the new
        // chord, C4 is (pitch class C)
        const std::vector<Ev> change { { 0.0, 60, true }, { 0.005, 64, true }, { 0.01, 67, true },
                                       { 1.0, 60, false }, { 1.0, 64, false }, { 1.0, 67, false },
                                       { 1.0, 65, true }, { 1.01, 69, true }, { 1.02, 72, true } };

        beginTest ("off by default; on: released non-common notes fade within the time, the common tone keeps its release");
        {
            SonoveilAudioProcessor p;
            expect (p.apvts.getRawParameterValue ("voice.chordSmooth")->load() < 0.5f);
            const auto off = render (false, change, 2.5);
            const auto on = render (true, change, 2.5);
            const double eOff = toneDb (off, hz (64), 1.5, 2.0), eOn = toneDb (on, hz (64), 1.5, 2.0);
            const double gOff = toneDb (off, hz (67), 1.5, 2.0), gOn = toneDb (on, hz (67), 1.5, 2.0);
            const double cOff = toneDb (off, hz (60), 1.5, 2.0), cOn = toneDb (on, hz (60), 1.5, 2.0);
            logMessage ("0.5-1 s after the change: E4 " + juce::String (eOn - eOff, 1) + " dB, G4 " + juce::String (gOn - gOff, 1)
                        + " dB, C4 (common) " + juce::String (cOn - cOff, 1) + " dB");
            expect (eOn - eOff < -40.0);
            expect (gOn - gOff < -40.0);
            expect (std::abs (cOn - cOff) < 1.0);
            // before the window closes (the first 30 ms) nothing changes
            expect (std::abs (toneDb (on, hz (64), 0.9, 1.0) - toneDb (off, hz (64), 0.9, 1.0)) < 0.1);
        }

        beginTest ("the new chord is not delayed or changed: identical onset; a longer time fades more slowly");
        {
            const auto off = render (false, change, 1.4), on = render (true, change, 1.4);
            const double aOff = toneDb (off, hz (69), 1.02, 1.12), aOn = toneDb (on, hz (69), 1.02, 1.12);
            logMessage ("A4 of the new chord, first 100 ms: " + juce::String (aOn - aOff, 2) + " dB");
            expect (std::abs (aOn - aOff) < 0.5);
            const auto fast = render (true, change, 2.0, 256, 100.0f), slow = render (true, change, 2.0, 256, 1500.0f);
            expect (toneDb (fast, hz (64), 1.2, 1.4) < toneDb (slow, hz (64), 1.2, 1.4) - 20.0);
        }

        beginTest ("held keys and the sustain pedal are never cut");
        {
            // E4 stays held across the change
            std::vector<Ev> holdE = change;
            holdE.erase (holdE.begin() + 4); // no E4 note-off
            const auto off = render (false, holdE, 2.5), on = render (true, holdE, 2.5);
            expect (std::abs (toneDb (on, hz (64), 1.5, 2.0) - toneDb (off, hz (64), 1.5, 2.0)) < 0.5);
            // the pedal is down through the change: the released notes are sustained, not cut
            std::vector<Ev> pedal = change;
            pedal.push_back ({ 0.5, -1, true });
            const auto pOff = render (false, pedal, 2.5), pOn = render (true, pedal, 2.5);
            expect (std::abs (toneDb (pOn, hz (64), 1.5, 2.0) - toneDb (pOff, hz (64), 1.5, 2.0)) < 0.5);
        }

        beginTest ("Sound Explorer: factory voice levels (the level-match target)");
        {
            std::vector<double> levels;
            for (const auto& f : sonoveil::presets::factory())
                if (f.name != "Init") levels.push_back (sonoveil::presets::voiceLevelDb (f));
            std::sort (levels.begin(), levels.end());
            logMessage ("factory voice levels: min " + juce::String (levels.front(), 1) + ", median " + juce::String (levels[levels.size() / 2], 1)
                        + ", max " + juce::String (levels.back(), 1) + " dBFS");
        }

        beginTest ("Sound Explorer: same request = same eight candidates; another seed differs; all load; levels matched");
        {
            using namespace sonoveil::presets;
            ExploreRequest req;
            req.tags = { "Warm", "Dreamy" };
            req.seed = 42;
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            std::vector<Preset> a;
            for (int i = 0; i < exploreCount; ++i) a.push_back (exploreCandidate (req, i, nullptr));
            logMessage ("8 candidates in " + juce::String (juce::Time::getMillisecondCounterHiRes() - t0, 0) + " ms");
            for (int i = 0; i < exploreCount; ++i)
            {
                expectEquals (toJson (exploreCandidate (req, i, nullptr)), toJson (a[(size_t) i]), "deterministic");
                Preset parsed;
                expect (parse (toJson (a[(size_t) i]), parsed).isEmpty(), a[(size_t) i].name + ": " + parse (toJson (a[(size_t) i]), parsed));
                SonoveilAudioProcessor p;
                expect (p.loadPreset (a[(size_t) i], false), a[(size_t) i].name);
                const double level = voiceLevelDb (a[(size_t) i]);
                logMessage (a[(size_t) i].name + ": " + a[(size_t) i].description + "  (" + juce::String (level, 1) + " dBFS)");
                expect (std::abs (level - exploreTargetDb) < 2.0, juce::String (level));
            }
            int differ = 0;
            for (int i = 0; i < exploreCount; ++i)
                for (int j = i + 1; j < exploreCount; ++j) differ += toJson (a[(size_t) i]) != toJson (a[(size_t) j]) ? 1 : 0;
            expectEquals (differ, exploreCount * (exploreCount - 1) / 2);
            req.seed = 43;
            expect (toJson (exploreCandidate (req, 0, nullptr)) != toJson (a[0]));
        }

        beginTest ("Sound Explorer: the tags steer the result (brightness, air, glass, stillness, pulse); safe limits");
        {
            using namespace sonoveil::presets;
            auto value = [] (const Preset& p, const char* id, double fallback) {
                for (const auto& e : p.parameters) if (e.id == id) return e.value;
                return fallback;
            };
            auto meanOver = [&] (juce::StringArray tags, const char* id, double fallback) {
                double sum = 0.0;
                for (std::uint32_t seed = 1; seed <= 4; ++seed)
                    for (int i = 0; i < exploreCount; ++i)
                    {
                        ExploreRequest r;
                        r.tags = tags;
                        r.seed = seed;
                        sum += value (exploreCandidate (r, i, nullptr, false), id, fallback);
                    }
                return sum / (4.0 * exploreCount);
            };
            const double bright = meanOver ({ "Bright" }, "layer.a.filter.cutoff", 20000), dark = meanOver ({ "Dark" }, "layer.a.filter.cutoff", 20000);
            logMessage ("mean cutoff: Bright " + juce::String (bright, 0) + " Hz, Dark " + juce::String (dark, 0) + " Hz");
            expect (bright > dark * 2.0);
            expect (meanOver ({ "Airy" }, "layer.d.enabled", 0) > 0.99);
            expect (meanOver ({ "Warm", "Calm" }, "layer.d.enabled", 0) < 0.01);
            expect (meanOver ({ "Glassy" }, "layer.b.fm.op2.ratio", 1) >= 2.0);
            expect (meanOver ({ "Soft", "Calm" }, "layer.a.amp.attack", 0) > meanOver ({ "Hard" }, "layer.a.amp.attack", 0));
            for (std::uint32_t seed = 1; seed <= 3; ++seed)
                for (int i = 0; i < exploreCount; ++i)
                {
                    ExploreRequest r;
                    r.tags = { "Still", "Calm" };
                    r.seed = seed;
                    const auto c = exploreCandidate (r, i, nullptr, false);
                    expect (c.description.contains ("Motion Still"), c.description);
                    expect (value (c, "layer.a.filter.resonance", 0) <= 12.0);
                    expect (value (c, "layer.b.fm.op2.index", 0) <= 1.5);
                    // practical (default): background cutoffs, no rhythmic FX unless asked for
                    expect (value (c, "layer.a.filter.cutoff", 0) <= 6000.0);
                    expect (! c.description.contains ("Pulsing Stars"), c.description);
                }
            ExploreRequest pulse;
            pulse.tags = { "Pulsing" };
            int rhythmic = 0;
            for (int i = 0; i < exploreCount; ++i)
            {
                const auto c = exploreCandidate (pulse, i, nullptr, false);
                rhythmic += c.description.contains ("Pulse") || c.description.contains ("Pulsing") ? 1 : 0;
            }
            logMessage ("Pulsing: " + juce::String (rhythmic) + " of 8 with a rhythmic Motion or FX");
            expect (rhythmic >= 4);
        }

        beginTest ("Sound Explorer: locks keep the current layer / FX");
        {
            using namespace sonoveil::presets;
            SonoveilAudioProcessor p;
            p.loadFactoryPreset (6); // Open Horizon
            const auto current = p.captureSound ("current");
            ExploreRequest r;
            r.tags = { "Dark", "Mysterious" };
            r.lockLayer[0] = true;
            r.lockFx = true;
            const auto c = exploreCandidate (r, 0, &current);
            auto value = [] (const Preset& x, const std::string& id) {
                for (const auto& e : x.parameters) if (e.id == id) return e.value;
                return -12345.0;
            };
            for (const char* id : { "layer.a.filter.cutoff", "layer.a.level", "layer.a.va.unison", "fx.master.1.type", "fx.sendA.fromA" })
                expectWithinAbsoluteError (value (c, id), value (current, id), 1.0e-6, id);
            int fxRoutes = 0;
            for (const auto& rt : c.routes) fxRoutes += juce::String (rt.destination).startsWith ("fx.") ? 1 : 0;
            int currentFx = 0;
            for (const auto& rt : current.routes) currentFx += juce::String (rt.destination).startsWith ("fx.") ? 1 : 0;
            expectEquals (fxRoutes, currentFx);
        }

        beginTest ("on: the output does not depend on the host block size");
        {
            const auto a = render (true, change, 2.0, 256), b = render (true, change, 2.0, 61);
            double err = 0.0;
            for (size_t i = 0; i < a.size(); ++i) err = std::max (err, (double) std::abs (a[i] - b[i]));
            logMessage ("largest difference 256 vs 61 samples: " + juce::String (err, 8));
            expect (err < 1.0e-4);
        }
    }
};

static Phase6Tests phase6Tests;
} // namespace
