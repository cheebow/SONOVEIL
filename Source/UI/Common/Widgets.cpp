#include "UI/Common/Widgets.h"

#include "Core/ParameterRegistry.h"
#include "Core/ValueText.h"
#include "Plugin/CheckedParameter.h"

namespace ui
{
std::optional<float> parseParameterText (const juce::String& text, const juce::RangedAudioParameter& p)
{
    if (auto* checked = dynamic_cast<const sonoveil::CheckedFloatParameter*> (&p))
    {
        const auto v = checked->valueForText (text);
        return v ? std::optional<float> ((float) *v) : std::nullopt;
    }
    return p.convertFrom0to1 (p.getValueForText (text)); // choices and toggles are not typed
}

double valueFromPlainText (const juce::String& text, const juce::String& unit, double current)
{
    auto t = text.trim();
    if (unit.isNotEmpty() && t.endsWithIgnoreCase (unit)) t = t.dropLastCharacters (unit.length()).trimEnd();
    const auto v = sonoveil::parseDecimalNumber (t.toStdString());
    return v ? *v : current;
}

// --------------------------------------------------------------------------------- HostKnob
HostKnob::HostKnob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& text) : Knob (text)
{
    addChildComponent (handleLayer);
    handleLayer.callbacks.geometry = [this] { return ringGeometry(); };
    handleLayer.callbacks.storedProportion = [this] { return storedProportion(); };
    handleLayer.callbacks.enabled = [this] { return ! unassigned && slider.isEnabled(); };
    const auto withHost = [this] (auto&& fn) {
        if (auto* host = findParentComponentOfClass<ModulationHost>(); host != nullptr && param != nullptr) fn (*host, param->getParameterID());
    };
    handleLayer.callbacks.beginDrag = [withHost] (int route) { withHost ([route] (ModulationHost& h, const juce::String& id) { h.beginHandleDrag (id, route); }); };
    handleLayer.callbacks.setAmount = [withHost] (int route, float amount) {
        withHost ([route, amount] (ModulationHost& h, const juce::String& id) { h.setHandleAmount (id, route, amount); });
    };
    handleLayer.callbacks.endDrag = [this] (int, float) { if (auto* host = findParentComponentOfClass<ModulationHost>()) host->endHandleDrag(); };
    handleLayer.callbacks.describe = [this] (int route) {
        auto* host = findParentComponentOfClass<ModulationHost>();
        return host != nullptr && param != nullptr ? host->handleText (param->getParameterID(), route) : juce::String();
    };
    handleLayer.callbacks.showMenu = [this] { if (auto* host = findParentComponentOfClass<ModulationHost>()) host->showKnobMenu (*this); };
    handleLayer.callbacks.showRoutes = [this] { if (auto* host = findParentComponentOfClass<ModulationHost>()) host->showKnobRoutes (*this); };
    // the whole knob (caption included) takes the mouse: drops of modulation sources and clicks on an unassigned macro
    setInterceptsMouseClicks (true, true);
    param = apvts.getParameter (paramId);
    jassert (param != nullptr);
    if (param == nullptr) return;
    attachment = std::make_unique<juce::SliderParameterAttachment> (*param, slider);
    // the Kit's wiring (text from the parameter, reset = one gesture, accessible name) with SONOVEIL's value text:
    // the parameter parses its own units; text that is no value changes nothing
    kit::bindParameterText (slider, *param, parseParameterText);
    slider.getProperties().remove ("bipolar"); // SONOVEIL's pages decide which knobs grow from the centre
    const auto* d = sonoveil::params::find (paramId.toStdString());
    modDestination = d != nullptr && d->modulatable;
    baseTooltip = param->getName (64) + " (host automatable). Alt-click: default, double-click: type a value"
                + (modDestination ? juce::String (", right-click: modulation") : juce::String());
    slider.setTooltip (baseTooltip);
    if (modDestination)
        // the right button opens this knob's menu
        slider.onContextMenu = [this] (const juce::MouseEvent&) {
            if (unassigned) return false;
            if (auto* host = findParentComponentOfClass<ModulationHost>()) host->showKnobMenu (*this);
            else showStandardMenu();
            return true;
        };
}

