#include <tuple>
// SONOVEIL unit test runner (JUCE UnitTest, registered with CTest).
// Usage: sonoveil_tests [category]   -> exit code 0 when every test passes.
#include <juce_core/juce_core.h>
#include <juce_events/juce_events.h>

#include "PluginEditor.h"
#include "UI/FxPage.h"
#include "Core/FxTypes.h"
#include "Core/ParameterRegistry.h"
#include "TestOs.h"

// --snapshot <dir> [scale]: renders the editor (Simple, Simple expanded, Advanced) to PNG files
// for visual review without a host. Not a test; used for docs/UI_COMPATIBILITY.md screenshots.
static int writeSnapshots (const juce::File& dir, float scale)
{
    dir.createDirectory();
    // Standalone variant (with the keyboard strip) as well as the plug-in variant.
    juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Standalone);
    {
        SonoveilAudioProcessor standaloneProc;
        std::unique_ptr<juce::AudioProcessorEditor> sa (standaloneProc.createEditor());
        const auto image = sa->createComponentSnapshot (sa->getLocalBounds(), true, scale);
        juce::FileOutputStream out (dir.getChildFile ("standalone.png"));
        out.setPosition (0);
        out.truncate();
        juce::PNGImageFormat().writeImageToStream (image, out);
        // the LAYERS page with the keyboard strip (the knobs must stay usable; Phase 7 UI)
        if (auto* se = dynamic_cast<SonoveilAudioProcessorEditor*> (sa.get()))
        {
            standaloneProc.loadFactoryPreset (1);
            se->showPage (true);
            if (auto* layers = dynamic_cast<ui::LayersPage*> (se->getAdvancedPage().tabs.getTabContentComponent (0)))
            {
                layers->select (1);
                layers->refresh();
            }
            const auto img = sa->createComponentSnapshot (sa->getLocalBounds(), true, scale);
            juce::FileOutputStream o2 (dir.getChildFile ("standalone_layers_fm.png"));
            o2.setPosition (0);
            o2.truncate();
            juce::PNGImageFormat().writeImageToStream (img, o2);
        }
    }
    juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);
    SonoveilAudioProcessor proc;
    // SONOVEIL_SNAPSHOT_PRESET="Deep Meadow": the screens show that factory sound instead of Init (site images)
    if (const auto wanted = juce::SystemStats::getEnvironmentVariable ("SONOVEIL_SNAPSHOT_PRESET", {}); wanted.isNotEmpty())
    {
        const auto& f = sonoveil::presets::factory();
        for (size_t i = 0; i < f.size(); ++i)
            if (f[i].name == wanted) proc.loadFactoryPreset ((int) i);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto* sed = dynamic_cast<SonoveilAudioProcessorEditor*> (ed.get());
    auto save = [&] (const juce::String& name) {
        const auto image = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
        juce::FileOutputStream out (dir.getChildFile (name));
        out.setPosition (0);
        out.truncate();
        juce::PNGImageFormat().writeImageToStream (image, out);
        std::printf ("wrote %s\n", dir.getChildFile (name).getFullPathName().toRawUTF8());
    };
    save ("simple.png");
    {
        // the sound view with a signal in the meter (a chord-like tone, a little wide)
        for (int frame = 0; frame < 6; ++frame)
        {
            std::vector<float> l (1024), r (1024);
            for (size_t i = 0; i < l.size(); ++i)
            {
                const float t = (float) (frame * 1024 + (int) i) / 48000.0f;
                const float m = 0.2f * (std::sin (6.2832f * 220.0f * t) + 0.7f * std::sin (6.2832f * 277.0f * t) + 0.6f * std::sin (6.2832f * 330.0f * t));
                const float sd = 0.12f * std::sin (6.2832f * 331.5f * t + 1.0f);
                l[i] = m + sd;
                r[i] = m - sd;
            }
            proc.spaceMeter.process (l.data(), r.data(), (int) l.size());
            sed->getSimplePage().sound.tick();
        }
        save ("simple_playing.png");
    }
    sed->showPage (false);
    proc.loadFactoryPreset (1);
    {
        // the browser as the header button opens it, before any tag is chosen (the Brightness tags must show)
        sed->showBrowser (true);
        save ("browser_plain.png");
        sed->showBrowser (false);
    }
    {
        // browser with a tag query
        sonoveil::presets::Query q;
        q.include = { "Cold" };
        sed->getBrowser().setVisible (true);
        sed->getBrowser().setQuery (q);
        save ("browser.png");
        // Sound Explorer: eight candidates from two tags
        q.include = { "Warm", "Dreamy" };
        sed->getBrowser().setQuery (q);
        sed->getBrowser().setExploreMode (true);
        sed->getBrowser().generateNow (7);
        save ("browser_explore.png");
        sed->getBrowser().setExploreMode (false);
        sed->getBrowser().setVisible (false);
    }
    ed->setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
    save ("simple-min.png");
    ed->setSize (SonoveilAudioProcessorEditor::defaultWidth, SonoveilAudioProcessorEditor::defaultHeight);
    proc.loadFactoryPreset (1); // Frozen Glass: A = VA, B = FM
    sed->showPage (true);
    auto& adv = sed->getAdvancedPage();
    adv.refresh();
    save ("advanced_layers_va.png");
    if (auto* layers = dynamic_cast<ui::LayersPage*> (adv.tabs.getTabContentComponent (0)))
    {
        layers->showView (1);
        save ("advanced_layers_filterenv.png");
        layers->showView (3);
        save ("advanced_layers_layer.png");
        layers->showView (0);
    }
    if (auto* layers = dynamic_cast<ui::LayersPage*> (adv.tabs.getTabContentComponent (0)))
    {
        layers->select (1);
        layers->refresh();
    }
    save ("advanced_layers_fm.png");
    ed->setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
    save ("advanced_layers_fm-min.png");
    ed->setSize (SonoveilAudioProcessorEditor::defaultWidth, SonoveilAudioProcessorEditor::defaultHeight);
    // the oscillator views of the other engines (Phase 7 UI): Velvet Stars A = WT, Golden Dust C = Noise, First Light A = Additive
    for (const auto& [preset, slot, file] : { std::tuple<int, int, const char*> { 9, 0, "advanced_layers_wt.png" }, { 8, 2, "advanced_layers_noise.png" },
                                               { 18, 0, "advanced_layers_additive.png" } })
    {
        proc.loadFactoryPreset (preset);
        if (auto* layers = dynamic_cast<ui::LayersPage*> (adv.tabs.getTabContentComponent (0)))
        {
            layers->select (slot);
            layers->refresh();
        }
        save (file);
    }
    proc.loadFactoryPreset (1);
    if (auto* layers = dynamic_cast<ui::LayersPage*> (adv.tabs.getTabContentComponent (0)))
    {
        layers->select (1);
        layers->refresh();
    }
    if (auto* layers = dynamic_cast<ui::LayersPage*> (adv.tabs.getTabContentComponent (0)))
    {
        layers->showRhythm (true);
        save ("advanced_layers_rhythm.png");
        layers->showRhythm (false);
    }
    // the modulation pictures show live traces: play a chord and let the pages tick as their timers would
    auto play = [&] (int ticks) {
        proc.setPlayConfigDetails (0, 2, 48000.0, 512);
        proc.prepareToPlay (48000.0, 512);
        juce::AudioBuffer<float> buffer (2, 512);
        juce::MidiBuffer midi;
        for (int note : { 48, 55, 64 }) midi.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) 90), 0);
        for (int t = 0; t < ticks; ++t)
        {
            for (int k = 0; k < 3; ++k) // about 32 ms a tick
            {
                buffer.clear();
                proc.processBlock (buffer, midi);
                midi.clear();
            }
            if (adv.modulation != nullptr) adv.modulation->tick();
            if (adv.motionPage != nullptr) adv.motionPage->tick();
        }
    };
    adv.tabs.setCurrentTabIndex (1);
    adv.refresh();
    play (240);
    save ("advanced_modulation.png");
    {
        const auto bounds = ed->getBounds();
        ed->setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
        save ("advanced_modulation-min.png");
        ed->setBounds (bounds);
    }
    if (adv.modulation != nullptr)
    {
        auto data = proc.getModData();
        for (int i = 0; i < 16; ++i) data.seqs[0].steps[(size_t) i].value = std::sin ((float) i * 0.9f);
        data.seqs[0].steps[3].length = 2;
        data.seqs[0].steps[5].glide = true;
        proc.setModData (data);
        adv.modulation->select (sonoveil::mod::mseg1);
        save ("advanced_modulation_mseg.png");
        adv.modulation->select (sonoveil::mod::seq1);
        save ("advanced_modulation_seq.png");
        adv.modulation->select (sonoveil::mod::lfo1);
    }
    adv.tabs.setCurrentTabIndex (2);
    play (12);
    save ("advanced_motion_still.png"); // a sound without modulator routes
    {
        const auto& motions = sonoveil::presets::factoryOf (sonoveil::presets::Kind::motion);
        if (motions.size() > 9) proc.loadPreset (motions[9]);
    }
    play (240);
    save ("advanced_motion.png");
    {
        const auto bounds = ed->getBounds();
        ed->setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
        save ("advanced_motion-min.png");
        ed->setBounds (bounds);
    }
    adv.tabs.setCurrentTabIndex (1);
    adv.refresh();
    if (adv.modulation != nullptr) { adv.modulation->refresh(); adv.modulation->select (sonoveil::mod::lfo2); } // (the editor's timer does this while showing)
    play (60);
    save ("advanced_modulation_motion.png"); // MODULATION with a Motion preset's routes
    if (adv.modulation != nullptr)
    {
        // the Matrix sub-tab (D-090): every route in pages, with the filters
        adv.modulation->showView (ui::ModPage::viewMatrix);
        adv.modulation->matrixTable().clearFilters();
        save ("advanced_modulation_matrix.png");
        const auto bounds = ed->getBounds();
        ed->setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
        save ("advanced_modulation_matrix-min.png");
        ed->setBounds (bounds);
        adv.modulation->showView (ui::ModPage::viewSources);
    }
    adv.tabs.setCurrentTabIndex (4);
    if (adv.fx != nullptr)
    {
        adv.fx->selectBus (sonoveil::fx::busMaster);
        adv.fx->selectSlot (sonoveil::fx::firstSlot[sonoveil::fx::busMaster]);
    }
    save ("advanced_fx.png");
    if (adv.fx != nullptr)
    {
        adv.fx->selectBus (sonoveil::fx::busSendA);
        adv.fx->selectSlot (sonoveil::fx::firstSlot[sonoveil::fx::busSendA]);
        save ("advanced_fx_send.png");
        adv.fx->selectBus (sonoveil::fx::busMaster);
        // Trance Gate / Volume Shaper with their step patterns (master 3 / 4)
        auto setType = [&] (int slot, sonoveil::fx::Type t) {
            auto* prm = proc.apvts.getParameter (juce::String (sonoveil::fx::slotParamId (slot, "type")));
            prm->setValueNotifyingHost (prm->convertTo0to1 ((float) t));
            const auto& ti = sonoveil::fx::info (t);
            for (int k = 0; k < ti.numParams; ++k)
                proc.apvts.getParameter (juce::String (sonoveil::fx::slotParamId (slot, "p" + std::to_string (k + 1))))
                    ->setValueNotifyingHost (sonoveil::fx::normalised (t, k, ti.params[(size_t) k].defaultValue));
        };
        const int m3 = sonoveil::fx::firstSlot[sonoveil::fx::busMaster] + 2;
        setType (m3, sonoveil::fx::Type::tranceGate);
        setType (m3 + 1, sonoveil::fx::Type::volumeShaper);
        adv.fx->selectSlot (m3);
        save ("advanced_fx_gate.png");
        adv.fx->selectSlot (m3 + 1);
        save ("advanced_fx_shaper.png");
        // the FX pictures (Phase 7 UI): one type per kind in master 3
        for (const auto& [t, file] : { std::pair<sonoveil::fx::Type, const char*> { sonoveil::fx::Type::plate, "advanced_fx_reverb.png" },
                                       { sonoveil::fx::Type::pingPongDelay, "advanced_fx_delay.png" }, { sonoveil::fx::Type::parametricEq, "advanced_fx_eq.png" },
                                       { sonoveil::fx::Type::compressor, "advanced_fx_comp.png" }, { sonoveil::fx::Type::tubeSaturation, "advanced_fx_sat.png" },
                                       { sonoveil::fx::Type::chorus, "advanced_fx_mod.png" }, { sonoveil::fx::Type::exciter, "advanced_fx_other.png" } })
        {
            setType (m3, t);
            proc.apvts.getParameter (juce::String (sonoveil::fx::slotParamId (m3, "on")))->setValueNotifyingHost (1.0f);
            adv.fx->selectSlot (m3);
            adv.fx->refreshNow();
            save (file);
        }
        // every type drawn by FxVizMore.cpp (fxviz_<id>.png)
        for (int t = 1; t < sonoveil::fx::numTypes; ++t)
        {
            if (ui::FxViz::kindOf (t) != ui::FxViz::Kind::special) continue;
            setType (m3, (sonoveil::fx::Type) t);
            proc.apvts.getParameter (juce::String (sonoveil::fx::slotParamId (m3, "on")))->setValueNotifyingHost (1.0f);
            adv.fx->selectSlot (m3);
            adv.fx->refreshNow();
            save ("fxviz_" + juce::String (std::string (sonoveil::fx::info (t).id)).replaceCharacter ('.', '_') + ".png");
        }
        setType (m3, sonoveil::fx::Type::off);
        setType (m3 + 1, sonoveil::fx::Type::off);
    }
    {
        // SPACE with a Space preset and a test signal in the meters (correlated noise + some side)
        proc.loadFactorySpace (1);
        juce::Random rnd (7);
        std::vector<float> l (4096), r (4096);
        for (size_t i = 0; i < l.size(); ++i) { const float m = rnd.nextFloat() - 0.5f, sd = 0.35f * (rnd.nextFloat() - 0.5f); l[i] = 0.4f * (m + sd); r[i] = 0.4f * (m - sd); }
        proc.spaceMeter.process (l.data(), r.data(), (int) l.size());
        adv.tabs.setCurrentTabIndex (3);
        if (adv.space != nullptr) adv.space->refreshNow();
        save ("advanced_space.png");
    }
    {
        sonoveil::mod::Route r;
        r.source = "macro.sound.5";
        r.destination = "layer.a.level";
        r.amount = 0.3f;
        r.bipolar = false;
        auto r2 = r;
        r2.destination = "layer.a.filter.cutoff";
        r2.curve = sonoveil::mod::sCurve;
        auto r3 = r;
        r3.source = "velocity"; // per note: the inner ring on the cutoff knob
        r3.destination = "layer.a.filter.cutoff";
        r3.amount = 0.4f;
        r3.curve = sonoveil::mod::linear;
        proc.setModRoutes ({ r, r2, r3 });
        adv.tabs.setCurrentTabIndex (5);
        adv.refresh();
        if (adv.assign != nullptr) { adv.assign->refresh(); adv.assign->selectSource (sonoveil::mod::macroSound1 + 4); }
        save ("advanced_macros.png");
        ed->setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
        save ("advanced_macros-min.png");
        if (adv.assign != nullptr) adv.assign->selectSource (sonoveil::mod::velocity); // a lit chip in Other Sources
        save ("advanced_macros-source-min.png");
        // the modulation rings on the knobs these routes move (drawn by the editor's timer while it shows: called here)
        ed->setSize (SonoveilAudioProcessorEditor::defaultWidth, SonoveilAudioProcessorEditor::defaultHeight);
        adv.tabs.setCurrentTabIndex (0);
        if (auto* layers = dynamic_cast<ui::LayersPage*> (adv.tabs.getTabContentComponent (0))) { layers->select (0); layers->showView (1); } // layer A's cutoff
        adv.refresh();
        ui::refreshModulationRings (*ed);
        save ("advanced_layers_rings.png");
        // the source focus (PS-002 R32): Velocity selected - its route's knob strong (with its handle), the other rings dim
        sed->modFocus().set ("velocity");
        save ("advanced_layers_focus.png");
        sed->modFocus().clear();
        // the knob's routes (PS-002 R33): opened from the count badge of the cutoff knob (two routes)
        {
            std::vector<ui::HostKnob*> knobs;
            ui::collectHostKnobs (*ed, knobs);
            for (auto* k : knobs)
                if (k->getParameter() != nullptr && k->getParameter()->getParameterID() == "layer.a.filter.cutoff" && k->routeBadgeShown())
                {
                    static_cast<ui::ModulationHost&> (*sed).showKnobRoutes (*k);
                    break;
                }
            save ("advanced_layers_routes_popup.png");
            sed->routePopup().close();
        }
        // About (a click on the logo); nothing is fetched (only the button does)
        sed->showAbout ([] (const juce::String&, int, int, ui::kit::FetchCancel&) { return ui::kit::FetchResponse {}; });
        save ("about.png");
        sed->aboutLauncher().close();
        // while a source is dragged: the knobs it can go to are outlined (an LFO on LAYERS; velocity on SPACE: none)
        for (const auto& [tab, source, file] : { std::tuple<int, const char*, const char*> { 0, "lfo1", "drag_hint_layers.png" }, { 3, "velocity", "drag_hint_space.png" } })
        {
            adv.tabs.setCurrentTabIndex (tab);
            adv.refresh();
            std::vector<ui::HostKnob*> knobs;
            ui::collectHostKnobs (*ed, knobs);
            for (auto* k : knobs)
                if (k->isModDestination() && k->getParameter() != nullptr)
                    k->setDragHint (proc.routeProblemFor (source, k->getParameter()->getParameterID()).isEmpty() ? 1 : 2);
            save (file);
            for (auto* k : knobs) k->setDragHint (0);
        }
        // ---- M5.1 (PS-002 R34 / R35): the numbers on the source chips, a source's routes, going to a knob
        {
            std::vector<sonoveil::mod::Route> routes;
            const auto add = [&] (const char* source, const char* destination, float amount, bool on = true) {
                if (proc.routeProblemFor (source, destination).isNotEmpty()) return;
                sonoveil::mod::Route nr;
                nr.source = source;
                nr.destination = destination;
                nr.amount = amount;
                nr.enabled = on;
                nr.bipolar = sonoveil::mod::defaultRouteBipolar (sonoveil::mod::sourceFromId (source));
                routes.push_back (nr);
            };
            add ("lfo1", "layer.a.filter.cutoff", 0.3f);
            add ("lfo1", "layer.b.filter.resonance", -0.2f);
            add ("lfo1", "space.width", 0.25f, false);
            add ("lfo1", "layer.a.level", 0.15f); // the level slider of the layer's card is no knob: Matrix only
            add ("lfo2", "layer.a.filter.cutoff", -0.25f);
            add ("lfo3", "layer.a.filter.cutoff", 0.1f, false);
            add ("velocity", "layer.a.filter.cutoff", 0.4f);
            add ("lfo4", "space.depth", 0.2f);
            proc.setModRoutes (routes);
            auto& bar = adv.sourceBar;
            const auto layersCutoff = [&] {
                adv.tabs.setCurrentTabIndex (0);
                if (auto* layers = dynamic_cast<ui::LayersPage*> (adv.tabs.getTabContentComponent (0))) { layers->select (0); layers->showView (1); }
                adv.refresh();
                ui::refreshModulationRings (*ed);
            };
            layersCutoff();
            bar.showKind (ui::modui::kindLfo);
            bar.refreshNow();
            save ("m51_chips_counts.png");
            bar.clickBadge (sonoveil::mod::lfo1);
            save ("m51_source_routes.png"); // LFO 1: four destinations, one off, one Matrix only
            ed->setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
            bar.refreshNow();
            sed->routePopup().close();
            bar.clickBadge (sonoveil::mod::lfo1);
            save ("m51_source_routes-min.png");
            sed->routePopup().close();
            ed->setSize (SonoveilAudioProcessorEditor::defaultWidth, SonoveilAudioProcessorEditor::defaultHeight);
            layersCutoff();
            bar.refreshNow();
            {
                std::vector<ui::HostKnob*> knobs;
                ui::collectHostKnobs (*ed, knobs);
                for (auto* k : knobs)
                    if (k->getParameter() != nullptr && k->getParameter()->getParameterID() == "layer.a.filter.cutoff" && k->routeBadgeShown())
                    {
                        static_cast<ui::ModulationHost&> (*sed).showKnobRoutes (*k);
                        break;
                    }
                save ("m51_knob_routes.png"); // the cutoff: four sources
                sed->routePopup().close();
            }
            // from SPACE: LFO 1's list > Go on the cutoff row: LAYERS opens and the knob is marked
            adv.tabs.setCurrentTabIndex (3);
            adv.refresh();
            sed->goToDestination ("layer.a.filter.cutoff", 0);
            adv.refresh();
            ui::refreshModulationRings (*ed);
            save ("m51_jump_highlight.png");
            sed->jumpHighlight().stop();
            // the selected source is of another group than the one shown (Velocity, while the LFOs are shown): kept in the row
            sed->modFocus().set ("velocity");
            bar.refreshNow();
            save ("m51_focus_other_group.png");
            ed->setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
            bar.refreshNow();
            save ("m51_focus_other_group-min.png");
            sed->modFocus().clear();
            ed->setSize (SonoveilAudioProcessorEditor::defaultWidth, SonoveilAudioProcessorEditor::defaultHeight);
        }
    }
    return 0;
}

