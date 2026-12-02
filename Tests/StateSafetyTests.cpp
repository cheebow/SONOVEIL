// Host state: what is saved comes back exactly, and a state that is not acceptable changes nothing
// (docs/PRE_RELEASE_QUALITY_REPORT.md §3.2). Also the state calls from a thread other than the message thread.
#include "Core/ParameterRegistry.h"
#include "Plugin/StateIO.h"
#include "Presets/PresetLibrary.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

#include <clocale>
#include <cstring>
#include <thread>

namespace
{
using namespace sonoveil;

juce::String str (std::string_view s) { return juce::String (juce::CharPointer_UTF8 (s.data()), s.size()); }

juce::MemoryBlock blobFromXml (const juce::String& xmlText)
{
    juce::MemoryBlock b;
    juce::AudioProcessor::copyXmlToBinary (*juce::parseXML (xmlText), b);
    return b;
}

std::vector<float> valuesOf (SonoveilAudioProcessor& p)
{
    std::vector<float> v;
    for (const auto& d : params::all()) v.push_back (p.apvts.getRawParameterValue (str (d.id))->load());
    return v;
}

bool sameBits (float a, float b) { return std::memcmp (&a, &b, sizeof (float)) == 0; }

// Everything a rejected state must leave alone.
struct Fingerprint
{
    std::vector<float> values;
    juce::String name, space, motion, fx, macroName;
    std::vector<mod::Route> routes;
    mod::ModData shapes;
    fx::FxData patterns;
    int generation = 0;

    static Fingerprint of (SonoveilAudioProcessor& p)
    {
        return { valuesOf (p), p.getCurrentPresetName(), p.getCurrentSpaceName(), p.getCurrentPartName (presets::Kind::motion), p.getCurrentPartName (presets::Kind::fx),
                 p.getCurrentSound().macroNames[0], p.getModRoutes(), p.getModData(), p.getFxData(), p.presetGeneration.load() };
    }
    bool operator== (const Fingerprint& o) const
    {
        if (values.size() != o.values.size() || routes.size() != o.routes.size()) return false;
        for (size_t i = 0; i < values.size(); ++i)
            if (! sameBits (values[i], o.values[i])) return false;
        for (size_t i = 0; i < routes.size(); ++i)
            if (routes[i].source != o.routes[i].source || routes[i].destination != o.routes[i].destination || ! sameBits (routes[i].amount, o.routes[i].amount)
                || routes[i].enabled != o.routes[i].enabled)
                return false;
        return name == o.name && space == o.space && motion == o.motion && fx == o.fx && macroName == o.macroName && generation == o.generation
               && std::memcmp (&shapes, &o.shapes, sizeof (shapes)) == 0 && std::memcmp (&patterns, &o.patterns, sizeof (patterns)) == 0;
    }
};

// A sound with a little of everything: a factory preset, an edited route, a shape, a pattern, a macro name.
void makeDistinctSound (SonoveilAudioProcessor& p)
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
}

class StateSafetyTests final : public juce::UnitTest
{
public:
    StateSafetyTests() : juce::UnitTest ("State safety", "statesafety") {}