HostKnob::~HostKnob() = default;

void HostKnob::refreshModulation()
{
    if (param == nullptr || ! modDestination) return;
    auto* host = findParentComponentOfClass<ModulationHost>();
    if (host == nullptr) return;
    const auto id = param->getParameterID();
    const auto ring = host->modulationRing (id);
    auto& props = slider.getProperties();
    const bool had = props.contains ("modLo"), hadPoly = props.contains ("modPolyLo");
    modulated = ring.lo < 0.0f || ring.hi > 0.0f;
    // the source focus (PS-002 R32): the selected source's part of the range strong, a knob without it dim
    const bool focusActive = host->modFocus().active();
    const bool focusedNow = modulated && focusActive && ring.focused;
    const bool dimNow = modulated && focusActive && ! ring.focused;
    bool focusChanged = dimNow != props.contains ("modDim") || focusedNow != props.contains ("modFocusLo");
    if (focusedNow)
    {
        focusChanged = focusChanged || ! juce::approximatelyEqual ((float) props["modFocusLo"], ring.focusLo)
                    || ! juce::approximatelyEqual ((float) props["modFocusHi"], ring.focusHi);
        props.set ("modFocusLo", ring.focusLo);
        props.set ("modFocusHi", ring.focusHi);
    }
    else
    {
        props.remove ("modFocusLo");
        props.remove ("modFocusHi");
    }
    if (dimNow) props.set ("modDim", true);
    else props.remove ("modDim");
    if (modulated)
    {
        props.set ("modLo", ring.lo);
        props.set ("modHi", ring.hi);
    }
    else
    {
        props.remove ("modLo");
        props.remove ("modHi");
        props.remove ("modLive");
    }
    if (ring.hasPoly && (ring.polyLo < 0.0f || ring.polyHi > 0.0f))
    {
        props.set ("modPolyLo", ring.polyLo);
        props.set ("modPolyHi", ring.polyHi);
    }
    else
    {
        props.remove ("modPolyLo");
        props.remove ("modPolyHi");
    }
    auto handles = modulated && ! unassigned ? host->modulationHandles (id) : std::vector<ModulationHost::Handle> {};
    const bool handlesChanged = handles.size() != shownHandles.size()
                             || ! std::equal (handles.begin(), handles.end(), shownHandles.begin(), [] (const auto& a, const auto& b) {
                                    return a.route == b.route && juce::exactlyEqual (a.amount, b.amount);
                                });
    if (handlesChanged)
    {
        shownHandles = std::move (handles);
        std::vector<kit::ModHandle> shown;
        for (const auto& h : shownHandles) shown.push_back ({ h.route, h.amount });
        handleLayer.setHandles (std::move (shown));
        repaint();
    }
    // two or more routes (off ones too): their count, which opens the knob's routes (no stacked handles)
    handleLayer.setRouteCount (unassigned ? 0 : host->modulationRouteCount (id));
    if (focusChanged) repaint();
    const auto summary = host->modulationSummary (id);
    slider.setTooltip (summary.isEmpty() ? baseTooltip : baseTooltip + "\nModulation (outer ring; dot = the value sounding now):\n" + summary);
    refreshLive();
    if (had || hadPoly || focusChanged || props.contains ("modLo")) slider.repaint();
}

void HostKnob::refreshLive() { refreshLive (juce::Time::getMillisecondCounter()); }

bool HostKnob::isLiveShown() const { return slider.getProperties().contains ("modLive"); }