// --palettes <dir>: renders the Simple page with each candidate accent into one comparison sheet.
static int writePalettes (const juce::File& dir)
{
    struct Candidate { const char* name; juce::uint32 accent, partner; };
    const Candidate candidates[] = {
        { "A  Mint (sea glass)    #7ED6B2 -> #C6E79C", 0xff7ed6b2, 0xffc6e79c },
        { "B  Rose (rose quartz)  #EBA2B8 -> #C9A6E6", 0xffeba2b8, 0xffc9a6e6 },
        { "C  Lilac               #B9A7F2 -> #E7A9D8", 0xffb9a7f2, 0xffe7a9d8 },
        { "D  Champagne gold      #E6C88A -> #EFA98E", 0xffe6c88a, 0xffefa98e },
        { "Ref  POLYBRISK orange / FMLUME cyan (current SONOVEIL #80C4E1 is too close)", 0xff80c4e1, 0xff9c9ae8 },
    };
    dir.createDirectory();
    const int w = 1200, cropH = 470, labelH = 34;
    juce::Image sheet (juce::Image::RGB, w, (int) std::size (candidates) * (cropH + labelH), true);
    juce::Graphics g (sheet);
    int y = 0;
    for (const auto& c : candidates)
    {
        ui::previewOverrideAccent (juce::Colour (c.accent), juce::Colour (c.partner));
        SonoveilAudioProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        if (auto* sed = dynamic_cast<SonoveilAudioProcessorEditor*> (ed.get())) sed->showPage (false);
        const auto image = ed->createComponentSnapshot ({ 0, 0, w, cropH }, true, 1.0f);
        g.setColour (juce::Colour (0xff0b0c12));
        g.fillRect (0, y, w, labelH);
        g.setColour (juce::Colours::white);
        g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
        g.drawText (c.name, 14, y, w - 28, labelH, juce::Justification::centredLeft);
        g.drawImageAt (image, 0, y + labelH);
        y += cropH + labelH;
    }
    juce::FileOutputStream out (dir.getChildFile ("palettes.png"));
    out.setPosition (0);
    out.truncate();
    juce::PNGImageFormat().writeImageToStream (sheet, out);
    std::printf ("wrote %s\n", dir.getChildFile ("palettes.png").getFullPathName().toRawUTF8());
    return 0;
}

