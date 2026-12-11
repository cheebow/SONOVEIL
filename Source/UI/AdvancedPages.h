// SONOVEIL Advanced pages (SPEC §11). Every control is attached to a real registry parameter.
//   LAYERS      (Phase 7 UI redesign, docs/UI_REDESIGN.md) the four layers as cards in a column on the left
//               (on, engine, thumbnail, level); the selected layer's editor on the right with the sub-views
//               OSC / FILTER·ENV / RHYTHM / LAYER
//   MODULATION  UI/ModPage.h (Phase 4B)
//   FX          UI/FxPage.h (Phase 4A)
#pragma once
#include "UI/Common/Widgets.h"
#include "UI/LayerGraphs.h"

namespace ui
{
// A titled panel holding rows of parameter controls (knob / combo / toggle chosen from the descriptor).
// Dials have a fixed diameter (`maxKnob`, one of knobSize::L / M / S); the rows are spread over the
// panel's content minus `reserve` (where graphs are placed over the panel).
class ParamSection final : public juce::Component, private juce::Timer
{
public:
    struct Item
    {
        juce::String id, caption; // empty id = a row label
        float weight = 1.0f;      // relative width of the cell
    };
    ParamSection (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, juce::String title);
    void addRow (const std::vector<Item>& items);
    void paint (juce::Graphics&) override;
    void resized() override;
    int maxKnob = knobSize::M;     // the dial diameter
    int bottomReserve = 0;         // space kept free at the bottom for a child drawn over the panel (e.g. a step grid)
    juce::BorderSize<int> reserve; // space kept free inside the panel for graphs placed over it
    bool drawPanel = true;         // false: knobs only (inside another panel)
    bool packTop = false;          // rows at the top with a fixed gap instead of spread over the height
    juce::Rectangle<int> contentArea() const; // the panel's content (before `reserve`), in this component
    int rowsHeight() const;        // the height the rows need (fixed dials)
    int numRows() const { return (int) rows.size(); }
    // The control of `id` is dimmed and inactive unless `when` holds for the value of `otherId`
    // (e.g. Pulse Width only for the Pulse wave). Checked a few times a second.
    void enableWhen (const juce::String& id, const juce::String& otherId, std::function<bool (float)> when);
    void setControlEnabled (const juce::String& id, bool enabled); // dimmed and inactive when the control has no effect
    void setControlTooltip (const juce::String& id, const juce::String& text);

private:
    void timerCallback() override;
    struct Condition
    {
        juce::Component* control;
        std::atomic<float>* other;
        std::function<bool (float)> when;
    };
    std::vector<Condition> conditions;
    std::vector<std::pair<juce::String, juce::Component*>> byId;
    juce::AudioProcessorValueTreeState& state;
    const ThemeTokens& tok;
    juce::String title;
    std::vector<std::vector<juce::Component*>> rows;
    std::vector<std::vector<float>> weights;
    std::vector<std::unique_ptr<juce::Component>> owned;
};

// 16-step on/off grid stored in one integer parameter (bit i = step i), e.g. layer.x.gate.pattern.
// Steps beyond `lengthParam` are drawn dimmed. Click toggles a step; dragging paints.
class StepGrid final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    StepGrid (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, const juce::String& patternId, const juce::String& lengthId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override { repaint(); }
    int stepAt (juce::Point<int>) const;
    void setStep (int step, bool on);
    const ThemeTokens& tok;
    juce::RangedAudioParameter* pattern = nullptr;
    std::atomic<float>* patternValue = nullptr;
    std::atomic<float>* lengthValue = nullptr;
    bool paintValue = true;
    int lastStep = -1;
};

// FM / PM engine editor: the algorithm diagram (click an operator) and the held tone's waveform with
// the layer-wide feedback / unison controls (top panel); the selected operator's eight knobs and its
// envelope graph (bottom panel).
class FmEditor final : public juce::Component, private juce::Timer
{
public:
    FmEditor (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, const juce::String& layerPrefix);
    void paint (juce::Graphics&) override;
    void resized() override;
    void selectOperator (int op);

private:
    void timerCallback() override; // keeps the operator's role text in step with the algorithm
    void updateTitle();
    juce::AudioProcessorValueTreeState& state;
    const ThemeTokens& tok;
    juce::String prefix;
    int selected = 1, shownAlgorithm = -1;
    std::unique_ptr<AlgoPicker> algorithm; // the algorithms as small diagrams
    AlgoView algo;
    OscView wave;
    ParamSection globals;
    std::array<std::unique_ptr<ParamSection>, 4> ops; // ratio, detune, level, index, A, D, S, R
    EnvelopeGraph opEnv;
    juce::String opTitle;
    juce::Rectangle<int> topPanel, opPanel;
};

// One layer in the column on the left: on / off, name and engine, a thumbnail of its oscillator,
// its level, and ARP / GATE badges. Click to select.
class LayerCard final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    LayerCard (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, int slot);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool selected = false;
    std::function<void()> onSelect;

private:
    void timerCallback() override;
    juce::AudioProcessorValueTreeState& state;
    const ThemeTokens& tok;
    int slot;
    juce::String prefix;
    OscView thumb;
    HostToggle power;
    juce::Slider level { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    std::unique_ptr<juce::SliderParameterAttachment> levelAttachment;
    juce::String shown;
};

// Editor of one layer slot (A-D) with its sub-views.
class SlotEditor final : public juce::Component
{
public:
    enum View { viewOsc, viewFilterEnv, viewRhythm, viewLayer };
    SlotEditor (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, char slot);
    void resized() override;
    void refresh(); // shows the editor of the current engine
    int currentEngine() const { return engine; }
    void showView (int view);
    void showRhythm (bool rhythm) { showView (rhythm ? View::viewRhythm : View::viewOsc); }

private:
    void updateVisibility();
    juce::AudioProcessorValueTreeState& state;
    juce::String prefix;
    int view = viewOsc;
    ParamSection filter, fenv, amp, arp, gate, tuning, range, space;
    StepGrid gateSteps;
    std::array<std::unique_ptr<ParamSection>, 5> engines; // VA, (FM: fmEditor), Wavetable, Noise, Additive
    std::unique_ptr<FmEditor> fmEditor;
    OscView osc;
    FilterCurve filterCurve;
    EnvelopeGraph fenvGraph, ampGraph;
    int engine = -1;
};

class LayersPage final : public juce::Component
{
public:
    LayersPage (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    void select (int slot);
    void showRhythm (bool rhythm) { showView (rhythm ? SlotEditor::viewRhythm : SlotEditor::viewOsc); }
    void showView (int view);

private:
    std::array<std::unique_ptr<LayerCard>, 4> cards;
    std::array<juce::TextButton, 4> viewButtons;
    juce::Label engineCaption;
    std::array<juce::ComboBox, 4> engineBoxes; // the selected layer's engine choice
    std::array<std::unique_ptr<juce::ComboBoxParameterAttachment>, 4> engineAttachments;
    std::array<std::unique_ptr<SlotEditor>, 4> editors;
    // settings shared by all layers (Phase 6-1): polyphony, Chord Smoothing on / time
    juce::Label polyCaption;
    juce::ComboBox polyBox;
    std::unique_ptr<juce::ComboBoxParameterAttachment> polyAttachment;
    std::unique_ptr<HostToggle> chordSmooth;
    juce::Slider chordTime { juce::Slider::LinearHorizontal, juce::Slider::TextBoxRight };
    std::unique_ptr<juce::SliderParameterAttachment> chordTimeAttachment;
    // Preset Level (D-088): the sound's level trim, beside the other settings of the whole sound
    std::unique_ptr<HostKnob> presetLevel;
    juce::Rectangle<int> voicePanel;
    int selected = 0, view = SlotEditor::viewOsc;
};

} // namespace ui