void HostKnob::refreshLive (juce::uint32 nowMs)
{
    if (param == nullptr) return;
    auto& props = slider.getProperties();
    if (! modulated)
    {
        if (props.contains ("modLive")) { props.remove ("modLive"); slider.repaint(); }
        return;
    }
    auto* host = findParentComponentOfClass<ModulationHost>();
    const auto live = host != nullptr ? host->modulationLive (param->getParameterID()) : std::nullopt;
    // the audio runs when the live value can be read (the meters are fresh); the series' rule decides the rest (PS-002 R20)
    const bool moving = live.has_value() && kit::LiveDotHold::isMoving (host->modulationNoteSounds(), *live - param->getValue());
    if (! liveHold.update (live.has_value(), moving, nowMs))
    {
        if (props.contains ("modLive")) { props.remove ("modLive"); slider.repaint(); }
        return;
    }
    const float old = props.contains ("modLive") ? (float) props["modLive"] : -1.0f;
    if (std::abs (old - *live) < 0.0015f) return;
    props.set ("modLive", *live);
    slider.repaint();
}

bool HostKnob::isInterestedInDragSource (const SourceDetails& d)
{
    return param != nullptr && modDestination && kit::modSourceDrag::sourceKey (d.description, modSourceDragPrefix).has_value();
}

void HostKnob::itemDragEnter (const SourceDetails& d)
{
    auto* host = findParentComponentOfClass<ModulationHost>();
    const auto source = kit::modSourceDrag::sourceKey (d.description, modSourceDragPrefix).value_or (juce::String());
    const auto problem = host != nullptr && param != nullptr ? host->dropProblem (source, param->getParameterID()) : juce::String ("no modulation here");
    dropState = problem.isEmpty() ? 1 : 2;
    if (host != nullptr && param != nullptr) host->dragOver (source, param->getParameterID(), problem);
    repaint();
}

void HostKnob::itemDragExit (const SourceDetails&)
{
    dropState = 0;
    repaint();
}

void HostKnob::itemDropped (const SourceDetails& d)
{
    dropState = 0;
    repaint();
    auto* host = findParentComponentOfClass<ModulationHost>();
    if (host == nullptr || param == nullptr) return;
    const auto source = kit::modSourceDrag::sourceKey (d.description, modSourceDragPrefix).value_or (juce::String());
    host->assignModulation (source, param->getParameterID()); // checks the drop and reports errors itself (no route when invalid)
    refreshModulation();
}

void HostKnob::setDragHint (int hint)
{
    if (hint == dragHint) return;
    dragHint = hint;
    repaint();
}

