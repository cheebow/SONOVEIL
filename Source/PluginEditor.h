// SONOVEIL editor (Phase 0). Layout follows FMLUME / POLYBRISK: header, page, status line and, in
// the Standalone only, the on-screen keyboard strip with BEND / MOD wheels (as in POLYBRISK).
// Default 1200x800, minimum 1000x650 (SPEC §11).
// Switching Simple / Advanced or resizing never touches processor state (UI_GUIDELINES §4).
#pragma once

#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "UI/Common/Header.h"

#include <cheebow/audio/ui/About.h>
#include <cheebow/audio/ui/Focus.h>
#include "UI/Browser.h"
#include "UI/Pages.h"

class SonoveilAudioProcessorEditor final : public juce::AudioProcessorEditor,
                                           public juce::DragAndDropContainer,
                                           public ui::ModulationHost,
                                           private juce::Timer,
                                           private juce::MidiKeyboardState::Listener
{
public:
    explicit SonoveilAudioProcessorEditor (SonoveilAudioProcessor&);
    ~SonoveilAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    // Esc closes the list of routes when one is open, else releases the source focus (taken only then; every other key
    // is the host's).
    bool keyPressed (const juce::KeyPress&) override;
    bool releaseModFocus();

    // About (a click on the logo / the product name): version, build kind (Release / Trial / Dev), format, licence, links
    // and the update check, which talks to the network only when its button is pressed.
    static ui::kit::ProductInfo productInfo (juce::AudioProcessor::WrapperType);
    void showAbout (ui::kit::FetchFunction fetch = ui::kit::fetchHttps);
    ui::kit::AboutLauncher& aboutLauncher() noexcept { return about; }

    static constexpr int defaultWidth = 1200, defaultHeight = 800;
    static constexpr int minWidth = 1000, minHeight = 650;

    // For tests / snapshots.
    ui::kit::DialogOwner& getDialogs() { return dialogs; }
    ui::kit::StatusLine& getStatusLine() { return status; }
    ui::Header& getHeader() { return header; }
    ui::kit::SegmentedControl& getViewSwitch() { return viewSwitch; }
    const ui::kit::KeyboardFocusGuard* getFocusGuard() const { return focusGuard.get(); }
    bool isAdvancedVisible() const { return advancedPage.isVisible(); }
    void showPage (bool advanced);
    bool isBrowserVisible() const { return browser.isVisible(); }
    ui::PresetBrowser& getBrowser() { return browser; }
    bool isKeyboardShown() const { return showKeyboard; }
    juce::MidiKeyboardState& getKeyboardState() { return keyboardState; } // tests
    // MIDI notes and wheels -> the keyboard strip (from the timer; tests call it instead of a message loop)
    void showMidiOnKeyboard();
    void showBrowser (bool show); // public for the UI snapshots
    ui::AdvancedPage& getAdvancedPage() { return advancedPage; }
    ui::SimplePage& getSimplePage() { return simplePage; }

private:
    void timerCallback() override;
    void setStatus (const juce::String& text, bool error);
    // ui::ModulationHost (drag a source onto a knob, rings, tooltips, the knobs' menu; D-090)
    juce::String assignModulation (const juce::String& sourceId, const juce::String& paramId) override;
    Ring modulationRing (const juce::String& paramId) override;
    juce::String modulationSummary (const juce::String& paramId) override;
    std::optional<float> modulationLive (const juce::String& paramId) override;
    juce::String dropProblem (const juce::String& sourceId, const juce::String& paramId) override { return audioProcessor.routeProblemFor (sourceId, paramId); }
    void dragOver (const juce::String& sourceId, const juce::String& paramId, const juce::String& problem) override;
public:
    void showKnobMenu (ui::HostKnob& knob) override;
    // Every route of the knob, to edit (the count badge on a knob with two or more routes; PS-002 R33).
    int modulationRouteCount (const juce::String& paramId) override;
    void showKnobRoutes (ui::HostKnob& knob) override;
    ui::kit::ModRoutePopup::Callbacks knobRouteCallbacks (const juce::String& paramId);
    ui::kit::ModRoutePopupLauncher& routePopup() noexcept { return knobRoutes; }
    // Every route of a source (it is the source or the Via of; off ones too, on any tab), to edit: the number on a
    // source chip (PS-002 R34). The rows are destinations; a row can go to its knob or to its row in the Matrix.
    void showSourceRoutes (int source, juce::Component& chip);
    ui::kit::ModRoutePopup::Callbacks sourceRouteCallbacks (int source);
    // Opens the tab / layer / sub-view / slot of the parameter's knob and marks the knob for a moment. Nothing but what
    // is shown changes. False (and the route's row in the Matrix is shown instead, when `route` >= 0) when the knob
    // cannot be shown now.
    bool goToDestination (const juce::String& paramId, int route = -1);
    ui::kit::ModJumpHighlight& jumpHighlight() noexcept { return jump; }
    std::vector<Handle> modulationHandles (const juce::String& paramId) override;
    void beginHandleDrag (const juce::String& paramId, int route) override;
    void setHandleAmount (const juce::String& paramId, int route, float amount) override;
    void endHandleDrag() override;
    juce::String handleText (const juce::String& paramId, int route) override;
    // The knob's menu as it would open, and what choosing an item does (tests; showKnobMenu shows the first and runs
    // the second with the chosen item).
    juce::PopupMenu buildKnobMenu (ui::HostKnob& knob);
    void applyKnobMenu (ui::HostKnob& knob, int item);
    enum KnobMenuItem { kmReset = 1, kmType = 2, kmShowAll = 3, kmRouteBase = 1000, kmRouteStride = 20, kmAddBase = 100000 };
    enum RouteAction { raAmount0 = 0, raAmountTyped = 8, raUni = 9, raBi = 10, raToggle = 11, raRemove = 12, raShow = 13 };
    static constexpr float menuAmounts[8] = { -1.0f, -0.5f, -0.25f, -0.1f, 0.1f, 0.25f, 0.5f, 1.0f };
    // Shows route `index` where it is edited (MACROS for a macro / XY / played source, else MODULATION > Matrix).
    void showRoute (int index);
    void refreshDragHints(); // the editor's timer (tests call it): marks the knobs a dragged source can go to
    // The time now and whether the audio thread wrote the meters since the last look (the timer; tests pass a time).
    void updateMeterClock (juce::uint32 nowMs);
    bool modulationNoteSounds() override;
private:
    sonoveil::mod::Route handleDragRoute; // the route a ring handle's drag holds (handleDragIndex < 0: no drag)
    int handleDragIndex = -1;
    bool metersFresh() const;
    void refreshPresetInfo();
    void saveDialog();
    void handleNoteOn (juce::MidiKeyboardState*, int, int note, float velocity) override;
    void handleNoteOff (juce::MidiKeyboardState*, int, int note, float) override;

    SonoveilAudioProcessor& audioProcessor;
    const bool showKeyboard;
    ui::SeriesLookAndFeel lookAndFeel { ui::sonoveilTokens() };
    juce::TooltipWindow tooltips { this, 600 };
    ui::kit::SegmentedControl viewSwitch;   // SIMPLE / ADVANCED, shown in the header (declared before it: outlives it)
    ui::Header header { ui::sonoveilHeaderOptions (SONOVEIL_DEV_IDENTITY != 0) };
    ui::SimplePage simplePage;
    ui::AdvancedPage advancedPage;
    ui::PresetBrowser browser;
    bool showingAdvanced = false, showingBrowser = false;
    ui::kit::StatusLine status;
    int seenRoutesVersion = -1;
    int ringTicks = 0;
    std::vector<juce::Component::SafePointer<ui::HostKnob>> modulatedKnobs; // the knobs with routes (rebuilt with the rings)
    ui::kit::LiveValueClock meterClock;     // whether the audio thread wrote the meters lately (the series' rule, PS-002 R20)
    juce::String hintedDrag;                // the source being dragged, whose drop targets are marked
    ui::kit::AboutLauncher about;
    ui::kit::ModRoutePopupLauncher knobRoutes; // the one list of routes: a knob's or a source's
    ui::kit::ModJumpHighlight jump;
    ui::kit::ModRoutePopup::Callbacks routeListCallbacks (std::function<bool (const sonoveil::mod::Route&)> belongs);
    juce::String shownStateMessage;
    int seenPresetGeneration = -1;

    juce::MidiKeyboardState keyboardState;
    juce::MidiKeyboardComponent keyboard { keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard };
    ui::PerformanceWheel bendWheel { ui::PerformanceWheel::Kind::pitchBend, "BEND" };
    ui::PerformanceWheel modWheel { ui::PerformanceWheel::Kind::modulation, "MOD" };
    // Keyboard strip as in POLYBRISK / FMLUME: 88 keys (A0..C8) filling the width, wheels on the left.
    static constexpr int keyboardHeight = 84, wheelWidth = 34, wheelAreaWidth = 2 * wheelWidth + 16;
    static constexpr int lowestKey = 21, highestKey = 108, whiteKeys = 52;

    // Keys belong to the host: a part that takes the keyboard focus (a button, a combo box) hands it to the editor at once;
    // only text fields keep it, and give it back after Return / Esc (the Kit's KeyboardFocusGuard).
    std::unique_ptr<ui::kit::KeyboardFocusGuard> focusGuard;
    // The editor's dialogs (Save): closed, unanswered, with the editor. Declared last, so it goes first.
    ui::kit::DialogOwner dialogs { *this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SonoveilAudioProcessorEditor)
};
