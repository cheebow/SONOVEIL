// Modulation screens and the knobs' modulation (series modulation M3, D-090, PS-002)
//   - the meters the knobs read (effective value, the note shown) come from the audio thread and change no sound
//   - why a route cannot be made (Poly -> Global, loops), shown before it is made; an invalid one makes none
//   - one route list: MODULATION's Matrix and MACROS show the same routes; an edit is one undo step
//   - the Matrix in pages (no scrolling): 128 routes, every one reachable; filters and the jumps never lose one
//   - the knob's right-click menu: the routes into it (macros and modulators apart), amount, polarity, on, remove, add
//   - the MSEG shapes use the existing MSEG data
//   - the editor open or closed: the same sound
//   - a measurement (not a requirement): Global modulation and the host's block size
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "Core/ModRouting.h"
#include "Core/ParameterRegistry.h"
#include "UI/ModAssign.h"
#include "UI/ModPage.h"
#include "UI/ModRoutes.h"

#include "TestOs.h"
#include <chrono>
#include <cstring>
#include <juce_core/juce_core.h>

namespace
{
namespace mod = sonoveil::mod;

void pump (double seconds = 0.05) { testos::runMessageLoop (seconds); }

// Runs the message loop in short steps until done() holds, for at most about limitMs on a monotonic clock, and returns at once when
// it holds. For what a component tells asynchronously (a TextEditor posts its change to the message queue): a fixed wait can end
// before a busy queue reaches the change.
template <typename Done>
bool pumpUntil (Done&& done, double limitMs = 2000.0)
{
    const auto start = std::chrono::steady_clock::now();
    while (! done())
    {
        if (std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - start).count() >= limitMs) return false;
        testos::runMessageLoop (0.01, true); // returns after one source is handled, or after 10 ms
    }
    return true;
}

template <typename T>
void collect (juce::Component& c, std::vector<T*>& out)
{
    if (auto* t = dynamic_cast<T*> (&c)) out.push_back (t);
    for (auto* child : c.getChildren()) collect (*child, out);
}

mod::Route route (const char* source, const std::string& destination, float amount = 0.25f)
{
    mod::Route r;
    r.source = source;
    r.destination = destination;
    r.amount = amount;
    r.bipolar = mod::defaultRouteBipolar (mod::sourceFromId (source));
    return r;
}

// 128 routes that compile: the 8 LFOs (Global) x 16 modulatable parameters
std::vector<mod::Route> fullMatrix (const SonoveilAudioProcessor& p)
{
    std::vector<std::string> dests;
    for (const auto& d : sonoveil::params::all())
        if (d.modulatable && dests.size() < 16 && p.routeProblemFor ("lfo1", juce::String (std::string (d.id))).isEmpty()) dests.emplace_back (d.id);
    std::vector<mod::Route> routes;
    for (int l = 0; l < 8; ++l)
        for (const auto& d : dests) routes.push_back (route (mod::sourceId (mod::lfo1 + l).data(), d, 0.01f * (float) (routes.size() % 50)));
    return routes;
}

juce::AudioBuffer<float> render (SonoveilAudioProcessor& p, int blocks, int blockSize, int note = 60)
{
    juce::AudioBuffer<float> out (2, blocks * blockSize), buffer (2, blockSize);
    juce::MidiBuffer midi;
    for (int b = 0; b < blocks; ++b)
    {
        midi.clear();
        if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, note, 0.8f), 0);
        buffer.clear();
        p.processBlock (buffer, midi);
        for (int ch = 0; ch < 2; ++ch) out.copyFrom (ch, b * blockSize, buffer, ch, 0, blockSize);
    }
    return out;
}

bool same (const std::vector<mod::Route>& a, const std::vector<mod::Route>& b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i)
    {
        const auto &x = a[i], &y = b[i];
        if (x.source != y.source || x.destination != y.destination || x.via != y.via || ! juce::exactlyEqual (x.amount, y.amount) || x.bipolar != y.bipolar
            || x.enabled != y.enabled || x.curve != y.curve || ! juce::exactlyEqual (x.smoothing, y.smoothing))
            return false;
    }
    return true;
}

bool identical (const juce::AudioBuffer<float>& a, const juce::AudioBuffer<float>& b)
{
    if (a.getNumSamples() != b.getNumSamples()) return false;
    for (int ch = 0; ch < a.getNumChannels(); ++ch)
        if (std::memcmp (a.getReadPointer (ch), b.getReadPointer (ch), sizeof (float) * (size_t) a.getNumSamples()) != 0) return false;
    return true;
}

void prepare (SonoveilAudioProcessor& p, int block = 256)
{
    p.setPlayConfigDetails (0, 2, 48000.0, block);
    p.prepareToPlay (48000.0, block);
}

bool menuHas (const juce::PopupMenu& menu, const juce::String& text, bool enabledOnly = false)
{
    for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
        if (it.getItem().text.contains (text) && (! enabledOnly || it.getItem().isEnabled)) return true;
    return false;
}

int menuItemId (const juce::PopupMenu& menu, const juce::String& text)
{
    for (juce::PopupMenu::MenuItemIterator it (menu, true); it.next();)
        if (it.getItem().text.contains (text) && it.getItem().itemID != 0) return it.getItem().itemID;
    return 0;
}

bool someViewportScrolls (juce::Component& root)
{
    std::vector<juce::Viewport*> views;
    collect (root, views);
    for (auto* v : views)
        if (v->isShowing() && (v->getVerticalScrollBar().isVisible() || v->getHorizontalScrollBar().isVisible())) return true;
    return false;
}
} // namespace

class ModUiTests final : public juce::UnitTest
{
public:
    ModUiTests() : juce::UnitTest ("Modulation UI (M3)", "ui") {}

