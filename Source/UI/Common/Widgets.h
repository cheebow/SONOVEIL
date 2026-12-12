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
#include <cheebow/audio/ui/Modulation.h>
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

class HostKnob;

// Product adapter for modulation editing on knobs (SPEC 9.2, COMMON_ARCHITECTURE: the common UI only
// sees this interface). An ancestor component (the editor) implements it. Every entrance edits the one route list
// (the processor's modRoutes, D-090).
class ModulationHost
{
public:
    virtual ~ModulationHost() = default;
    // Drop of a modulation source (drag description "modsrc:<sourceId>") on a parameter. Returns an
    // error text, or empty when the route was added.
    virtual juce::String assignModulation (const juce::String& sourceId, const juce::String& paramId) = 0;
    // What the routes do to the parameter, normalised, for the ring on the knob: the range of every enabled route
    // (lo <= 0 <= hi) and the part of it that moves each note by itself (Poly routes).
    struct Ring
    {
        float lo = 0.0f, hi = 0.0f;
        bool hasPoly = false;
        float polyLo = 0.0f, polyHi = 0.0f;
        // While a source is selected (modFocus, PS-002 R32): the part of the range that is the selected source's routes.
        bool focused = false;                      // the selected source has an enabled route here (drawn strong)
        float focusLo = 0.0f, focusHi = 0.0f;
    };
    virtual Ring modulationRing (const juce::String& paramId) = 0;
    // One line per route ("LFO 1  +25 %"), for the tooltip.
    virtual juce::String modulationSummary (const juce::String& paramId) = 0;
    // The value sounding now (normalised), read from the audio thread; nothing when it is not known (no audio).
    virtual std::optional<float> modulationLive (const juce::String& paramId) = 0;
    // A note sounds now (the live dot of a knob shows while a note sounds or the value is off the knob's, PS-002 R20).
    virtual bool modulationNoteSounds() { return false; }
    // Why the source cannot be dropped on the parameter (empty: it can). Shown while dragging; nothing is added.
    virtual juce::String dropProblem (const juce::String& sourceId, const juce::String& paramId) = 0;
    // A drag entered a knob (problem as dropProblem): the host may say what a drop would do.
    virtual void dragOver (const juce::String& sourceId, const juce::String& paramId, const juce::String& problem) { juce::ignoreUnused (sourceId, paramId, problem); }
    // Right-click on a destination knob: the knob's menu (reset, type a value, its routes, add, ...).
    virtual void showKnobMenu (HostKnob& knob) = 0;
    // The source focus (PS-002 R32): a state of the screen only, never saved in a sound or the host's state. Nothing
    // selected ("All"): every route's range shows, a knob with one route has that route's handle, a knob with several shows
    // their count instead of stacked handles. A source selected: its routes' knobs, rings and handles are strong, the other
    // rings dim, and the handles are the selected source's routes only. The key is the source's id.
    kit::ModFocus& modFocus() noexcept { return focus; }
    const kit::ModFocus& modFocus() const noexcept { return focus; }
    // How many routes go to the parameter (off ones too): two or more show the count badge on the knob.
    virtual int modulationRouteCount (const juce::String& paramId) { juce::ignoreUnused (paramId); return 0; }
    // The badge was clicked: every route of the knob, to edit (PS-002 R33).
    virtual void showKnobRoutes (HostKnob& knob) { juce::ignoreUnused (knob); }
    // Ring handles (PS-002 R31): the routes whose handles show on the parameter's ring, at the end of their amount
    // (base + amount): the only enabled route, or the selected source's enabled routes.
    struct Handle
    {
        int route = -1;      // the route's position in the list
        float amount = 0.0f; // normalised offset of the handle from the knob's value (the route's Amount)
    };
    virtual std::vector<Handle> modulationHandles (const juce::String& paramId) { juce::ignoreUnused (paramId); return {}; }
    // A handle's drag: begin, the new amount (-1..1) while the mouse moves, end (one undo step for the whole drag).
    virtual void beginHandleDrag (const juce::String& paramId, int route) { juce::ignoreUnused (paramId, route); }
    virtual void setHandleAmount (const juce::String& paramId, int route, float amount) { juce::ignoreUnused (paramId, route, amount); }
    virtual void endHandleDrag() {}
    // Hover text of a handle ("Route 3: LFO 1 > Width +25 %").
    virtual juce::String handleText (const juce::String& paramId, int route) { juce::ignoreUnused (paramId, route); return {}; }

private:
    kit::ModFocus focus;
};
inline constexpr const char* modSourceDragPrefix = "modsrc:";