// --dump-params: prints the docs/PARAMETER_IDS.md table rows from the registry.
static int dumpParams()
{
    auto str = [] (std::string_view v) { return juce::String (juce::CharPointer_UTF8 (v.data()), v.size()); };
    for (const auto& d : sonoveil::params::all())
    {
        juce::String range;
        if (d.kind == sonoveil::ParamKind::choice)
        {
            juce::StringArray items;
            for (auto c : d.choices) items.add (str (c));
            range = items.joinIntoString (" / ");
        }
        else if (d.kind == sonoveil::ParamKind::toggle) range = "Off / On";
        else range = juce::String (d.minValue, juce::exactlyEqual (d.minValue, std::floor (d.minValue)) ? 0 : 3) + " .. " + juce::String (d.maxValue, juce::exactlyEqual (d.maxValue, std::floor (d.maxValue)) ? 0 : 3)
                     + (d.isSkewed() ? " (centre " + juce::String (d.skewCentre, 3).trimCharactersAtEnd ("0").trimCharactersAtEnd (".") + ")" : juce::String());
        const juce::String def = d.kind == sonoveil::ParamKind::choice ? str (d.choices[(size_t) d.defaultValue])
                               : d.kind == sonoveil::ParamKind::toggle ? (d.defaultValue >= 0.5f ? "On" : "Off")
                               : juce::String (d.defaultValue, 3).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
        std::printf ("| `%s` | %s | %s | %s | %s | %s | %s |\n", str (d.id).toRawUTF8(), str (d.name).toRawUTF8(), range.toRawUTF8(), def.toRawUTF8(),
                     str (d.unit).toRawUTF8(), d.automatable ? "o" : "-", d.modulatable ? "o" : "-");
    }
    return 0;
}

