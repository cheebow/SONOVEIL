#include "UI/ModRoutes.h"

#include "Core/ParameterRegistry.h"
#include "UI/ModAssign.h"

#include <algorithm>
#include <cmath>

namespace ui
{
namespace mod = sonoveil::mod;
using sonoveil::mod::Route;

namespace
{
juce::String jstr (std::string_view s) { return juce::String (juce::CharPointer_UTF8 (s.data()), s.size()); }
} // namespace

// ============================================================================ modui
namespace modui
{
int kindOf (int s)
{
    if (s >= mod::lfo1 && s <= mod::lfo8) return kindLfo;
    if (s >= mod::mseg1 && s <= mod::mseg8) return kindMseg;
    if (s >= mod::random1 && s <= mod::random4) return kindRandom;
    if (s >= mod::seq1 && s <= mod::seq4) return kindStep;
    if (s >= mod::follower1 && s <= mod::follower2) return kindFollower;
    if (s >= mod::math1 && s <= mod::math8) return kindMath;
    if (s >= mod::macroSound1 && s <= mod::macroSound8) return kindSoundMacro;
    if (s >= mod::macroFx1 && s <= mod::macroFx8) return kindFxMacro;
    if (s >= mod::xy1x && s <= mod::xy2y) return kindXy;
    if (s >= mod::ampEnvA && s <= mod::filterEnvD) return kindEnvelope;
    return kindPlayed; // mod wheel, aftertouch, velocity, key, note random
}

juce::String kindName (int k)
{
    static const char* names[] = { "LFO", "MSEG", "Random", "Step", "Follower", "Math", "Played", "Envelopes", "Sound Macros", "FX Macros", "XY" };
    return k >= 0 && k < numKinds ? names[k] : "";
}

std::vector<int> sourcesOf (int k)
{
    std::vector<int> out;
    for (int s = 0; s < mod::numSources; ++s)
        if (kindOf (s) == k) out.push_back (s);
    return out;
}

juce::String sourceName (const SonoveilAudioProcessor& proc, int s)
{
    if (s < 0 || s >= mod::numSources) return "?";
    const auto& meta = proc.getCurrentSound();
    if (s >= mod::macroSound1 && s <= mod::macroFx8)
    {
        const int i = s - mod::macroSound1;
        const auto n = meta.macroNames[(size_t) i];
        if (n.isNotEmpty()) return n;
        return i < 8 ? jstr (sonoveil::params::defaultSoundMacroNames[(size_t) i]) : jstr (sonoveil::params::defaultFxMacroNames[(size_t) (i - 8)]);
    }
    if (s >= mod::xy1x && s <= mod::xy2y)
    {
        const auto n = meta.xyNames[(size_t) (s - mod::xy1x)];
        return jstr (mod::sourceName (s)) + (n.isNotEmpty() ? " - " + n : juce::String());
    }
    return jstr (mod::sourceName (s));
}

juce::String shortSourceName (const SonoveilAudioProcessor& proc, int s)
{
    if (s >= mod::macroSound1 && s <= mod::macroFx8) return sourceName (proc, s);
    if (s >= mod::xy1x && s <= mod::xy2y)
    {
        static const char* axes[] = { "XY 1 X", "XY 1 Y", "XY 2 X", "XY 2 Y" };
        return axes[s - mod::xy1x];
    }
    if (s >= mod::ampEnvA && s <= mod::ampEnvD) return "Amp " + juce::String::charToString ((juce::juce_wchar) ('A' + s - mod::ampEnvA));
    if (s >= mod::filterEnvA && s <= mod::filterEnvD) return "Filter " + juce::String::charToString ((juce::juce_wchar) ('A' + s - mod::filterEnvA));
    if (s == mod::modWheel) return "Wheel";
    if (s == mod::noteRandom) return "Note Rnd";
    return jstr (mod::sourceName (s));
}

int areaOf (const std::string& id)
{
    const juce::String d (id);
    if (d.startsWith ("layer.a.")) return areaLayerA;
    if (d.startsWith ("layer.b.")) return areaLayerB;
    if (d.startsWith ("layer.c.")) return areaLayerC;
    if (d.startsWith ("layer.d.")) return areaLayerD;
    if (d.startsWith ("fx.")) return areaFx;
    if (d.startsWith ("space.")) return areaSpace;
    if (d.startsWith ("macro.") || d.startsWith ("xy.")) return areaMacros;
    if (d.startsWith ("mod.")) return areaModulators;
    return areaOther;
}

juce::String areaName (int a)
{
    static const char* names[] = { "Layer A", "Layer B", "Layer C", "Layer D", "FX", "Space", "Modulators", "Macros & XY", "Other" };
    return a >= 0 && a < numAreas ? names[a] : "";
}

juce::String noteName (int note)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    if (note < 0 || note > 127) return "-";
    return juce::String (names[note % 12]) + juce::String (note / 12 - 1);
}

juce::String amountText (float amount)
{
    const float pct = amount * 100.0f;
    return (pct >= 0.0f ? "+" : "") + juce::String (pct, std::abs (pct - std::round (pct)) < 0.05f ? 0 : 1) + " %";
}

void startSourceDrag (juce::Component& from, int source)
{
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (&from))
        if (! container->isDragAndDropActive())
            container->startDragging (kit::modSourceDrag::description (modSourceDragPrefix, jstr (mod::sourceId (source))), &from);
}

juce::PopupMenu sourceMenu (const SonoveilAudioProcessor& proc, std::function<juce::String (int)> problemOf, int ticked)
{
    juce::PopupMenu menu;
    for (int k = 0; k < numKinds; ++k)
    {
        juce::PopupMenu sub;
        for (int s : sourcesOf (k))
        {
            const auto problem = problemOf ? problemOf (s) : juce::String();
            sub.addItem (s + 1, sourceName (proc, s) + (problem.isNotEmpty() ? "   (" + problem + ")" : juce::String()), problem.isEmpty(), s == ticked);
        }
        menu.addSubMenu (kindName (k), sub);
    }
    return menu;
}
} // namespace modui

