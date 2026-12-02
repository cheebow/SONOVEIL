#include "UI/Common/Widgets.h"

#include "Core/ParameterRegistry.h"
#include "Core/ValueText.h"
#include "Plugin/CheckedParameter.h"

namespace ui
{
double valueFromParameterText (const juce::RangedAudioParameter& p, const juce::String& text, double current)
{
    if (auto* checked = dynamic_cast<const sonoveil::CheckedFloatParameter*> (&p))
    {
        const auto v = checked->valueForText (text);
        return v ? (double) *v : current;
    }
    return (double) p.convertFrom0to1 (p.getValueForText (text)); // choices and toggles are not typed
}

double valueFromPlainText (const juce::String& text, const juce::String& unit, double current)
{
    auto t = text.trim();
    if (unit.isNotEmpty() && t.endsWithIgnoreCase (unit)) t = t.dropLastCharacters (unit.length()).trimEnd();
    const auto v = sonoveil::parseDecimalNumber (t.toStdString());
    return v ? *v : current;
}

// --------------------------------------------------------------------------------- SeriesSlider
SeriesSlider::SeriesSlider()
{
    setWantsKeyboardFocus (false); // keys belong to the host (same policy as POLYBRISK / FMLUME)
}

void SeriesSlider::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu menu;
        menu.addItem (1, "Reset to default", onReset != nullptr);
        menu.addItem (2, "Type a value...");
        menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe = juce::Component::SafePointer<SeriesSlider> (this)] (int r) {
            if (safe == nullptr || r == 0) return;
            if (r == 1 && safe->onReset) safe->onReset();
            else if (r == 2) safe->showTextBox();
        });
        return;
    }
    if (e.mods.isAltDown())
    {
        if (onReset) onReset();
        return;
    }
    setMouseDragSensitivity (e.mods.isShiftDown() ? 1200 : 220);
    juce::Slider::mouseDown (e);
}

void SeriesSlider::mouseDrag (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mods.isAltDown()) return;
    juce::Slider::mouseDrag (e);
}

void SeriesSlider::mouseDoubleClick (const juce::MouseEvent&)
{
    if (onDoubleClick) onDoubleClick(); else showTextBox();
}

// --------------------------------------------------------------------------------- Knob
Knob::Knob (const juce::String& text)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    slider.setDoubleClickReturnValue (false, 0.0);
    addAndMakeVisible (slider);
    caption.setText (text, juce::dontSendNotification);
    caption.setJustificationType (juce::Justification::centred);
    caption.setFont (font (12.0f));
    caption.setColour (juce::Label::textColourId, col::textDim);
    caption.setInterceptsMouseClicks (false, false);
    caption.setMinimumHorizontalScale (0.7f);
    addAndMakeVisible (caption);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    const int capH = large ? 20 : 15;
    caption.setFont (font (large ? 15.0f : 12.0f, large));
    caption.setBounds (r.removeFromTop (capH));
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (r.getWidth(), 92), large ? 20 : 16);
    slider.setBounds (r);
}

