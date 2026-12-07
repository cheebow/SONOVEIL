// Host state against everything else that replaces the sound (docs/PRE_RELEASE_QUALITY_FIX_REPORT.md
// R-01 .. R-03): the order of restores and preset loads, a rejected state next to a valid one that
// waits, numbers out of range, and the first block after a restore (FX; the latency is always 0, D-076).
// The tests run on the message thread without a message loop: "the message thread is stopped" is the
// normal condition here, and a std::thread stands in for the host's state thread.
#include "Core/ParameterRegistry.h"
#include "Core/ValueText.h"
#include "DSP/FX/FxRack.h"
#include "Plugin/StateIO.h"
#include "Presets/PresetLibrary.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>
#include <cheebow/audio/JsonSafety.h>

#include <cstring>
#include <thread>

namespace
{
using namespace sonoveil;

juce::String text (std::string_view s) { return juce::String (juce::CharPointer_UTF8 (s.data()), s.size()); }

juce::MemoryBlock xmlBlob (const juce::String& xmlText)
{
    juce::MemoryBlock b;
    juce::AudioProcessor::copyXmlToBinary (*juce::parseXML (xmlText), b);
    return b;
}

float valueOf (SonoveilAudioProcessor& p, const char* id) { return p.apvts.getRawParameterValue (id)->load(); }

void setValue (SonoveilAudioProcessor& p, const char* id, float physical)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (physical));
}

// The whole sound as one comparable thing: what the editor shows and what a save writes.
struct Whole
{
    std::vector<float> values;
    juce::String name, program;
    std::vector<mod::Route> routes;
    mod::ModData shapes;
    fx::FxData patterns;
    juce::String macro0;

    static Whole of (SonoveilAudioProcessor& p)
    {
        Whole w;
        for (const auto& d : params::all()) w.values.push_back (p.apvts.getRawParameterValue (text (d.id))->load());
        w.name = p.getCurrentPresetName();
        w.program = p.getProgramName (0);
        w.routes = p.getModRoutes();
        w.shapes = p.getModData();
        w.patterns = p.getFxData();
        w.macro0 = p.getCurrentSound().macroNames[0];
        return w;
    }
    juce::String differenceFrom (const Whole& o) const
    {
        juce::StringArray d;
        // (a parameter whose new value is within JUCE's "approximately equal" of the old one keeps the old bits)
        int values_ = 0;
        for (size_t i = 0; i < values.size(); ++i)
            if (std::abs (values[i] - o.values[i]) > 1.0e-4f * std::max ({ 1.0f, std::abs (values[i]), std::abs (o.values[i]) })) ++values_;
        if (values_ > 0) d.add (juce::String (values_) + " parameter(s)");
        if (name != o.name) d.add ("name " + name + " / " + o.name);
        if (program != o.program) d.add ("program name " + program + " / " + o.program);
        if (macro0 != o.macro0) d.add ("macro name");
        bool sameRoutes = routes.size() == o.routes.size();
        for (size_t i = 0; sameRoutes && i < routes.size(); ++i)
            sameRoutes = routes[i].source == o.routes[i].source && routes[i].destination == o.routes[i].destination && routes[i].enabled == o.routes[i].enabled
                         && std::memcmp (&routes[i].amount, &o.routes[i].amount, sizeof (float)) == 0;
        if (! sameRoutes) d.add ("routes");
        if (std::memcmp (&shapes, &o.shapes, sizeof (shapes)) != 0) d.add ("shapes");
        if (std::memcmp (&patterns, &o.patterns, sizeof (patterns)) != 0) d.add ("patterns");
        return d.joinIntoString (", ");
    }
};

// The saved state read back into a new processor: what a project would hold.
Whole reloaded (const juce::MemoryBlock& blob)
{
    SonoveilAudioProcessor check;
    check.setStateInformation (blob.getData(), (int) blob.getSize());
    return Whole::of (check);
}

// Sound A: a factory sound with an edited route, shape, pattern and macro name. Sound B: another one.
void makeSoundA (SonoveilAudioProcessor& p)
{
    p.loadFactoryPreset (7);
    auto routes = p.getModRoutes();
    mod::Route r;
    r.source = "lfo1";
    r.destination = "layer.a.filter.cutoff";
    r.amount = 0.3125f;
    routes.push_back (r);
    p.setModRoutes (routes);
    auto shapes = p.getModData();
    shapes.seqs[1].steps[3].value = -0.625f;
    p.setModData (shapes);
    auto patterns = p.getFxData();
    patterns.slots[2].custom = true;
    patterns.slots[2].steps[5] = 0.375f;
    p.setFxData (patterns);
    auto meta = p.getCurrentSound();
    meta.macroNames[0] = "Glow";
    p.setCurrentSoundMetadata (meta);
    setValue (p, "macro.sound.1", 10.0f);
}

