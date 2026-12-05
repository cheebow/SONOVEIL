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

double valueFromParameterText (const juce::RangedAudioParameter& p, const juce::String& text, double current)
{
    const auto v = parseParameterText (text, p);
    return v ? (double) *v : current;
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
    baseTooltip = param->getName (64) + " (host automatable). Alt-click: default, double-click: type a value";
    slider.setTooltip (baseTooltip);
}

void HostKnob::refreshModulation()
{
    if (param == nullptr) return;
    auto* host = findParentComponentOfClass<ModulationHost>();
    if (host == nullptr) return;
    const auto id = param->getParameterID();
    const auto range = host->modulationRange (id);
    auto& props = slider.getProperties();
    const bool had = props.contains ("modLo");
    if (range.first < 0.0f || range.second > 0.0f)
    {
        props.set ("modLo", range.first);
        props.set ("modHi", range.second);
    }
    else
    {
        props.remove ("modLo");
        props.remove ("modHi");
    }
    const auto summary = host->modulationSummary (id);
    slider.setTooltip (summary.isEmpty() ? baseTooltip : baseTooltip + "\nModulation:\n" + summary);
    if (had || props.contains ("modLo")) slider.repaint();
}

bool HostKnob::isInterestedInDragSource (const SourceDetails& d)
{
    return param != nullptr && d.description.toString().startsWith (modSourceDragPrefix);
}

void HostKnob::itemDropped (const SourceDetails& d)
{
    dropHighlight = false;
    repaint();
    auto* host = findParentComponentOfClass<ModulationHost>();
    if (host == nullptr || param == nullptr) return;
    const auto source = d.description.toString().fromFirstOccurrenceOf (modSourceDragPrefix, false, false);
    host->assignModulation (source, param->getParameterID()); // the host reports errors itself
    refreshModulation();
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

void HostKnob::mouseUp (const juce::MouseEvent& e)
{
    if (unassigned && e.mouseWasClicked() && ! e.mods.isPopupMenu() && onUnassignedClick) onUnassignedClick();
}

void HostKnob::paintOverChildren (juce::Graphics& g)
{
    if (! dropHighlight) return;
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.drawRoundedRectangle (slider.getBounds().toFloat().reduced (1.0f), 6.0f, 2.0f);
}

void refreshModulationRings (juce::Component& root)
{
    if (auto* k = dynamic_cast<HostKnob*> (&root)) k->refreshModulation();
    for (auto* child : root.getChildren()) refreshModulationRings (*child);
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
