#include "PluginEditor.h"

#include "UI/SavePrompt.h"
#include "UI/ModAssign.h"
#include "UI/ModRoutes.h"
#include "Core/ValueText.h"

#include "Presets/PresetLibrary.h"

#include <CheebowBuildInfo.h> // version, build kind and commit (written by CMake: cheebow_product_build_info)

namespace
{
const juce::String readyText = "Ready. Hover over any control for help.";
}

ui::kit::ProductInfo SonoveilAudioProcessorEditor::productInfo (juce::AudioProcessor::WrapperType wrapper)
{
    ui::kit::ProductInfo info;
    info.id = "sonoveil";
    info.name = "SONOVEIL";
    info.version = CHEEBOW_BUILD_VERSION;
    info.kind = ui::kit::buildKindFromString (CHEEBOW_BUILD_KIND);
    info.commit = CHEEBOW_BUILD_COMMIT;
    info.format = ui::kit::formatName (wrapper);
    info.license = "GNU AGPL v3.0";
    info.copyright = juce::String (juce::CharPointer_UTF8 ("\xc2\xa9")) + " 2026 CHEEBOW";
    info.productUrl = "https://cheebow.info/AudioPlugins/sonoveil/";
    info.guideUrl = "https://github.com/cheebow/SONOVEIL/blob/main/docs/USER_GUIDE.md";
    // as THIRD_PARTY_NOTICES.md (Audio Unit is a format of macOS only: not in a build for another system)
    info.thirdParty = { { "JUCE 9", "AGPL-3.0" },
                        { "CheebowAudioKit-Shared", "AGPL-3.0+" },
                        { "VST3 SDK (Steinberg)", "MIT, in JUCE" } };
   #if JUCE_MAC
    info.thirdParty.push_back ({ "Audio Unit SDK (Apple)", "in JUCE" });
   #endif
    return info;
}

void SonoveilAudioProcessorEditor::showAbout (ui::kit::FetchFunction fetch)
{
    knobRoutes.close();
    about.show (*this, productInfo (audioProcessor.wrapperType),
                [] (juce::Graphics& g, juce::Rectangle<float> area, const ui::kit::Theme& theme) { ui::drawLogoMark (g, area, theme); }, std::move (fetch));
}

bool SonoveilAudioProcessorEditor::releaseModFocus()
{
    if (! modFocus().active()) return false;
    modFocus().clear();
    return true;
}

bool SonoveilAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    if (key != juce::KeyPress::escapeKey) return false;
    if (knobRoutes.isOpen()) // the list first (it takes Esc itself while it has the keyboard); the focus stays
    {
        knobRoutes.close();
        return true;
    }
    return releaseModFocus();
}