// ============================================================================ SourceGrip
SourceGrip::SourceGrip (const SonoveilAudioProcessor& p, int s) : proc (p), source (s)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setSize (size, size);
    refreshTooltip();
}

void SourceGrip::refreshTooltip()
{
    setTooltip ("Drag onto a knob to modulate it with " + modui::sourceName (proc, source) + " (25 %; right-click the knob to change it).");
}

void SourceGrip::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    const auto& t = kit::themeOf (*this);
    const bool hot = isMouseOver();
    g.setColour (t.accent.withAlpha (hot ? 0.35f : 0.16f));
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (t.accent.withAlpha (hot ? 1.0f : 0.7f));
    const auto c = b.getCentre();
    for (int i = -1; i <= 1; ++i)
        for (int j = -1; j <= 1; j += 2) g.fillEllipse (c.x + (float) j * 2.5f - 1.2f, c.y + (float) i * 3.5f - 1.2f, 2.4f, 2.4f);
}

void SourceGrip::mouseDrag (const juce::MouseEvent& e)
{
    if (e.getDistanceFromDragStart() >= 4) modui::startSourceDrag (*this, source);
}

// ============================================================================ SourceBar
class SourceBar::Chip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Chip (SourceBar& o, int s, bool isPinned = false) : source (s), pinned (isPinned), owner (o) { setMouseCursor (juce::MouseCursor::DraggingHandCursor); }
    juce::Rectangle<int> body() const { return getLocalBounds().reduced (1, 2); }
    int shownCount() const { return showBadge ? used : 0; } // the number drawn (none on the kept chip in a narrow window)
    bool overBadge (juce::Point<int> p) const { return kit::modChipBadge::hit (body(), shownCount(), p); }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f, 2.0f);
        const auto& t = owner.tok;
        const bool hot = isMouseOver();
        const auto* host = findParentComponentOfClass<ModulationHost>();
        const bool selected = host != nullptr && host->modFocus().isSource (juce::String (std::string (mod::sourceId (source))));
        g.setColour (hot ? col::panelHi : col::panel);
        g.fillRoundedRectangle (b, 5.0f);
        if (selected) // the selected source (the source focus): filled and a thick frame
        {
            g.setColour (t.accentPartner.withAlpha (0.38f));
            g.fillRoundedRectangle (b, 5.0f);
        }
        // the live value as a bar along the bottom (natural range)
        const float v = owner.proc.sourceMeters[(size_t) source].load();
        const float x = mod::isBipolarSource (source) ? std::abs (v) : juce::jlimit (0.0f, 1.0f, v);
        g.setColour (t.accentPartner.withAlpha (0.55f));
        g.fillRoundedRectangle (b.withTop (b.getBottom() - 3.0f).withWidth (b.getWidth() * juce::jlimit (0.0f, 1.0f, x)), 1.5f);
        g.setColour (selected ? col::text : (used > 0 ? t.accent : col::outline));
        g.drawRoundedRectangle (selected ? b.reduced (0.5f) : b, 5.0f, selected ? 2.0f : (used > 0 ? 1.4f : 1.0f));
        g.setColour (used > 0 || selected ? col::text : col::textDim);
        g.setFont (font (12.0f, used > 0 || selected));
        // the name keeps clear of the number at the upper right
        if (shownCount() > 0 && text.length() <= 2) // a narrow chip: the number in the group, in all the room left of the number of routes
        {
            const auto room = body().withTrimmedLeft (1).withRight (juce::jmax (body().getX() + 8, (int) kit::modChipBadge::bounds (body(), shownCount()).getX()));
            g.drawText (text, room.withSizeKeepingCentre (juce::jmax (room.getWidth(), 20), room.getHeight()), juce::Justification::centred, false); // not cut short
        }
        else
        {
            const int badge = shownCount() > 0 ? juce::roundToInt (kit::modChipBadge::bounds (body(), shownCount()).getWidth()) + 2 : 0;
            g.drawFittedText (text, getLocalBounds().reduced (4, 0).withTrimmedRight (badge), juce::Justification::centred, 1, 0.7f);
        }
        kit::modChipBadge::paint (g, body(), shownCount(), t.accentPartner, kit::themeOf (*this), badgeHover, badgePressed);
    }
    void mouseEnter (const juce::MouseEvent& e) override { mouseMove (e); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { badgeHover = false; repaint(); }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const bool over = overBadge (e.getPosition());
        if (over == badgeHover) return;
        badgeHover = over;
        setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::DraggingHandCursor);
        repaint();
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        badgePressed = ! e.mods.isPopupMenu() && overBadge (e.getPosition());
        if (badgePressed) repaint();
    }
    // a drag is the chip's whole body's, the number too: it assigns the source (and is then no click on the number)
    void mouseDrag (const juce::MouseEvent& e) override { if (e.getDistanceFromDragStart() >= 4) modui::startSourceDrag (*this, source); }
    // a click selects the source or, on the selected one, releases it (the second click of a double-click is the
    // double-click's: it opens the source and leaves it selected). A click on the number lists the source's routes.
    void mouseUp (const juce::MouseEvent& e) override
    {
        const bool onBadge = badgePressed;
        badgePressed = false;
        if (onBadge)
        {
            repaint();
            if (kit::modChipBadge::isClick (e) && overBadge (e.getPosition())) owner.clickBadge (source);
            return;
        }
        if (e.mouseWasClicked() && ! e.mods.isPopupMenu() && e.getNumberOfClicks() == 1) owner.clickSource (source);
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (overBadge (e.getPosition())) return; // the number's clicks are its own
        if (auto* host = findParentComponentOfClass<ModulationHost>()) host->modFocus().set (juce::String (std::string (mod::sourceId (source))));
        if (owner.onOpenSource) owner.onOpenSource (source);
    }
    int source;
    bool pinned = false;   // the selected source of another group, kept in the row
    int used = 0;
    juce::String text;
    float lastValue = 0.0f;
    bool badgeHover = false, badgePressed = false;
    bool showBadge = true;

private:
    SourceBar& owner;
};

