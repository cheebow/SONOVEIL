// Series widgets. SeriesSlider / Knob / HostKnob are adapted from FMLUME
// Source/UI/Common/Widgets.{h,cpp} (LumeSlider / Knob / HostKnob, commit d8359369, AGPL-3.0,
// (c) CHEEBOW). Interaction rules follow FMLUME (docs/UI_COMPATIBILITY.md §Knob):
// drag sensitivity 220 px, Shift = fine (1200 px), Option/Alt-click = default,
// double-click = type a value, right-click = context menu.
#pragma once
#include "UI/Common/Theme.h"

#include <juce_audio_processors/juce_audio_processors.h>

namespace ui
{
class SeriesSlider : public juce::Slider
{
public:
    SeriesSlider();
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    std::function<void()> onReset;
    std::function<void()> onDoubleClick; // replaces "type a value" when set
};

// Knob sizes of the series layout (Phase 7 UI, docs/UI_REDESIGN.md): the dial diameter in pixels.
// L = macros / the page's main controls, M = the main values, S = secondary values. Never below S:
// what does not fit moves to a sub-view. A test checks every visible dial.
namespace knobSize
{
inline constexpr int L = 64, M = 46, S = 34;
inline constexpr int XL = 92;   // only the Simple page's four main macros (the page's hero)
inline constexpr int textH = 31; // caption above (15) + value below (16)
} // namespace knobSize

// Rotary knob with caption above and editable value below.
class Knob : public juce::Component
{
public:
    explicit Knob (const juce::String& caption = {});
    void resized() override;
    void setCaption (const juce::String& text) { caption.setText (text, juce::dontSendNotification); }
    SeriesSlider slider;
    juce::Label caption;
    bool large = false;
};

// Product adapter for modulation editing on knobs (SPEC 9.2, COMMON_ARCHITECTURE: the common UI only
// sees this interface). An ancestor component (the editor) implements it.
class ModulationHost
{
public:
    virtual ~ModulationHost() = default;
    // Drop of a modulation source (drag description "modsrc:<sourceId>") on a parameter. Returns an
    // error text, or empty when the route was added.
    virtual juce::String assignModulation (const juce::String& sourceId, const juce::String& paramId) = 0;
    // Normalised range the routes can move the parameter by (lo <= 0 <= hi), for the ring on the knob.
    virtual std::pair<float, float> modulationRange (const juce::String& paramId) = 0;
    // One line per route ("LFO 1  +25 %"), for the tooltip.
    virtual juce::String modulationSummary (const juce::String& paramId) = 0;
};
inline constexpr const char* modSourceDragPrefix = "modsrc:";

// Knob attached to a host (APVTS) parameter. Begin/end gestures are sent by the attachment.
// Accepts modulation sources dropped on it and shows the modulation range as an outer ring.
class HostKnob final : public Knob, public juce::DragAndDropTarget, public juce::SettableTooltipClient
{
public:
    HostKnob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& caption);
    void refreshModulation();               // ring + tooltip from the ModulationHost ancestor
    juce::RangedAudioParameter* getParameter() const noexcept { return param; }
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override { dropHighlight = true; repaint(); }
    void itemDragExit (const SourceDetails&) override { dropHighlight = false; repaint(); }
    void itemDropped (const SourceDetails&) override;
    void paintOverChildren (juce::Graphics&) override;
    // A macro nothing is assigned to (Simple page): dimmed, not turned by the mouse, a click calls
    // onUnassignedClick. The parameter stays attached (host automation still shows).
    void setUnassigned (bool unassigned);
    bool isUnassigned() const noexcept { return unassigned; }
    std::function<void()> onUnassignedClick;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
    juce::String baseTooltip;
    bool dropHighlight = false;
    bool unassigned = false;
};
// Calls refreshModulation() on every HostKnob below `root` (after routes changed).
void refreshModulationRings (juce::Component& root);

// Combo box attached to a host choice parameter, with a caption above (series layout).
class HostCombo final : public juce::Component
{
public:
    HostCombo (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& caption);
    void resized() override;
    juce::ComboBox combo;
    juce::Label caption;

private:
    std::unique_ptr<juce::ComboBoxParameterAttachment> attachment;
};

// Toggle attached to a host bool parameter (series pill / rocker switch, caption = button text).
class HostToggle final : public juce::ToggleButton
{
public:
    HostToggle (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& text);

private:
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

// Creates the right control for a registry parameter (choice -> combo, toggle -> toggle, else knob).
std::unique_ptr<juce::Component> makeControl (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& caption);

// Wheel next to the on-screen keyboard (series control, from FMLUME / POLYBRISK). Pitch bend is
// centred and springs back on release; modulation stays where it is left. Not a parameter:
// values are reported through onChange (bend -1..1, modulation 0..1).
class PerformanceWheel final : public juce::Component, public juce::SettableTooltipClient
{
public:
    enum class Kind { pitchBend, modulation };
    PerformanceWheel (Kind kind, const juce::String& labelText, const ThemeTokens& tokens);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    std::function<void (float)> onChange;
    static constexpr int labelHeight = 14;

private:
    juce::Rectangle<float> track() const;
    void setValue (float newValue);
    Kind kind;
    juce::String label;
    const ThemeTokens& tok;
    float value = 0.0f, valueAtDown = 0.0f;
};

// A slider's "value from text" for a host parameter (the slider works in the parameter's own units):
// the value typed, or `current` when the text is not a value, so the slider stays where it is and no
// automation gesture is sent (Plugin/CheckedParameter.h).
double valueFromParameterText (const juce::RangedAudioParameter& p, const juce::String& text, double current);
// The same for a slider that is not a parameter: a plain number, optionally followed by `unit`.
double valueFromPlainText (const juce::String& text, const juce::String& unit, double current);

// Sets a host parameter (normalised 0..1) as one complete automation gesture.
inline void setHostParam (juce::RangedAudioParameter& p, float normalised)
{
    p.beginChangeGesture();
    p.setValueNotifyingHost (normalised);
    p.endChangeGesture();
}

void layoutKnobRow (juce::Rectangle<int> row, const std::vector<juce::Component*>& items, int maxSize, int pad = 4);
void styleLabel (juce::Label& l, float size = 12.0f, juce::Colour colour = col::textDim, juce::Justification j = juce::Justification::centredLeft);
} // namespace ui