SonoveilAudioProcessorEditor::SonoveilAudioProcessorEditor (SonoveilAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      showKeyboard (p.wrapperType == juce::AudioProcessor::wrapperType_Standalone),
      simplePage (p, ui::sonoveilTokens()),
      advancedPage (p, ui::sonoveilTokens(), [&p] {
          // read-only listing of the current routes (editing UI: Phase 4B)
          const auto& routes = p.getModRoutes();
          if (routes.empty()) return juce::String ("No modulation routes in this sound.\nRoute editing arrives in Phase 4B; presets can already contain routes (sources: lfo1, lfo2, seq1, macros, mod wheel, aftertouch).");
          juce::String t;
          for (const auto& r : routes)
              t << juce::String (r.source) << "  >  " << juce::String (r.destination) << "   " << (r.amount >= 0 ? "+" : "") << juce::String (juce::roundToInt (r.amount * 100.0f)) << " %"
                << (r.via.empty() ? juce::String() : "   via " + juce::String (r.via)) << (r.bipolar ? "" : "   unipolar") << (r.enabled ? "" : "   (off)") << "\n";
          return t;
      }),
      browser (p, ui::sonoveilTokens())
{
    setLookAndFeel (&lookAndFeel);
    ui::setUpHeader (header, viewSwitch, p.apvts, juce::String (std::string (sonoveil::params::masterOutputGain)));
    addAndMakeVisible (header);
    addAndMakeVisible (simplePage);
    addChildComponent (advancedPage);
    addChildComponent (browser);
    browser.onClose = [this] { showBrowser (false); };
    browser.onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
    header.onSave = [this] { saveDialog(); };
    header.setOnLogoClicked ([this] { showAbout(); }); // the logo and the product name: About
    // the source focus (a state of the screen only): the rings and handles follow it at once
    modFocus().onChange = [this] {
        ui::refreshModulationRings (*this);
        advancedPage.sourceBar.refreshFocus();
    };
    if (advancedPage.assign != nullptr) advancedPage.assign->onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
    if (advancedPage.space != nullptr) advancedPage.space->onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
    if (advancedPage.modulation != nullptr) advancedPage.modulation->onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
    simplePage.space.onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
    simplePage.motion.onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
    simplePage.fx.onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
    advancedPage.sourceBar.onShowRoutes = [this] (int source, juce::Component& chip) { showSourceRoutes (source, chip); };
    simplePage.sound.onLayerClicked = [this] (int layer) { // a layer chip: open that layer in Advanced
        showPage (true);
        advancedPage.tabs.setCurrentTabIndex (0);
        if (auto* layers = dynamic_cast<ui::LayersPage*> (advancedPage.tabs.getTabContentComponent (0))) layers->select (layer);
    };
    simplePage.onAssignRequested = [this] (int source) { // a dimmed macro / XY pad: assign its targets in MACROS
        showPage (true);
        advancedPage.tabs.setCurrentTabIndex (advancedPage.tabs.getTabNames().indexOf ("MACROS"));
        if (advancedPage.assign != nullptr) advancedPage.assign->selectSource (source);
    };
    if (advancedPage.fx != nullptr) advancedPage.fx->onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
    if (advancedPage.motionPage != nullptr) advancedPage.motionPage->presets.onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
    viewSwitch.onPress = [this] (int index) { showPage (index == 1); }; // pressing the shown view again closes the browser, as before

    header.onStep = [this] (int d) { audioProcessor.stepPreset (d); };
    header.onNameClicked = [this] { showBrowser (! showingBrowser); };
    refreshPresetInfo();

    // the status line as before (a Label: 12.5 px, insets 1 / 5, the idle text dim)
    status.fontSize = 12.5f;
    status.textInsets = juce::BorderSize<int> (1, 5, 1, 5);
    status.minimumHorizontalScale = 0.0f;
    status.setIdleText (readyText);
    addAndMakeVisible (status);

    keyboardState.addListener (this);
    if (showKeyboard)
        audioProcessor.getKeyboardDisplay().start (keyboardState); // MIDI notes light the keys (shown from the timer)
    keyboard.setAvailableRange (lowestKey, highestKey);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd9dde6));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, ui::sonoveilTokens().accent.withAlpha (0.75f));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, ui::sonoveilTokens().accent.withAlpha (0.25f));
    keyboard.setWantsKeyboardFocus (false); // never play from the computer keyboard (host keeps its keys)
    bendWheel.setTooltip ("Pitch bend. Drag up or down; it springs back when released.");
    modWheel.setTooltip ("Mod wheel (MIDI CC 1). Stays where you leave it; double-click to reset.");
    bendWheel.onChange = [this] (float v) { audioProcessor.setUiPitchBend (v); };
    modWheel.onChange = [this] (float v) { audioProcessor.setUiModWheel (v); };
    for (juce::Component* c : { (juce::Component*) &keyboard, (juce::Component*) &bendWheel, (juce::Component*) &modWheel })
    {
        addChildComponent (c);
        c->setVisible (showKeyboard);
    }

    ui::kit::markAsFocusSink (*this);
    setWantsKeyboardFocus (false); // as before: the editor itself is not focused by a click (EDITOR_WANTS_KEYBOARD_FOCUS FALSE)
    focusGuard = std::make_unique<ui::kit::KeyboardFocusGuard> (*this, *this);

    setResizable (true, true);
    // Standalone: the keyboard strip is added below, so the pages keep the plug-in's size (Phase 7 UI)
    const int extra = showKeyboard ? keyboardHeight : 0;
    setResizeLimits (minWidth, minHeight + extra, defaultWidth * 2, defaultHeight * 2 + extra);
    setSize (defaultWidth, defaultHeight + extra);
    startTimerHz (30);
}

SonoveilAudioProcessorEditor::~SonoveilAudioProcessorEditor()
{
    stopTimer();
    if (showKeyboard)
        audioProcessor.getKeyboardDisplay().stop (keyboardState);
    keyboardState.allNotesOff (0); // keys may still be held on screen when the window closes
    audioProcessor.setUiPitchBend (0.0f);
    audioProcessor.monitorMono.store (false); // MONO is a listening aid of the open editor: never left on for a bounce
    keyboardState.removeListener (this);
    setLookAndFeel (nullptr);
}

void SonoveilAudioProcessorEditor::showPage (bool advanced)
{
    showingAdvanced = advanced;
    if (! advanced) modFocus().clear(); // the chips that select a source are Advanced's
    viewSwitch.setSelectedIndex (advanced ? 1 : 0);
    showBrowser (false);
}

void SonoveilAudioProcessorEditor::showBrowser (bool show)
{
    knobRoutes.close();
    if (showingBrowser && ! show) browser.closing();
    showingBrowser = show;
    header.setPresetMenuOpen (show);
    browser.setVisible (show);
    simplePage.setVisible (! show && ! showingAdvanced);
    advancedPage.setVisible (! show && showingAdvanced);
    if (show) browser.open();
}