juce::MemoryBlock stateOf (const std::function<void (SonoveilAudioProcessor&)>& make)
{
    SonoveilAudioProcessor p;
    make (p);
    juce::MemoryBlock blob;
    p.getStateInformation (blob);
    return blob;
}

// A chord from the first sample, `blocks` blocks of `blockSize`.
juce::AudioBuffer<float> renderChord (SonoveilAudioProcessor& p, int blockSize, int blocks)
{
    juce::AudioBuffer<float> out (2, blockSize * blocks), buffer (2, blockSize);
    juce::MidiBuffer midi;
    for (int b = 0; b < blocks; ++b)
    {
        midi.clear();
        if (b == 0)
            for (const int note : { 48, 55, 60, 64 }) midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);
        buffer.clear();
        p.processBlock (buffer, midi);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, b * blockSize, buffer, ch, 0, blockSize);
    }
    return out;
}

float largestDifference (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    float d = 0.0f;
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < a.getNumSamples(); ++i) d = std::max (d, std::abs (a.getSample (ch, i) - b.getSample (ch, i)));
    return d;
}

void onHostThread (const std::function<void()>& work)
{
    std::thread host (work);
    host.join();
}

class StateOrderTests final : public juce::UnitTest
{
public:
    StateOrderTests() : juce::UnitTest ("State order", "statesafety") {}

