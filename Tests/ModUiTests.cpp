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

#include <CoreFoundation/CoreFoundation.h>
#include <cstring>
#include <juce_core/juce_core.h>

namespace
{
namespace mod = sonoveil::mod;

void pump (double seconds = 0.05) { CFRunLoopRunInMode (kCFRunLoopDefaultMode, seconds, false); }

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
                // the search
                t.searchBox().setText ("LFO 8", true);
                pump(); // a TextEditor tells its change asynchronously
                expectEquals (t.numShown(), 16);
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

        beginTest ("ring handles: one per enabled route at the end of its amount; a drag changes only that route (Shift = fine) and is one undo step");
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
                const auto& h = knob->handles();
                expectEquals ((int) h.size(), 2, "the route that is off has no handle");
                if (h.size() == 2)
                {
                    expect (h[0].route == 0 && h[1].route == 1 && juce::exactlyEqual (h[1].amount, -0.2f));
                    // found where it is drawn; the mouse there reaches the handle layer, the knob's centre still the slider
                    const auto at = knob->handlePoint (0);
                    expect (knob->handleAt (at) == 0 && knob->handleAt (knob->handlePoint (1)) == 1);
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