void SonoveilAudioProcessorEditor::saveDialog()
{
    juce::Component::SafePointer<SonoveilAudioProcessorEditor> safe (this);
    dialogs.askText ("Save Preset", "Saved to your user preset folder. Factory presets are never overwritten.", audioProcessor.getCurrentPresetName(), "Save", "Cancel",
                     [safe] (const juce::String& text) {
        const auto name = text.trim();
        if (safe == nullptr || name.isEmpty()) return;
        ui::saveWithOverwriteCheck (safe->dialogs, safe->audioProcessor, name, sonoveil::presets::Kind::fullSound,
            [safe, name] (const juce::String* revision) { return safe != nullptr ? safe->audioProcessor.saveUserPreset (name, sonoveil::presets::Kind::fullSound, revision) : juce::String(); },
            [safe, name] (const juce::String& error, bool cancelled) {
                if (safe == nullptr) return;
                if (! cancelled) safe->setStatus (error.isEmpty() ? "Saved \"" + name + "\"." : "Save failed: " + error, error.isNotEmpty());
                if (safe->browser.isVisible()) safe->browser.libraryChanged(); // the library was rescanned: the browser's rows point into it
            });
        if (safe != nullptr && safe->browser.isVisible()) safe->browser.libraryChanged(); // (also while the question is open)
    }, "Name");
}

void SonoveilAudioProcessorEditor::paint (juce::Graphics& g) { g.fillAll (ui::col::bg); }

void SonoveilAudioProcessorEditor::resized()
{
    auto r = getLocalBounds();
    header.setBounds (r.removeFromTop (ui::Header::height));
    if (showKeyboard)
    {
        auto strip = r.removeFromBottom (keyboardHeight);
        auto wheels = strip.removeFromLeft (wheelAreaWidth).reduced (5, 2);
        bendWheel.setBounds (wheels.removeFromLeft (wheelWidth));
        wheels.removeFromLeft (6);
        modWheel.setBounds (wheels.removeFromLeft (wheelWidth));
        keyboard.setKeyWidth ((float) strip.getWidth() / (float) whiteKeys); // 88 keys fill the strip
        keyboard.setBounds (strip);
    }
    status.setBounds (r.removeFromBottom (18).reduced (14, 0));
    simplePage.setBounds (r);
    advancedPage.setBounds (r);
    browser.setBounds (r);
}

void SonoveilAudioProcessorEditor::setStatus (const juce::String& text, bool error)
{
    // as before: a message in the text colour for 5 s, an error in red with "! " for 30 s, then the idle text
    if (error) status.show ("! " + text, ui::kit::StatusLine::Tone::error, 30000);
    else status.show (text, ui::kit::StatusLine::Tone::info, 5000);
}

juce::String SonoveilAudioProcessorEditor::assignModulation (const juce::String& sourceId, const juce::String& paramId)
{
    const int s = sonoveil::mod::sourceFromId (sourceId.toStdString());
    const auto name = s >= 0 ? ui::modui::sourceName (audioProcessor, s) : sourceId;
    const auto dest = ui::destinationName (paramId.toStdString());
    // an invalid combination makes no route (PS-002 R18): say why
    auto error = audioProcessor.routeProblemFor (sourceId, paramId);
    if (error.isEmpty()) error = audioProcessor.addModRoute (sourceId, paramId);
    if (error.isNotEmpty()) setStatus ("Not assigned: " + error, true);
    else setStatus (name + " > " + dest + " (25 %). Right-click the knob to change or remove it; Undo takes it back.", false);
    return error;
}

ui::ModulationHost::Ring SonoveilAudioProcessorEditor::modulationRing (const juce::String& paramId)
{
    Ring ring;
    const auto range = audioProcessor.modulationRange (paramId);
    ring.lo = range.first;
    ring.hi = range.second;
    const auto id = paramId.toStdString();
    for (const auto& r : audioProcessor.getModRoutes())
    {
        if (! r.enabled || r.destination != id || ! audioProcessor.routeIsPoly (r)) continue;
        ring.hasPoly = true;
        const float a = r.amount;
        if (r.bipolar) { ring.polyLo -= std::abs (a); ring.polyHi += std::abs (a); }
        else if (a >= 0.0f) ring.polyHi += a;
        else ring.polyLo += a;
    }
    // the selected source's part of the range (the source focus, PS-002 R32), as modulationRange adds the whole
    if (modFocus().active())
    {
        const auto selected = modFocus().source().toStdString();
        for (const auto& r : audioProcessor.getModRoutes())
        {
            if (! r.enabled || r.destination != id || r.source != selected) continue;
            ring.focused = true;
            const float a = r.amount;
            if (r.bipolar) { ring.focusLo -= std::abs (a); ring.focusHi += std::abs (a); }
            else if (a >= 0.0f) ring.focusHi += a;
            else ring.focusLo += a;
        }
    }
    return ring;
}

std::vector<ui::ModulationHost::Handle> SonoveilAudioProcessorEditor::modulationHandles (const juce::String& paramId)
{
    // All: the handle of a knob's only enabled route (several: the count badge, no stacked handles). A source selected:
    // the handles of its enabled routes only (the series' rule, PS-002 R32)
    std::vector<ui::kit::ModKnobRoute> enabled;
    const auto id = paramId.toStdString();
    const auto& routes = audioProcessor.getModRoutes();
    for (size_t i = 0; i < routes.size(); ++i)
        if (routes[i].enabled && routes[i].destination == id) enabled.push_back ({ (int) i, juce::String (routes[i].source), routes[i].amount });
    std::vector<Handle> out;
    for (const auto& h : ui::kit::visibleHandles (enabled, modFocus())) out.push_back ({ h.route, h.amount });
    return out;
}

