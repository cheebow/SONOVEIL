// SONOVEIL editor (Phase 0). Layout follows FMLUME / POLYBRISK: header, page, status line and, in
// the Standalone only, the on-screen keyboard strip with BEND / MOD wheels (as in POLYBRISK).
// Default 1200x800, minimum 1000x650 (SPEC §11).
// Switching Simple / Advanced or resizing never touches processor state (UI_GUIDELINES §4).
#pragma once

#include "PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "UI/Common/Header.h"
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

    static constexpr int defaultWidth = 1200, defaultHeight = 800;
    static constexpr int minWidth = 1000, minHeight = 650;

    // For tests / snapshots.
    bool isAdvancedVisible() const { return advancedPage.isVisible(); }
    void showPage (bool advanced);
    bool isBrowserVisible() const { return browser.isVisible(); }
    ui::PresetBrowser& getBrowser() { return browser; }
    bool isKeyboardShown() const { return showKeyboard; }
    void showBrowser (bool show); // public for the UI snapshots
    ui::AdvancedPage& getAdvancedPage() { return advancedPage; }
    ui::SimplePage& getSimplePage() { return simplePage; }

private:
    void timerCallback() override;
    void setStatus (const juce::String& text, bool error);
    // ui::ModulationHost (drag a source onto a knob, rings, tooltips)
    juce::String assignModulation (const juce::String& sourceId, const juce::String& paramId) override;
    std::pair<float, float> modulationRange (const juce::String& paramId) override { return audioProcessor.modulationRange (paramId); }
    juce::String modulationSummary (const juce::String& paramId) override { return audioProcessor.modulationSummary (paramId); }
    void refreshPresetInfo();
    void saveDialog();
    void handleNoteOn (juce::MidiKeyboardState*, int, int note, float velocity) override;
    void handleNoteOff (juce::MidiKeyboardState*, int, int note, float) override;

    SonoveilAudioProcessor& audioProcessor;
    const bool showKeyboard;
    ui::SeriesLookAndFeel lookAndFeel { ui::sonoveilTokens() };
    juce::TooltipWindow tooltips { this, 600 };
    ui::Header header;
    ui::SimplePage simplePage;
    ui::AdvancedPage advancedPage;
    ui::PresetBrowser browser;
    bool showingAdvanced = false, showingBrowser = false;
    juce::Label status;
    int statusCountdown = 0;
    int seenRoutesVersion = -1;
    int ringTicks = 0;
    juce::String shownStateMessage;
    int seenPresetGeneration = -1;

    juce::MidiKeyboardState keyboardState;
    juce::MidiKeyboardComponent keyboard { keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard };
    ui::PerformanceWheel bendWheel { ui::PerformanceWheel::Kind::pitchBend, "BEND", ui::sonoveilTokens() };
    ui::PerformanceWheel modWheel { ui::PerformanceWheel::Kind::modulation, "MOD", ui::sonoveilTokens() };
    // Keyboard strip as in POLYBRISK / FMLUME: 88 keys (A0..C8) filling the width, wheels on the left.
    static constexpr int keyboardHeight = 84, wheelWidth = 34, wheelAreaWidth = 2 * wheelWidth + 16;
    static constexpr int lowestKey = 21, highestKey = 108, whiteKeys = 52;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SonoveilAudioProcessorEditor)
};