// SONOVEIL's value text for a host parameter, as the Kit's ValueParser: the value typed (in the parameter's own units),
// or nothing when the text is not a value, so the slider stays where it is and no automation gesture is sent
// (Plugin/CheckedParameter.h).
std::optional<float> parseParameterText (const juce::String& text, const juce::RangedAudioParameter& p);

// Knob attached to a host (APVTS) parameter. Begin/end gestures are sent by the attachment.
// A modulatable parameter's knob (the registry's `modulatable`) accepts modulation sources dropped on it, shows the
// modulation range, the per-note part and the live value as an outer ring, and has the modulation menu on the right
// button (the Kit's two items first). The ring's geometry, the handles, the live dot's rule and the right-click hook are
// the series' shared parts (CheebowAudioKit ui/Modulation.h and ValueSlider::onContextMenu, M4); routes, undo and text
// are SONOVEIL's.
class HostKnob final : public Knob, public juce::DragAndDropTarget, public juce::SettableTooltipClient
{
public:
    HostKnob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& caption);
    ~HostKnob() override;
    void refreshModulation();               // ring + tooltip from the ModulationHost ancestor
    void refreshLive();                     // the live dot only (the editor's timer, while modulated and showing)
    // The dot shows while the audio runs (modulationLive has a value) and something moves the value (a note sounds, or
    // the value is off the knob's), held 0.3 s so that it does not blink at a zero crossing (PS-002 R20). Tests pass a time.
    void refreshLive (juce::uint32 nowMs);
    bool isLiveShown() const;
    bool isModulated() const noexcept { return modulated; }
    bool isModDestination() const noexcept { return modDestination; }
    juce::RangedAudioParameter* getParameter() const noexcept { return param; }
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;
    void paintOverChildren (juce::Graphics&) override;
    // While a source is dragged anywhere in the editor: 1 = a drop here would add a route, 2 = it would not, 0 = no drag.
    void setDragHint (int hint);
    int getDragHint() const noexcept { return dragHint; }
    // A macro nothing is assigned to (Simple page): dimmed, not turned by the mouse, a click calls
    // onUnassignedClick. The parameter stays attached (host automation still shows).
    void setUnassigned (bool unassigned);
    bool isUnassigned() const noexcept { return unassigned; }
    std::function<void()> onUnassignedClick;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void showStandardMenu();                // the Kit's items only (no ModulationHost above)
    void resized() override;

    // Ring handles (PS-002 R31): drag one up or down to change that route's amount (Shift = fine). The live dot is a
    // small filled dot; a handle is a larger ring that fills while hovered or dragged.
    const std::vector<ModulationHost::Handle>& handles() const noexcept { return shownHandles; }
    int handleAt (juce::Point<float> pos) const { return handleLayer.handleAt (pos); } // this knob's coordinates; the topmost one, or -1
    juce::Point<float> handlePoint (int route) const { return handleLayer.handlePoint (route); }
    int activeHandle() const noexcept { return handleLayer.activeHandle(); }
    void beginHandleDrag (int route) { handleLayer.beginDrag (route); }
    void handleDragged (float dy, bool fine) { handleLayer.dragTo (dy, fine); } // dy: pixels moved down since the press
    void endHandleDrag() { handleLayer.endDrag(); }
    // The count badge (two or more routes to this knob, below the ring): a click opens the knob's routes.
    bool routeBadgeShown() const { return handleLayer.badgeShown(); }
    int routeCount() const noexcept { return handleLayer.routeCount(); }
    juce::Point<float> routeBadgeCentre() const { return handleLayer.badgeCentre(); }
    bool isFocusDimmed() const { return slider.getProperties().contains ("modDim"); }
    bool isFocused() const { return slider.getProperties().contains ("modFocusLo"); }

private:
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
    juce::String baseTooltip;
    bool modDestination = false, modulated = false;
    int dropState = 0;                      // a drag over this knob: 1 = would add, 2 = would not
    int dragHint = 0;
    bool unassigned = false;
    kit::ModRingGeometry ringGeometry() const;
    float storedProportion() const;
    std::vector<ModulationHost::Handle> shownHandles;
    kit::ModHandleLayer handleLayer;
    kit::LiveDotHold liveHold;
};
// Calls refreshModulation() on every HostKnob below `root` (after routes changed).
void refreshModulationRings (juce::Component& root);
// Every HostKnob below `root` (shown or not).
void collectHostKnobs (juce::Component& root, std::vector<HostKnob*>& out);

// Creates the right control for a registry parameter (choice -> combo, toggle -> toggle, else knob).
std::unique_ptr<juce::Component> makeControl (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& caption);

// A slider's "value from text" for a slider that is not a host parameter: a plain number, optionally followed by `unit`;
// the value typed, or `current` when the text is not a value. (Host parameters: parseParameterText, bound by kit::bindParameterText.)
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