    void runTest() override
    {
        beginTest ("numbers come back bit for bit: tiny, negative, huge, exponent notation");
        {
            std::vector<state::Entry> entries;
            const float samples[] = { 0.0f, -0.0f, 1.0f, -1.0f, 0.1f, -51.75f, 1.0e-10f, -1.0e-10f, 1.17549435e-38f, 1.0e-45f, 3.4028235e38f, -3.4028235e38f,
                                      123456.789f, 0.333333343f, 16777217.0f, 1.0e-5f, 9.99999975e-6f, 1.0e6f, 999999.94f, 0.5f, 20000.0f, 1.5e-7f };
            juce::Random rng (9);
            const auto descriptors = params::all();
            size_t next = 0;
            auto add = [&] (float v) {
                const auto n = next++;
                entries.push_back ({ std::string (descriptors[n % descriptors.size()].id) + (n >= descriptors.size() ? "#" + std::to_string (n) : ""), (double) v });
            };
            for (const float v : samples) add (v);
            for (int i = 0; i < 4000; ++i)
            {
                float v;
                const auto bits = (juce::uint32) rng.nextInt();
                std::memcpy (&v, &bits, sizeof (v));
                if (std::isfinite (v)) add (v);
            }
            const auto blob = stateio::encode (entries);
            const auto decoded = stateio::decode (blob.getData(), (int) blob.getSize());
            expect (decoded.ok, decoded.error);
            expectEquals ((int) decoded.entries.size(), (int) entries.size());
            int different = 0;
            for (size_t i = 0; i < entries.size() && i < decoded.entries.size(); ++i)
                if (! sameBits ((float) entries[i].value, (float) decoded.entries[i].value) && ++different < 5)
                    expect (false, juce::String (entries[i].value, 12, true) + " came back as " + juce::String (decoded.entries[i].value, 12, true));
            expectEquals (different, 0);

            // exponent notation and a leading '+' written by something else are read too
            const auto other = blobFromXml ("<SONOVEIL_STATE stateVersion=\"1\"><PARAMS><PARAM id=\"a\" value=\"1e-10\"/><PARAM id=\"b\" value=\"-2.5E+3\"/>"
                                            "<PARAM id=\"c\" value=\"+.5\"/><PARAM id=\"d\" value=\" 7 \"/></PARAMS></SONOVEIL_STATE>");
            const auto d2 = stateio::decode (other.getData(), (int) other.getSize());
            expect (d2.ok, d2.error);
            if (d2.ok)
            {
                expectEquals (d2.entries[0].value, 1.0e-10);
                expectEquals (d2.entries[1].value, -2500.0);
                expectEquals (d2.entries[2].value, 0.5);
                expectEquals (d2.entries[3].value, 7.0);
            }
        }

        beginTest ("a whole sound comes back bit for bit, also in a process locale with a decimal comma");
        {
            SonoveilAudioProcessor a;
            juce::Random rng (21);
            for (auto* param : a.getParameters()) param->setValueNotifyingHost (rng.nextFloat());
            juce::MemoryBlock classic;
            a.getStateInformation (classic);
            {
                const auto decoded = stateio::decode (classic.getData(), (int) classic.getSize());
                expect (decoded.ok);
                const auto now = valuesOf (a);
                int different = 0;
                for (size_t i = 0; i < now.size() && i < decoded.entries.size(); ++i)
                    if (! sameBits (now[i], (float) decoded.entries[i].value)) ++different;
                expectEquals (different, 0, "parameter values in the blob");
            }
            const std::string previous = std::setlocale (LC_ALL, nullptr);
            const bool comma = std::setlocale (LC_ALL, "de_DE.UTF-8") != nullptr && std::string (std::localeconv()->decimal_point) == ",";
            if (! comma) logMessage ("de_DE.UTF-8 is not installed: the locale part of this test did not run");
            juce::MemoryBlock inComma;
            a.getStateInformation (inComma);
            SonoveilAudioProcessor b;
            b.setStateInformation (classic.getData(), (int) classic.getSize());
            const bool accepted = ! b.lastStateWasRejected();
            const auto restored = valuesOf (b);
            std::setlocale (LC_ALL, previous.c_str());
            expect (inComma == classic, "the blob does not depend on the locale");
            expect (accepted, "a blob is read in a comma locale");
            SonoveilAudioProcessor c;
            c.setStateInformation (classic.getData(), (int) classic.getSize());
            const auto reference = valuesOf (c);
            int different = 0;
            for (size_t i = 0; i < reference.size(); ++i)
                if (! sameBits (reference[i], restored[i])) ++different;
            expectEquals (different, 0, "the same values whatever the locale");
        }

        beginTest ("a state that is not acceptable changes nothing: values, routes, shapes, patterns, names");
        {
            const juce::String open = "<SONOVEIL_STATE stateVersion=\"1\">", close = "</SONOVEIL_STATE>";
            const juce::String okParams = "<PARAMS><PARAM id=\"macro.sound.1\" value=\"10\"/></PARAMS>";
            auto withValue = [&] (const juce::String& v) { return open + "<PARAMS><PARAM id=\"macro.sound.1\" value=\"" + v + "\"/></PARAMS>" + close; };
            const std::vector<std::pair<juce::String, juce::String>> rejected = {
                { "no PARAMS element (right root and version)", open + close },
                { "PARAM directly under the root", open + "<PARAM id=\"macro.sound.1\" value=\"10\"/>" + close },
                { "only other elements", open + "<ROUTES/><SOUND>{}</SOUND>" + close },
                { "two PARAMS", open + okParams + okParams + close },
                { "two ROUTES", open + "<ROUTES/><ROUTES/>" + okParams + close },
                { "two MODDATA", open + "<MODDATA>{}</MODDATA><MODDATA>{}</MODDATA>" + okParams + close },
                { "two FXDATA", open + "<FXDATA>{}</FXDATA><FXDATA>{}</FXDATA>" + okParams + close },
                { "two SOUND", open + "<SOUND>{}</SOUND><SOUND>{}</SOUND>" + okParams + close },
                { "PARAMS with a misspelt element only", open + "<PARAMS><PARM id=\"macro.sound.1\" value=\"10\"/></PARAMS>" + close },
                { "PARAMS with a misspelt element among good ones", open + "<PARAMS><PARAM id=\"macro.sound.1\" value=\"10\"/><PARM id=\"macro.sound.2\" value=\"10\"/></PARAMS>" + close },
                { "PARAMS with text in it", open + "<PARAMS>macro.sound.1 = 10</PARAMS>" + close },
                { "ROUTES with a misspelt element", open + "<ROUTES><ROUT source=\"lfo1\" destination=\"layer.a.filter.cutoff\" amount=\"0.5\"/></ROUTES>" + okParams + close },
                { "MODDATA of the wrong type", open + "<MODDATA>[1,2]</MODDATA>" + okParams + close },
                { "MODDATA that is not JSON", open + "<MODDATA>{{</MODDATA>" + okParams + close },
                { "FXDATA of the wrong type", open + "<FXDATA>\"x\"</FXDATA>" + okParams + close },
                { "FXDATA step out of range", open + "<FXDATA>{\"slots\":[{\"slot\":\"master.1\",\"steps\":[2.0]}]}</FXDATA>" + okParams + close },
                { "value: letters", withValue ("abc") },
                { "value: a number and letters", withValue ("12abc34") },
                { "value: only a sign", withValue ("-") },
                { "value: only a point", withValue (".") },
                { "value: two points", withValue ("1.2.3") },
                { "value: unfinished exponent", withValue ("1e") },
                { "value: only an exponent", withValue ("e5") },
                { "value: decimal comma", withValue ("1,5") },
                { "value: hexadecimal", withValue ("0x10") },
                { "value: two numbers", withValue ("1 2") },
                { "value: nan", withValue ("nan") },
                { "value: inf", withValue ("inf") },
                { "value: -Infinity", withValue ("-Infinity") },
                { "value: beyond a double", withValue ("1e999") },
                { "value: empty", withValue ("") },
                { "PARAM without value", open + "<PARAMS><PARAM id=\"macro.sound.1\"/></PARAMS>" + close },
                { "PARAM without id", open + "<PARAMS><PARAM value=\"1\"/></PARAMS>" + close },
                { "duplicate id", open + "<PARAMS><PARAM id=\"macro.fx.2\" value=\"1\"/><PARAM id=\"macro.fx.2\" value=\"2\"/></PARAMS>" + close },
                { "version 0", "<SONOVEIL_STATE stateVersion=\"0\">" + okParams + close },
                { "a newer version", "<SONOVEIL_STATE stateVersion=\"2\">" + okParams + close },
                { "a version with more digits than an int", "<SONOVEIL_STATE stateVersion=\"99999999999999999999\">" + okParams + close },
                { "a version of 2^32 + 1 (must not wrap to 1)", "<SONOVEIL_STATE stateVersion=\"4294967297\">" + okParams + close },
                { "a negative version", "<SONOVEIL_STATE stateVersion=\"-1\">" + okParams + close },
                { "version 1.0", "<SONOVEIL_STATE stateVersion=\"1.0\">" + okParams + close },
                { "no version", "<SONOVEIL_STATE>" + okParams + close },
                { "another product's root", "<OTHER_STATE stateVersion=\"1\">" + okParams + "</OTHER_STATE>" },
            };
            SonoveilAudioProcessor p;
            makeDistinctSound (p);
            const auto before = Fingerprint::of (p);
            expect (before.routes.size() > 0 && before.macroName == "Glow");
            for (const auto& [what, xml] : rejected)
            {
                const auto blob = blobFromXml (xml);
                p.setStateInformation (blob.getData(), (int) blob.getSize());
                expect (p.lastStateWasRejected(), what + ": accepted");
                expect (p.getLastStateMessage().isNotEmpty(), what + ": no message");
                expect (Fingerprint::of (p) == before, what + ": the current sound changed");
            }
            p.setStateInformation (nullptr, 0);
            expect (p.lastStateWasRejected() && Fingerprint::of (p) == before, "no data");
            const char garbage[] = "not a state at all";
            p.setStateInformation (garbage, (int) sizeof (garbage));
            expect (p.lastStateWasRejected() && Fingerprint::of (p) == before, "garbage");

            // the same sound still saves and loads
            juce::MemoryBlock blob;
            p.getStateInformation (blob);
            SonoveilAudioProcessor q;
            q.setStateInformation (blob.getData(), (int) blob.getSize());
            expect (! q.lastStateWasRejected(), q.getLastStateMessage());
            expectEquals (q.getCurrentPresetName(), before.name);
            expectEquals (q.getCurrentSound().macroNames[0], juce::String ("Glow"));
            expectEquals ((int) q.getModRoutes().size(), (int) before.routes.size());
            expect (std::memcmp (&q.getModData(), &before.shapes, sizeof (before.shapes)) == 0, "shapes");
            expect (std::memcmp (&q.getFxData(), &before.patterns, sizeof (before.patterns)) == 0, "patterns");
        }

        beginTest ("accepted with a note: an empty PARAMS (all defaults), a route with a broken number, unreadable sound metadata");
        {
            SonoveilAudioProcessor p;
            makeDistinctSound (p);
            auto blob = blobFromXml ("<SONOVEIL_STATE stateVersion=\"1\"><PARAMS/></SONOVEIL_STATE>");
            p.setStateInformation (blob.getData(), (int) blob.getSize());
            expect (! p.lastStateWasRejected());
            expectEquals (p.getCurrentPresetName(), juce::String ("Init"));

            blob = blobFromXml ("<SONOVEIL_STATE stateVersion=\"1\"><ROUTES>"
                                "<ROUTE source=\"lfo1\" destination=\"layer.a.filter.cutoff\" amount=\"lots\"/>"
                                "<ROUTE source=\"lfo2\" destination=\"layer.a.filter.cutoff\" amount=\"0.25\" smoothing=\"soon\"/>"
                                "</ROUTES><PARAMS/></SONOVEIL_STATE>");
            p.setStateInformation (blob.getData(), (int) blob.getSize());
            expect (! p.lastStateWasRejected());
            expectEquals ((int) p.getModRoutes().size(), 2);
            if (p.getModRoutes().size() == 2)
            {
                expect (! p.getModRoutes()[0].enabled, "an amount that is not a number: the route is kept, switched off (not applied as 0)");
                expectEquals (p.getModRoutes()[0].amount, 0.0f);
                expect (p.getModRoutes()[1].enabled);
                expectEquals (p.getModRoutes()[1].amount, 0.25f);
                expectEquals (p.getModRoutes()[1].smoothing, 0.0f);
            }
            expect (p.getLastStateMessage().contains ("switched off"), p.getLastStateMessage());

            blob = blobFromXml ("<SONOVEIL_STATE stateVersion=\"1\" presetName=\"Kept Name\"><SOUND>this is not JSON</SOUND>"
                                "<PARAMS><PARAM id=\"macro.sound.1\" value=\"12\"/></PARAMS></SONOVEIL_STATE>");
            p.setStateInformation (blob.getData(), (int) blob.getSize());
            expect (! p.lastStateWasRejected(), "the sound itself is fine");
            expectEquals (p.getCurrentPresetName(), juce::String ("Kept Name"));
            expectEquals (p.apvts.getRawParameterValue ("macro.sound.1")->load(), 12.0f);
            expect (p.getCurrentSound().tags.empty() && p.getCurrentSound().macroNames[0].isEmpty(), "nothing from the unreadable metadata");
            expect (p.getLastStateMessage().contains ("tags and names"), p.getLastStateMessage());
        }

        beginTest ("the names and tags of a sound that was never saved as a preset (no uuid) survive the state");
        {
            SonoveilAudioProcessor a;
            auto blob = blobFromXml ("<SONOVEIL_STATE stateVersion=\"1\"><PARAMS><PARAM id=\"macro.sound.1\" value=\"12\"/></PARAMS></SONOVEIL_STATE>");
            a.setStateInformation (blob.getData(), (int) blob.getSize());
            expectEquals (a.getCurrentPresetName(), juce::String ("Untitled"));
            expect (a.getCurrentSound().uuid.isEmpty());
            auto meta = a.getCurrentSound();
            meta.macroNames[2] = "Shine";
            meta.xyNames[1] = "Depth";
            meta.tags = { { "Warm", 70 } };
            meta.category = "pad";
            a.setCurrentSoundMetadata (meta);
            a.getStateInformation (blob);
            SonoveilAudioProcessor b;
            b.setStateInformation (blob.getData(), (int) blob.getSize());
            expect (! b.lastStateWasRejected());
            expectEquals (b.getLastStateMessage(), juce::String());
            expectEquals (b.getCurrentPresetName(), juce::String ("Untitled"));
            expectEquals (b.getCurrentSound().macroNames[2], juce::String ("Shine"));
            expectEquals (b.getCurrentSound().xyNames[1], juce::String ("Depth"));
            expectEquals (b.getCurrentSound().tagWeight ("Warm"), 70);
            expectEquals (b.getCurrentSound().category, juce::String ("pad"));
        }

        beginTest ("a state set from a host thread: the sound at once, the model on the message thread; get answers from any thread");
        {
            SonoveilAudioProcessor source;
            makeDistinctSound (source);
            juce::MemoryBlock blob;
            source.getStateInformation (blob);
            const auto wanted = Fingerprint::of (source);

            SonoveilAudioProcessor p;
            p.setPlayConfigDetails (0, 2, 48000.0, 256);
            p.prepareToPlay (48000.0, 256);
            const auto modelBefore = p.getCurrentPresetName();
            juce::MemoryBlock readBack;
            std::thread host ([&] {
                p.setStateInformation (blob.getData(), (int) blob.getSize());
                p.getStateInformation (readBack); // a host that saves again right away gets the state it set
            });
            host.join();
            // before the message thread has run: the parameters are in place (the host may render now) ...
            const auto now = valuesOf (p);
            int different = 0;
            for (size_t i = 0; i < now.size(); ++i)
                if (std::abs (now[i] - wanted.values[i]) > 1.0e-4f * juce::jmax (1.0f, std::abs (wanted.values[i]))) ++different;
            expectEquals (different, 0, "parameters applied on the host's thread");
            expect (readBack == blob, "get on the host thread returns the pending state");
            // ... and the model is still the message thread's
            expectEquals (p.getCurrentPresetName(), modelBefore);
            {
                juce::AudioBuffer<float> buffer (2, 256);
                juce::MidiBuffer midi;
                midi.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
                p.processBlock (buffer, midi); // renders with the graph, shapes and patterns handed over from the host thread
                for (int i = 0; i < 256; ++i) expect (std::isfinite (buffer.getSample (0, i)));
            }
            // the message thread's next look at the state commits the model
            juce::MemoryBlock afterCommit;
            p.getStateInformation (afterCommit);
            expect (! p.lastStateWasRejected(), p.getLastStateMessage());
            expectEquals (p.getCurrentPresetName(), wanted.name);
            expectEquals (p.getCurrentSound().macroNames[0], juce::String ("Glow"));
            expectEquals ((int) p.getModRoutes().size(), (int) wanted.routes.size());
            expect (std::memcmp (&p.getModData(), &wanted.shapes, sizeof (wanted.shapes)) == 0, "shapes");
            expect (std::memcmp (&p.getFxData(), &wanted.patterns, sizeof (wanted.patterns)) == 0, "patterns");
            SonoveilAudioProcessor check;
            check.setStateInformation (afterCommit.getData(), (int) afterCommit.getSize());
            expectEquals (check.getCurrentPresetName(), wanted.name);
            expectEquals ((int) check.getModRoutes().size(), (int) wanted.routes.size());

            // a rejected state from a host thread changes nothing, and the editor gets the message
            const auto before = Fingerprint::of (p);
            const auto bad = blobFromXml ("<SONOVEIL_STATE stateVersion=\"1\"></SONOVEIL_STATE>");
            std::thread host2 ([&] { p.setStateInformation (bad.getData(), (int) bad.getSize()); });
            host2.join();
            juce::MemoryBlock unused;
            p.getStateInformation (unused);
            expect (p.lastStateWasRejected());
            expect (Fingerprint::of (p) == before, "the current sound changed");

            // a state set on the message thread supersedes one still waiting from a host thread
            std::thread host3 ([&] { p.setStateInformation (blob.getData(), (int) blob.getSize()); });
            host3.join();
            const auto init = blobFromXml ("<SONOVEIL_STATE stateVersion=\"1\"><PARAMS/></SONOVEIL_STATE>");
            p.setStateInformation (init.getData(), (int) init.getSize());
            p.getStateInformation (unused);
            expectEquals (p.getCurrentPresetName(), juce::String ("Init"));
            expectEquals ((int) p.getModRoutes().size(), 0);
        }

        beginTest ("a host thread saves and restores while the message thread edits the sound and the audio thread renders");
        {
            SonoveilAudioProcessor p;
            p.setPlayConfigDetails (0, 2, 48000.0, 256);
            p.prepareToPlay (48000.0, 256);
            SonoveilAudioProcessor source;
            makeDistinctSound (source);
            juce::MemoryBlock good;
            source.getStateInformation (good);
            const auto bad = blobFromXml ("<SONOVEIL_STATE stateVersion=\"1\"></SONOVEIL_STATE>");

            std::atomic<bool> stop { false }, unreadable { false };
            std::atomic<int> saves { 0 };
            std::thread audio ([&] {
                juce::AudioBuffer<float> buffer (2, 256);
                juce::MidiBuffer midi;
                while (! stop.load())
                {
                    buffer.clear();
                    p.processBlock (buffer, midi);
                }
            });
            std::thread host ([&] {
                int n = 0;
                while (! stop.load())
                {
                    juce::MemoryBlock blob;
                    p.getStateInformation (blob);
                    // every blob a host thread gets is a complete, loadable state
                    stateio::Meta meta;
                    if (! stateio::read (blob.getData(), (int) blob.getSize(), &meta).ok) unreadable = true;
                    ++saves;
                    if (++n % 7 == 0) p.setStateInformation (good.getData(), (int) good.getSize());
                    if (n % 11 == 0) p.setStateInformation (bad.getData(), (int) bad.getSize());
                }
            });
            juce::Random rng (31);
            const auto& factory = presets::factory();
            for (int round = 0; round < 120; ++round)
            {
                p.loadFactoryPreset (rng.nextInt ((int) factory.size()));
                auto routes = p.getModRoutes();
                mod::Route r;
                r.source = "lfo1";
                r.destination = "layer.a.filter.cutoff";
                r.amount = rng.nextFloat() * 0.5f;
                routes.push_back (r);
                p.setModRoutes (routes);
                auto meta = p.getCurrentSound();
                meta.macroNames[0] = "Name " + juce::String (round);
                meta.tags.push_back ({ "Tag" + juce::String (round), 50 });
                p.setCurrentSoundMetadata (meta);
                juce::MemoryBlock mine;
                p.getStateInformation (mine); // also commits a state the host thread set meanwhile
                std::this_thread::sleep_for (std::chrono::milliseconds (1));
            }
            stop = true;
            host.join();
            audio.join();
            expect (! unreadable.load(), "a state read from the host thread did not load");
            expect (saves.load() > 0);
        }
    }
};

StateSafetyTests stateSafetyTests;
} // namespace
