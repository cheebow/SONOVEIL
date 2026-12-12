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
// Over the knob, catching the mouse only on a route's handle (elsewhere the slider and the knob get it as before).
struct HostKnob::HandleLayer final : public juce::Component, public juce::TooltipClient
{
    explicit HandleLayer (HostKnob& o) : owner (o)
    {
        setInterceptsMouseClicks (true, false);
        setAlwaysOnTop (true);
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    }
    bool hitTest (int x, int y) override { return owner.handleAt (owner.getLocalPoint (this, juce::Point<float> ((float) x, (float) y))) >= 0; }
    juce::String getTooltip() override
    {
        const int r = owner.activeHandle();
        auto* host = owner.findParentComponentOfClass<ModulationHost>();
        return r >= 0 && host != nullptr && owner.param != nullptr
                 ? host->handleText (owner.param->getParameterID(), r) + "  (drag up / down to change; Shift = fine)"
                 : juce::String();
    }
    void mouseMove (const juce::MouseEvent& e) override { setHover (owner.handleAt (e.getEventRelativeTo (&owner).position)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            if (auto* host = owner.findParentComponentOfClass<ModulationHost>()) host->showKnobMenu (owner);
            return;
        }
        owner.beginHandleDrag (owner.handleAt (e.getEventRelativeTo (&owner).position));
    }
    void mouseDrag (const juce::MouseEvent& e) override { owner.handleDragged ((float) e.getDistanceFromDragStartY(), e.mods.isShiftDown()); }
    void mouseUp (const juce::MouseEvent&) override { owner.endHandleDrag(); }
    void setHover (int r)
    {
        if (r == owner.hoverRoute) return;
        owner.hoverRoute = r;
        owner.repaint();
    }
    HostKnob& owner;
};

HostKnob::HostKnob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& text) : Knob (text)
{
    handleLayer = std::make_unique<HandleLayer> (*this);
    addChildComponent (*handleLayer);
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
    {
        // the right button opens this knob's menu (the Kit's slider swallows it and does nothing)
        kit::Interaction rules;
        rules.contextMenu = false;
        rules.rightClickDrags = false;
        slider.interactionOverride = rules;
        slider.addMouseListener (this, false);
    }
}

HostKnob::~HostKnob()
{
    slider.removeMouseListener (this);
}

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
        handleLayer->setVisible (dragRoute >= 0 || ! shownHandles.empty());
        if (hoverRoute >= 0 && handleAt (getMouseXYRelative().toFloat()) != hoverRoute) hoverRoute = -1;
        repaint();
    }
    const auto summary = host->modulationSummary (id);
    slider.setTooltip (summary.isEmpty() ? baseTooltip : baseTooltip + "\nModulation (outer ring; dot = the value sounding now):\n" + summary);
    refreshLive();
    if (had || hadPoly || props.contains ("modLo")) slider.repaint();
}

void HostKnob::refreshLive() { refreshLive (juce::Time::getMillisecondCounter()); }

bool HostKnob::isLiveShown() const { return slider.getProperties().contains ("modLive"); }

void HostKnob::refreshLive (juce::uint32 nowMs)
{
    if (param == nullptr) return;
    if (nowMs == 0) nowMs = 1;
    auto& props = slider.getProperties();
    if (! modulated)
    {
        if (props.contains ("modLive")) { props.remove ("modLive"); slider.repaint(); }
        return;
    }
    auto* host = findParentComponentOfClass<ModulationHost>();
    const auto live = host != nullptr ? host->modulationLive (param->getParameterID()) : std::nullopt;
    if (live.has_value() && (host->modulationNoteSounds() || std::abs (*live - param->getValue()) >= 0.002f)) liveMovedAt = nowMs;
    if (! live.has_value() || liveMovedAt == 0 || nowMs - liveMovedAt >= 300)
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
    return param != nullptr && modDestination && d.description.toString().startsWith (modSourceDragPrefix);
}

void HostKnob::itemDragEnter (const SourceDetails& d)
{
    auto* host = findParentComponentOfClass<ModulationHost>();
    const auto source = d.description.toString().fromFirstOccurrenceOf (modSourceDragPrefix, false, false);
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
    const auto source = d.description.toString().fromFirstOccurrenceOf (modSourceDragPrefix, false, false);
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
    handleLayer->setBounds (getLocalBounds());
}

