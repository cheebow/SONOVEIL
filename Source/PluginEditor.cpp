#include "PluginEditor.h"

#include "UI/SavePrompt.h"

#include "Presets/PresetLibrary.h"

namespace
{
const juce::String readyText = "Ready. Hover over any control for help.";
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
    if (advancedPage.assign != nullptr) advancedPage.assign->onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
    if (advancedPage.space != nullptr) advancedPage.space->onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
    if (advancedPage.modulation != nullptr) advancedPage.modulation->onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
    simplePage.space.onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
    simplePage.motion.onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
    simplePage.fx.onStatus = [this] (const juce::String& t, bool e) { setStatus (t, e); };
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
    viewSwitch.setSelectedIndex (advanced ? 1 : 0);
    showBrowser (false);
}

void SonoveilAudioProcessorEditor::showBrowser (bool show)
{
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
    const auto error = audioProcessor.addModRoute (sourceId, paramId);
    const int s = sonoveil::mod::sourceFromId (sourceId.toStdString());
    const auto name = s >= 0 ? juce::String (std::string (sonoveil::mod::sourceName (s))) : sourceId;
    if (error.isNotEmpty()) setStatus ("Not assigned: " + error, true);
    else setStatus (name + " assigned to " + paramId + " (25 %). Edit the amount in MODULATION > Matrix; Undo removes it.", false);
    return error;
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
    if (const int rv = audioProcessor.routesVersion.load(); rv != seenRoutesVersion || ++ringTicks >= 15)
    {
        seenRoutesVersion = rv;
        ringTicks = 0;
        ui::refreshModulationRings (*this);
        simplePage.refreshAssigned (audioProcessor.getModRoutes());
    }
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