int SonoveilAudioProcessorEditor::modulationRouteCount (const juce::String& paramId)
{
    int count = 0;
    const auto id = paramId.toStdString();
    for (const auto& r : audioProcessor.getModRoutes()) count += r.destination == id ? 1 : 0;
    return count;
}

ui::kit::ModRoutePopup::Callbacks SonoveilAudioProcessorEditor::routeListCallbacks (std::function<bool (const sonoveil::mod::Route&)> belongs)
{
    // The editing of a list of routes (a knob's or a source's), by the routes' positions in the route list: a row changes
    // that route only, also when the same source goes to the same knob twice. The rows are read again after every edit
    // (a removal moves the later routes up); an edit of a row that is not the list's route any more does nothing.
    juce::Component::SafePointer<SonoveilAudioProcessorEditor> safe (this);
    ui::kit::ModRoutePopup::Callbacks c;
    // Amount: the ring handles' path (the whole drag, or one typed value, is one undo step)
    c.beginAmount = [safe, belongs] (int route) {
        if (safe == nullptr) return;
        const auto& routes = safe->audioProcessor.getModRoutes();
        if (route < 0 || route >= (int) routes.size() || ! belongs (routes[(size_t) route])) return;
        safe->beginHandleDrag (juce::String (routes[(size_t) route].destination), route);
    };
    c.setAmount = [safe] (int route, float amount) {
        if (safe != nullptr && safe->handleDragIndex == route) safe->setHandleAmount (juce::String (safe->handleDragRoute.destination), route, amount);
    };
    c.endAmount = [safe] (int, float) { if (safe != nullptr) safe->endHandleDrag(); };
    // polarity, on / off, remove: one undo step each
    const auto edit = [safe, belongs] (int route, const std::function<void (std::vector<sonoveil::mod::Route>&)>& change) {
        if (safe == nullptr) return;
        auto routes = safe->audioProcessor.getModRoutes();
        if (route < 0 || route >= (int) routes.size() || ! belongs (routes[(size_t) route])) return; // not this list's route any more
        change (routes);
        if (const auto e = safe->audioProcessor.editModRoutes (std::move (routes)); e.isNotEmpty()) safe->setStatus ("Route not changed: " + e, true);
        ui::refreshModulationRings (*safe);
    };
    c.setBipolar = [edit] (int route, bool bipolar) { edit (route, [route, bipolar] (auto& rs) { rs[(size_t) route].bipolar = bipolar; }); };
    c.setOn = [edit] (int route, bool on) { edit (route, [route, on] (auto& rs) { rs[(size_t) route].enabled = on; }); };
    c.remove = [edit] (int route) { edit (route, [route] (auto& rs) { rs.erase (rs.begin() + route); }); };
    c.showInMatrix = [safe] (int route) { if (safe != nullptr) safe->showRoute (route); };
    return c;
}

ui::kit::ModRoutePopup::Callbacks SonoveilAudioProcessorEditor::knobRouteCallbacks (const juce::String& paramId)
{
    // Every route to the knob (off ones too, whatever source is selected)
    juce::Component::SafePointer<SonoveilAudioProcessorEditor> safe (this);
    const auto id = paramId.toStdString();
    auto c = routeListCallbacks ([id] (const sonoveil::mod::Route& r) { return r.destination == id; });
    c.rows = [safe, id] {
        std::vector<ui::kit::ModRouteRow> rows;
        if (safe == nullptr) return rows;
        const auto& routes = safe->audioProcessor.getModRoutes();
        for (size_t i = 0; i < routes.size(); ++i)
        {
            const auto& r = routes[i];
            if (r.destination != id) continue;
            const int s = sonoveil::mod::sourceFromId (r.source);
            rows.push_back ({ (int) i, s >= 0 ? ui::modui::sourceName (safe->audioProcessor, s) : juce::String (r.source), r.amount, r.enabled, true, r.bipolar,
                              ui::sonoveilTokens().accentPartner });
        }
        return rows;
    };
    return c;
}

void SonoveilAudioProcessorEditor::showKnobRoutes (ui::HostKnob& knob)
{
    if (knob.getParameter() == nullptr) return;
    const auto id = knob.getParameter()->getParameterID();
    knobRoutes.show (*this, getLocalArea (&knob, knob.getLocalBounds()), ui::destinationName (id.toStdString()), knobRouteCallbacks (id));
}