HostKnob::RingGeometry HostKnob::ringGeometry() const
{
    // the modulation ring's circle (SeriesLookAndFeel::drawRotarySlider: the dial's radius + 2.5 px)
    auto& s = const_cast<juce::Slider&> (static_cast<const juce::Slider&> (slider)); // (JUCE: not marked const)
    const auto layout = s.getLookAndFeel().getSliderLayout (s);
    const auto bounds = layout.sliderBounds.translated (slider.getX(), slider.getY()).toFloat().reduced (4.0f);
    const auto rotary = slider.getRotaryParameters();
    RingGeometry g;
    g.centre = bounds.getCentre();
    g.radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f + 2.5f;
    g.start = rotary.startAngleRadians;
    g.end = rotary.endAngleRadians;
    return g;
}

float HostKnob::storedProportion() const
{
    auto& s = const_cast<juce::Slider&> (static_cast<const juce::Slider&> (slider));
    return (float) s.valueToProportionOfLength (s.getValue());
}

juce::Point<float> HostKnob::handlePoint (int route) const
{
    for (const auto& h : shownHandles)
        if (h.route == route) return ringGeometry().pointAt (storedProportion() + h.amount);
    return {};
}

int HostKnob::handleAt (juce::Point<float> pos) const
{
    if (shownHandles.empty() || unassigned || ! slider.isEnabled()) return -1;
    const auto geometry = ringGeometry();
    const float position = storedProportion();
    for (auto it = shownHandles.rbegin(); it != shownHandles.rend(); ++it) // the one drawn last is on top
        if (geometry.pointAt (position + it->amount).getDistanceFrom (pos) <= 7.0f) return it->route;
    return -1;
}

void HostKnob::beginHandleDrag (int route)
{
    auto* host = findParentComponentOfClass<ModulationHost>();
    if (route < 0 || host == nullptr || param == nullptr) return;
    for (const auto& h : shownHandles)
        if (h.route == route)
        {
            dragRoute = route;
            dragAmount = h.amount;
            dragLastDy = 0.0f;
            host->beginHandleDrag (param->getParameterID(), route);
            repaint();
            return;
        }
}

void HostKnob::handleDragged (float dy, bool fine)
{
    auto* host = findParentComponentOfClass<ModulationHost>();
    if (dragRoute < 0 || host == nullptr || param == nullptr) return;
    dragAmount = juce::jlimit (-1.0f, 1.0f, dragAmount - (dy - dragLastDy) / handlePixelsPerUnit * (fine ? 0.2f : 1.0f));
    dragLastDy = dy;
    host->setHandleAmount (param->getParameterID(), dragRoute, std::round (dragAmount * 1000.0f) / 1000.0f); // 0.1 % steps
}

void HostKnob::endHandleDrag()
{
    if (dragRoute < 0) return;
    dragRoute = -1;
    if (auto* host = findParentComponentOfClass<ModulationHost>()) host->endHandleDrag();
    repaint();
}

void HostKnob::paintOverChildren (juce::Graphics& g)
{
    // each route's handle at the end of its amount: a ring that can be grabbed (filled while hovered or dragged)
    if (! shownHandles.empty() && ! unassigned && slider.isEnabled())
    {
        const auto& tok = kit::themeOf (*this);
        const auto geometry = ringGeometry();
        const float position = storedProportion();
        for (const auto& h : shownHandles)
        {
            const auto box = juce::Rectangle<float> (9.0f, 9.0f).withCentre (geometry.pointAt (position + h.amount));
            const bool active = h.route == activeHandle();
            g.setColour (col::bg);
            g.fillEllipse (box);
            g.setColour (active ? col::text : tok.accentPartner);
            if (active) g.fillEllipse (box.reduced (1.5f));
            g.drawEllipse (box, 1.6f);
        }
        // the value sounding now stays visible on top of a handle
        if (slider.getProperties().contains ("modLive"))
        {
            const auto dot = juce::Rectangle<float> (4.4f, 4.4f).withCentre (geometry.pointAt ((float) slider.getProperties()["modLive"]));
            g.setColour (col::bg);
            g.fillEllipse (dot.expanded (1.0f));
            g.setColour (col::text);
            g.fillEllipse (dot);
        }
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
    if (dragHint == 1) // while dragging: every knob that would take the source
    {
        g.setColour (kit::themeOf (*this).accent.withAlpha (0.35f));
        g.drawRoundedRectangle (box, 6.0f, 1.0f);
    }
    else if (dragHint == 2) // while dragging: this knob would not take it (dimmed; hovering says why)
    {
        g.setColour (col::bg.withAlpha (0.55f));
        g.fillRoundedRectangle (box, 6.0f);
    }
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