SourceBar::SourceBar (SonoveilAudioProcessor& p, const ThemeTokens& tokens) : proc (p), tok (tokens)
{
    for (int k = 0; k < modui::numKinds; ++k) group.addItem (modui::kindName (k), k + 1);
    group.setSelectedId (kind + 1, juce::dontSendNotification);
    group.setTooltip ("Modulation sources: choose a group, then drag a chip onto any knob");
    group.setWantsKeyboardFocus (false);
    group.onChange = [this] { showKind (group.getSelectedId() - 1); };
    addAndMakeVisible (group);
    all.setTooltip ("Show every source's routes (Esc). Click a chip to show and edit only that source's routes.");
    all.setWantsKeyboardFocus (false);
    all.setClickingTogglesState (false);
    all.setToggleState (true, juce::dontSendNotification);
    all.onClick = [this] { clickAll(); };
    addAndMakeVisible (all);
    showKind (kind);
    startTimerHz (15);
}

void SourceBar::clickSource (int source)
{
    if (auto* host = findParentComponentOfClass<ModulationHost>()) host->modFocus().toggle (juce::String (std::string (mod::sourceId (source))));
}

void SourceBar::clickAll()
{
    if (auto* host = findParentComponentOfClass<ModulationHost>()) host->modFocus().clear();
}

juce::Component* SourceBar::chipFor (int source) const
{
    for (auto* c : chips)
        if (c->source == source) return c;
    if (pinned != nullptr && pinned->source == source) return pinned.get();
    return nullptr;
}

int SourceBar::routeCount (int source) const { return source >= 0 && source < mod::numSources ? counts[(size_t) source] : 0; }

void SourceBar::clickBadge (int source)
{
    if (routeCount (source) <= 0 || ! onShowRoutes) return;
    if (auto* c = chipFor (source)) onShowRoutes (source, *c);
}

juce::Rectangle<int> SourceBar::badgeArea (int source) const
{
    if (const auto* c = dynamic_cast<const Chip*> (chipFor (source))) return kit::modChipBadge::hitArea (c->body(), c->shownCount());
    return {};
}

int SourceBar::pinnedSource() const noexcept { return pinned != nullptr ? pinned->source : -1; }

void SourceBar::updatePinned()
{
    // the selected source's chip stays in view: when its group is not the one shown, it is the first chip of the row
    int wanted = -1;
    if (const auto* host = findParentComponentOfClass<ModulationHost>(); host != nullptr && host->modFocus().active())
        if (const int s = mod::sourceFromId (host->modFocus().source().toStdString()); s >= 0 && modui::kindOf (s) != kind) wanted = s;
    if (wanted == pinnedSource()) return;
    pinned.reset();
    if (wanted >= 0)
    {
        pinned = std::make_unique<Chip> (*this, wanted, true);
        addAndMakeVisible (*pinned);
        updateChip (*pinned);
    }
    resized();
}

void SourceBar::updateChip (Chip& c)
{
    c.used = counts[(size_t) c.source];
    const auto name = modui::sourceName (proc, c.source);
    c.setTooltip (name + (c.used > 0 ? " (" + juce::String (c.used) + (c.used == 1 ? " route" : " routes") + ": click the number to list and edit them)" : juce::String (" (not used yet)"))
                  + (c.pinned ? juce::String (". Selected: its group (") + modui::kindName (modui::kindOf (c.source)) + ") is not the one shown. Click it, ALL or Esc to show every source's routes again"
                              : juce::String (". Click to show and edit only its routes (again, ALL or Esc: all)"))
                  + ", drag onto any knob to modulate it, double-click to edit it.");
    c.repaint();
}

SourceBar::~SourceBar() { stopTimer(); }

int SourceBar::numChips() const { return chips.size(); }
SourceBar::Chip* SourceBar::chip (int i) const { return chips[i]; }

void SourceBar::showKind (int k)
{
    kind = juce::jlimit (0, modui::numKinds - 1, k);
    group.setSelectedId (kind + 1, juce::dontSendNotification);
    chips.clear();
    for (int s : modui::sourcesOf (kind))
    {
        auto* c = chips.add (new Chip (*this, s));
        addAndMakeVisible (c);
    }
    updatePinned();
    updateCounts(); // the new chips' numbers (also while the bar is not shown yet)
}

void SourceBar::refreshFocus()
{
    const auto* host = findParentComponentOfClass<ModulationHost>();
    if (host == nullptr || host->modFocus().source() == seenFocus) return;
    seenFocus = host->modFocus().source();
    all.setToggleState (seenFocus.isEmpty(), juce::dontSendNotification);
    updatePinned();
    repaint();
    for (auto* c : chips) c->repaint();
}

void SourceBar::timerCallback()
{
    refreshFocus();
    if (! isShowing()) return;
    const int rv = proc.routesVersion.load(), gen = proc.presetGeneration.load();
    if (rv != seenRoutes || gen != seenGeneration) updateCounts();
    const auto meter = [this] (Chip& c) {
        const float v = proc.sourceMeters[(size_t) c.source].load();
        if (std::abs (v - c.lastValue) > 0.01f) { c.lastValue = v; c.repaint(); }
    };
    for (auto* c : chips) meter (*c);
    if (pinned != nullptr) meter (*pinned);
}

void SourceBar::refreshNow()
{
    refreshFocus();
    updateCounts();
}

void SourceBar::updateCounts()
{
    {
        seenRoutes = proc.routesVersion.load();
        seenGeneration = proc.presetGeneration.load();
        // every route the source is in, as the source or the Via (a route with the same source and Via counts once);
        // off routes too, whatever tab or group is shown. The fixed modulations (envelopes, key tracking) are not routes
        counts = {};
        for (const auto& r : proc.getModRoutes())
        {
            const int s = mod::sourceFromId (r.source), v = mod::sourceFromId (r.via);
            if (s >= 0) ++counts[(size_t) s];
            if (v >= 0 && v != s) ++counts[(size_t) v];
        }
        for (auto* c : chips) updateChip (*c);
        if (pinned != nullptr) updateChip (*pinned);
        resized();
    }
}