ui::kit::ModRoutePopup::Callbacks SonoveilAudioProcessorEditor::sourceRouteCallbacks (int source)
{
    // Every route the source is in: as the source, or as the Via of another source's route (said under the name).
    // A row is a destination with where its knob is; a destination without a knob to show says "Matrix only" and has
    // the Matrix button only.
    juce::Component::SafePointer<SonoveilAudioProcessorEditor> safe (this);
    const std::string sid (sonoveil::mod::sourceId (source));
    auto c = routeListCallbacks ([sid] (const sonoveil::mod::Route& r) { return r.source == sid || r.via == sid; });
    c.rows = [safe, sid] {
        std::vector<ui::kit::ModRouteRow> rows;
        if (safe == nullptr) return rows;
        const auto& routes = safe->audioProcessor.getModRoutes();
        for (size_t i = 0; i < routes.size(); ++i)
        {
            const auto& r = routes[i];
            if (r.source != sid && r.via != sid) continue;
            ui::kit::ModRouteRow row { (int) i, ui::destinationName (r.destination), r.amount, r.enabled, true, r.bipolar, ui::sonoveilTokens().accentPartner };
            const auto id = juce::String (r.destination);
            row.canGoTo = safe->advancedPage.hasKnobFor (id);
            row.detail = safe->advancedPage.placeOf (id);
            if (r.source != sid) // the source is this route's Via: the route is another source's
            {
                const int other = sonoveil::mod::sourceFromId (r.source);
                row.detail = "Via of " + (other >= 0 ? ui::modui::shortSourceName (safe->audioProcessor, other) : juce::String (r.source)) + " - " + row.detail;
            }
            rows.push_back (row);
        }
        return rows;
    };
    c.goTo = [safe] (int route) {
        if (safe == nullptr) return;
        const auto& routes = safe->audioProcessor.getModRoutes();
        if (route >= 0 && route < (int) routes.size()) safe->goToDestination (juce::String (routes[(size_t) route].destination), route);
    };
    return c;
}

void SonoveilAudioProcessorEditor::showSourceRoutes (int source, juce::Component& chip)
{
    if (source < 0 || source >= sonoveil::mod::numSources) return;
    knobRoutes.show (*this, getLocalArea (&chip, chip.getLocalBounds()), ui::modui::sourceName (audioProcessor, source), sourceRouteCallbacks (source));
}

bool SonoveilAudioProcessorEditor::goToDestination (const juce::String& paramId, int route)
{
    // what is shown only: the tab, the layer, the sub-view, the slot. No parameter and nothing of the sound changes, and
    // the selected source stays selected
    knobRoutes.close();
    showPage (true);
    if (auto* knob = advancedPage.revealKnob (paramId))
    {
        resized(); // the page that was opened is laid out before the knob is marked
        jump.flash (*knob, ui::sonoveilTokens().accentPartner);
        setStatus (ui::destinationName (paramId.toStdString()) + ": shown in " + advancedPage.placeOf (paramId), false);
        return true;
    }
    if (route >= 0)
    {
        showRoute (route);
        setStatus (ui::destinationName (paramId.toStdString()) + " has no knob on screen now: its route is shown here instead", false);
    }
    return false;
}

juce::String SonoveilAudioProcessorEditor::handleText (const juce::String& paramId, int route)
{
    const auto& routes = audioProcessor.getModRoutes();
    if (route < 0 || route >= (int) routes.size() || routes[(size_t) route].destination != paramId.toStdString()) return {};
    const auto& r = routes[(size_t) route];
    const int s = sonoveil::mod::sourceFromId (r.source);
    const auto* d = sonoveil::params::find (r.destination);
    const int pct = juce::roundToInt (r.amount * 100.0f);
    return "Route " + juce::String (route + 1) + ": " + (s >= 0 ? juce::String (sonoveil::mod::sourceName (s).data(), sonoveil::mod::sourceName (s).size()) : juce::String (r.source))
         + " > " + (d != nullptr ? juce::String (d->name.data(), d->name.size()) : paramId) + " " + (pct > 0 ? "+" : "") + juce::String (pct) + " %";
}

void SonoveilAudioProcessorEditor::beginHandleDrag (const juce::String& paramId, int route)
{
    const auto& routes = audioProcessor.getModRoutes();
    if (route < 0 || route >= (int) routes.size() || routes[(size_t) route].destination != paramId.toStdString()) return;
    handleDragRoute = routes[(size_t) route];
    handleDragIndex = route;
    audioProcessor.beginModRouteDrag();
}

void SonoveilAudioProcessorEditor::setHandleAmount (const juce::String& paramId, int route, float amount)
{
    auto routes = audioProcessor.getModRoutes();
    // another entrance changed the list under the mouse: the route is not the one grabbed any more
    if (route != handleDragIndex || route < 0 || route >= (int) routes.size() || routes[(size_t) route].source != handleDragRoute.source
        || routes[(size_t) route].destination != paramId.toStdString())
        return;
    routes[(size_t) route].amount = juce::jlimit (-1.0f, 1.0f, amount);
    if (const auto error = audioProcessor.dragModRoutes (std::move (routes)); error.isNotEmpty())
    {
        setStatus ("Route not changed: " + error, true);
        return;
    }
    ui::refreshModulationRings (*this);
    setStatus (handleText (paramId, route), false);
}

void SonoveilAudioProcessorEditor::endHandleDrag()
{
    if (handleDragIndex < 0) return;
    handleDragIndex = -1;
    audioProcessor.endModRouteDrag();
    ui::refreshModulationRings (*this);
}