void HostKnob::setUnassigned (bool u)
{
    if (u == unassigned) return;
    unassigned = u;
    slider.setInterceptsMouseClicks (! u, ! u); // clicks reach this component instead
    setAlpha (u ? 0.4f : 1.0f);
    setTooltip (u ? "No targets: this control changes nothing in this sound. Click to assign targets in Advanced > MACROS." : juce::String());
    setMouseCursor (u ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void HostKnob::mouseDown (const juce::MouseEvent& e)
{
    if (! modDestination || unassigned || ! e.mods.isPopupMenu() || ! slider.isEnabled()) return;
    if (e.eventComponent != &slider && ! slider.getBounds().contains (e.getEventRelativeTo (this).getPosition())) return;
    if (auto* host = findParentComponentOfClass<ModulationHost>()) host->showKnobMenu (*this);
    else showStandardMenu();
}

void HostKnob::showStandardMenu()
{
    juce::PopupMenu menu;
    menu.addItem (1, "Reset to default", slider.onReset != nullptr);
    menu.addItem (2, "Type a value...");
    juce::Component::SafePointer<HostKnob> safe (this);
    showMenuFor (*this, std::move (menu), juce::PopupMenu::Options().withTargetComponent (&slider), [safe] (int r) {
        if (safe == nullptr) return;
        if (r == 1 && safe->slider.onReset) safe->slider.onReset();
        else if (r == 2) safe->slider.showTextBox();
    });
}

void HostKnob::mouseUp (const juce::MouseEvent& e)
{
    if (unassigned && e.mouseWasClicked() && ! e.mods.isPopupMenu() && onUnassignedClick) onUnassignedClick();
}

void HostKnob::resized()
{
    Knob::resized();
    handleLayer.setBounds (getLocalBounds());
}

kit::ModRingGeometry HostKnob::ringGeometry() const
{
    // the modulation ring's circle (SeriesLookAndFeel::drawRotarySlider: the dial's radius + 2.5 px)
    return kit::ModRingGeometry::around (slider, slider.getPosition(), 2.5f);
}

float HostKnob::storedProportion() const
{
    auto& s = const_cast<juce::Slider&> (static_cast<const juce::Slider&> (slider)); // (JUCE: not marked const)
    return (float) s.valueToProportionOfLength (s.getValue());
}

void HostKnob::paintOverChildren (juce::Graphics& g)
{
    // each route's handle at the end of its amount: a ring that can be grabbed (filled while hovered or dragged)
    // ... and, for a knob with two or more routes, their count (a click opens the knob's routes)
    if (handleLayer.isVisible())
    {
        handleLayer.paintHandles (g, kit::themeOf (*this).accentPartner, col::text, col::bg);
        // the value sounding now stays visible on top of a handle
        if (! shownHandles.empty() && slider.getProperties().contains ("modLive"))
            kit::drawLiveDot (g, ringGeometry().pointAt ((float) slider.getProperties()["modLive"]), col::text, col::bg);
    }
    const auto box = slider.getBounds().toFloat().reduced (1.0f);
    if (dropState == 1) // a drop here adds a route
    {
        g.setColour (kit::themeOf (*this).accent.withAlpha (0.9f));
        g.drawRoundedRectangle (box, 6.0f, 2.0f);
        return;
    }
    if (dropState == 2) // a drop here does nothing (the status line says why)
    {
        g.setColour (col::bad.withAlpha (0.85f));
        g.drawRoundedRectangle (box, 6.0f, 1.5f);
        const auto c = box.getCentre();
        g.drawLine (c.x - 6.0f, c.y - 6.0f, c.x + 6.0f, c.y + 6.0f, 2.0f);
        g.drawLine (c.x - 6.0f, c.y + 6.0f, c.x + 6.0f, c.y - 6.0f, 2.0f);
        return;
    }
    // while dragging: every knob that would take the source (a thin frame), or that would not (dimmed; hovering says why)
    kit::DropHintStyle style;
    style.acceptAlpha = 0.35f;
    style.acceptStroke = 1.0f;
    style.refuseAlpha = 0.55f;
    style.cornerRadius = 6.0f;
    kit::drawDropHint (g, box, dragHint == 1 ? kit::DropHint::accepts : dragHint == 2 ? kit::DropHint::refuses : kit::DropHint::none,
                       kit::themeOf (*this).accent, col::bg, style);
}

void refreshModulationRings (juce::Component& root)
{
    if (auto* k = dynamic_cast<HostKnob*> (&root)) k->refreshModulation();
    for (auto* child : root.getChildren()) refreshModulationRings (*child);
}

void collectHostKnobs (juce::Component& root, std::vector<HostKnob*>& out)
{
    if (auto* k = dynamic_cast<HostKnob*> (&root)) out.push_back (k);
    for (auto* child : root.getChildren()) collectHostKnobs (*child, out);
}

std::unique_ptr<juce::Component> makeControl (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& caption)
{
    const auto* d = sonoveil::params::find (paramId.toStdString());
    jassert (d != nullptr);
    if (d != nullptr && d->kind == sonoveil::ParamKind::choice) return std::make_unique<HostCombo> (apvts, paramId, caption);
    if (d != nullptr && d->kind == sonoveil::ParamKind::toggle) return std::make_unique<HostToggle> (apvts, paramId, caption);
    return std::make_unique<HostKnob> (apvts, paramId, caption);
}

void layoutKnobRow (juce::Rectangle<int> row, const std::vector<juce::Component*>& items, int maxSize, int pad)
{
    if (items.empty()) return;
    const int cellW = row.getWidth() / (int) items.size();
    for (size_t i = 0; i < items.size(); ++i)
    {
        auto cell = row.withX (row.getX() + (int) i * cellW).withWidth (cellW);
        const int w = juce::jmin (maxSize, cellW - pad), h = juce::jmin (maxSize, cell.getHeight());
        items[i]->setBounds (cell.withSizeKeepingCentre (w, h));
    }
}
} // namespace ui