void SourceBar::paint (juce::Graphics&) {}

void SourceBar::resized()
{
    auto r = getLocalBounds();
    const int gap = 4, numGroup = chips.size();
    const auto f = font (12.0f, true);
    const auto badgeWidth = [&] (const Chip& c) { return c.used > 0 ? kit::modChipBadge::bounds ({ 0, 0, 96, r.getHeight() }, c.used).getWidth() + 2.0f : 0.0f; };
    // the kept chip (the selected source of another group) is as wide as its name needs, as far as the group's chips
    // keep room for their numbers; in a narrow window the group menu gives some of its width for it
    const int minChip = 26;
    int groupWidth = 120, keptWidth = 0;
    if (pinned != nullptr)
    {
        const auto name = modui::shortSourceName (proc, pinned->source);
        const float nameWidth = juce::GlyphArrangement::getStringWidth (f, name);
        int wanted = juce::jmin (96, juce::roundToInt (nameWidth + 12.0f + badgeWidth (*pinned)));
        const auto roomFor = [&] (int groupW) { return r.getWidth() - groupW - 6 - 40 - 6 - numGroup * (minChip + gap); };
        pinned->showBadge = true;
        if (roomFor (groupWidth) < wanted)
        {
            // a narrow window: the name only (its number of routes is in its tooltip and on its chip in its own group)
            groupWidth = 84;
            pinned->showBadge = false;
            wanted = juce::jmin (96, juce::roundToInt (nameWidth * 0.85f + 10.0f));
        }
        keptWidth = juce::jlimit (minChip, 96, juce::jmin (wanted, roomFor (groupWidth)));
        pinned->text = name;
    }
    group.setBounds (r.removeFromLeft (groupWidth).reduced (0, 2));
    r.removeFromLeft (6);
    all.setBounds (r.removeFromLeft (40).reduced (0, 2));
    r.removeFromLeft (6);
    int x = r.getX();
    if (pinned != nullptr)
    {
        pinned->setBounds (x, r.getY(), keptWidth, r.getHeight());
        pinned->repaint();
        x += keptWidth + gap;
    }
    if (numGroup == 0) return;
    const int w = juce::jmin (96, (r.getRight() - x - (numGroup - 1) * gap) / numGroup);
    // the full names when every one fits (beside its number of routes), else the numbers within the group for all of
    // them (the group is shown on the left)
    bool allFit = true;
    for (auto* c : chips)
        allFit = allFit && juce::GlyphArrangement::getStringWidth (f, modui::shortSourceName (proc, c->source)) <= (float) w - 10.0f - badgeWidth (*c);
    for (int i = 0; i < numGroup; ++i)
    {
        auto* c = chips[i];
        const auto full = modui::shortSourceName (proc, c->source);
        c->text = allFit ? full : juce::String (i + 1);
        c->setBounds (x, r.getY(), w, r.getHeight());
        c->repaint();
        x += w + gap;
    }
}

// ============================================================================ RouteTable
namespace
{
struct Columns
{
    juce::Rectangle<int> on, source, via, dest, amount, polarity, curve, smooth, dup, del;
};
Columns columns (juce::Rectangle<int> row, bool sourceColumn)
{
    Columns c;
    auto r = row.reduced (6, 3);
    const bool narrow = row.getWidth() < 900;
    c.on = r.removeFromLeft (38);
    c.del = r.removeFromRight (26);
    r.removeFromRight (3);
    c.dup = r.removeFromRight (26);
    r.removeFromRight (8);
    c.smooth = r.removeFromRight (narrow ? 84 : 104);
    r.removeFromRight (6);
    c.curve = r.removeFromRight (narrow ? 66 : 76);
    r.removeFromRight (6);
    c.polarity = r.removeFromRight (44);
    r.removeFromRight (8);
    const int w = r.getWidth();
    if (sourceColumn) { c.source = r.removeFromLeft (w * 20 / 100); r.removeFromLeft (4); }
    c.via = r.removeFromLeft (narrow ? 74 : 92);
    r.removeFromLeft (8);
    c.dest = r.removeFromLeft (w * (sourceColumn ? 30 : 38) / 100);
    r.removeFromLeft (6);
    c.amount = r;
    return c;
}
} // namespace