juce::String SonoveilAudioProcessorEditor::modulationSummary (const juce::String& paramId)
{
    auto text = audioProcessor.modulationSummary (paramId);
    if (text.isEmpty()) return text;
    if (modulationRing (paramId).hasPoly)
    {
        const int note = audioProcessor.getMeterVoiceNote();
        text << "\nThe dot shows " << (note >= 0 ? "the newest note (" + ui::modui::noteName (note) + ")" : juce::String ("no note (none is playing)"));
    }
    return text;
}

void SonoveilAudioProcessorEditor::updateMeterClock (juce::uint32 nowMs)
{
    // the first look only takes the count: blocks counted before the editor opened are not "the audio runs now"
    meterClock.observe (audioProcessor.getMeterBlocks(), nowMs);
}

bool SonoveilAudioProcessorEditor::metersFresh() const
{
    // the audio thread wrote the meters within the last half second (else: no audio, nothing to show)
    return meterClock.audioRunning();
}

bool SonoveilAudioProcessorEditor::modulationNoteSounds() { return audioProcessor.activeVoices.load (std::memory_order_relaxed) > 0; }

std::optional<float> SonoveilAudioProcessorEditor::modulationLive (const juce::String& paramId)
{
    if (! metersFresh()) return std::nullopt;
    const auto index = sonoveil::params::indexOf (paramId.toStdString());
    if (! index) return std::nullopt;
    return audioProcessor.getEffectiveNormalised ((int) *index);
}

void SonoveilAudioProcessorEditor::dragOver (const juce::String& sourceId, const juce::String& paramId, const juce::String& problem)
{
    const int s = sonoveil::mod::sourceFromId (sourceId.toStdString());
    const auto name = s >= 0 ? ui::modui::sourceName (audioProcessor, s) : sourceId;
    if (problem.isEmpty()) status.show ("Drop: " + name + " > " + ui::destinationName (paramId.toStdString()) + " (25 %)", ui::kit::StatusLine::Tone::info, 3000);
    else status.show ("! " + name + " cannot go here: " + problem, ui::kit::StatusLine::Tone::error, 4000);
}

void SonoveilAudioProcessorEditor::refreshDragHints()
{
    juce::String dragged;
    if (isDragAndDropActive()) dragged = ui::kit::modSourceDrag::sourceKey (getCurrentDragDescription(), ui::modSourceDragPrefix).value_or (juce::String());
    if (dragged == hintedDrag) return;
    hintedDrag = dragged;
    std::vector<ui::HostKnob*> knobs;
    ui::collectHostKnobs (*this, knobs);
    for (auto* k : knobs)
    {
        if (dragged.isEmpty() || ! k->isModDestination() || ! k->isShowing() || k->getParameter() == nullptr) { k->setDragHint (0); continue; }
        k->setDragHint (audioProcessor.routeProblemFor (dragged, k->getParameter()->getParameterID()).isEmpty() ? 1 : 2);
    }
}

void SonoveilAudioProcessorEditor::showRoute (int index)
{
    const auto& routes = audioProcessor.getModRoutes();
    if (index < 0 || index >= (int) routes.size()) return;
    const int s = sonoveil::mod::sourceFromId (routes[(size_t) index].source);
    showPage (true);
    advancedPage.showRoute (index, s >= 0 && ! sonoveil::mod::isModulator (s));
}