// --dump-host-params: what a host sees of every parameter, in registration order (id, version hint, name,
// label, steps, default, automatable, discrete, and the text at five positions). Compared between builds
// to show that a change did not alter the parameter definitions (docs/PRE_RELEASE_QUALITY_REPORT.md).
static int dumpHostParams()
{
    SonoveilAudioProcessor proc;
    int index = 0;
    for (auto* base : proc.getParameters())
    {
        auto* p = dynamic_cast<juce::RangedAudioParameter*> (base);
        if (p == nullptr) { std::printf ("%d\t(not ranged)\n", index++); continue; }
        const auto& r = p->getNormalisableRange();
        juce::String line;
        line << index++ << "\t" << p->getParameterID() << "\t" << p->getVersionHint() << "\t" << p->getName (128) << "\t[" << p->getLabel() << "]\t"
             << juce::String (r.start, 6) << ".." << juce::String (r.end, 6) << " step " << juce::String (r.interval, 6) << " skew " << juce::String (r.skew, 9)
             << "\tsteps " << p->getNumSteps() << "\tdefault " << juce::String (p->getDefaultValue(), 9) << "\t" << (p->isAutomatable() ? "auto" : "noauto")
             << (p->isDiscrete() ? " discrete" : "") << (p->isBoolean() ? " bool" : "");
        for (const float n : { 0.0f, 0.25f, 0.5f, 0.75f, 1.0f }) line << "\t" << p->getText (n, 64) << " = " << juce::String (p->convertFrom0to1 (n), 9);
        std::printf ("%s\n", line.toRawUTF8());
    }
    return 0;
}