    void runTest() override
    {
        const auto blobA = stateOf (makeSoundA);
        const auto blobB = stateOf ([] (SonoveilAudioProcessor& p) { p.loadFactoryPreset (23); });
        const auto wholeA = reloaded (blobA), wholeB = reloaded (blobB);
        expect (wholeA.differenceFrom (wholeB).isNotEmpty(), "the two sounds differ");

        beginTest ("R-01: a state from a host thread, then a preset auditioned before the message thread took the state over: the preset stays, whole");
        {
            SonoveilAudioProcessor p;
            p.setPlayConfigDetails (0, 2, 48000.0, 256);
            p.prepareToPlay (48000.0, 256);
            onHostThread ([&] { p.setStateInformation (blobA.getData(), (int) blobA.getSize()); });
            expectEquals (p.getProgramName (0), wholeA.name, "the host is told the restored sound's name before the message thread ran");
            expect (p.loadFactoryPreset (23)); // what a click in the browser does (no undo point, no look at the state first)
            p.commitPendingState();            // the async update arrives late
            p.deliverAsyncUpdateForTests();
            expectEquals (Whole::of (p).differenceFrom (wholeB), juce::String(), "the auditioned preset is the sound");
            juce::MemoryBlock saved;
            p.getStateInformation (saved);
            expectEquals (reloaded (saved).differenceFrom (wholeB), juce::String(), "and it is what a save writes");
            juce::MemoryBlock fromHost;
            onHostThread ([&] { p.getStateInformation (fromHost); });
            expectEquals (reloaded (fromHost).differenceFrom (wholeB), juce::String(), "the host thread reads the same state");
        }

        beginTest ("R-01: a valid state, then a rejected one before the message thread ran: the valid one is the sound and the model");
        for (const bool rejectedOnHostThread : { true, false })
        {
            SonoveilAudioProcessor p;
            p.setPlayConfigDetails (0, 2, 48000.0, 256);
            p.prepareToPlay (48000.0, 256);
            const auto bad = xmlBlob ("<SONOVEIL_STATE stateVersion=\"1\"></SONOVEIL_STATE>");
            onHostThread ([&] { p.setStateInformation (blobA.getData(), (int) blobA.getSize()); });
            if (rejectedOnHostThread) onHostThread ([&] { p.setStateInformation (bad.getData(), (int) bad.getSize()); });
            else p.setStateInformation (bad.getData(), (int) bad.getSize());
            onHostThread ([&] {
                juce::MemoryBlock fromHost;
                p.getStateInformation (fromHost);
                expect (fromHost == blobA, "the host reads the valid state back");
            });
            p.commitPendingState();
            expectEquals (Whole::of (p).differenceFrom (wholeA), juce::String(), rejectedOnHostThread ? "rejected on the host thread" : "rejected on the message thread");
            expect (p.lastStateWasRejected(), "the editor is told about the rejected state");
            juce::MemoryBlock saved;
            p.getStateInformation (saved);
            expectEquals (reloaded (saved).differenceFrom (wholeA), juce::String(), "the save is the valid state, not a mix");
        }

        beginTest ("R-01: two restores from two host threads at the same moment: the result is one of them, whole");
        {
            int asA = 0, asB = 0;
            for (int round = 0; round < 60; ++round)
            {
                SonoveilAudioProcessor p;
                p.setPlayConfigDetails (0, 2, 48000.0, 256);
                p.prepareToPlay (48000.0, 256);
                std::atomic<int> ready { 0 };
                std::atomic<bool> go { false };
                auto restore = [&] (const juce::MemoryBlock& blob) {
                    ++ready;
                    while (! go.load()) std::this_thread::yield();
                    p.setStateInformation (blob.getData(), (int) blob.getSize());
                };
                std::thread one ([&] { restore (blobA); }), two ([&] { restore (blobB); });
                while (ready.load() < 2) std::this_thread::yield();
                go = true;
                one.join();
                two.join();
                juce::MemoryBlock fromHost;
                onHostThread ([&] { p.getStateInformation (fromHost); });
                const auto read = reloaded (fromHost);
                const bool isA = read.differenceFrom (wholeA).isEmpty(), isB = read.differenceFrom (wholeB).isEmpty();
                if (! (isA || isB)) { expect (false, "round " + juce::String (round) + ": the state is a mix of the two"); break; }
                p.commitPendingState();
                const auto difference = Whole::of (p).differenceFrom (isA ? wholeA : wholeB);
                if (difference.isNotEmpty()) { expect (false, "round " + juce::String (round) + ": the model is not the state the host reads: " + difference); break; }
                (isA ? asA : asB)++;
            }
            expectEquals (asA + asB, 60);
            logMessage ("  last restore was A " + juce::String (asA) + " times, B " + juce::String (asB) + " times");
        }

        beginTest ("R-01: a parameter moved after a restore that still waits is in the next save; so are values the restore moved into range");
        {
            SonoveilAudioProcessor p;
            onHostThread ([&] { p.setStateInformation (blobA.getData(), (int) blobA.getSize()); });
            expectWithinAbsoluteError (valueOf (p, "macro.sound.1"), 10.0f, 1.0e-4f);
            setValue (p, "macro.sound.1", 80.0f); // automation, or a knob in the host's own UI
            juce::MemoryBlock fromHost;
            onHostThread ([&] { p.getStateInformation (fromHost); });
            SonoveilAudioProcessor check;
            check.setStateInformation (fromHost.getData(), (int) fromHost.getSize());
            expectWithinAbsoluteError (valueOf (check, "macro.sound.1"), 80.0f, 1.0e-3f, "the saved value is the one from before the automation");
            expectEquals (check.getCurrentPresetName(), wholeA.name);

            // a state with a value out of range: restored with the value moved into range, and saved that way
            SonoveilAudioProcessor q;
            const auto wide = xmlBlob ("<SONOVEIL_STATE stateVersion=\"1\"><PARAMS><PARAM id=\"macro.sound.1\" value=\"250\"/></PARAMS></SONOVEIL_STATE>");
            onHostThread ([&] { q.setStateInformation (wide.getData(), (int) wide.getSize()); });
            onHostThread ([&] { q.getStateInformation (fromHost); });
            const auto decoded = stateio::decode (fromHost.getData(), (int) fromHost.getSize());
            expect (decoded.ok);
            for (const auto& e : decoded.entries)
                if (e.id == "macro.sound.1") expectWithinAbsoluteError ((float) e.value, 100.0f, 1.0e-4f);
        }

        beginTest ("R-01: restores from a host thread while the message thread loads presets and the audio thread renders: every state read is one whole sound");
        {
            SonoveilAudioProcessor p;
            p.setPlayConfigDetails (0, 2, 48000.0, 256);
            p.prepareToPlay (48000.0, 256);
            std::atomic<bool> stop { false };
            std::atomic<int> reads { 0 };
            std::vector<juce::MemoryBlock> seen; // the different states the host read (looked at afterwards, on this thread)
            const auto whole40 = reloaded (stateOf ([] (SonoveilAudioProcessor& x) { x.loadFactoryPreset (40); }));
            // (the first sound is one of the three too: the host thread may read before the first load below)
            expect (p.loadFactoryPreset (40));
            std::thread audio ([&] {
                juce::AudioBuffer<float> buffer (2, 256);
                juce::MidiBuffer midi;
                while (! stop.load()) { buffer.clear(); p.processBlock (buffer, midi); }
            });
            std::thread host ([&] {
                int n = 0;
                while (! stop.load())
                {
                    if (++n % 3 == 0) p.setStateInformation (blobA.getData(), (int) blobA.getSize());
                    juce::MemoryBlock blob;
                    p.getStateInformation (blob);
                    ++reads;
                    bool known = false;
                    for (const auto& s : seen) known = known || s == blob;
                    if (! known && seen.size() < 400) seen.push_back (blob);
                }
            });
            for (int i = 0; i < 60; ++i)
            {
                p.loadFactoryPreset (i % 2 == 0 ? 23 : 40);
                p.commitPendingState();
            }
            stop = true;
            host.join();
            audio.join();
            expect (reads.load() > 0 && ! seen.empty());
            // nothing but whole sounds were applied, and no parameter moves on its own: each read is one of them
            int mixed = 0;
            juce::StringArray mixedNames;
            for (const auto& blob : seen)
            {
                const auto read = reloaded (blob);
                if (read.differenceFrom (wholeA).isNotEmpty() && read.differenceFrom (wholeB).isNotEmpty() && read.differenceFrom (whole40).isNotEmpty())
                {
                    ++mixed;
                    mixedNames.add (read.name);
                }
            }
            expectEquals (mixed, 0, "a state read by the host mixed two sounds (" + juce::String ((int) seen.size()) + " different states read; named "
                                        + mixedNames.joinIntoString (", ") + ")");
        }

        beginTest ("R-02: numbers no double holds are refused, not wrapped: parameters reject the state, a route is kept but switched off");
        {
            SonoveilAudioProcessor p, twin;
            for (auto* x : { &p, &twin })
            {
                x->setPlayConfigDetails (0, 2, 48000.0, 256);
                x->prepareToPlay (48000.0, 256);
                makeSoundA (*x);
                x->syncFx();
            }
            const auto before = Whole::of (p);
            const char* const outOfRange[] = { "1e4294967296", "-1e4294967296", "1e-4294967296", "1e2147483648", "1e999999999999999999999", "1e400", "-1e400", "1e-400",
                                               "0.5e4294967297", "1E+4294967296" };
            for (const auto* number : outOfRange)
            {
                const auto blob = xmlBlob ("<SONOVEIL_STATE stateVersion=\"1\"><PARAMS><PARAM id=\"macro.sound.1\" value=\"" + juce::String (number) + "\"/></PARAMS></SONOVEIL_STATE>");
                const auto decoded = stateio::decode (blob.getData(), (int) blob.getSize());
                expect (! decoded.ok, juce::String (number) + " was read as a value");
                p.setStateInformation (blob.getData(), (int) blob.getSize());
                expect (p.lastStateWasRejected(), juce::String (number));
                expectEquals (Whole::of (p).differenceFrom (before), juce::String(), juce::String (number));
            }
            // ... and the sound is the one from before, sample for sample
            const auto after = renderChord (p, 256, 24), reference = renderChord (twin, 256, 24);
            expect (reference.getMagnitude (0, reference.getNumSamples()) > 1.0e-3f);
            expectEquals (largestDifference (after, reference), 0.0f, "the rejected states changed the sound");

            for (const auto* number : outOfRange)
            {
                const auto blob = xmlBlob ("<SONOVEIL_STATE stateVersion=\"1\"><ROUTES>"
                                           "<ROUTE source=\"lfo1\" destination=\"layer.a.filter.cutoff\" amount=\"" + juce::String (number) + "\" bipolar=\"1\" enabled=\"1\"/>"
                                           "<ROUTE source=\"lfo2\" destination=\"layer.a.level\" amount=\"0.25\" smoothing=\"" + juce::String (number) + "\" bipolar=\"1\" enabled=\"1\"/>"
                                           "</ROUTES><PARAMS/></SONOVEIL_STATE>");
                SonoveilAudioProcessor q;
                q.setStateInformation (blob.getData(), (int) blob.getSize());
                expect (! q.lastStateWasRejected(), "a route's number does not cost the project its sound");
                expectEquals ((int) q.getModRoutes().size(), 2);
                if (q.getModRoutes().size() == 2)
                {
                    expect (! q.getModRoutes()[0].enabled && q.getModRoutes()[0].amount == 0.0f, juce::String (number) + ": the route with the unreadable amount is off");
                    expect (q.getModRoutes()[1].enabled && q.getModRoutes()[1].smoothing == 0.0f, juce::String (number) + ": unreadable smoothing is no smoothing");
                }
                expect (q.getLastStateMessage().contains ("switched off"), q.getLastStateMessage());
            }
        }

        beginTest ("a finite number that no float holds is out of range like any other: the nearer end of the range, not the default (SDK 0.12.0, K-3)");
        {
            // "1e300" passes the number check (a double holds it). It used to be converted to float as it was -
            // infinity, and so the default; it is now limited as a double first, as "1000" always was.
            // Values inside the range are the same floats as before.
            const auto range = SonoveilAudioProcessor().apvts.getParameterRange ("macro.sound.1");
            const float inside = range.start + 0.375f * (range.end - range.start);
            const std::pair<juce::String, float> cases[] = { { "1e300", range.end }, { "-1e300", range.start }, { "1e39", range.end }, { "-1e39", range.start },
                                                             { juce::String (range.end + 900.0f), range.end }, { juce::String (range.start - 900.0f), range.start },
                                                             { juce::String (inside, 6), inside } };
            for (const auto& [number, expected] : cases)
            {
                const auto blob = xmlBlob ("<SONOVEIL_STATE stateVersion=\"1\"><PARAMS><PARAM id=\"macro.sound.1\" value=\"" + number + "\"/></PARAMS></SONOVEIL_STATE>");
                SonoveilAudioProcessor q;
                q.setStateInformation (blob.getData(), (int) blob.getSize());
                expect (! q.lastStateWasRejected(), number + ": " + q.getLastStateMessage());
                expectWithinAbsoluteError (valueOf (q, "macro.sound.1"), expected, 1.0e-4f * (range.end - range.start), number);
            }
        }

        beginTest ("R-02: an element that is there holds an object: empty, blank or wrong MODDATA / FXDATA reject the state; numbers in them are checked too");
        {
            SonoveilAudioProcessor p;
            makeSoundA (p);
            const auto before = Whole::of (p);
            const char* const bodies[] = { "<MODDATA/>", "<MODDATA></MODDATA>", "<MODDATA>   \n </MODDATA>", "<MODDATA>[]</MODDATA>", "<MODDATA>7</MODDATA>", "<MODDATA>\"x\"</MODDATA>",
                                           "<MODDATA>null</MODDATA>", "<FXDATA/>", "<FXDATA>  </FXDATA>", "<FXDATA>[1]</FXDATA>",
                                           "<MODDATA>{\"seqs\":[{\"index\":1,\"steps\":[[1e4294967296,1,0]]}]}</MODDATA>",
                                           "<FXDATA>{\"slots\":[{\"slot\":1,\"steps\":[1E99999]}]}</FXDATA>",
                                           "<SOUND>{\"schemaVersion\":1,\"kind\":\"fullSound\",\"tags\":{\"Warm\":1e4294967296}}</SOUND>" };
            for (const auto* body : bodies)
            {
                const auto blob = xmlBlob ("<SONOVEIL_STATE stateVersion=\"1\">" + juce::String (body) + "<PARAMS/></SONOVEIL_STATE>");
                p.setStateInformation (blob.getData(), (int) blob.getSize());
                if (juce::String (body).startsWith ("<SOUND>"))
                {
                    // the sound's metadata is not the sound: it is left out with a note, as before
                    expect (! p.lastStateWasRejected() && p.getLastStateMessage().contains ("not readable"), p.getLastStateMessage());
                    continue;
                }
                expect (p.lastStateWasRejected(), juce::String (body) + " was accepted");
                expectEquals (Whole::of (p).differenceFrom (before), juce::String(), juce::String (body));
            }
            // absent is still "the defaults", and an empty object too
            for (const auto* body : { "", "<MODDATA>{}</MODDATA>", "<FXDATA>{}</FXDATA>" })
            {
                SonoveilAudioProcessor q;
                const auto blob = xmlBlob ("<SONOVEIL_STATE stateVersion=\"1\">" + juce::String (body) + "<PARAMS/></SONOVEIL_STATE>");
                q.setStateInformation (blob.getData(), (int) blob.getSize());
                expect (! q.lastStateWasRejected(), juce::String (body) + ": " + q.getLastStateMessage());
            }
            expect (cheebow::audio::jsonHasUnsafeNumber ("[1e12345]") && cheebow::audio::jsonHasUnsafeNumber ("{\"a\":2.5E-99999}") && cheebow::audio::jsonHasUnsafeNumber ("1.e+000123456"));
            expect (! cheebow::audio::jsonHasUnsafeNumber ("[1e300, 1e-0000000300, \"1e99999\", \"a\\\"1e99999\", 12e3]") && ! cheebow::audio::jsonHasUnsafeNumber ("{\"name\":\"Tone99999\"}"));
        }

        beginTest ("R-02: what the encoder writes comes back bit for bit: signed zero, normal and denormal floats, every float exponent");
        {
            std::vector<state::Entry> entries;
            std::vector<float> wanted;
            auto add = [&] (float v) { entries.push_back ({ "v" + std::to_string (wanted.size()), (double) v }); wanted.push_back (v); };
            for (const float v : { 0.0f, -0.0f, 1.0e-45f, -1.0e-45f, 1.1754942e-38f, 1.17549435e-38f, 3.4028235e38f, -3.4028235e38f, 1.0e-39f, 7.0e-42f })
                add (v);
            juce::Random rng (2026);
            for (int exponent = 0; exponent < 255; ++exponent) // every float exponent, both signs, denormals (0) included
                for (int n = 0; n < 40; ++n)
                {
                    const auto bits = ((juce::uint32) (n & 1) << 31) | ((juce::uint32) exponent << 23) | ((juce::uint32) rng.nextInt() & 0x7fffffu);
                    float v;
                    std::memcpy (&v, &bits, sizeof (v));
                    add (v);
                }
            const auto blob = stateio::encode (entries);
            const auto decoded = stateio::decode (blob.getData(), (int) blob.getSize());
            expect (decoded.ok, decoded.error);
            int different = 0;
            if (decoded.entries.size() == wanted.size())
                for (size_t i = 0; i < wanted.size(); ++i)
                {
                    const auto back = (float) decoded.entries[i].value;
                    if (std::memcmp (&back, &wanted[i], sizeof (float)) != 0) ++different;
                }
            else different = -1;
            expectEquals (different, 0, "values changed on the way through the state");
            // route amounts take the same path
            stateio::Meta meta;
            mod::Route r;
            r.source = "lfo1";
            r.destination = "layer.a.filter.cutoff";
            for (const float amount : { -0.0f, 0.1f, -0.333333343f, 1.0e-39f, 1.0f })
            {
                r.amount = amount;
                meta.routes = { r };
                const auto routeBlob = stateio::encode ({}, meta);
                const auto routeBack = stateio::decode (routeBlob.getData(), (int) routeBlob.getSize());
                expect (routeBack.ok && routeBack.meta.routes.size() == 1 && std::memcmp (&routeBack.meta.routes[0].amount, &amount, sizeof (float)) == 0,
                        "route amount " + juce::String (amount, 12));
            }
        }

        // A factory sound with a Limiter on Master 5 that limits (-12 dB): an effect unit the restore must have in
        // place from its first sample. Before D-076 this was a factory sound with a look-ahead effect (Spectral
        // Blur, a latency); no effect has a latency now, so the latency checks below expect 0 everywhere.
        const auto limitedSound = stateOf ([] (SonoveilAudioProcessor& x) {
            x.loadFactoryPreset (7);
            setValue (x, "fx.master.5.type", (float) fx::Type::limiter);
            setValue (x, "fx.master.5.p1", fx::normalised (fx::Type::limiter, 0, -12.0f));
        });
        beginTest ("R-03: a state restored after prepare, message thread stopped: the first note is that of the state restored before prepare; no latency");
        {
            // sounds with modulation, a custom pattern and a limiting effect; the processor starts from Init
            // (other effects) and nobody but the host thread and the audio thread touches it
            std::vector<juce::MemoryBlock> states { blobA, blobB, limitedSound,
                                                    stateOf ([] (SonoveilAudioProcessor& x) { x.loadFactoryPreset (61); }),
                                                    stateOf ([] (SonoveilAudioProcessor& x) { x.loadFactoryPreset (104); }) };
            for (const int blockSize : { 1, 64, 256, 1024 })
                for (size_t s = 0; s < states.size(); ++s)
                {
                    const auto& blob = states[s];
                    const int blocks = juce::jmax (8, 4096 / blockSize);
                    SonoveilAudioProcessor reference; // the state first, then prepare: what a project that is opened does
                    reference.setStateInformation (blob.getData(), (int) blob.getSize());
                    reference.setPlayConfigDetails (0, 2, 48000.0, blockSize);
                    reference.prepareToPlay (48000.0, blockSize);
                    const auto wanted = renderChord (reference, blockSize, blocks);

                    for (const bool silenceFirst : { false, true })
                    {
                        SonoveilAudioProcessor p;
                        p.setPlayConfigDetails (0, 2, 48000.0, blockSize);
                        p.prepareToPlay (48000.0, blockSize);
                        if (silenceFirst)
                        {
                            // the host ran the plug-in for a moment before it set the state
                            juce::AudioBuffer<float> buffer (2, blockSize);
                            juce::MidiBuffer midi;
                            for (int b = 0; b < juce::jmax (4, 2048 / blockSize); ++b) { buffer.clear(); p.processBlock (buffer, midi); }
                        }
                        onHostThread ([&] { p.setStateInformation (blob.getData(), (int) blob.getSize()); });
                        const auto label = "sound " + juce::String ((int) s) + ", block " + juce::String (blockSize) + (silenceFirst ? ", after silent blocks" : "");
                        expectEquals (p.getLatencySamples(), 0, label + ": latency (D-076: always 0)");
                        expectEquals (reference.getLatencySamples(), 0, label + ": latency of the reference");
                        const auto got = renderChord (p, blockSize, blocks);
                        if (! silenceFirst) expectEquals (largestDifference (got, wanted), 0.0f, label + ": the first note differs");
                        else
                        {
                            // Blocks ran before the restore: the free-running parts of the engine (modulator phases, noise)
                            // are elsewhere than in a freshly prepared one, so the samples are not comparable. The slots'
                            // behaviour after silence is checked on the rack below; here: the latency, and a sane note.
                            bool finite = true;
                            for (int i = 0; i < got.getNumSamples(); ++i) finite = finite && std::isfinite (got.getSample (0, i)) && std::isfinite (got.getSample (1, i));
                            const float level = got.getMagnitude (0, got.getNumSamples()), wantedLevel = wanted.getMagnitude (0, wanted.getNumSamples());
                            expect (finite && level > 0.25f * wantedLevel && level < 4.0f * wantedLevel + 1.0e-6f,
                                    label + ": level " + juce::String (level, 6) + " against " + juce::String (wantedLevel, 6));
                        }
                    }
                }
        }

        beginTest ("R-03: restores one after the other from a host thread: the last one's sound; no latency");
        {
            for (const int blockSize : { 1, 64, 256, 1024 })
                for (const bool lastIsLimited : { true, false })
                {
                    const auto& last = lastIsLimited ? limitedSound : blobA;
                    const auto& first = lastIsLimited ? blobA : limitedSound;
                    SonoveilAudioProcessor reference;
                    reference.setStateInformation (last.getData(), (int) last.getSize());
                    reference.setPlayConfigDetails (0, 2, 48000.0, blockSize);
                    reference.prepareToPlay (48000.0, blockSize);
                    SonoveilAudioProcessor p;
                    p.setPlayConfigDetails (0, 2, 48000.0, blockSize);
                    p.prepareToPlay (48000.0, blockSize);
                    onHostThread ([&] {
                        p.setStateInformation (first.getData(), (int) first.getSize());
                        p.setStateInformation (last.getData(), (int) last.getSize());
                    });
                    expectEquals (p.getLatencySamples(), 0, "latency after two restores, block " + juce::String (blockSize));
                    const int blocks = juce::jmax (8, 4096 / blockSize);
                    expectEquals (largestDifference (renderChord (p, blockSize, blocks), renderChord (reference, blockSize, blocks)), 0.0f,
                                  "sound after two restores, block " + juce::String (blockSize));
                }
        }

        beginTest ("R-03: a slot that is sounding keeps its fades; a silent slot takes the restored state's unit at once");
        {
            using dsp::FxRack;
            const double sr = 48000.0;
            const int block = 64;
            const int slot = fx::firstSlot[fx::busMaster];
            dsp::FxValues values {};
            values.slots[(size_t) slot].type = (int) fx::Type::chorus;
            values.slots[(size_t) slot].on = true;
            values.slots[(size_t) slot].mix = 1.0f;
            for (const bool sounding : { false, true })
                for (const bool wholeState : { false, true })
                {
                    FxRack rack;
                    rack.prepare (sr, block);
                    dsp::FxTypes types {};
                    types[(size_t) slot] = (int) fx::Type::chorus;
                    rack.buildNow (types);
                    std::vector<float> l ((size_t) block), r ((size_t) block);
                    dsp::fxunits::Context context;
                    auto run = [&] (float level) {
                        std::fill (l.begin(), l.end(), level);
                        std::fill (r.begin(), r.end(), level);
                        rack.beginBlock (values, context);
                        rack.processBus (fx::busMaster, l.data(), r.data(), block);
                    };
                    values.slots[(size_t) slot].type = (int) fx::Type::chorus;
                    for (int b = 0; b < 8; ++b) run (sounding ? 0.5f : 0.0f);
                    // the sound changes: a limiter (slotUnitType shows when that unit is in place)
                    types[(size_t) slot] = (int) fx::Type::limiter;
                    values.slots[(size_t) slot].type = (int) fx::Type::limiter;
                    if (wholeState) rack.requestSnap (types);
                    else rack.request (types);
                    run (sounding ? 0.5f : 0.0f);
                    const bool adoptedAtOnce = rack.slotUnitType (slot) == (int) fx::Type::limiter;
                    const auto label = juce::String (sounding ? "sounding" : "silent") + (wholeState ? ", restored state" : ", preset change");
                    if (sounding) expect (! adoptedAtOnce, label + ": the old unit was cut off without its fade");
                    else if (wholeState) expect (adoptedAtOnce, label + ": the new unit waits for a fade nobody hears");
                    if (! sounding && wholeState)
                    {
                        // ... and from its first sample it is fully there: the same output as a rack built with that unit
                        FxRack built;
                        built.prepare (sr, block);
                        built.buildNow (types);
                        std::vector<float> bl ((size_t) block), br ((size_t) block);
                        auto runBuilt = [&] (float level) {
                            std::fill (bl.begin(), bl.end(), level);
                            std::fill (br.begin(), br.end(), level);
                            built.beginBlock (values, context);
                            built.processBus (fx::busMaster, bl.data(), br.data(), block);
                        };
                        runBuilt (0.0f); // (the block in which the restored rack took the unit)
                        bool same = true, sound = false;
                        for (int b = 0; b < 12; ++b)
                        {
                            run (0.5f);
                            runBuilt (0.5f);
                            same = same && l == bl && r == br;
                            for (const float x : l) sound = sound || std::abs (x) > 0.01f;
                        }
                        expect (same && sound, label + ": the unit fades in or passes dry signal first");
                        continue;
                    }
                    for (int b = 0; b < 40; ++b) run (sounding ? 0.5f : 0.0f); // 10 ms out, then in
                    expect (rack.slotUnitType (slot) == (int) fx::Type::limiter, label + ": the new unit never arrived");
                    rack.collect();
                }
        }

        beginTest ("the processor goes while an async update is still queued, and while one is running");
        {
            {
                auto p = std::make_unique<SonoveilAudioProcessor>();
                onHostThread ([&] { p->setStateInformation (blobA.getData(), (int) blobA.getSize()); }); // triggers the async update
                p.reset(); // never delivered: cancelled
                expect (true);
            }
            {
                auto p = std::make_unique<SonoveilAudioProcessor>();
                onHostThread ([&] { p->setStateInformation (blobA.getData(), (int) blobA.getSize()); });
                std::atomic<bool> entered { false }, destroyed { false }, destroyedWhileRunning { false };
                SonoveilAudioProcessor::testHookInAsyncUpdate = [&] {
                    entered = true;
                    juce::Thread::sleep (150);            // the destroyer is at the destructor by now ...
                    destroyedWhileRunning = destroyed.load(); // ... and must be waiting there
                };
                auto* raw = p.release();
                std::thread destroyer ([&] {
                    while (! entered.load()) std::this_thread::yield();
                    delete raw; // from a thread that is not the message thread, as an Audio Unit host may do
                    destroyed = true;
                });
                raw->deliverAsyncUpdateForTests(); // the message thread runs the callback
                destroyer.join();
                SonoveilAudioProcessor::testHookInAsyncUpdate = nullptr;
                expect (entered.load() && destroyed.load());
                expect (! destroyedWhileRunning.load(), "the processor was destroyed under a running callback");
            }
        }
    }
};

StateOrderTests stateOrderTests;
} // namespace