juce::PopupMenu SonoveilAudioProcessorEditor::buildKnobMenu (ui::HostKnob& knob)
{
    namespace m = sonoveil::mod;
    juce::PopupMenu menu;
    auto* param = knob.getParameter();
    if (param == nullptr) return menu;
    const auto id = param->getParameterID();
    menu.addSectionHeader (param->getName (64));
    menu.addItem (kmReset, "Reset to default", knob.slider.onReset != nullptr);
    menu.addItem (kmType, "Type a value...");
    const auto& routes = audioProcessor.getModRoutes();
    auto routeMenu = [&] (int i, bool macroLike) {
        const auto& r = routes[(size_t) i];
        const int base = kmRouteBase + i * kmRouteStride;
        juce::PopupMenu sub;
        sub.addSectionHeader ("Amount");
        for (int a = 0; a < 8; ++a)
            sub.addItem (base + raAmount0 + a, ui::modui::amountText (menuAmounts[a]), true, std::abs (r.amount - menuAmounts[a]) < 0.0005f);
        sub.addItem (base + raAmountTyped, "Type an amount...  (now " + ui::modui::amountText (r.amount) + ")");
        sub.addSectionHeader ("Polarity");
        sub.addItem (base + raUni, "Uni (one way from the knob)", true, ! r.bipolar);
        sub.addItem (base + raBi, "Bi (both ways around the knob)", true, r.bipolar);
        sub.addSeparator();
        sub.addItem (base + raToggle, "On", true, r.enabled);
        sub.addItem (base + raRemove, "Remove");
        sub.addItem (base + raShow, macroLike ? "Show in MACROS" : "Show in the Matrix");
        const int s = m::sourceFromId (r.source);
        juce::String label = (s >= 0 ? ui::modui::sourceName (audioProcessor, s) : juce::String (r.source)) + "   " + ui::modui::amountText (r.amount);
        if (! r.via.empty()) { const int v = m::sourceFromId (r.via); label << "  x " << (v >= 0 ? ui::modui::shortSourceName (audioProcessor, v) : juce::String (r.via)); }
        if (r.enabled && audioProcessor.routeIsPoly (r)) label << "   (each note)";
        if (const auto problem = audioProcessor.routeProblem (i); problem.isNotEmpty()) label << "   (" << problem << ")";
        menu.addSubMenu (label, sub);
    };
    // macro assignments and the other modulation: the same routes (one list), shown in two groups (PS-002 R22)
    for (const bool macros : { true, false })
    {
        std::vector<int> mine;
        for (int i = 0; i < (int) routes.size(); ++i)
        {
            if (routes[(size_t) i].destination != id.toStdString()) continue;
            const int s = m::sourceFromId (routes[(size_t) i].source);
            const bool macroLike = s >= 0 && ! m::isModulator (s);
            if (macroLike == macros) mine.push_back (i);
        }
        menu.addSectionHeader (macros ? "Macros, XY and played sources" : "Modulators (LFO, MSEG, ...)");
        if (mine.empty()) menu.addItem (-1, "None", false, false);
        for (int i : mine) routeMenu (i, macros);
    }
    menu.addSeparator();
    juce::PopupMenu add;
    for (int k = 0; k < ui::modui::numKinds; ++k)
    {
        juce::PopupMenu sub;
        for (int s : ui::modui::sourcesOf (k))
        {
            const auto problem = audioProcessor.routeProblemFor (juce::String (std::string (m::sourceId (s))), id);
            juce::String text = ui::modui::sourceName (audioProcessor, s);
            if (problem.isNotEmpty()) text << "   (" << (problem.contains ("per note") ? juce::String ("per note: not for this knob") : problem.contains ("loop") ? juce::String ("would make a loop") : problem) << ")";
            sub.addItem (kmAddBase + s, text, problem.isEmpty());
        }
        add.addSubMenu (ui::modui::kindName (k), sub);
    }
    menu.addSubMenu ("Add modulation", add);
    int count = 0;
    for (const auto& r : routes) count += r.destination == id.toStdString() ? 1 : 0;
    menu.addItem (kmShowAll, "Show this knob's routes in the Matrix" + (count > 0 ? " (" + juce::String (count) + ")" : juce::String()), count > 0);
    return menu;
}

void SonoveilAudioProcessorEditor::applyKnobMenu (ui::HostKnob& knob, int item)
{
    namespace m = sonoveil::mod;
    auto* param = knob.getParameter();
    if (item <= 0 || param == nullptr) return;
    const auto id = param->getParameterID();
    if (item == kmReset) { if (knob.slider.onReset) knob.slider.onReset(); return; }
    if (item == kmType) { knob.slider.showTextBox(); return; }
    if (item == kmShowAll)
    {
        showPage (true);
        advancedPage.tabs.setCurrentTabIndex (1);
        if (advancedPage.modulation != nullptr) advancedPage.modulation->showDestination (id);
        return;
    }
    if (item >= kmAddBase)
    {
        assignModulation (juce::String (std::string (m::sourceId (item - kmAddBase))), id);
        return;
    }
    const int i = (item - kmRouteBase) / kmRouteStride, action = (item - kmRouteBase) % kmRouteStride;
    auto routes = audioProcessor.getModRoutes();
    if (i < 0 || i >= (int) routes.size() || routes[(size_t) i].destination != id.toStdString()) return;
    auto& r = routes[(size_t) i];
    if (action == raShow) { showRoute (i); return; }
    if (action == raAmountTyped)
    {
        juce::Component::SafePointer<SonoveilAudioProcessorEditor> safe (this);
        const auto paramId = id;
        dialogs.askText ("Route amount", "Amount in % (-100 to 100): how far the full swing of the source moves this knob.",
                         juce::String (r.amount * 100.0f, 1), "Set", "Cancel", [safe, i, paramId] (const juce::String& text) {
            if (safe == nullptr) return;
            const auto v = sonoveil::parseDecimalNumber (text.trim().trimCharactersAtEnd ("% ").toStdString());
            auto rs = safe->audioProcessor.getModRoutes();
            if (! v || i >= (int) rs.size() || rs[(size_t) i].destination != paramId.toStdString()) return;
            rs[(size_t) i].amount = juce::jlimit (-1.0f, 1.0f, (float) *v / 100.0f);
            if (const auto e = safe->audioProcessor.editModRoutes (rs); e.isNotEmpty()) safe->setStatus ("Route not changed: " + e, true);
        }, "Amount");
        return;
    }
    if (action >= raAmount0 && action < raAmount0 + 8) r.amount = menuAmounts[action - raAmount0];
    else if (action == raUni) r.bipolar = false;
    else if (action == raBi) r.bipolar = true;
    else if (action == raToggle) r.enabled = ! r.enabled;
    else if (action == raRemove) routes.erase (routes.begin() + i);
    else return;
    if (const auto e = audioProcessor.editModRoutes (routes); e.isNotEmpty()) setStatus ("Route not changed: " + e, true);
    knob.refreshModulation();
}