class RouteTable::Row final : public juce::Component, public juce::TooltipClient
{
public:
    explicit Row (RouteTable& t) : owner (t)
    {
        amount.setSliderStyle (juce::Slider::LinearHorizontal);
        amount.setScrollWheelEnabled (false);
        amount.setRange (-100.0, 100.0, 0.1);
        amount.getProperties().set ("bipolar", true);
        amount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 22);
        amount.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " %"; };
        amount.valueFromTextFunction = [this] (const juce::String& text) { return valueFromPlainText (text, "%", amount.getValue()); };
        amount.onDragEnd = [this] { commit(); };
        amount.onValueChange = [this] { if (! amount.isMouseButtonDown()) commit(); };
        amount.setTooltip ("Amount: how far the full swing of the source moves the destination (of its whole range). Negative: the other way. "
                           "One drag = one undo step");
        smooth.setSliderStyle (juce::Slider::LinearHorizontal);
        smooth.setScrollWheelEnabled (false);
        smooth.setRange (0.0, 100.0, 1.0);
        smooth.setTextBoxStyle (juce::Slider::TextBoxRight, false, 40, 22);
        smooth.textFromValueFunction = [] (double v) { return juce::String ((int) v) + " %"; };
        smooth.valueFromTextFunction = [this] (const juce::String& text) { return valueFromPlainText (text, "%", smooth.getValue()); };
        smooth.onDragEnd = [this] { commit(); };
        smooth.onValueChange = [this] { if (! smooth.isMouseButtonDown()) commit(); };
        smooth.setTooltip ("Smoothing of this route (100 % = 0.5 s)");
        curve.addItemList ({ "Linear", "Exp", "Log", "S" }, 1);
        curve.onChange = [this] { commit(); };
        curve.setTooltip ("Response curve of this route");
        polarity.setClickingTogglesState (true);
        polarity.setTooltip ("Bi: the source swings the destination both ways around its knob. Uni: it pushes one way from the knob");
        polarity.onClick = [this] { commit(); };
        on.setButtonText ("");
        on.setTooltip ("Route on / off");
        on.onClick = [this] { commit(); };
        via.setTooltip ("Via: a second source that scales this route (0..1). Click to choose one, or none");
        via.onClick = [this] { chooseVia(); };
        dup.setButtonText ("+");
        dup.setTooltip ("Duplicate this route");
        dup.onClick = [this] {
            auto routes = owner.proc.getModRoutes();
            if (index < (int) routes.size()) { routes.insert (routes.begin() + index + 1, routes[(size_t) index]); owner.apply (routes, index + 1); }
        };
        del.setButtonText ("x");
        del.setTooltip ("Delete this route");
        del.onClick = [this] {
            auto routes = owner.proc.getModRoutes();
            if (index < (int) routes.size()) { routes.erase (routes.begin() + index); owner.apply (routes); }
        };
        for (juce::Component* c : { (juce::Component*) &on, (juce::Component*) &via, (juce::Component*) &amount, (juce::Component*) &polarity,
                                    (juce::Component*) &curve, (juce::Component*) &smooth, (juce::Component*) &dup, (juce::Component*) &del })
        {
            c->setWantsKeyboardFocus (false);
            addAndMakeVisible (c);
        }
    }

    void set (int routeIndex, bool striped)
    {
        index = routeIndex;
        stripe = striped;
        const auto& routes = owner.proc.getModRoutes();
        if (index < 0 || index >= (int) routes.size()) return;
        const auto& r = routes[(size_t) index];
        source = mod::sourceFromId (r.source);
        sourceText = source >= 0 ? modui::sourceName (owner.proc, source) : juce::String (r.source);
        destText = destinationName (r.destination);
        destId = juce::String (r.destination);
        const int v = r.via.empty() ? -1 : mod::sourceFromId (r.via);
        via.setButtonText (r.via.empty() ? juce::String (juce::CharPointer_UTF8 ("\xe2\x80\x94")) : (v >= 0 ? modui::shortSourceName (owner.proc, v) : juce::String (r.via)));
        amount.setValue (r.amount * 100.0, juce::dontSendNotification);
        smooth.setValue (r.smoothing * 100.0, juce::dontSendNotification);
        curve.setSelectedId (r.curve + 1, juce::dontSendNotification);
        polarity.setToggleState (r.bipolar, juce::dontSendNotification);
        polarity.setButtonText (r.bipolar ? "Bi" : "Uni");
        on.setToggleState (r.enabled, juce::dontSendNotification);
        enabled = r.enabled;
        for (juce::Component* c : { (juce::Component*) &via, (juce::Component*) &amount, (juce::Component*) &polarity, (juce::Component*) &curve, (juce::Component*) &smooth })
            c->setAlpha (r.enabled ? 1.0f : 0.45f);
        updateInfo();
        repaint();
    }

    void updateInfo()
    {
        const auto& routes = owner.proc.getModRoutes();
        if (index < 0 || index >= (int) routes.size()) return;
        const auto p = owner.proc.routeProblem (index);
        const bool poly = owner.proc.routeIsPoly (routes[(size_t) index]);
        if (p != problem || poly != perNote)
        {
            problem = p;
            perNote = poly;
            repaint();
        }
    }

    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat();
        if (stripe) { g.setColour (col::panelHi.withAlpha (0.3f)); g.fillRoundedRectangle (b, 4.0f); }
        const auto c = columns (getLocalBounds(), owner.options.sourceColumn);
        auto two = [&] (juce::Rectangle<int> r, const juce::String& first, const juce::String& second, juce::Colour firstColour, juce::Colour secondColour, bool bold) {
            const float alpha = enabled ? 1.0f : 0.5f;
            g.setColour (firstColour.withMultipliedAlpha (alpha));
            g.setFont (font (13.0f, bold));
            g.drawFittedText (first, r.withTrimmedBottom (second.isEmpty() ? 0 : 13), juce::Justification::centredLeft, 1, 0.8f);
            if (second.isEmpty()) return;
            g.setColour (secondColour);
            g.setFont (font (10.5f));
            g.drawFittedText (second, r.withTrimmedTop (r.getHeight() - 14), juce::Justification::centredLeft, 1, 0.8f);
        };
        if (owner.options.sourceColumn)
            two (c.source, sourceText, perNote ? "each note" : "global", hotSource ? owner.tok.accent : col::text, col::textDim, true);
        two (c.dest, destText, problem.isNotEmpty() ? juce::String ("! ") + problem : (owner.options.sourceColumn ? juce::String() : (perNote ? "each note" : juce::String())),
             col::text, problem.isNotEmpty() ? col::warn : col::textDim, false);
    }

    void resized() override
    {
        const auto c = columns (getLocalBounds(), owner.options.sourceColumn);
        on.setBounds (c.on.withSizeKeepingCentre (c.on.getWidth(), 24));
        via.setBounds (c.via.reduced (0, 5));
        amount.setBounds (c.amount.reduced (0, 4));
        polarity.setBounds (c.polarity.reduced (0, 5));
        curve.setBounds (c.curve.reduced (0, 5));
        smooth.setBounds (c.smooth.reduced (0, 4));
        dup.setBounds (c.dup.reduced (0, 6));
        del.setBounds (c.del.reduced (0, 6));
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        const bool h = owner.options.sourceColumn && columns (getLocalBounds(), true).source.contains (e.getPosition());
        if (h != hotSource)
        {
            hotSource = h;
            setMouseCursor (h ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }
    }
    void mouseExit (const juce::MouseEvent&) override { if (hotSource) { hotSource = false; repaint(); } }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (owner.options.sourceColumn && columns (getLocalBounds(), true).source.contains (e.getPosition()) && e.mouseWasClicked() && source >= 0 && owner.onOpenSource)
            owner.onOpenSource (source);
    }
    juce::String getTooltip() override
    {
        return destId + (problem.isNotEmpty() ? "\nDoes nothing now: " + problem : juce::String())
             + (perNote ? "\nRuns for each note by itself (a per-note source)" : juce::String ("\nGlobal: one value for all notes"))
             + (owner.options.sourceColumn ? "\nClick the source to edit it" : juce::String());
    }

    int index = -1;
    juce::ToggleButton on;
    juce::TextButton via, polarity, dup, del;
    SeriesSlider amount, smooth;
    juce::ComboBox curve;
    juce::String problem;
    bool perNote = false;