// --------------------------------------------------------------------------------- HostKnob
HostKnob::HostKnob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& text) : Knob (text)
{
    param = apvts.getParameter (paramId);
    jassert (param != nullptr);
    if (param == nullptr) return;
    attachment = std::make_unique<juce::SliderParameterAttachment> (*param, slider);
    slider.textFromValueFunction = [this] (double v) { return param->getText (param->convertTo0to1 ((float) v), 16); };
    slider.valueFromTextFunction = [this] (const juce::String& t) {
        return valueFromParameterText (*param, t, slider.getValue()); // the parameter parses its own units; text that is no value changes nothing
    };
    slider.updateText();
    slider.onReset = [this] { setHostParam (*param, param->getDefaultValue()); };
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

// ------------------------------------------------------------- PerformanceWheel (from FMLUME)
PerformanceWheel::PerformanceWheel (Kind k, const juce::String& labelText, const ThemeTokens& tokens) : kind (k), label (labelText), tok (tokens)
{
    setWantsKeyboardFocus (false);
}

juce::Rectangle<float> PerformanceWheel::track() const
{
    return getLocalBounds().toFloat().withTrimmedBottom ((float) labelHeight).reduced (5.0f, 4.0f);
}

void PerformanceWheel::setValue (float v)
{
    v = juce::jlimit (kind == Kind::pitchBend ? -1.0f : 0.0f, 1.0f, v);
    if (juce::approximatelyEqual (v, value)) return;
    value = v;
    repaint();
    if (onChange) onChange (value);
}

void PerformanceWheel::paint (juce::Graphics& g)
{
    const auto area = track();
    const bool bend = kind == Kind::pitchBend;
    const auto colour = bend ? tok.accent : tok.accentPartner;

    g.setColour (col::bg.darker (0.4f));
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (col::outline);
    g.drawRoundedRectangle (area.reduced (0.5f), 5.0f, 1.0f);

    const float thumbHeight = 14.0f;
    const float travel = area.getHeight() - thumbHeight - 4.0f;
    const float position = bend ? 0.5f * (value + 1.0f) : value;
    const float thumbY = area.getBottom() - 2.0f - thumbHeight - position * travel;

    // fill from the zero position to the thumb
    const float zeroY = area.getBottom() - 2.0f - thumbHeight * 0.5f - (bend ? 0.5f : 0.0f) * travel;
    const float thumbCentre = thumbY + thumbHeight * 0.5f;
    g.setColour (colour.withAlpha (0.35f));
    g.fillRoundedRectangle ({ area.getX() + 3.0f, juce::jmin (zeroY, thumbCentre), area.getWidth() - 6.0f, std::abs (zeroY - thumbCentre) }, 2.0f);
    if (bend)
    {
        g.setColour (col::textDim.withAlpha (0.5f));
        g.fillRect (juce::Rectangle<float> (area.getX() + 2.0f, zeroY - 0.5f, area.getWidth() - 4.0f, 1.0f));
    }

    // thumb with three grooves
    const juce::Rectangle<float> thumb (area.getX() + 2.0f, thumbY, area.getWidth() - 4.0f, thumbHeight);
    g.setColour (col::panelHi.brighter (isMouseButtonDown() ? 0.35f : 0.15f));
    g.fillRoundedRectangle (thumb, 3.0f);
    g.setColour (colour);
    g.fillRect (juce::Rectangle<float> (thumb.getX() + 3.0f, thumb.getCentreY() - 1.0f, thumb.getWidth() - 6.0f, 2.0f));
    g.setColour (col::bg.withAlpha (0.6f));
    g.fillRect (juce::Rectangle<float> (thumb.getX() + 3.0f, thumb.getY() + 3.0f, thumb.getWidth() - 6.0f, 1.0f));
    g.fillRect (juce::Rectangle<float> (thumb.getX() + 3.0f, thumb.getBottom() - 4.0f, thumb.getWidth() - 6.0f, 1.0f));

    g.setColour (col::textDim);
    g.setFont (font (9.5f, true));
    g.drawText (label, getLocalBounds().removeFromBottom (labelHeight), juce::Justification::centred);
}

void PerformanceWheel::mouseDown (const juce::MouseEvent&) { valueAtDown = value; repaint(); }

void PerformanceWheel::mouseDrag (const juce::MouseEvent& e)
{
    // relative drag: the full track height covers the full range
    const float travel = juce::jmax (1.0f, track().getHeight() - 18.0f);
    setValue (valueAtDown - (float) e.getDistanceFromDragStartY() / travel * (kind == Kind::pitchBend ? 2.0f : 1.0f));
}

void PerformanceWheel::mouseUp (const juce::MouseEvent&)
{
    if (kind == Kind::pitchBend) setValue (0.0f); // spring back to the centre
    repaint();
}

void PerformanceWheel::mouseDoubleClick (const juce::MouseEvent&) { setValue (0.0f); }

// --------------------------------------------------------------------------------- HostCombo
HostCombo::HostCombo (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& text)
{
    auto* param = apvts.getParameter (paramId);
    jassert (param != nullptr);
    if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param)) combo.addItemList (choice->choices, 1);
    combo.setWantsKeyboardFocus (false);
    combo.setTooltip (param != nullptr ? param->getName (64) : paramId);
    addAndMakeVisible (combo);
    if (param != nullptr) attachment = std::make_unique<juce::ComboBoxParameterAttachment> (*param, combo);
    caption.setText (text, juce::dontSendNotification);
    styleLabel (caption, 12.0f, col::textDim, juce::Justification::centred);
    addAndMakeVisible (caption);
}

void HostCombo::resized()
{
    auto r = getLocalBounds();
    caption.setBounds (r.removeFromTop (15));
    combo.setBounds (r.withSizeKeepingCentre (r.getWidth(), juce::jmin (26, r.getHeight())));
}

// --------------------------------------------------------------------------------- HostToggle
HostToggle::HostToggle (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& text) : juce::ToggleButton (text)
{
    setWantsKeyboardFocus (false);
    if (auto* param = apvts.getParameter (paramId))
    {
        attachment = std::make_unique<juce::ButtonParameterAttachment> (*param, *this);
        setTooltip (param->getName (64));
    }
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

void styleLabel (juce::Label& l, float size, juce::Colour colour, juce::Justification j)
{
    l.setFont (font (size));
    l.setColour (juce::Label::textColourId, colour);
    l.setJustificationType (j);
    l.setInterceptsMouseClicks (false, false);
}
} // namespace ui