int sonoveilPresetWorker (const juce::File& root, int id, int rounds, const juce::String& sharedUuid); // Tests/PresetSafetyTests.cpp

int sonoveilPresetOp (const juce::StringArray& arguments); // Tests/PresetGuardTests.cpp

int sonoveilHostNotifyChild (const juce::String& which); // Tests/HostNotificationTests.cpp

int sonoveilUiKitDialogsChild(); // Tests/UiKitTests.cpp

#if JUCE_WINDOWS
// JUCE's log goes to the debugger only on Windows: the names of the tests and the failures go to stderr, as on macOS.
struct StderrLogger final : juce::Logger
{
    StderrLogger() { juce::Logger::setCurrentLogger (this); }
    ~StderrLogger() override { juce::Logger::setCurrentLogger (nullptr); }
    void logMessage (const juce::String& message) override { std::fprintf (stderr, "%s\n", message.toRawUTF8()); std::fflush (stderr); }
};
#endif

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; // editor tests need a MessageManager
   #if JUCE_WINDOWS
    const StderrLogger logger;
   #endif
    const auto utf8Arguments = testos::commandLineArguments (argc, argv); // (Windows: argv is in the system's code page)
    if (argc > 2 && juce::String (argv[1]) == "--preset-op")
    {
        juce::StringArray arguments;
        for (int i = 2; i < argc; ++i) arguments.add (utf8Arguments[i]);
        return sonoveilPresetOp (arguments);
    }
    if (argc > 5 && juce::String (argv[1]) == "--preset-worker")
        return sonoveilPresetWorker (juce::File (utf8Arguments[2]), std::atoi (argv[3]), std::atoi (argv[4]), utf8Arguments[5]);
    if (argc > 2 && juce::String (argv[1]) == "--hostnotify-child") return sonoveilHostNotifyChild (juce::String (argv[2]));
    if (argc > 1 && juce::String (argv[1]) == "--uikit-dialogs-child") return sonoveilUiKitDialogsChild();
    if (argc > 1 && juce::String (argv[1]) == "--dump-params") return dumpParams();
    if (argc > 1 && juce::String (argv[1]) == "--dump-host-params") return dumpHostParams();
    if (argc > 2 && juce::String (argv[1]) == "--palettes")
        return writePalettes (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]));
    if (argc > 2 && juce::String (argv[1]) == "--snapshot")
        return writeSnapshots (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]), argc > 3 ? (float) std::atof (argv[3]) : 1.0f);

    if (argc > 1 && juce::String (argv[1]) == "--list-categories") // for a run of each category in a process of its own
    {
        for (const auto& category : juce::UnitTest::getAllCategories()) std::printf ("%s\n", category.toRawUTF8());
        return 0;
    }

    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    if (argc > 1) runner.runTestsInCategory (argv[1]);
    else runner.runAllTests (0x5011);

    int failures = 0, passes = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        failures += runner.getResult (i)->failures;
        passes += runner.getResult (i)->passes;
    }
    std::printf ("\nSONOVEIL tests: %d passed, %d failed\n", passes, failures);
    return failures == 0 && passes > 0 ? 0 : 1;
}