private:
    void commit()
    {
        auto routes = owner.proc.getModRoutes();
        if (index < 0 || index >= (int) routes.size()) return;
        auto& r = routes[(size_t) index];
        r.amount = (float) amount.getValue() / 100.0f;
        r.smoothing = (float) smooth.getValue() / 100.0f;
        r.curve = curve.getSelectedId() - 1;
        r.bipolar = polarity.getToggleState();
        r.enabled = on.getToggleState();
        owner.apply (routes);
    }

    void chooseVia()
    {
        const auto& routes = owner.proc.getModRoutes();
        if (index < 0 || index >= (int) routes.size()) return;
        const int current = routes[(size_t) index].via.empty() ? -1 : mod::sourceFromId (routes[(size_t) index].via);
        auto menu = modui::sourceMenu (owner.proc, {}, current);
        juce::PopupMenu root;
        root.addItem (100000, "None", true, current < 0);
        root.addSeparator();
        for (juce::PopupMenu::MenuItemIterator it (menu); it.next();)
            root.addSubMenu (it.getItem().text, *it.getItem().subMenu);
        juce::Component::SafePointer<Row> safe (this);
        const int at = index;
        showMenuFor (via, std::move (root), juce::PopupMenu::Options().withTargetComponent (&via), [safe, at] (int picked) {
            if (safe == nullptr || picked <= 0) return;
            auto rs = safe->owner.proc.getModRoutes();
            if (at >= (int) rs.size()) return;
            rs[(size_t) at].via = picked == 100000 ? std::string() : std::string (mod::sourceId (picked - 1));
            safe->owner.apply (rs);
        });
    }

    RouteTable& owner;
    int source = -1;
    bool stripe = false, enabled = true, hotSource = false;
    juce::String sourceText, destText, destId;
};

RouteTable::RouteTable (SonoveilAudioProcessor& p, const ThemeTokens& tokens, Options o) : proc (p), tok (tokens), options (o)
{
    search.setTextToShowWhenEmpty ("Search source / destination", col::textDim);
    search.onTextChange = [this] { page = 0; rebuild(); };
    sourceFilter.setTooltip ("Show the routes of one group of sources, or of one source");
    sourceFilter.addItem ("All sources", 1);
    for (int k = 0; k < modui::numKinds; ++k) sourceFilter.addItem ("All " + modui::kindName (k), 100 + k);
    sourceFilter.addSeparator();
    for (int s = 0; s < mod::numSources; ++s) sourceFilter.addItem (jstr (mod::sourceName (s)), 1000 + s);
    sourceFilter.setSelectedId (1, juce::dontSendNotification);
    sourceFilter.onChange = [this] { page = 0; rebuild(); };
    areaFilter.setTooltip ("Show the routes into one part of the sound");
    areaFilter.addItem ("All destinations", 1);
    for (int a = 0; a < modui::numAreas; ++a) areaFilter.addItem (modui::areaName (a), 100 + a);
    areaFilter.setSelectedId (1, juce::dontSendNotification);
    areaFilter.onChange = [this] { destinationOnly = {}; page = 0; rebuild(); };
    scopeFilter.setTooltip ("Global: one value for all notes. Each note: per-note (Poly) routes, computed for every voice");
    scopeFilter.addItemList ({ "Voice + Global", "Global", "Each note" }, 1);
    scopeFilter.setSelectedId (1, juce::dontSendNotification);
    scopeFilter.onChange = [this] { page = 0; rebuild(); };
    clear.setTooltip ("Clear the search and the filters");
    clear.onClick = [this] { clearFilters(); };
    prev.onClick = [this] { showPage (page - 1); };
    next.onClick = [this] { showPage (page + 1); };
    prev.setTooltip ("Previous page");
    next.setTooltip ("Next page");
    add.setTooltip (options.sourceColumn ? "Add a route: choose the source, then the destination" : "Add a destination for this source");
    add.onClick = [this] { addRoute(); };
    styleLabel (count, 12.0f);
    styleLabel (pageLabel, 12.0f, col::textDim, juce::Justification::centred);
    for (juce::Component* c : { (juce::Component*) &search, (juce::Component*) &sourceFilter, (juce::Component*) &areaFilter, (juce::Component*) &scopeFilter,
                                (juce::Component*) &clear })
    {
        c->setWantsKeyboardFocus (c == &search);
        addChildComponent (c);
        c->setVisible (options.filters);
    }
    clear.setVisible (false);
    for (juce::Component* c : { (juce::Component*) &prev, (juce::Component*) &next, (juce::Component*) &add, (juce::Component*) &count, (juce::Component*) &pageLabel })
    {
        c->setWantsKeyboardFocus (false);
        addAndMakeVisible (c);
    }
    startTimerHz (4);
}

RouteTable::~RouteTable() { stopTimer(); }

int RouteTable::numPages() const noexcept { return juce::jmax (1, ((int) shown.size() + rowsPerPage() - 1) / rowsPerPage()); }

bool RouteTable::filtersActive() const
{
    return search.getText().trim().isNotEmpty() || sourceFilter.getSelectedId() != 1 || areaFilter.getSelectedId() != 1 || scopeFilter.getSelectedId() != 1
        || destinationOnly.isNotEmpty();
}