    void runTest() override
    {
        beginTest ("meters: the effective value follows a route into a macro; the note shown is the newest; nothing changes the sound");
        {
            SonoveilAudioProcessor p, plain;
            prepare (p);
            prepare (plain);
            for (auto* q : { &p, &plain })
            {
                q->loadFactoryPreset (1);
                q->syncFx();
            }
            const auto a = render (p, 64, 256), b = render (plain, 64, 256);
            expect (identical (a, b), "two processors, same sound");
            expect (p.getMeterBlocks() > 0, "the audio thread counts its blocks");
            // a route into Sound Macro 2 from the mod wheel: base + amount x wheel
            SonoveilAudioProcessor q;
            prepare (q);
            expectEquals (q.editModRoutes ({ route ("modWheel", "macro.sound.2", 0.5f) }), juce::String());
            q.apvts.getParameter ("macro.sound.2")->setValueNotifyingHost (0.2f);
            juce::AudioBuffer<float> buffer (2, 256);
            juce::MidiBuffer midi;
            midi.addEvent (juce::MidiMessage::controllerEvent (1, 1, 127), 0);
            for (int i = 0; i < 8; ++i) { q.processBlock (buffer, midi); midi.clear(); }
            const auto index = (int) *sonoveil::params::indexOf ("macro.sound.2");
            logMessage ("macro.sound.2: base 0.2, wheel 127, amount 0.5 -> effective " + juce::String (q.getEffectiveNormalised (index), 4));
            expect (std::abs (q.getEffectiveNormalised (index) - 0.7f) < 0.02f, "the effective value is base + amount");
            // per note: the note shown is the newest one
            SonoveilAudioProcessor v;
            prepare (v);
            expectEquals (v.editModRoutes ({ route ("velocity", "layer.a.filter.cutoff", 0.5f) }), juce::String());
            midi.clear();
            midi.addEvent (juce::MidiMessage::noteOn (1, 48, 0.5f), 0);
            midi.addEvent (juce::MidiMessage::noteOn (1, 67, 1.0f), 10);
            v.processBlock (buffer, midi);
            expectEquals (v.getMeterVoiceNote(), 67, "the newest note");
            midi.clear();
            midi.addEvent (juce::MidiMessage::allNotesOff (1), 0);
            for (int i = 0; i < 400; ++i) { v.processBlock (buffer, midi); midi.clear(); }
            expectEquals (v.getMeterVoiceNote(), -1, "no note shown when none plays");
        }

        beginTest ("why a route cannot be made: Poly -> Global, a loop, a full matrix; an invalid drop makes no route");
        {
            SonoveilAudioProcessor p;
            expectEquals (p.routeProblemFor ("lfo1", "layer.a.filter.cutoff"), juce::String());
            const auto poly = p.routeProblemFor ("velocity", "space.width");
            expect (poly.contains ("per note"), poly);
            expect (p.routeProblemFor ("nothing", "space.width").isNotEmpty());
            // a loop: LFO 1 moves LFO 2's rate, LFO 2 then moving LFO 1's rate would close it
            expectEquals (p.editModRoutes ({ route ("lfo1", "mod.lfo2.rate") }), juce::String());
            const auto loop = p.routeProblemFor ("lfo2", "mod.lfo1.rate");
            expect (loop.contains ("loop"), loop);
            const auto before = p.getModRoutes();
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            auto& host = static_cast<ui::ModulationHost&> (ed);
            expect (host.assignModulation ("lfo2", "mod.lfo1.rate").isNotEmpty());
            expect (host.assignModulation ("velocity", "space.width").isNotEmpty());
            expect (same (p.getModRoutes(), before), "no route made");
            expect (ed.getStatusLine().getText().startsWith ("! Not assigned") || ed.getStatusLine().getText().contains ("Not assigned"));
            // full: 128 routes; one more is refused with the reason
            expectEquals (p.editModRoutes (fullMatrix (p)), juce::String());
            expectEquals ((int) p.getModRoutes().size(), mod::maxRoutes);
            expect (p.routeProblemFor ("lfo3", "layer.b.level").contains ("128"));
            // why an existing route does nothing: switched off
            auto routes = p.getModRoutes();
            routes[5].enabled = false;
            expectEquals (p.editModRoutes (routes), juce::String());
            expect (p.routeProblem (5).startsWith ("off"), p.routeProblem (5));
        }

        beginTest ("an edit of the routes is one undo step; an invalid edit changes nothing");
        {
            SonoveilAudioProcessor p;
            const auto start = p.getModRoutes();
            expectEquals (p.editModRoutes ({ route ("lfo1", "layer.a.level"), route ("lfo2", "layer.b.level") }), juce::String());
            auto routes = p.getModRoutes();
            routes[0].amount = -0.5f;
            routes[1].bipolar = ! routes[1].bipolar;
            expectEquals (p.editModRoutes (routes), juce::String());
            const auto edited = p.getModRoutes();
            routes.push_back (route ("velocity", "space.width"));
            expect (p.editModRoutes (routes).isNotEmpty(), "Poly -> Global refused");
            expect (same (p.getModRoutes(), edited), "the refused edit left the routes");
            p.undo();
            expectEquals ((int) p.getModRoutes().size(), 2);
            expect (juce::exactlyEqual (p.getModRoutes()[0].amount, 0.25f), "one undo: the amount and the polarity back together");
            p.undo();
            expect (same (p.getModRoutes(), start));
            p.redo();
            p.redo();
            expect (same (p.getModRoutes(), edited), "redo");
        }

        beginTest ("Matrix: 128 routes in pages, no scrolling; every route on a page; filters, Show all and the jumps lose none");
        {
            SonoveilAudioProcessor p;
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            expectEquals (p.editModRoutes (fullMatrix (p)), juce::String());
            for (int size = 0; size < 2; ++size)
            {
                if (size == 1) ed.setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
                ed.showPage (true);
                auto& adv = ed.getAdvancedPage();
                adv.tabs.setCurrentTabIndex (1);
                auto& page = *adv.modulation;
                page.showView (ui::ModPage::viewMatrix);
                auto& t = page.matrixTable();
                t.clearFilters();
                pump();
                expect (t.isVisible() && page.isVisible() && ! t.getBounds().isEmpty(), "the Matrix is up");
                expect (t.rowsPerPage() >= 8, "at least 8 rows: " + juce::String (t.rowsPerPage()));
                expectEquals (t.numShown(), 128);
                expectEquals (t.numPages(), (128 + t.rowsPerPage() - 1) / t.rowsPerPage());
                std::vector<int> seen;
                for (int pg = 0; pg < t.numPages(); ++pg)
                {
                    t.showPage (pg);
                    for (int i : t.routesOnPage()) seen.push_back (i);
                }
                std::sort (seen.begin(), seen.end());
                expectEquals ((int) seen.size(), 128, "every route once");
                expect (std::adjacent_find (seen.begin(), seen.end()) == seen.end());
                expect (! someViewportScrolls (ed), "no scroll bar on the Matrix");
                expect (t.countText().contains ("128 / 128"), t.countText());
                // a filter: LFO 3 only (16 routes)
                t.setSourceFilter (mod::lfo1 + 2);
                expectEquals (t.numShown(), 16);
                expect (t.countText().startsWith ("16 of 128"), t.countText());
                // a jump to a route the filter hides clears the filter and shows its page
                t.highlight (100);
                expectEquals (t.numShown(), 128);
                const auto onPage = t.routesOnPage();
                expect (std::find (onPage.begin(), onPage.end(), 100) != onPage.end(), "route 100 on the page shown");
                // the search, as typed: the TextEditor tells its change through the message queue, so wait until the list has
                // changed (at most about 2 s), then check it exactly
                auto typeInSearch = [&] (const juce::String& text, int expected)
                {
                    const int before = t.numShown();
                    t.searchBox().setText (text, true);
                    expect (pumpUntil ([&] { return t.numShown() != before; }),
                            "search \"" + text + "\": the list did not change within 2 s (expected " + juce::String (expected) + ", shown "
                                + juce::String (t.numShown()) + ", count \"" + t.countText() + "\")");
                    expectEquals (t.numShown(), expected, "search \"" + text + "\"");
                };
                expectEquals (t.numShown(), 128, "before the search");
                typeInSearch ("LFO 8", 16);
                {
                    std::vector<int> found; // the routes found: those of LFO 8, each once
                    for (int pg = 0; pg < t.numPages(); ++pg)
                    {
                        t.showPage (pg);
                        for (int i : t.routesOnPage()) found.push_back (i);
                    }
                    std::sort (found.begin(), found.end());
                    expectEquals ((int) found.size(), 16, "routes found");
                    expect (std::adjacent_find (found.begin(), found.end()) == found.end());
                    const auto& routes = p.getModRoutes();
                    for (int i : found) expectEquals (mod::sourceFromId (routes[(size_t) i].source), (int) mod::lfo1 + 7, "a route found is of LFO 8");
                }
                typeInSearch ({}, 128); // the search emptied, as typed
                t.clearFilters();
                // the Sources sub-tab: the routes of the selected modulator only
                page.showView (ui::ModPage::viewSources);
                page.select (mod::lfo2);
                pump();
                expectEquals (page.selectedTable().numShown(), 16);
                expect (! someViewportScrolls (ed), "no scroll bar on Sources");
            }
        }

        beginTest ("one route list: MACROS and the Matrix show the same routes; an edit in one shows in the other");
        {
            SonoveilAudioProcessor p;
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            ed.showPage (true);
            auto& adv = ed.getAdvancedPage();
            const int macrosTab = adv.tabs.getTabNames().indexOf ("MACROS");
            expect (macrosTab >= 0 && adv.assign != nullptr);
            expectEquals (p.editModRoutes ({ route ("lfo1", "layer.a.level"), route ("macro.sound.3", "layer.a.filter.cutoff", 0.4f),
                                             route ("macro.sound.3", "space.width", 0.2f), route ("velocity", "layer.a.level") }),
                          juce::String());
            adv.tabs.setCurrentTabIndex (macrosTab);
            adv.assign->selectSource (mod::macroSound1 + 2);
            pump();
            auto& targets = adv.assign->targets();
            expectEquals (targets.numShown(), 2, "the macro's two routes");
            auto shown = targets.routesOnPage();
            expect (shown == std::vector<int> { 1, 2 });
            // edit there (as a row does): the Matrix shows it
            auto routes = p.getModRoutes();
            routes[2].amount = -0.6f;
            targets.apply (routes);
            pump();
            adv.tabs.setCurrentTabIndex (1);
            adv.modulation->showSourceInMatrix (mod::macroSound1 + 2);
            expectEquals (adv.modulation->matrixTable().numShown(), 2);
            expect (juce::exactlyEqual (p.getModRoutes()[2].amount, -0.6f));
            p.undo();
            expect (juce::exactlyEqual (p.getModRoutes()[2].amount, 0.2f), "the table's edit was one undo step");
            // the right-click "Show" of a macro route goes to MACROS, of an LFO route to the Matrix
            ed.showRoute (3);
            expectEquals (adv.tabs.getCurrentTabIndex(), macrosTab);
            expectEquals (adv.assign->getSelectedSource(), (int) mod::velocity);
            ed.showRoute (0);
            expectEquals (adv.tabs.getCurrentTabIndex(), 1);
            expectEquals (adv.modulation->currentView(), (int) ui::ModPage::viewMatrix);
            const auto onPage = adv.modulation->matrixTable().routesOnPage();
            expect (std::find (onPage.begin(), onPage.end(), 0) != onPage.end());
            // MACROS: no scroll bar; the "now" text is only drawn while audio runs (no audio here)
            adv.tabs.setCurrentTabIndex (macrosTab);
            pump();
            expect (! someViewportScrolls (ed), "no scroll bar on MACROS");
        }

        beginTest ("the knob's menu: Reset, Type, macro and modulator routes apart, amount / polarity / on / remove, add (invalid ones off)");
        {
            SonoveilAudioProcessor p;
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            ed.showPage (true);
            // a Global knob on screen (one value for all notes): a per-note source cannot move it. SPACE tab: a
            // TabbedComponent holds only the shown tab's page
            ed.getAdvancedPage().tabs.setCurrentTabIndex (3);
            std::vector<ui::HostKnob*> knobs;
            collect (ed, knobs);
            ui::HostKnob* width = nullptr;
            for (auto* k : knobs)
                if (width == nullptr && k->getParameter() != nullptr && k->isModDestination() && k->getParameter()->getParameterID().startsWith ("space.")
                    && p.routeProblemFor ("velocity", k->getParameter()->getParameterID()).isNotEmpty())
                    width = k;
            expect (width != nullptr, "a Global knob");
            if (width != nullptr)
            {
                const auto id = width->getParameter()->getParameterID().toStdString();
                logMessage ("the knob: " + juce::String (id));
                expectEquals (p.editModRoutes ({ route ("lfo1", id), route ("macro.fx.2", id, 0.3f) }), juce::String());
                auto menu = ed.buildKnobMenu (*width);
                expect (menuHas (menu, "Reset to default") && menuHas (menu, "Type a value"));
                expect (menuHas (menu, "Macros, XY and played sources") && menuHas (menu, "Modulators (LFO"));
                expect (menuHas (menu, "LFO 1") && menuHas (menu, "Show this knob's routes in the Matrix (2)"));
                expect (menuHas (menu, "Velocity") && ! menuHas (menu, "Velocity", true), "a per-note source is listed, off, for a Global knob");
                // amount -50 % on route 0, then Uni, then off, then remove
                using E = SonoveilAudioProcessorEditor;
                ed.applyKnobMenu (*width, (int) E::kmRouteBase + (int) E::raAmount0 + 1);
                expect (juce::exactlyEqual (p.getModRoutes()[0].amount, -0.5f));
                ed.applyKnobMenu (*width, (int) E::kmRouteBase + (int) E::raUni);
                expect (! p.getModRoutes()[0].bipolar);
                ed.applyKnobMenu (*width, (int) E::kmRouteBase + (int) E::raToggle);
                expect (! p.getModRoutes()[0].enabled);
                menu = ed.buildKnobMenu (*width);
                expect (menuHas (menu, "(off)"), "an off route says so");
                ed.applyKnobMenu (*width, (int) E::kmRouteBase + (int) E::raRemove);
                expectEquals ((int) p.getModRoutes().size(), 1);
                // add from the menu: LFO 4 (valid) makes a route; an item for another knob's route does nothing
                ed.applyKnobMenu (*width, (int) E::kmAddBase + mod::lfo1 + 3);
                expectEquals ((int) p.getModRoutes().size(), 2);
                expect (p.getModRoutes()[1].source == "lfo4");
                expectEquals (p.editModRoutes ({ route ("lfo1", id), route ("lfo2", "layer.a.level") }), juce::String());
                ed.applyKnobMenu (*width, (int) E::kmRouteBase + (int) E::kmRouteStride + (int) E::raRemove); // route 1 goes to layer.a.level
                expectEquals ((int) p.getModRoutes().size(), 2, "a stale item does not touch another knob's route");
                // Show in the Matrix: the knob's routes only
                ed.applyKnobMenu (*width, E::kmShowAll);
                expectEquals (ed.getAdvancedPage().modulation->matrixTable().numShown(), 1);
                // the ring: the Global range; a per-note route adds the inner (Poly) range on a per-note knob
                expectEquals (p.editModRoutes ({ route ("velocity", "layer.a.filter.cutoff", 0.5f), route ("lfo1", "layer.a.filter.cutoff", 0.1f) }), juce::String());
                auto& mhost = static_cast<ui::ModulationHost&> (ed);
                const auto ring = mhost.modulationRing ("layer.a.filter.cutoff");
                expect (ring.hasPoly && ring.polyHi > 0.49f, "the per-note range");
                expect (ring.hi >= 0.59f, "the whole range");
                expect (mhost.modulationSummary ("layer.a.filter.cutoff").contains ("The dot shows"));
                expect (! mhost.modulationLive ("layer.a.filter.cutoff").has_value(), "no dot without audio");
            }
        }

        beginTest ("ring handles: the selected source's route at the end of its amount; a drag changes only that route (Shift = fine) and is one undo step");
        {
            SonoveilAudioProcessor p;
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            ed.showPage (true);
            ed.getAdvancedPage().tabs.setCurrentTabIndex (3); // SPACE (only the shown tab's page is there)
            std::vector<ui::HostKnob*> knobs;
            collect (ed, knobs);
            ui::HostKnob* knob = nullptr;
            for (auto* k : knobs)
                if (knob == nullptr && k->getParameter() != nullptr && k->isModDestination() && k->getParameter()->getParameterID().startsWith ("space."))
                    knob = k;
            expect (knob != nullptr, "a SPACE knob");
            if (knob != nullptr)
            {
                const auto id = knob->getParameter()->getParameterID().toStdString();
                auto off = route ("lfo3", id, 0.9f);
                off.enabled = false;
                expectEquals (p.editModRoutes ({ route ("lfo1", id, 0.3f), route ("lfo2", id, -0.2f), off }), juce::String());
                knob->refreshModulation();
                // All (no source selected): several routes show their count, not stacked handles (PS-002 R32)
                expect (knob->handles().empty() && knob->routeCount() == 3 && knob->routeBadgeShown(), "several routes: the count, no handles");
                // a source selected: its routes' handles only (the route that is off never has one)
                ed.modFocus().set ("lfo3");
                expect (knob->handles().empty(), "the route that is off has no handle");
                ed.modFocus().set ("lfo2");
                expect (knob->handles().size() == 1 && knob->handles()[0].route == 1 && juce::exactlyEqual (knob->handles()[0].amount, -0.2f));
                ed.modFocus().set ("lfo1");
                const auto& h = knob->handles();
                expectEquals ((int) h.size(), 1);
                if (h.size() == 1)
                {
                    expect (h[0].route == 0);
                    // found where it is drawn; the mouse there reaches the handle layer, the knob's centre still the slider
                    const auto at = knob->handlePoint (0);
                    expect (knob->handleAt (at) == 0);
                    auto* hit = knob->getComponentAt (at.roundToInt());
                    expect (hit != nullptr && hit != &knob->slider && hit->getParentComponent() == knob, "the handle layer takes the press");
                    expect (knob->getComponentAt (knob->slider.getBounds().getCentre()) == &knob->slider);
                    if (hit != nullptr)
                    {
                        const auto event = [&] (juce::Point<float> pos, juce::ModifierKeys mods) {
                            const auto now = juce::Time::getCurrentTime();
                            return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), hit->getLocalPoint (knob, pos), mods,
                                                     juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation,
                                                     juce::MouseInputSource::defaultRotation, juce::MouseInputSource::defaultTiltX,
                                                     juce::MouseInputSource::defaultTiltY, hit, hit, now, hit->getLocalPoint (knob, at), now, 1, true);
                        };
                        const auto value = knob->slider.getValue();
                        const auto left = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
                        hit->mouseDown (event (at, left));
                        expect (knob->activeHandle() == 0);
                        hit->mouseDrag (event (at.translated (0.0f, -40.0f), left)); // 40 px up: +20 %
                        expectWithinAbsoluteError (p.getModRoutes()[0].amount, 0.5f, 1.0e-4f);
                        hit->mouseDrag (event (at.translated (0.0f, -50.0f), juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier)));
                        expectWithinAbsoluteError (p.getModRoutes()[0].amount, 0.51f, 1.0e-4f); // Shift: 10 px = +1 %
                        expectWithinAbsoluteError (knob->handles()[0].amount, 0.51f, 1.0e-4f, "the ring follows during the drag");
                        hit->mouseUp (event (at.translated (0.0f, -50.0f), left));
                        expect (juce::exactlyEqual (p.getModRoutes()[1].amount, -0.2f), "the other route is untouched");
                        expect (juce::exactlyEqual (knob->slider.getValue(), value), "and so is the knob's value");
                        auto& mhost = static_cast<ui::ModulationHost&> (ed);
                        expect (mhost.handleText (juce::String (id), 0).contains ("+51 %"));
                        // the whole drag is one undo step
                        p.undo();
                        expect (juce::exactlyEqual (p.getModRoutes()[0].amount, 0.3f), "one undo takes the whole drag back");
                        p.redo();
                        expectWithinAbsoluteError (p.getModRoutes()[0].amount, 0.51f, 1.0e-4f);
                        // -100 % .. +100 %
                        ed.modFocus().set ("lfo2");
                        knob->refreshModulation();
                        knob->beginHandleDrag (1);
                        knob->handleDragged (1000.0f, false);
                        knob->endHandleDrag();
                        expect (juce::exactlyEqual (p.getModRoutes()[1].amount, -1.0f));
                        // a press and release without moving: no undo step
                        knob->refreshModulation();
                        const bool couldUndo = p.canUndo();
                        p.undo(); // (the -100 % drag)
                        const auto routesBefore = p.getModRoutes();
                        ed.modFocus().set ("lfo1");
                        knob->refreshModulation();
                        knob->beginHandleDrag (0);
                        knob->endHandleDrag();
                        expect (couldUndo && same (p.getModRoutes(), routesBefore));
                        p.redo();
                        expect (juce::exactlyEqual (p.getModRoutes()[1].amount, -1.0f), "no step was added by the click (redo still there)");
                    }
                }
            }
        }

        beginTest ("source focus (PS-002 R32): a clicked chip shows and edits only its routes; the same chip, ALL and Esc release it; never saved");
        {
            SonoveilAudioProcessor p;
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            ed.showPage (true);
            ed.getAdvancedPage().tabs.setCurrentTabIndex (3); // SPACE
            std::vector<ui::HostKnob*> knobs;
            collect (ed, knobs);
            std::vector<ui::HostKnob*> space;
            for (auto* k : knobs)
                if (k->getParameter() != nullptr && k->isModDestination() && k->getParameter()->getParameterID().startsWith ("space.")
                    && p.routeProblemFor ("lfo1", k->getParameter()->getParameterID()).isEmpty())
                    space.push_back (k);
            expect (space.size() >= 2, "two SPACE knobs");
            if (space.size() >= 2)
            {
                auto* a = space[0];
                auto* b = space[1];
                const auto idA = a->getParameter()->getParameterID().toStdString(), idB = b->getParameter()->getParameterID().toStdString();
                expectEquals (p.editModRoutes ({ route ("lfo1", idA, 0.3f), route ("lfo2", idA, -0.2f), route ("lfo2", idB, 0.4f) }), juce::String());
                ui::refreshModulationRings (ed);
                juce::MemoryBlock stateBefore;
                p.getStateInformation (stateBefore);
                const bool dirtyBefore = p.isPresetDirty();
                const bool undoBefore = p.canUndo();
                auto& bar = ed.getAdvancedPage().sourceBar;

                // All: every range; a knob with one route has its handle, a knob with several their count
                expect (! ed.modFocus().active() && bar.allButton().getToggleState());
                expect (b->handles().size() == 1 && ! b->routeBadgeShown() && ! b->isFocusDimmed() && ! b->isFocused());
                expect (a->isModulated() && a->handles().empty() && a->routeBadgeShown() && a->routeCount() == 2);

                // LFO 1 selected: knob A strong (its range and handle), knob B dim (no handle)
                bar.clickSource (mod::lfo1);
                expect (ed.modFocus().isSource ("lfo1"));
                expect (! bar.allButton().getToggleState(), "ALL goes out at once");
                expect (a->isFocused() && ! a->isFocusDimmed() && a->handles().size() == 1 && a->handles()[0].route == 0);
                expectWithinAbsoluteError ((float) a->slider.getProperties()["modFocusHi"], 0.3f, 1.0e-6f);
                expectWithinAbsoluteError ((float) a->slider.getProperties()["modFocusLo"], -0.3f, 1.0e-6f);
                expectWithinAbsoluteError ((float) a->slider.getProperties()["modLo"], -0.5f, 1.0e-6f, "the whole range is still drawn (dim)");
                expect (b->isFocusDimmed() && ! b->isFocused() && b->handles().empty());
                expect (a->routeBadgeShown(), "the count stays: the knob's routes show whatever is selected");

                // the handle changes the selected source's route only
                a->beginHandleDrag (0);
                a->handleDragged (-20.0f, false);
                a->endHandleDrag();
                expectWithinAbsoluteError (p.getModRoutes()[0].amount, 0.4f, 1.0e-4f);
                expect (juce::exactlyEqual (p.getModRoutes()[1].amount, -0.2f) && juce::exactlyEqual (p.getModRoutes()[2].amount, 0.4f));
                p.undo();
                expect (juce::exactlyEqual (p.getModRoutes()[0].amount, 0.3f));

                // another source, the same chip again, ALL, Esc
                bar.clickSource (mod::lfo2);
                expect (ed.modFocus().isSource ("lfo2") && b->isFocused() && a->handles().size() == 1 && a->handles()[0].route == 1);
                bar.clickSource (mod::lfo2);
                expect (! ed.modFocus().active() && ! b->isFocused() && a->handles().empty());
                bar.clickSource (mod::lfo1);
                bar.clickAll();
                expect (! ed.modFocus().active());
                expect (! ed.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)), "Esc is the host's while nothing is selected");
                bar.clickSource (mod::lfo1);
                expect (! ed.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)), "every other key stays the host's");
                expect (ed.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && ! ed.modFocus().active());

                // a real click on the chip selects; a double-click opens the source (as before) and leaves it selected
                bar.showKind (ui::modui::kindLfo);
                if (auto* chip = bar.chipFor (mod::lfo2))
                {
                    // on the name, left of where a click is the number's: with an even width the centre is that area's first pixel
                    const auto at = chip->getLocalBounds().toFloat().getRelativePoint (0.25f, 0.5f);
                    expect (! bar.badgeArea (mod::lfo2).contains (at.toInt()));
                    const auto event = [chip, at] (juce::ModifierKeys mods, int clicks) {
                        const auto now = juce::Time::getCurrentTime();
                        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, mods, juce::MouseInputSource::defaultPressure,
                                                 juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation,
                                                 juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY, chip, chip, now, at, now, clicks, false);
                    };
                    const juce::ModifierKeys left (juce::ModifierKeys::leftButtonModifier);
                    chip->mouseDown (event (left, 1));
                    chip->mouseUp (event (left, 1));
                    expect (ed.modFocus().isSource ("lfo2"));
                    chip->mouseDown (event (left, 2));
                    chip->mouseDoubleClick (event (left, 2));
                    chip->mouseUp (event (left, 2));
                    expect (ed.modFocus().isSource ("lfo2"), "still selected after the double-click");
                    expectEquals (ed.getAdvancedPage().tabs.getCurrentTabIndex(), 1, "the double-click still opens the modulator");
                }
                else
                    expect (false, "the LFO 2 chip");

                // a state of the screen only: the saved state, the dirty flag and the undo history are as they were
                juce::MemoryBlock stateAfter;
                p.getStateInformation (stateAfter);
                expect (stateBefore == stateAfter && p.isPresetDirty() == dirtyBefore && p.canUndo() == undoBefore, "the focus is no part of the state");
                juce::Image image (juce::Image::ARGB, ed.getWidth(), ed.getHeight(), true);
                {
                    juce::Graphics g (image);
                    ed.paintEntireComponent (g, true);
                }
                // Simple releases it; another editor of the instance starts at All
                ed.showPage (false);
                expect (! ed.modFocus().active());
                std::unique_ptr<juce::AudioProcessorEditor> e2 (p.createEditor());
                expect (! dynamic_cast<SonoveilAudioProcessorEditor*> (e2.get())->modFocus().active());
            }
        }

        beginTest ("the knob's routes (PS-002 R33): the count opens every route; a row edits its own route, also with the same pair twice; undo");
        {
            SonoveilAudioProcessor p;
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            ed.showPage (true);
            ed.getAdvancedPage().tabs.setCurrentTabIndex (3); // SPACE
            std::vector<ui::HostKnob*> knobs;
            collect (ed, knobs);
            std::vector<ui::HostKnob*> space;
            for (auto* k : knobs)
                if (k->getParameter() != nullptr && k->isModDestination() && k->getParameter()->getParameterID().startsWith ("space.")
                    && p.routeProblemFor ("lfo1", k->getParameter()->getParameterID()).isEmpty())
                    space.push_back (k);
            expect (space.size() >= 2);
            if (space.size() >= 2)
            {
                auto* knob = space[0];
                const auto idA = knob->getParameter()->getParameterID().toStdString(), idB = space[1]->getParameter()->getParameterID().toStdString();
                auto second = route ("lfo1", idA, 0.1f); // the same source and destination a second time, off
                second.enabled = false;
                expectEquals (p.editModRoutes ({ route ("lfo1", idA, 0.3f), route ("lfo2", idB, 0.4f), second, route ("lfo3", idA, -0.5f) }), juce::String());
                ui::refreshModulationRings (ed);
                expect (knob->routeBadgeShown() && knob->routeCount() == 3);

                // the badge belongs to the handle layer; a press and release on it opens the knob's routes and changes nothing
                const auto badge = knob->routeBadgeCentre();
                auto* hit = knob->getComponentAt (badge.roundToInt());
                expect (hit != nullptr && hit != &knob->slider && hit->getParentComponent() == knob, "the badge takes the press");
                if (hit != nullptr)
                {
                    const auto event = [&] (juce::ModifierKeys mods) {
                        const auto now = juce::Time::getCurrentTime();
                        const auto pos = hit->getLocalPoint (knob, badge);
                        return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), pos, mods, juce::MouseInputSource::defaultPressure,
                                                 juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation,
                                                 juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY, hit, hit, now, pos, now, 1, false);
                    };
                    const auto before = p.getModRoutes();
                    const bool undoBefore = p.canUndo();
                    hit->mouseDown (event (juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier)));
                    hit->mouseUp (event (juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier)));
                    expect (same (p.getModRoutes(), before) && p.canUndo() == undoBefore, "opening changes nothing");
                }
                auto* popup = ed.routePopup().get();
                expect (popup != nullptr, "the knob's routes are open");
                if (popup != nullptr)
                {
                    // every route of the knob, off ones too, whatever source is selected
                    ed.modFocus().set ("lfo3");
                    popup->refresh();
                    expectEquals (popup->numRows(), 3);
                    expect (popup->routeOfRow (0) == 0 && popup->routeOfRow (1) == 2 && popup->routeOfRow (2) == 3);
                    expect (ed.getLocalBounds().contains (popup->cardBounds()) && popup->cardBounds().getWidth() > 0, "inside the editor: nothing scrolls");
                    expect (popup->onButton (1)->getButtonText() == "Off" && popup->polarityButton (0)->getButtonText() == "Bi");
                    ed.modFocus().clear();

                    // row 2 (the second LFO 1 > the knob): its amount only, one undo step
                    popup->amountSlider (1)->setValue (-35.0, juce::sendNotificationSync);
                    expectWithinAbsoluteError (p.getModRoutes()[2].amount, -0.35f, 1.0e-6f);
                    expect (juce::exactlyEqual (p.getModRoutes()[0].amount, 0.3f), "the first route of the same pair is untouched");
                    expect (juce::exactlyEqual (p.getModRoutes()[1].amount, 0.4f), "a route to another knob is untouched");
                    p.undo();
                    expect (juce::exactlyEqual (p.getModRoutes()[2].amount, 0.1f), "one undo takes the amount back");
                    p.redo();
                    expectWithinAbsoluteError (p.getModRoutes()[2].amount, -0.35f, 1.0e-6f);

                    // on / off and polarity: one undo step each
                    popup->onButton (1)->onClick();
                    expect (p.getModRoutes()[2].enabled && ! p.getModRoutes()[3].bipolar == ! route ("lfo3", idA).bipolar);
                    const bool wasBipolar = p.getModRoutes()[3].bipolar;
                    popup->polarityButton (2)->onClick();
                    expect (p.getModRoutes()[3].bipolar != wasBipolar && p.getModRoutes()[0].bipolar == route ("lfo1", idA).bipolar);
                    p.undo();
                    expect (p.getModRoutes()[3].bipolar == wasBipolar && p.getModRoutes()[2].enabled, "undo: the polarity only");
                    p.redo();

                    // remove the first: the later routes move up; the next edit goes to the new positions
                    popup->removeButton (0)->onClick();
                    popup->refresh();
                    expectEquals ((int) p.getModRoutes().size(), 3);
                    expect (p.getModRoutes()[0].destination == idB && p.getModRoutes()[1].source == "lfo1" && p.getModRoutes()[2].source == "lfo3");
                    expectEquals (popup->numRows(), 2);
                    expect (popup->routeOfRow (0) == 1 && popup->routeOfRow (1) == 2);
                    popup->amountSlider (1)->setValue (20.0, juce::sendNotificationSync);
                    expectWithinAbsoluteError (p.getModRoutes()[2].amount, 0.2f, 1.0e-6f);
                    expect (juce::exactlyEqual (p.getModRoutes()[0].amount, 0.4f) && juce::exactlyEqual (p.getModRoutes()[1].amount, -0.35f));
                    p.undo();
                    p.undo();
                    expectEquals ((int) p.getModRoutes().size(), 4, "undo: the removed route is back");
                    p.redo();
                    p.redo();
                    popup->refresh();

                    // Matrix: closes and shows the route in MODULATION
                    popup->matrixButton (1)->onClick();
                    expect (! ed.routePopup().isOpen());
                    expectEquals (ed.getAdvancedPage().tabs.getCurrentTabIndex(), 1);
                }
                // Esc closes it; so does the browser
                ed.getAdvancedPage().tabs.setCurrentTabIndex (3);
                knobs.clear();
                collect (ed, knobs);
                ui::HostKnob* again = nullptr;
                for (auto* k : knobs)
                    if (again == nullptr && k->getParameter() != nullptr && k->getParameter()->getParameterID().toStdString() == idA) again = k;
                expect (again != nullptr);
                if (again != nullptr)
                {
                    static_cast<ui::ModulationHost&> (ed).showKnobRoutes (*again);
                    popup = ed.routePopup().get();
                    expect (popup != nullptr && ! popup->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)), "other keys stay the host's");
                    expect (popup != nullptr && popup->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && ! ed.routePopup().isOpen());
                    static_cast<ui::ModulationHost&> (ed).showKnobRoutes (*again);
                    expect (ed.routePopup().isOpen());
                    juce::Image image (juce::Image::ARGB, ed.getWidth(), ed.getHeight(), true);
                    {
                        juce::Graphics g (image);
                        ed.paintEntireComponent (g, true);
                    }
                    ed.showBrowser (true);
                    expect (! ed.routePopup().isOpen());
                    ed.showBrowser (false);
                }
            }
        }

        beginTest ("source chips (PS-002 R34): the number of routes on a chip; a click on it lists the source's routes; the body still selects and drags");
        {
            SonoveilAudioProcessor p;
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            ed.showPage (true);
            auto& adv = ed.getAdvancedPage();
            auto& bar = adv.sourceBar;
            adv.tabs.setCurrentTabIndex (3); // SPACE
            std::vector<ui::HostKnob*> knobs;
            collect (ed, knobs);
            std::vector<std::string> space;
            for (auto* k : knobs)
                if (k->getParameter() != nullptr && k->isModDestination() && k->getParameter()->getParameterID().startsWith ("space.")
                    && p.routeProblemFor ("lfo1", k->getParameter()->getParameterID()).isEmpty())
                    space.push_back (k->getParameter()->getParameterID().toStdString());
            // a destination without a knob: a modulatable parameter no page shows
            std::string knobless;
            for (const auto& d : sonoveil::params::all())
                if (knobless.empty() && d.modulatable && ! adv.hasKnobFor (juce::String (std::string (d.id))) && p.routeProblemFor ("lfo1", juce::String (std::string (d.id))).isEmpty())
                    knobless = std::string (d.id);
            expect (space.size() >= 2 && ! knobless.empty(), "two SPACE knobs and a destination without a knob");
            logMessage ("a destination without a knob: " + juce::String (knobless));
            if (space.size() >= 2 && ! knobless.empty())
            {
                const auto idA = space[0], idB = space[1];
                const std::string cutoff = "layer.a.filter.cutoff";
                bar.showKind (ui::modui::kindLfo);
                bar.refreshNow();
                expectEquals (bar.routeCount (mod::lfo1), 0);
                expect (bar.badgeArea (mod::lfo1).isEmpty(), "no routes: no number");
                bar.clickBadge (mod::lfo1);
                expect (! ed.routePopup().isOpen(), "nothing to list");

                // routes: LFO 1 -> A, LFO 1 -> A again (off), LFO 1 -> the cutoff (another tab), LFO 1 -> no knob,
                // LFO 2 -> A, LFO 3 -> B, LFO 2 -> B
                auto second = route ("lfo1", idA, 0.1f);
                second.enabled = false;
                expectEquals (p.editModRoutes ({ route ("lfo1", idA, 0.3f), second, route ("lfo1", cutoff, 0.2f), route ("lfo1", knobless, 0.15f), route ("lfo2", idA, -0.2f),
                                                 route ("lfo3", idB, 0.4f), route ("lfo2", idB, 0.25f) }),
                              juce::String());
                ui::refreshModulationRings (ed);
                bar.refreshNow();
                expectEquals (bar.routeCount (mod::lfo1), 4, "every route, the off one and the ones on other tabs too");
                expectEquals (bar.routeCount (mod::lfo2), 2);
                expectEquals (bar.routeCount (mod::lfo1 + 2), 1);
                expectEquals (bar.routeCount (mod::lfo1 + 3), 0);
                expectEquals (bar.routeCount (mod::ampEnvA), 0, "the fixed modulations are not routes");
                expect (! bar.badgeArea (mod::lfo1).isEmpty() && ! bar.badgeArea (mod::lfo1 + 2).isEmpty() && bar.badgeArea (mod::lfo1 + 3).isEmpty());
                for (int i = 0; i < bar.numChips(); ++i)
                    expect (bar.getLocalBounds().contains (bar.chipFor (mod::lfo1 + i)->getBounds()), "the chips stay in the bar: nothing scrolls");

                auto* chip = bar.chipFor (mod::lfo1);
                expect (chip != nullptr);
                if (chip == nullptr) return;
                const auto event = [&] (juce::Component& c, juce::Point<int> at, juce::Point<int> downAt, bool dragged, int clicks = 1) {
                    const auto now = juce::Time::getCurrentTime();
                    return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at.toFloat(), juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier),
                                             juce::MouseInputSource::defaultPressure, juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation,
                                             juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY, &c, &c, now, downAt.toFloat(), now, clicks, dragged);
                };
                const auto onBadge = bar.badgeArea (mod::lfo1).getCentre();
                const juce::Point<int> onBody (8, chip->getHeight() - 6);
                expect (! bar.badgeArea (mod::lfo1).contains (onBody));
                juce::MemoryBlock stateBefore;
                p.getStateInformation (stateBefore);
                const auto routesBefore = p.getModRoutes();
                const bool undoBefore = p.canUndo(), dirtyBefore = p.isPresetDirty();

                // the body: selects the source, again releases it; no list
                chip->mouseDown (event (*chip, onBody, onBody, false));
                chip->mouseUp (event (*chip, onBody, onBody, false));
                expect (ed.modFocus().source() == "lfo1" && ! ed.routePopup().isOpen(), "a click on the body selects");
                chip->mouseDown (event (*chip, onBody, onBody, false));
                chip->mouseUp (event (*chip, onBody, onBody, false));
                expect (! ed.modFocus().active(), "the same chip again releases");

                // a press on the number that moves away: no list, no focus change
                chip->mouseDown (event (*chip, onBadge, onBadge, false));
                chip->mouseUp (event (*chip, onBadge + juce::Point<int> (-30, 6), onBadge, true));
                expect (! ed.routePopup().isOpen() && ! ed.modFocus().active(), "a drag from the number opens nothing");
                // a double-click on the number does not open the source's editor
                chip->mouseDoubleClick (event (*chip, onBadge, onBadge, false, 2));
                expectEquals (adv.tabs.getCurrentTabIndex(), 3);
                expect (! ed.modFocus().active());

                // a click on the number: the list of the source's routes; the focus is as it was; nothing changes
                ed.modFocus().set ("lfo2");
                chip->mouseDown (event (*chip, onBadge, onBadge, false));
                chip->mouseUp (event (*chip, onBadge, onBadge, false));
                auto* popup = ed.routePopup().get();
                expect (popup != nullptr, "the source's routes are open");
                expect (ed.modFocus().source() == "lfo2", "the number does not change the focus");
                ed.modFocus().clear();
                juce::MemoryBlock stateOpen;
                p.getStateInformation (stateOpen);
                expect (stateOpen == stateBefore && same (p.getModRoutes(), routesBefore) && p.canUndo() == undoBefore && p.isPresetDirty() == dirtyBefore,
                        "the focus and the list are not saved and change nothing");
                if (popup == nullptr) return;
                expectEquals (popup->numRows(), 4);
                expect (popup->routeOfRow (0) == 0 && popup->routeOfRow (1) == 1 && popup->routeOfRow (2) == 2 && popup->routeOfRow (3) == 3);
                expect (ed.getLocalBounds().contains (popup->cardBounds()) && popup->cardBounds().getWidth() > 0, "inside the editor");
                expectEquals (popup->detailOfRow (0), juce::String ("Space"));
                expectEquals (popup->detailOfRow (2), juce::String ("Layer A"));
                expectEquals (popup->detailOfRow (3), juce::String ("Matrix only"));
                expect (popup->goButton (0)->isVisible() && popup->goButton (2)->isVisible() && ! popup->goButton (3)->isVisible(), "no knob: no Go, the Matrix only");
                expect (popup->matrixButton (3) != nullptr && popup->matrixButton (3)->isVisible());
                expect (popup->onButton (1)->getButtonText() == "Off");

                // the list at the smallest and at a larger size
                for (const auto size : { juce::Point<int> (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight), juce::Point<int> (1500, 1000),
                                         juce::Point<int> (SonoveilAudioProcessorEditor::defaultWidth, SonoveilAudioProcessorEditor::defaultHeight) })
                {
                    ed.setSize (size.x, size.y);
                    bar.refreshNow();
                    ed.routePopup().close();
                    bar.clickBadge (mod::lfo1);
                    popup = ed.routePopup().get();
                    expect (popup != nullptr && ed.getLocalBounds().contains (popup->cardBounds()) && popup->numRows() == 4, "the list is inside the editor at every size");
                    expect (bar.getLocalBounds().contains (bar.chipFor (mod::lfo1)->getBounds()));
                    expect (! someViewportScrolls (ed));
                }
                if (popup == nullptr) return;

                // the second of the same pair: its amount only; one undo step; redo
                popup->amountSlider (1)->setValue (-35.0, juce::sendNotificationSync);
                expectWithinAbsoluteError (p.getModRoutes()[1].amount, -0.35f, 1.0e-6f);
                expect (juce::exactlyEqual (p.getModRoutes()[0].amount, 0.3f) && juce::exactlyEqual (p.getModRoutes()[4].amount, -0.2f), "the other routes are untouched");
                expect (p.isPresetDirty(), "an edit marks the sound as changed");
                p.undo();
                expect (juce::exactlyEqual (p.getModRoutes()[1].amount, 0.1f));
                p.redo();
                expectWithinAbsoluteError (p.getModRoutes()[1].amount, -0.35f, 1.0e-6f);
                // on / off and polarity
                popup->onButton (1)->onClick();
                expect (p.getModRoutes()[1].enabled && p.getModRoutes()[0].enabled);
                const bool wasBipolar = p.getModRoutes()[2].bipolar;
                popup->polarityButton (2)->onClick();
                expect (p.getModRoutes()[2].bipolar != wasBipolar && p.getModRoutes()[0].bipolar == routesBefore[0].bipolar);
                p.undo();
                expect (p.getModRoutes()[2].bipolar == wasBipolar && p.getModRoutes()[1].enabled, "undo: the polarity only");
                bar.refreshNow();
                expectEquals (bar.routeCount (mod::lfo1), 4);

                // going to a knob on another tab: the tab and the layer's sub-view open, the knob is marked; no value changes
                juce::MemoryBlock stateBeforeGo;
                p.getStateInformation (stateBeforeGo);
                const auto engineBefore = p.apvts.getRawParameterValue ("layer.a.engine")->load();
                ed.modFocus().set ("lfo1");
                popup->refresh();
                popup->goButton (2)->onClick();
                pump();
                expect (! ed.routePopup().isOpen(), "the list closes");
                expectEquals (adv.tabs.getCurrentTabIndex(), 0, "LAYERS");
                expect (ed.jumpHighlight().isActive(), "the knob is marked");
                auto* target = dynamic_cast<ui::HostKnob*> (ed.jumpHighlight().target());
                expect (target != nullptr && target->getParameter() != nullptr && target->getParameter()->getParameterID() == juce::String (cutoff));
                if (target != nullptr)
                {
                    expect (target->isShowing() || ! ed.isShowing(), "the knob is on the page shown");
                    bool visible = true;
                    for (juce::Component* c = target; c != nullptr && c != &ed; c = c->getParentComponent()) visible = visible && c->isVisible();
                    expect (visible && ! target->getBounds().isEmpty() && ed.getLocalBounds().contains (ed.getLocalArea (target, target->getLocalBounds())));
                }
                expect (ed.modFocus().source() == "lfo1", "the focus stays");
                juce::MemoryBlock stateAfterGo;
                p.getStateInformation (stateAfterGo);
                expect (stateAfterGo == stateBeforeGo && juce::exactlyEqual (p.apvts.getRawParameterValue ("layer.a.engine")->load(), engineBefore), "going there changes no value");
                ed.jumpHighlight().advanceForTests (ui::kit::ModJumpHighlight::durationMs + 100);
                expect (! ed.jumpHighlight().isActive(), "the mark goes away by itself");
                ed.modFocus().clear();

                // a destination without a knob: not gone to; its row in the Matrix instead
                expect (! ed.goToDestination (juce::String (knobless), 3));
                expect (! ed.jumpHighlight().isActive());
                expectEquals (adv.tabs.getCurrentTabIndex(), 1, "MODULATION (the Matrix)");
                expect (adv.modulation != nullptr && adv.modulation->currentView() == ui::ModPage::viewMatrix);
                juce::MemoryBlock stateAfterMatrix;
                p.getStateInformation (stateAfterMatrix);
                expect (stateAfterMatrix == stateBeforeGo);

                // several sources to one destination: each source's list has its own row; the knob's list has them all
                bar.refreshNow();
                bar.clickBadge (mod::lfo2);
                popup = ed.routePopup().get();
                expect (popup != nullptr && popup->numRows() == 2 && popup->routeOfRow (0) == 4 && popup->routeOfRow (1) == 6);
                // remove from the source's list: the later routes move up; undo brings it back
                if (popup != nullptr)
                {
                    popup->removeButton (0)->onClick();
                    popup->refresh();
                    expectEquals ((int) p.getModRoutes().size(), 6);
                    expect (popup->numRows() == 1 && popup->routeOfRow (0) == 5 && p.getModRoutes()[5].source == "lfo2");
                    p.undo();
                    expectEquals ((int) p.getModRoutes().size(), 7);
                    popup->refresh();
                    expectEquals (popup->numRows(), 2);
                }

                // Esc: the list first (the focus stays), then the focus
                ed.modFocus().set ("lfo2");
                expect (ed.routePopup().isOpen());
                expect (ed.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && ! ed.routePopup().isOpen() && ed.modFocus().source() == "lfo2");
                expect (ed.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && ! ed.modFocus().active());
                expect (! ed.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)), "nothing to release: the key is the host's");

                // a source that is a route's Via: counted, listed, and said so
                {
                    auto routes = p.getModRoutes();
                    routes[5].via = "lfo4";
                    if (p.editModRoutes (routes).isEmpty())
                    {
                        bar.refreshNow();
                        expectEquals (bar.routeCount (mod::lfo1 + 3), 1);
                        bar.clickBadge (mod::lfo1 + 3);
                        popup = ed.routePopup().get();
                        expect (popup != nullptr && popup->numRows() == 1 && popup->routeOfRow (0) == 5 && popup->detailOfRow (0).startsWith ("Via of LFO 3"));
                        ed.routePopup().close();
                    }
                }

                // with the list open: another sound, then a state. The list follows the routes or closes; nothing breaks
                bar.clickBadge (mod::lfo1);
                expect (ed.routePopup().isOpen());
                juce::MemoryBlock withRoutes;
                p.getStateInformation (withRoutes);
                p.loadFactoryPreset (1);
                pump();
                if (auto* open = ed.routePopup().get())
                {
                    open->refresh();
                    if (auto* still = ed.routePopup().get())
                        for (int r = 0; r < still->numRows(); ++r)
                        {
                            const int index = still->routeOfRow (r);
                            expect (index >= 0 && index < (int) p.getModRoutes().size() && (p.getModRoutes()[(size_t) index].source == "lfo1" || p.getModRoutes()[(size_t) index].via == "lfo1"));
                        }
                }
                p.setStateInformation (withRoutes.getData(), (int) withRoutes.getSize());
                pump();
                bar.refreshNow();
                expectEquals (bar.routeCount (mod::lfo1), 4, "the state brings the routes back");
                ed.routePopup().close();
                bar.clickBadge (mod::lfo1);
                popup = ed.routePopup().get();
                expect (popup != nullptr && popup->numRows() == 4);
                // an edit of a row whose route is gone does nothing
                if (popup != nullptr)
                {
                    auto fewer = p.getModRoutes();
                    fewer.erase (fewer.begin(), fewer.begin() + 4); // LFO 1's routes go (as another editor's change would)
                    expectEquals (p.editModRoutes (fewer), juce::String());
                    const auto after = p.getModRoutes();
                    popup->onButton (0)->onClick(); // row 0 was route 0: now LFO 2's
                    expect (same (p.getModRoutes(), after), "a row of a route that is gone changes nothing");
                    popup->refresh();
                    expect (! ed.routePopup().isOpen(), "no routes left: the list closes");
                }
            }
        }

        beginTest ("the selected source stays in view (PS-002 R35): its chip is kept in the row when another group is shown; a click, ALL or Esc releases it");
        {
            SonoveilAudioProcessor p;
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            ed.showPage (true);
            auto& bar = ed.getAdvancedPage().sourceBar;
            expectEquals (p.editModRoutes ({ route ("velocity", "layer.a.filter.cutoff", 0.4f), route ("lfo1", "layer.a.level", 0.2f) }), juce::String());
            for (const auto size : { juce::Point<int> (SonoveilAudioProcessorEditor::defaultWidth, SonoveilAudioProcessorEditor::defaultHeight),
                                     juce::Point<int> (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight), juce::Point<int> (1500, 1000) })
            {
                ed.setSize (size.x, size.y);
                bar.showKind (ui::modui::kindLfo);
                bar.refreshNow();
                expectEquals (bar.pinnedSource(), -1);
                expect (bar.chipFor (mod::velocity) == nullptr, "Velocity is of another group");
                ed.modFocus().set ("velocity");
                expectEquals (bar.pinnedSource(), (int) mod::velocity, "the selected source of another group is kept in the row");
                auto* kept = bar.chipFor (mod::velocity);
                expect (kept != nullptr && kept->isVisible() && bar.getLocalBounds().contains (kept->getBounds()) && ! kept->getBounds().isEmpty());
                for (int i = 0; i < 8; ++i)
                {
                    auto* c = bar.chipFor (mod::lfo1 + i);
                    expect (c != nullptr && bar.getLocalBounds().contains (c->getBounds()) && (kept == nullptr || ! c->getBounds().intersects (kept->getBounds())), "the group's chips fit beside it");
                }
                expectEquals (bar.routeCount (mod::velocity), 1);
                // (in a narrow window the kept chip shows its name only, so that the group's chips keep their numbers)
                expect (size.x == SonoveilAudioProcessorEditor::minWidth || ! bar.badgeArea (mod::velocity).isEmpty(), "the kept chip has its number too");
                // its number lists its routes
                bar.clickBadge (mod::velocity);
                expect (ed.routePopup().isOpen() && ed.routePopup().get()->numRows() == 1 && ed.getLocalBounds().contains (ed.routePopup().get()->cardBounds()));
                ed.routePopup().close();
                // the group of the selected source shown: its own chip there, none kept
                bar.showKind (ui::modui::kindOf (mod::velocity));
                expectEquals (bar.pinnedSource(), -1);
                expect (bar.chipFor (mod::velocity) != nullptr);
                bar.showKind (ui::modui::kindLfo);
                expectEquals (bar.pinnedSource(), (int) mod::velocity);
                // a click on the kept chip releases the focus and the chip goes
                bar.clickSource (mod::velocity);
                expect (! ed.modFocus().active() && bar.pinnedSource() == -1 && bar.chipFor (mod::velocity) == nullptr);
                // ALL and Esc too
                ed.modFocus().set ("velocity");
                expectEquals (bar.pinnedSource(), (int) mod::velocity);
                bar.clickAll();
                expectEquals (bar.pinnedSource(), -1);
                ed.modFocus().set ("velocity");
                expect (ed.keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && bar.pinnedSource() == -1);
                // a source of the group shown: no kept chip
                ed.modFocus().set ("lfo2");
                expectEquals (bar.pinnedSource(), -1);
                ed.modFocus().clear();
            }
        }

        beginTest ("About: the logo opens it inside the editor; version and build kind come from the build; the network only on the button");
        {
            SonoveilAudioProcessor p;
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            const auto info = SonoveilAudioProcessorEditor::productInfo (juce::AudioProcessor::wrapperType_VST3);
            expect (info.id == "sonoveil" && info.name == "SONOVEIL" && info.format == "VST3");
            expectEquals (info.version, juce::String (SONOVEIL_TEST_VERSION), "the version is the CMake project version");
            expect (info.kind != ui::kit::BuildKind::release, "a development build never calls itself a release");
            expect (info.commit.isNotEmpty() && ui::kit::isAllowedLink (info.productUrl) && ui::kit::isAllowedLink (info.guideUrl));
            expect (ui::kit::versionInfoText (info).contains ("SONOVEIL " + info.version));
            expect (juce::File (SONOVEIL_SOURCE_DIR).getChildFile ("docs/USER_GUIDE.md").existsAsFile(), "the guide the link names is in the repository");

            auto& logo = ed.getHeader().logoButton();
            expect (logo.isVisible() && logo.getTooltip() == "About SONOVEIL" && ! ed.aboutLauncher().isOpen());
            auto fetches = std::make_shared<std::atomic<int>> (0);
            const auto slowFetch = [fetches] (const juce::String&, int, int, ui::kit::FetchCancel& cancel) {
                ++*fetches;
                for (int i = 0; i < 100 && ! cancel.cancelled(); ++i) juce::Thread::sleep (10);
                return ui::kit::FetchResponse {};
            };
            ed.showAbout (slowFetch);
            auto* panel = ed.aboutLauncher().get();
            expect (panel != nullptr && fetches->load() == 0, "opening does not fetch");
            if (panel != nullptr)
            {
                expect (panel->getParentComponent() == &ed && panel->getBounds() == ed.getLocalBounds(), "inside the editor (no window of its own)");
                expect (panel->updateResult().state == ui::kit::UpdateState::notChecked);
                juce::Image image (juce::Image::ARGB, ed.getWidth(), ed.getHeight(), true);
                {
                    juce::Graphics g (image);
                    ed.paintEntireComponent (g, true);
                }
                expect (fetches->load() == 0, "drawing does not fetch either");

                // this product's entry in versions.json
                const auto json = [] (const juce::String& version) {
                    return juce::String (R"({"schemaVersion":1,"products":{"sonoveil":{"name":"SONOVEIL","version":")") + version
                         + R"(","releaseDate":"2027-01-01","minimumMacOS":"13.0","architectures":["arm64","x86_64"],)"
                           R"("productUrl":"https://cheebow.info/AudioPlugins/sonoveil/","downloadUrl":"https://cheebow.info/AudioPlugins/sonoveil/",)"
                           R"("releaseNotesUrl":"https://github.com/cheebow/SONOVEIL/releases/tag/v1"}}})";
                };
                const ui::kit::SystemInfo system { "14.0", "arm64" };
                expect (ui::kit::evaluateVersions (json ("9.0.0"), info, system).state == ui::kit::UpdateState::updateAvailable);
                expect (ui::kit::evaluateVersions (json (info.version), info, system).state == ui::kit::UpdateState::releaseOfThisVersion,
                        "a development or trial build of the released version says so (never 'up to date')");
                expect (ui::kit::evaluateVersions (json ("9.0.0"), info, { "12.0", "arm64" }).state == ui::kit::UpdateState::unsupportedSystem);
                expect (ui::kit::evaluateVersions (R"({"schemaVersion":1,"products":{}})", info, system).state == ui::kit::UpdateState::productMissing);

                // closing while it checks (Esc, the editor going away) is safe; the state is not touched
                juce::MemoryBlock stateBefore, stateAfter;
                p.getStateInformation (stateBefore);
                panel->checkNow();
                expect (panel->updateResult().state == ui::kit::UpdateState::checking);
                expect (! panel->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)), "other keys stay the host's");
                expect (panel->keyPressed (juce::KeyPress (juce::KeyPress::escapeKey)) && ! ed.aboutLauncher().isOpen());
                expect (fetches->load() <= 1);
                {
                    std::unique_ptr<juce::AudioProcessorEditor> e2 (p.createEditor());
                    auto& other = *dynamic_cast<SonoveilAudioProcessorEditor*> (e2.get());
                    other.showAbout (slowFetch);
                    other.aboutLauncher().get()->checkNow();
                }
                p.getStateInformation (stateAfter);
                expect (stateBefore == stateAfter, "About and the update check do not touch the state");
            }
        }

        beginTest ("the live dot: only while the audio runs and something moves the value (a note, or the value off the knob's); held 0.3 s");
        {
            SonoveilAudioProcessor p;
            prepare (p);
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            ed.showPage (true);
            ed.getAdvancedPage().tabs.setCurrentTabIndex (3); // SPACE: Global knobs (moved also without a note)
            std::vector<ui::HostKnob*> knobs;
            collect (ed, knobs);
            ui::HostKnob* knob = nullptr;
            for (auto* k : knobs)
                if (knob == nullptr && k->getParameter() != nullptr && k->isModDestination() && k->getParameter()->getParameterID().startsWith ("space."))
                    knob = k;
            expect (knob != nullptr, "a SPACE knob");
            if (knob != nullptr)
            {
                const auto id = knob->getParameter()->getParameterID().toStdString();
                expectEquals (p.editModRoutes ({ route ("modWheel", id, 0.5f) }), juce::String());
                knob->refreshModulation();
                juce::AudioBuffer<float> buffer (2, 256);
                const auto block = [&] (juce::MidiBuffer midi) { buffer.clear(); p.processBlock (buffer, midi); };
                juce::uint32 now = 1000;
                const auto look = [&] { ed.updateMeterClock (now); knob->refreshLive (now); return knob->isLiveShown(); };
                expect (! look(), "no audio: no dot");
                block ({});
                now += 40;
                expect (! look(), "the audio runs, but nothing moves the value");
                {
                    juce::MidiBuffer on;
                    on.addEvent (juce::MidiMessage::noteOn (1, 60, 1.0f), 0);
                    block (on);
                }
                now += 40;
                expect (look(), "a note sounds");
                now += 600;
                expect (! look(), "the audio stopped");
                {
                    juce::MidiBuffer off;
                    off.addEvent (juce::MidiMessage::allSoundOff (1), 0);
                    off.addEvent (juce::MidiMessage::controllerEvent (1, 1, 127), 1);
                    block (off);
                }
                for (int i = 0; i < 800 && p.activeVoices.load() > 0; ++i) block ({});
                for (int i = 0; i < 40; ++i) block ({});
                expectEquals (p.activeVoices.load(), 0);
                now += 40;
                expect (look(), "no note, the wheel up: the value is off the knob's");
                {
                    juce::MidiBuffer wheel;
                    wheel.addEvent (juce::MidiMessage::controllerEvent (1, 1, 0), 0);
                    block (wheel);
                }
                for (int i = 0; i < 200; ++i) block ({}); // (past the route's smoothing)
                now += 40;
                expect (look(), "held 0.3 s");
                block ({});
                now += 400;
                expect (! look(), "then gone");
            }
        }

        beginTest ("Simple has no source grips (D-093): modulation is edited in Advanced; MACROS keeps its grips");
        {
            SonoveilAudioProcessor p;
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            std::vector<ui::SourceGrip*> simpleGrips, advancedGrips;
            collect (ed.getSimplePage(), simpleGrips);
            expectEquals ((int) simpleGrips.size(), 0);
            collect (ed.getAdvancedPage(), advancedGrips);
            ed.showPage (true);
            ed.getAdvancedPage().tabs.setCurrentTabIndex (ed.getAdvancedPage().tabs.getNumTabs() - 1); // MACROS
            advancedGrips.clear();
            collect (ed.getAdvancedPage(), advancedGrips);
            expect (! advancedGrips.empty(), "MACROS still has its grips");
        }

        beginTest ("MSEG shapes: an ADSR template writes the MSEG's own points and sustain; undo takes it back");
        {
            SonoveilAudioProcessor p;
            std::unique_ptr<juce::AudioProcessorEditor> e (p.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            ed.showPage (true);
            auto& adv = ed.getAdvancedPage();
            adv.tabs.setCurrentTabIndex (1);
            adv.modulation->showView (ui::ModPage::viewSources);
            adv.modulation->select (mod::mseg1 + 2);
            const auto before = p.getModData().msegs[2];
            adv.modulation->applyMsegTemplate (1);
            const auto& m = p.getModData().msegs[2];
            expectEquals (m.count, 4);
            expectEquals (m.sustain, 2);
            expect (mod::validate (p.getModData()).empty());
            p.undo();
            expect (p.getModData().msegs[2].count == before.count && p.getModData().msegs[2].sustain == before.sustain, "undo");
        }

        beginTest ("the editor open or closed: the same sound (meters, rings, the knobs' dots only read)");
        {
            auto make = [] (SonoveilAudioProcessor& q) {
                prepare (q);
                q.loadFactoryPreset (3);
                q.syncFx();
                q.editModRoutes ({ route ("lfo1", "layer.a.filter.cutoff", 0.3f), route ("velocity", "layer.a.level", 0.2f) });
            };
            SonoveilAudioProcessor a, b;
            make (a);
            make (b);
            std::unique_ptr<juce::AudioProcessorEditor> e (b.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            ed.showPage (true);
            ed.getAdvancedPage().tabs.setCurrentTabIndex (1);
            juce::AudioBuffer<float> outA (2, 256), outB (2, 256);
            juce::MidiBuffer midi;
            bool same = true;
            for (int block = 0; block < 120; ++block)
            {
                midi.clear();
                if (block == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 57, 0.9f), 0);
                if (block == 80) midi.addEvent (juce::MidiMessage::noteOff (1, 57), 0);
                outA.clear();
                outB.clear();
                a.processBlock (outA, midi);
                b.processBlock (outB, midi);
                if (block % 10 == 0) pump (0.02); // the editor's timers run (rings, dots, tables)
                same = same && identical (outA, outB);
            }
            expect (same, "the editor changed the sound");
            e.reset();
            pump();
        }

        beginTest ("measurement: Global modulation and the host's block size (PS-002 R6 note; not a requirement)");
        {
            auto run = [] (int blockSize) {
                SonoveilAudioProcessor q;
                prepare (q, blockSize);
                q.loadFactoryPreset (1);
                q.syncFx();
                q.editModRoutes ({ route ("lfo1", "space.width", 0.8f) });
                return render (q, 48000 / blockSize / 2 * 2, blockSize);
            };
            const auto a = run (16), b = run (256), c = run (1000 / 8 * 8);
            auto diff = [] (const juce::AudioBuffer<float>& x, const juce::AudioBuffer<float>& y) {
                float m = 0.0f;
                const int n = juce::jmin (x.getNumSamples(), y.getNumSamples());
                for (int ch = 0; ch < 2; ++ch)
                    for (int i = 0; i < n; ++i) m = juce::jmax (m, std::abs (x.getSample (ch, i) - y.getSample (ch, i)));
                return m;
            };
            logMessage ("LFO 1 > Space Width, 0.5 s: max |difference| 16 vs 256 = " + juce::String (diff (a, b), 7) + ", 16 vs 1000 = " + juce::String (diff (a, c), 7)
                        + " (peak " + juce::String (a.getMagnitude (0, a.getNumSamples()), 4) + ")");
            expect (true);
        }
    }
};

static ModUiTests modUiTests;
