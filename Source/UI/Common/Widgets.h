// Series widgets: the CheebowAudioKit UI parts (stage 6E-1, docs/DECISIONS.md D-079) with what is SONOVEIL's own.
//   - SeriesSlider, Knob, the knob sizes, HostCombo, HostToggle, PerformanceWheel: the Kit's parts (extracted from this
//     file, originally FMLUME's). Interaction as before (docs/UI_COMPATIBILITY.md §Knob): drag 220 px, Shift = fine
//     (1200 px), Option/Alt-click = default, double-click = type a value, right-click = context menu.
//   - HostKnob: a Kit Knob attached to a host parameter, with SONOVEIL's modulation editing (drop a source, ring,
//     tooltip), the "unassigned macro" state, and SONOVEIL's value text (Plugin/CheckedParameter.h) as the Kit's
//     ValueParser.
//   - makeControl (from the parameter registry), layoutKnobRow, the value-text helpers.
#pragma once
#include "UI/Common/Theme.h"

#include <cheebow/audio/ui/Controls.h>
#include <cheebow/audio/ui/Focus.h>
#include <cheebow/audio/ui/Popups.h>
#include <cheebow/audio/ui/Widgets.h>

#include <juce_audio_processors/juce_audio_processors.h>

namespace ui
{
using SeriesSlider = kit::ValueSlider;
using Knob = kit::Knob;
using HostCombo = kit::ParamChoice;
using HostToggle = kit::ParamToggle;
using PerformanceWheel = kit::PerformanceWheel;

// Knob sizes of the series layout (Phase 7 UI, docs/UI_REDESIGN.md): the dial diameter in pixels (the Kit's values).
// L = macros / the page's main controls, M = the main values, S = secondary values. Never below S:
// what does not fit moves to a sub-view. A test checks every visible dial.
namespace knobSize
{
inline constexpr int L = kit::knobSize::L, M = kit::knobSize::M, S = kit::knobSize::S;
inline constexpr int XL = kit::knobSize::XL;               // only the Simple page's four main macros (the page's hero)
inline constexpr int textH = kit::knobSize::textHeight;   // caption above (15) + value below (16)
} // namespace knobSize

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

// SONOVEIL's value text for a host parameter, as the Kit's ValueParser: the value typed (in the parameter's own units),
// or nothing when the text is not a value, so the slider stays where it is and no automation gesture is sent
// (Plugin/CheckedParameter.h).
std::optional<float> parseParameterText (const juce::String& text, const juce::RangedAudioParameter& p);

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

// Creates the right control for a registry parameter (choice -> combo, toggle -> toggle, else knob).
std::unique_ptr<juce::Component> makeControl (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& caption);

// A slider's "value from text" for a host parameter (the slider works in the parameter's own units):
// the value typed, or `current` when the text is not a value (parseParameterText).
double valueFromParameterText (const juce::RangedAudioParameter& p, const juce::String& text, double current);
// The same for a slider that is not a parameter: a plain number, optionally followed by `unit`.
double valueFromPlainText (const juce::String& text, const juce::String& unit, double current);

// Sets a host parameter (normalised 0..1) as one complete automation gesture.
inline void setHostParam (juce::RangedAudioParameter& p, float normalised) { kit::setParameterAsGesture (p, normalised); }

// A menu in the editor's theme (the Kit's showMenu: the menu takes `target`'s LookAndFeel; the result is dropped when
// `target` has gone). Options as before: none = at the mouse, withTargetComponent = below that part.
inline void showMenuFor (juce::Component& target, juce::PopupMenu menu, const juce::PopupMenu::Options& options, std::function<void (int)> onResult)
{
    kit::showMenu (std::move (menu), target, std::move (onResult), options);
}

void layoutKnobRow (juce::Rectangle<int> row, const std::vector<juce::Component*>& items, int maxSize, int pad = 4);
inline void styleLabel (juce::Label& l, float size = 12.0f, juce::Colour colour = col::textDim, juce::Justification j = juce::Justification::centredLeft)
{
    kit::styleLabel (l, size, colour, j);
}
} // namespace ui