bool RouteTable::passesFilters (int i) const
{
    const auto& routes = proc.getModRoutes();
    const auto& r = routes[(size_t) i];
    const int s = mod::sourceFromId (r.source);
    if (fixedSource && s != fixedSource()) return false;
    if (! options.filters) return true;
    if (destinationOnly.isNotEmpty() && juce::String (r.destination) != destinationOnly) return false;
    if (const int sf = sourceFilter.getSelectedId(); sf >= 1000) { if (s != sf - 1000) return false; }
    else if (sf >= 100) { if (s < 0 || modui::kindOf (s) != sf - 100) return false; }
    if (const int af = areaFilter.getSelectedId(); af >= 100 && modui::areaOf (r.destination) != af - 100) return false;
    if (const int sc = scopeFilter.getSelectedId(); sc > 1 && proc.routeIsPoly (r) != (sc == 3)) return false;
    const auto q = search.getText().trim();
    if (q.isNotEmpty())
    {
        const int v = r.via.empty() ? -1 : mod::sourceFromId (r.via);
        const auto text = (s >= 0 ? modui::sourceName (proc, s) + " " + jstr (mod::sourceName (s)) : juce::String (r.source)) + " " + destinationName (r.destination) + " "
                        + juce::String (r.destination) + (v >= 0 ? " " + modui::sourceName (proc, v) : juce::String());
        if (! text.containsIgnoreCase (q)) return false;
    }
    return true;
}

void RouteTable::rebuild()
{
    const auto& routes = proc.getModRoutes();
    shown.clear();
    for (int i = 0; i < (int) routes.size(); ++i)
        if (passesFilters (i)) shown.push_back (i);
    page = juce::jlimit (0, numPages() - 1, page);
    int total = 0;
    if (fixedSource)
        for (const auto& r : routes) total += mod::sourceFromId (r.source) == fixedSource() ? 1 : 0;
    else
        total = (int) routes.size();
    juce::String text;
    if ((int) shown.size() != total) text << (int) shown.size() << " of ";
    text << total << (total == 1 ? " route" : " routes");
    if (! fixedSource) text << "  (" << (int) routes.size() << " / " << mod::maxRoutes << ")";
    count.setText (text, juce::dontSendNotification);
    count.setTooltip ((int) shown.size() != total ? juce::String ((int) (total - (int) shown.size())) + " route(s) hidden by the search / filters: Show all lists them again"
                                                   : juce::String ("Routes in this sound (at most ") + juce::String (mod::maxRoutes) + ")");
    clear.setVisible (options.filters && filtersActive());
    pageLabel.setText (juce::String (page + 1) + " / " + juce::String (numPages()), juce::dontSendNotification);
    prev.setEnabled (page > 0);
    next.setEnabled (page + 1 < numPages());
    seenVersion = proc.routesVersion.load();
    seenGeneration = proc.presetGeneration.load();
    layoutToolbar();
    fillRows();
    repaint();
}

void RouteTable::fillRows()
{
    const int first = page * rowsPerPage();
    for (int k = 0; k < (int) rows.size(); ++k)
    {
        const int at = first + k;
        auto& row = *rows[(size_t) k];
        if (at < (int) shown.size())
        {
            row.set (shown[(size_t) at], k % 2 == 1);
            row.setVisible (true);
        }
        else
        {
            row.index = -1;
            row.setVisible (false);
        }
    }
}

void RouteTable::refresh()
{
    if (proc.routesVersion.load() != seenVersion || proc.presetGeneration.load() != seenGeneration) rebuild();
}

void RouteTable::timerCallback()
{
    if (! isShowing()) return;
    refresh();
    // why a route does nothing changes with the parameters too (a layer switched off, a scope): a few times a second
    for (auto& r : rows)
        if (r->isVisible()) r->updateInfo();
    if (flashIndex >= 0 && juce::Time::getMillisecondCounter() > flashUntil) { flashIndex = -1; repaint(); }
}

void RouteTable::showPage (int p)
{
    page = juce::jlimit (0, numPages() - 1, p);
    rebuild();
}

std::vector<int> RouteTable::routesOnPage() const
{
    std::vector<int> out;
    for (const auto& r : rows)
        if (r->isVisible() && r->index >= 0) out.push_back (r->index);
    return out;
}

RouteTable::Row* RouteTable::rowFor (int routeIndex) const
{
    for (const auto& r : rows)
        if (r->isVisible() && r->index == routeIndex) return r.get();
    return nullptr;
}

void RouteTable::clearFilters()
{
    search.setText ({}, juce::dontSendNotification);
    sourceFilter.setSelectedId (1, juce::dontSendNotification);
    areaFilter.setSelectedId (1, juce::dontSendNotification);
    scopeFilter.setSelectedId (1, juce::dontSendNotification);
    destinationOnly = {};
    page = 0;
    rebuild();
}

void RouteTable::setSourceFilter (int s)
{
    sourceFilter.setSelectedId (s >= 0 ? 1000 + s : 1, juce::dontSendNotification);
    page = 0;
    rebuild();
}

void RouteTable::setDestinationFilter (const juce::String& id)
{
    destinationOnly = id;
    areaFilter.setSelectedId (1, juce::dontSendNotification);
    page = 0;
    rebuild();
}

void RouteTable::highlight (int index)
{
    rebuild();
    if (index < 0 || index >= (int) proc.getModRoutes().size()) return;
    if (std::find (shown.begin(), shown.end(), index) == shown.end() && options.filters)
    {
        // the filters hide it: show everything rather than lose it
        search.setText ({}, juce::dontSendNotification);
        sourceFilter.setSelectedId (1, juce::dontSendNotification);
        areaFilter.setSelectedId (1, juce::dontSendNotification);
        scopeFilter.setSelectedId (1, juce::dontSendNotification);
        destinationOnly = {};
        rebuild();
    }
    const auto it = std::find (shown.begin(), shown.end(), index);
    if (it == shown.end()) return;
    page = (int) (it - shown.begin()) / rowsPerPage();
    flashIndex = index;
    flashUntil = juce::Time::getMillisecondCounter() + 1800;
    rebuild();
}

