// SONOVEIL — FX page (SPEC §8, §11; UI_GUIDELINES "FX: bus selection and chain").
// Chain editing follows FMLUME's FX tab (Source/UI/Advanced/FxTab.cpp): rows top to bottom in signal
// order, click = select, drag = reorder, an On switch per row; plus SONOVEIL's buses and slot types.
//   bus buttons (Layer A-D, Send A, Send B, Master) | Bypass All | Tail Spillover
//   CHAIN: the bus's slots in order (empty slots included), bus Bypass, sends / return of the bus
//   SLOT:  type (choosing one = add), Mix / Input / Output and the type's parameters; Trance Gate /
//          Volume Shaper also show their step pattern (draw with the mouse, right-click for presets)
// Every control is a real host parameter. Structural edits (type, reorder, duplicate, clear) are
// undo points.
#pragma once

#include "PluginProcessor.h"
#include "UI/Common/Widgets.h"
#include "UI/FxViz.h"

namespace ui
{
class FxPage final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    FxPage (SonoveilAudioProcessor& processor, const ThemeTokens& tokens);
    ~FxPage() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void refreshNow();                       // re-reads the parameters (timer / snapshots)
    void selectBus (int bus);
    void selectSlot (int slot);              // global slot index
    std::function<void (const juce::String&, bool)> onStatus; // status line (text, is warning)

private:
    void timerCallback() override { if (isShowing()) refreshNow(); }
    juce::RangedAudioParameter* param (const std::string& id) const;
    float value (const std::string& id) const;
    void set (const std::string& id, float physical);
    int slotType (int slot) const;
    void readOrder();
    void writeOrder (const int* newOrder);
    void applyType (int slot, int type);
    void duplicate (int slot);
    void clear (int slot);
    void move (int fromPos, int toPos);
    void showMenu (int pos);
    void showChainMenu();                    // load a template / user chain, save the chain or the whole FX (D-054)
    void loadPart (const sonoveil::presets::Preset& p, int slot); // slot -1 = the chain of this bus
    void askName (const juce::String& title, const juce::String& suggestion, std::function<void (const juce::String&)> done);
    void rebuildBusControls();
    void rebuildSlotEditor();
    juce::Rectangle<int> rowBounds (int pos) const;
    int rowAt (juce::Point<int> p) const;
    int count() const;

    SonoveilAudioProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    const ThemeTokens& tok;
    int bus = 6, selected = -1;               // selected = global slot index
    int order[8] {};
    int shownType = -1;                       // type the slot editor was built for

    std::array<juce::TextButton, 7> busButtons;
    HostToggle bypassAll, spillover;
    juce::TextButton panicButton { "Panic" };
    juce::TextButton chainButton { "Chain" };
    bool applyModulation = true;              // the "+ Mod" choice for chains / slots loaded here
    std::unique_ptr<HostToggle> busBypass;
    std::vector<std::unique_ptr<HostToggle>> rowOn;
    std::vector<std::unique_ptr<juce::Component>> busControls;
    juce::Label busNote;

    juce::Label title, hint, emptyNote;
    juce::ComboBox typeBox;
    std::vector<std::unique_ptr<juce::Component>> slotControls; // Mix / Input / Output + type parameters
    struct ChoiceParam;                                          // combo bound to a P parameter of a choice kind
    struct PatternEditor;                                        // Trance Gate / Volume Shaper steps (FxData, D-051)
    std::unique_ptr<PatternEditor> patternEditor;
    FxViz viz;                                                   // picture of the selected effect (Phase 7 UI)
    void resetPattern (int slot);                                // back to the type default (no undo point)

    juce::Rectangle<int> listArea, slotArea, routingArea;
    bool dragging = false;
    int dragPos = -1, dragTarget = -1, dragY = 0;
    kit::DialogOwner dialogs { *this }; // save names, Replace Preset: closed with the page (declared last: goes first)
};
} // namespace ui