void SonoveilAudioProcessorEditor::showKnobMenu (ui::HostKnob& knob)
{
    juce::Component::SafePointer<ui::HostKnob> safe (&knob);
    juce::Component::SafePointer<SonoveilAudioProcessorEditor> self (this);
    ui::kit::showMenu (buildKnobMenu (knob), knob, [safe, self] (int result) {
        if (safe != nullptr && self != nullptr) self->applyKnobMenu (*safe, result);
    }, juce::PopupMenu::Options().withTargetComponent (&knob.slider));
}

void SonoveilAudioProcessorEditor::showMidiOnKeyboard()
{
    if (! showKeyboard) return;
    audioProcessor.getKeyboardDisplay().show (keyboardState);
    float v = 0.0f;
    if (audioProcessor.takeMidiPitchBend (v)) bendWheel.setDisplayValue (v); // (does not send the value back)
    if (audioProcessor.takeMidiModWheel (v)) modWheel.setDisplayValue (v);
}

void SonoveilAudioProcessorEditor::timerCallback()
{
    showMidiOnKeyboard(); // also while hidden: the keys must not show stale notes when the window comes back
    if (! isShowing()) return; // meters only while visible (SPEC §11)
    if (audioProcessor.presetGeneration.load() != seenPresetGeneration) refreshPresetInfo();
    header.setDirty (audioProcessor.isPresetDirty());
    if (advancedPage.isVisible()) advancedPage.refresh();
    // rings and "Modulation:" tooltips: at once when the routes change, and twice a second for knobs that
    // were not in the tree then (another tab) or were created since (an FX slot, an engine editor)
    updateMeterClock (juce::Time::getMillisecondCounter());
    if (const int rv = audioProcessor.routesVersion.load(); rv != seenRoutesVersion || ++ringTicks >= 15)
    {
        seenRoutesVersion = rv;
        ringTicks = 0;
        std::vector<ui::HostKnob*> knobs;
        ui::collectHostKnobs (*this, knobs);
        modulatedKnobs.clear();
        for (auto* k : knobs)
        {
            k->refreshModulation();
            if (k->isModulated()) modulatedKnobs.emplace_back (k);
        }
        simplePage.refreshAssigned (audioProcessor.getModRoutes());
    }
    else
        for (auto& k : modulatedKnobs) // the live dots (PS-002 R20 / R21), only the knobs with routes that show
            if (k != nullptr && k->isShowing()) k->refreshLive();
    refreshDragHints();
    if (simplePage.isVisible()) { simplePage.space.refresh(); simplePage.motion.refresh(); simplePage.fx.refresh(); }
    header.setMeter (audioProcessor.getPeak (0), audioProcessor.getPeak (1));

    // a rejected state, or one loaded with something left out / switched off
    if (audioProcessor.getLastStateMessage() != shownStateMessage)
    {
        shownStateMessage = audioProcessor.getLastStateMessage();
        if (audioProcessor.lastStateWasRejected()) setStatus (shownStateMessage + ". The current settings were kept.", true);
        else if (shownStateMessage.isNotEmpty()) setStatus ("Loaded with changes: " + shownStateMessage + ".", true);
    }
}

void SonoveilAudioProcessorEditor::refreshPresetInfo()
{
    seenPresetGeneration = audioProcessor.presetGeneration.load();
    header.setPresetName (audioProcessor.getCurrentPresetName());
    // Info line as in POLYBRISK / FMLUME: tags, then the description. Whether a sound was listened to is
    // recorded in the preset file ("status") and docs/PRESET_REVIEW.md, not shown (user, 2026-11-29, D-063).
    const auto& p = audioProcessor.getCurrentSound();
    juce::String first = sonoveil::presets::tagSummary (p);
    if (p.familyName.isNotEmpty()) first << "  |  " << p.familyName << (p.variantRole.isNotEmpty() ? " (" + p.variantRole + ")" : "");
    simplePage.setInfo (first, p.description);
    simplePage.setNames (p);
    simplePage.refreshAssigned (audioProcessor.getModRoutes());
}

// Keys played on screen. A key lit for a MIDI note (KeyboardDisplayFeed::show) is not played again.
void SonoveilAudioProcessorEditor::handleNoteOn (juce::MidiKeyboardState*, int channel, int note, float velocity)
{
    auto& display = audioProcessor.getKeyboardDisplay();
    if (display.isShowing()) return;
    display.screenKeyDown (channel, note);
    audioProcessor.pushUiNote (note, velocity, true);
}

void SonoveilAudioProcessorEditor::handleNoteOff (juce::MidiKeyboardState*, int channel, int note, float)
{
    auto& display = audioProcessor.getKeyboardDisplay();
    if (display.isShowing()) return;
    display.screenKeyUp (channel, note);
    audioProcessor.pushUiNote (note, 0.0f, false);
}