void RouteTable::apply (std::vector<Route> routes, int highlightAfter)
{
    const auto problem = proc.editModRoutes (std::move (routes));
    if (problem.isNotEmpty() && onStatus) onStatus ("Route not changed: " + problem, true);
    // rebuild asynchronously: a row may be the caller
    juce::Component::SafePointer<RouteTable> safe (this);
    juce::MessageManager::callAsync ([safe, highlightAfter, ok = problem.isEmpty()] {
        if (safe == nullptr) return;
        if (ok && highlightAfter >= 0) safe->highlight (highlightAfter);
        else safe->rebuild();
    });
}

void RouteTable::addRoute()
{
    juce::Component::SafePointer<RouteTable> safe (this);
    auto askDestination = [safe] (int s) {
        if (safe == nullptr) return;
        juce::PopupMenu dests;
        auto ids = std::make_shared<std::vector<std::string>>();
        addDestinations (dests, *ids);
        showMenuFor (*safe, std::move (dests), juce::PopupMenu::Options().withTargetComponent (&safe->add), [safe, ids, s] (int d) {
            if (safe == nullptr || d <= 0 || d > (int) ids->size()) return;
            const auto paramId = juce::String ((*ids)[(size_t) d - 1]);
            const auto sourceId = jstr (mod::sourceId (s));
            if (const auto problem = safe->proc.routeProblemFor (sourceId, paramId); problem.isNotEmpty())
            {
                if (safe->onStatus) safe->onStatus ("Route not added: " + problem, true);
                return;
            }
            const auto problem = safe->proc.addModRoute (sourceId, paramId);
            if (problem.isNotEmpty() && safe->onStatus) safe->onStatus ("Route not added: " + problem, true);
            else if (safe->onStatus) safe->onStatus (modui::sourceName (safe->proc, s) + " > " + destinationName (paramId.toStdString()) + " (25 %) added.", false);
            safe->highlight ((int) safe->proc.getModRoutes().size() - 1);
        });
    };
    if (fixedSource)
    {
        askDestination (fixedSource());
        return;
    }
    showMenuFor (*this, modui::sourceMenu (proc), juce::PopupMenu::Options().withTargetComponent (&add), [askDestination] (int picked) {
        if (picked > 0) askDestination (picked - 1);
    });
}

void RouteTable::paint (juce::Graphics& g)
{
    const int listTop = captionY + captionHeight;
    const auto c = columns (juce::Rectangle<int> (0, captionY, getWidth(), rowHeight), options.sourceColumn);
    g.setColour (col::textDim);
    g.setFont (font (11.0f));
    auto text = [&] (const char* t, juce::Rectangle<int> r) { g.drawText (t, r.withY (captionY).withHeight (captionHeight), juce::Justification::centredLeft); };
    text ("On", c.on);
    if (options.sourceColumn) text ("Source", c.source);
    text ("Via", c.via);
    text ("Destination", c.dest);
    text ("Amount", c.amount);
    text ("Polarity", c.polarity);
    text ("Curve", c.curve);
    text ("Smoothing", c.smooth);
    if (shown.empty())
    {
        g.setFont (font (13.0f));
        const bool none = proc.getModRoutes().empty() || fixedSource;
        g.drawFittedText (! none && options.filters && filtersActive() ? juce::String ("No route matches the search / filters. Show all lists every route.")
                                                                         : (emptyText.isNotEmpty() ? emptyText : juce::String ("No routes yet. Drag a source onto any knob, or use Add.")),
                          juce::Rectangle<int> (0, listTop, getWidth(), getHeight() - listTop).reduced (20), juce::Justification::centred, 3);
    }
}

void RouteTable::paintOverChildren (juce::Graphics& g)
{
    if (flashIndex < 0) return;
    if (auto* r = rowFor (flashIndex))
    {
        g.setColour (tok.accent);
        g.drawRoundedRectangle (r->getBounds().toFloat().reduced (0.5f), 5.0f, 2.0f);
    }
}

void RouteTable::layoutToolbar()
{
    auto top = getLocalBounds().removeFromTop (toolbarHeight);
    add.setBounds (top.removeFromRight (76).reduced (0, 1));
    top.removeFromRight (8);
    next.setBounds (top.removeFromRight (28).reduced (0, 1));
    pageLabel.setBounds (top.removeFromRight (54));
    prev.setBounds (top.removeFromRight (28).reduced (0, 1));
    top.removeFromRight (8);
    if (options.filters)
    {
        if (clear.isVisible()) { clear.setBounds (top.removeFromRight (74).reduced (0, 1)); top.removeFromRight (6); }
        count.setBounds (top.removeFromRight (150));
        top.removeFromRight (6);
        scopeFilter.setBounds (top.removeFromRight (122).reduced (0, 1));
        top.removeFromRight (6);
        areaFilter.setBounds (top.removeFromRight (140).reduced (0, 1));
        top.removeFromRight (6);
        sourceFilter.setBounds (top.removeFromRight (140).reduced (0, 1));
        top.removeFromRight (6);
        search.setBounds (top.reduced (0, 1));
    }
    else
        count.setBounds (top.removeFromRight (juce::jmin (200, top.getWidth())));
}

void RouteTable::resized()
{
    layoutToolbar();
    auto r = getLocalBounds();
    r.removeFromTop (toolbarHeight + 4);
    captionY = r.getY();
    r.removeFromTop (captionHeight);
    // as many rows as fit (no scrolling, PS-002 R30); the rest are on the next pages
    const int fit = juce::jmax (1, r.getHeight() / rowHeight);
    if (fit != (int) rows.size())
    {
        while ((int) rows.size() < fit)
        {
            rows.push_back (std::make_unique<Row> (*this));
            addChildComponent (*rows.back());
        }
        while ((int) rows.size() > fit) rows.pop_back();
        page = juce::jlimit (0, numPages() - 1, page);
        pageLabel.setText (juce::String (page + 1) + " / " + juce::String (numPages()), juce::dontSendNotification);
        prev.setEnabled (page > 0);
        next.setEnabled (page + 1 < numPages());
    }
    for (int k = 0; k < (int) rows.size(); ++k) rows[(size_t) k]->setBounds (r.getX(), r.getY() + k * rowHeight, r.getWidth(), rowHeight);
    fillRows();
}
} // namespace ui
