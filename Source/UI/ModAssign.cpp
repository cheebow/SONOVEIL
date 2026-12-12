#include "UI/ModAssign.h"

#include "Core/ParameterRegistry.h"

#include <map>

namespace ui
{
using sonoveil::mod::Route;
namespace mod = sonoveil::mod;

namespace
{
juce::String str (std::string_view s) { return juce::String (juce::CharPointer_UTF8 (s.data()), s.size()); }
} // namespace

// Readable destination name: the parameter's host name.
juce::String destinationName (const std::string& id)
{
    const auto* d = sonoveil::params::find (id);
    return d != nullptr ? str (d->name) : juce::String (id);
}

// Hierarchical menu of all modulatable parameters (path from the id: layer.a.fm.op2.index ->
// Layer A > fm > op2 > Index). `onPick` receives the id.
void addDestinations (juce::PopupMenu& root, std::vector<std::string>& idsOut)
{
    std::map<juce::String, juce::PopupMenu> groups;
    std::map<juce::String, std::map<juce::String, juce::PopupMenu>> sub;
    for (const auto& d : sonoveil::params::all())
    {
        if (! d.modulatable) continue;
        const juce::String id = str (d.id);
        const auto parts = juce::StringArray::fromTokens (id, ".", "");
        const juce::String group = str (d.group);
        idsOut.push_back (std::string (d.id));
        const int itemId = (int) idsOut.size();
        juce::String section = parts.size() > 3 ? parts[2] : juce::String();
        if (parts[0] == "layer" && parts.size() > 3) section = parts[2] + (parts.size() > 4 ? " " + parts[3] : juce::String());
        if (section.isNotEmpty()) sub[group][section].addItem (itemId, str (d.name).fromFirstOccurrenceOf (" ", false, false).fromFirstOccurrenceOf (" ", false, false));
        else groups[group].addItem (itemId, str (d.name));
    }
    juce::StringArray order;
    for (const auto& d : sonoveil::params::all()) order.addIfNotAlreadyThere (str (d.group));
    for (const auto& g : order)
    {
        juce::PopupMenu m = groups.count (g) ? groups[g] : juce::PopupMenu();
        if (sub.count (g))
            for (auto& [name, menu] : sub[g]) m.addSubMenu (name, menu);
        if (m.getNumItems() > 0) root.addSubMenu (g, m);
    }
}

// ============================================================================ XYPad
XYPad::XYPad (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, int pad) : tok (tokens)
{
    px = apvts.getParameter ("xy." + juce::String (pad) + ".x");
    py = apvts.getParameter ("xy." + juce::String (pad) + ".y");
    title = "XY " + juce::String (pad);
    setAssigned (true, true);
    startTimerHz (20);
}

void XYPad::setAssigned (bool x, bool y)
{
    hasX = x;
    hasY = y;
    const bool none = ! x && ! y;
    setAlpha (none ? 0.45f : 1.0f);
    setMouseCursor (none ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    setTooltip (none ? "No targets: this pad changes nothing in this sound. Click to assign targets in Advanced > MACROS."
                     : "XY pad (host automatable). Drag to move, double-click to centre. Assign targets in Advanced > MACROS.");
    repaint();
}

void XYPad::moveTo (juce::Point<float> p)
{
    const auto r = getLocalBounds().toFloat().reduced (6.0f);
    if (px != nullptr) px->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, (p.x - r.getX()) / r.getWidth()));
    if (py != nullptr) py->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, 1.0f - (p.y - r.getY()) / r.getHeight()));
}

void XYPad::mouseDown (const juce::MouseEvent& e)
{
    inert = ! hasX && ! hasY;
    if (inert) return;
    for (auto* p : { px, py }) if (p != nullptr) p->beginChangeGesture();
    centring = e.getNumberOfClicks() >= 2; // the second click of a double-click: centre, do not jump to the click first
    if (! centring) moveTo (e.position);
}
void XYPad::mouseDrag (const juce::MouseEvent& e) { if (! inert && ! centring) moveTo (e.position); }
void XYPad::mouseUp (const juce::MouseEvent& e)
{
    if (inert)
    {
        inert = false;
        if (e.mouseWasClicked() && onUnassignedClick) onUnassignedClick();
        return;
    }
    for (auto* p : { px, py }) if (p != nullptr) p->endChangeGesture();
    centring = false;
}
void XYPad::mouseDoubleClick (const juce::MouseEvent&)
{
    if (inert || (! hasX && ! hasY)) return;
    // inside the gesture mouseDown opened (mouseUp closes it): no nested begin / end
    for (auto* p : { px, py }) if (p != nullptr) p->setValueNotifyingHost (0.5f);
}

void XYPad::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (6.0f);
    g.setColour (col::bg);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (col::outline);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
    g.drawVerticalLine ((int) r.getCentreX(), r.getY(), r.getBottom());
    const float x = r.getX() + (px != nullptr ? px->getValue() : 0.5f) * r.getWidth();
    const float y = r.getBottom() - (py != nullptr ? py->getValue() : 0.5f) * r.getHeight();
    g.setColour (tok.accent.withAlpha (0.25f));
    g.fillEllipse (x - 14.0f, y - 14.0f, 28.0f, 28.0f);
    g.setColour (tok.accent);
    g.fillEllipse (x - 6.0f, y - 6.0f, 12.0f, 12.0f);
    g.setColour (col::textDim);
    g.setFont (font (11.5f));
    if (hasX || hasY)
    {
        // an axis that moves nothing says so in place of its name
        g.setColour (hasX ? col::textDim : col::textDim.withAlpha (0.55f));
        g.drawText (hasX ? xName : juce::String ("X: no target"), r.reduced (6.0f, 4.0f), juce::Justification::bottomRight);
        g.setColour (hasY ? col::textDim : col::textDim.withAlpha (0.55f));
        g.drawText (hasY ? yName : juce::String ("Y: no target"), r.reduced (6.0f, 4.0f), juce::Justification::topLeft);
        g.setColour (col::textDim);
    }
    else
        g.drawText ("No targets", r.reduced (6.0f, 4.0f), juce::Justification::centredTop);
    g.setFont (font (11.5f, true));
    g.drawText (title, r.reduced (6.0f, 4.0f), juce::Justification::bottomLeft);
}

// ============================================================================ AssignPage
// A macro as a dial that selects itself when touched; the number of its targets in the corner; a grip in the
// other corner drags the macro onto a knob; "now" = the macro's effective value when routes move it.
class AssignPage::Tile final : public juce::Component
{
public:
    Tile (AssignPage& o, int s, const juce::String& paramId) : source (s), knob (o.proc.apvts, paramId, {}), grip (o.proc, s), owner (o)
    {
        addAndMakeVisible (knob);
        addAndMakeVisible (grip);
        knob.addMouseListener (this, true); // touching the dial selects the macro (and turns it)
        if (const auto i = sonoveil::params::indexOf (paramId.toStdString())) registryIndex = (int) *i;
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const bool sel = owner.selectedSource == source;
        if (sel)
        {
            g.setColour (col::panelHi);
            g.fillRoundedRectangle (b, 8.0f);
            g.setColour (owner.tok.accent);
            g.drawRoundedRectangle (b, 8.0f, 2.0f);
        }
        else if (hot)
        {
            g.setColour (col::panelHi.withAlpha (0.5f));
            g.fillRoundedRectangle (b, 8.0f);
        }
    }
    void paintOverChildren (juce::Graphics& g) override
    {
        if (count > 0)
        {
            const auto badge = juce::Rectangle<float> (18.0f, 16.0f).withPosition ((float) getWidth() - 23.0f, 5.0f);
            g.setColour (owner.tok.accent);
            g.fillRoundedRectangle (badge, 8.0f);
            g.setColour (col::bg);
            g.setFont (font (11.0f, true));
            g.drawText (juce::String (count), badge, juce::Justification::centred);
        }
        if (nowText.isNotEmpty())
        {
            g.setColour (owner.tok.accentPartner);
            g.setFont (font (10.5f));
            g.drawText (nowText, getLocalBounds().removeFromBottom (12), juce::Justification::centred);
        }
    }
    void resized() override
    {
        knob.setBounds (getLocalBounds().reduced (3, 0).withSizeKeepingCentre (getWidth() - 6, knobSize::M + knobSize::textH)); // the dial is exactly M
        grip.setTopLeftPosition (5, 5);
    }
    void mouseDown (const juce::MouseEvent&) override { owner.selectSource (source); }
    void mouseEnter (const juce::MouseEvent&) override { if (! hot) { hot = true; repaint(); } }
    void mouseExit (const juce::MouseEvent& e) override
    {
        if (hot && ! getLocalBounds().contains (e.getEventRelativeTo (this).getPosition())) { hot = false; repaint(); }
    }
    // the macro's effective value (base + the routes into it), when routes move it and audio runs
    void updateNow (bool live)
    {
        juce::String t;
        if (live && knob.isModulated() && registryIndex >= 0)
            t = "now " + juce::String (owner.proc.getEffectiveNormalised (registryIndex) * 100.0f, 1) + " %";
        if (t != nowText) { nowText = t; repaint(); }
    }
    int source;
    int count = 0;
    HostKnob knob;
    SourceGrip grip;

private:
    AssignPage& owner;
    bool hot = false;
    int registryIndex = -1;
    juce::String nowText;
};

// A source chip: click = select it, drag = assign it to a knob.
class AssignPage::Chip final : public juce::TextButton
{
public:
    explicit Chip (int s) : source (s) {}
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() >= 6) { dragged = true; modui::startSourceDrag (*this, source); return; }
        juce::TextButton::mouseDrag (e);
    }
    void mouseDown (const juce::MouseEvent& e) override { dragged = false; juce::TextButton::mouseDown (e); }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (dragged) { dragged = false; setState (juce::Button::buttonNormal); return; } // a drag is no click
        juce::TextButton::mouseUp (e);
    }
    int source;

private:
    bool dragged = false;
};

AssignPage::AssignPage (SonoveilAudioProcessor& p, const ThemeTokens& tokens) : proc (p), tok (tokens)
{
    for (int i = 0; i < 8; ++i) addAndMakeVisible (tiles.add (new Tile (*this, mod::macroSound1 + i, juce::String (sonoveil::params::soundMacroId (i + 1)))));
    for (int i = 0; i < 8; ++i) addAndMakeVisible (tiles.add (new Tile (*this, mod::macroFx1 + i, juce::String (sonoveil::params::fxMacroId (i + 1)))));
    for (int s = mod::xy1x; s <= mod::xy2y; ++s) chipSources.push_back (s);
    for (int s : { (int) mod::modWheel, (int) mod::aftertouch }) chipSources.push_back (s);
    for (int s = mod::velocity; s <= mod::filterEnvD; ++s) chipSources.push_back (s);
    for (int s : chipSources)
    {
        auto* b = chips.add (new Chip (s));
        b->setClickingTogglesState (true);
        b->setRadioGroupId (7302);
        b->setWantsKeyboardFocus (false);
        b->onClick = [this, s, b] { if (b->getToggleState()) selectSource (s); };
        b->setTooltip (str (mod::sourceName (s)) + ": click to show and edit what it moves; drag onto a knob to modulate it");
        addAndMakeVisible (b);
    }
    styleLabel (heading, 16.0f, col::text);
    heading.setFont (font (16.0f, true));
    nameEditor.setTextToShowWhenEmpty ("Display name", col::textDim);
    nameEditor.setTooltip ("The name shown on the Simple page and in the host");
    nameEditor.onReturnKey = [this] { nameEditor.unfocusAllComponents(); };
    nameEditor.onFocusLost = [this] {
        auto meta = proc.getCurrentSound();
        const int s = selectedSource;
        if (s >= mod::macroSound1 && s <= mod::macroFx8) meta.macroNames[(size_t) (s - mod::macroSound1)] = nameEditor.getText().trim();
        else if (s >= mod::xy1x && s <= mod::xy2y) meta.xyNames[(size_t) (s - mod::xy1x)] = nameEditor.getText().trim();
        else return;
        proc.setCurrentSoundMetadata (meta);
        updateTiles();
        heading.setText (sourceLabel (s), juce::dontSendNotification);
    };
    inMatrix.setWantsKeyboardFocus (false);
    inMatrix.setTooltip ("MODULATION > Matrix with the routes of this source (the same routes: an edit there shows here)");
    inMatrix.onClick = [this] { if (onShowInMatrix) onShowInMatrix (selectedSource); };
    table = std::make_unique<RouteTable> (proc, tok, RouteTable::Options { false, false });
    table->fixedSource = [this] { return selectedSource; };
    table->emptyText = "No targets yet. Add... chooses a knob for this source; or drag the grip (top left of a macro) or a chip onto any knob.";
    table->onStatus = [this] (const juce::String& t, bool e) { if (onStatus) onStatus (t, e); };
    for (auto* c : std::initializer_list<juce::Component*> { &heading, &nameEditor, &inMatrix, table.get() }) addAndMakeVisible (c);
    selectSource (mod::macroSound1);
    startTimerHz (10);
}

AssignPage::~AssignPage() { stopTimer(); }

AssignPage::Tile* AssignPage::tileFor (int source) const
{
    for (auto* t : tiles)
        if (t->source == source) return t;
    return nullptr;
}

juce::Component* AssignPage::chipFor (int source) const
{
    for (auto* c : chips)
        if (c->source == source) return c;
    return nullptr;
}

void AssignPage::timerCallback()
{
    if (! isShowing()) return;
    // "now": only while audio runs (the values are the audio thread's)
    const auto blocks = proc.getMeterBlocks();
    const bool live = blocks != lastBlocks;
    lastBlocks = blocks;
    for (auto* t : tiles) t->updateNow (live);
}

int AssignPage::chipGroup (int s)
{
    if (s >= mod::xy1x && s <= mod::xy2y) return 0;
    if (s >= mod::ampEnvA && s <= mod::ampEnvD) return 2;
    if (s >= mod::filterEnvA && s <= mod::filterEnvD) return 3;
    return 1; // wheel, aftertouch, velocity, key, note random
}

juce::String AssignPage::shortName (int s) const { return modui::shortSourceName (proc, s); }

juce::String AssignPage::sourceLabel (int s) const
{
    if (s >= mod::macroSound1 && s <= mod::macroSound8) return "Sound Macro " + juce::String (s - mod::macroSound1 + 1) + "  -  " + shortName (s);
    if (s >= mod::macroFx1 && s <= mod::macroFx8) return "FX Macro " + juce::String (s - mod::macroFx1 + 1) + "  -  " + shortName (s);
    if (s >= mod::xy1x && s <= mod::xy2y)
    {
        const auto n = proc.getCurrentSound().xyNames[(size_t) (s - mod::xy1x)];
        return shortName (s) + (n.isNotEmpty() ? "  -  " + n : juce::String());
    }
    return str (mod::sourceName (s));
}

void AssignPage::updateTiles()
{
    std::array<int, mod::numSources> n {};
    for (const auto& r : proc.getModRoutes())
        if (const int s = mod::sourceFromId (r.source); s >= 0) ++n[(size_t) s];
    for (auto* t : tiles)
    {
        t->knob.setCaption (shortName (t->source));
        t->grip.refreshTooltip();
        t->count = n[(size_t) t->source];
        t->repaint();
    }
    for (auto* c : chips)
    {
        const int s = c->source;
        c->setButtonText (shortName (s) + (n[(size_t) s] > 0 ? "  " + juce::String (n[(size_t) s]) : juce::String()));
        c->setToggleState (s == selectedSource, juce::dontSendNotification);
    }
}

void AssignPage::selectSource (int s)
{
    const bool changed = s != selectedSource;
    selectedSource = s;
    // light the chip of the selected source (none while a macro is selected)
    for (auto* c : chips) c->setToggleState (c->source == s, juce::dontSendNotification);
    heading.setText (sourceLabel (s), juce::dontSendNotification);
    const bool named = (s >= mod::macroSound1 && s <= mod::macroFx8) || (s >= mod::xy1x && s <= mod::xy2y);
    nameEditor.setVisible (named);
    const auto& meta = proc.getCurrentSound();
    if (s >= mod::macroSound1 && s <= mod::macroFx8) nameEditor.setText (meta.macroNames[(size_t) (s - mod::macroSound1)], false);
    else if (s >= mod::xy1x && s <= mod::xy2y) nameEditor.setText (meta.xyNames[(size_t) (s - mod::xy1x)], false);
    if (changed) table->showPage (0);
    table->rebuild();
    updateTiles();
    for (auto* t : tiles) t->repaint();
    resized();
    repaint();
}

void AssignPage::showRoute (int index)
{
    const auto& routes = proc.getModRoutes();
    if (index < 0 || index >= (int) routes.size()) return;
    selectSource (mod::sourceFromId (routes[(size_t) index].source));
    table->highlight (index);
}

void AssignPage::refresh()
{
    // presets / undo can replace the routes (names too): the table follows by itself; the tiles and names here
    if (proc.presetGeneration.load() != seenGeneration || proc.routesVersion.load() != seenVersion)
    {
        seenVersion = proc.routesVersion.load();
        seenGeneration = proc.presetGeneration.load();
        selectSource (selectedSource);
    }
}

void AssignPage::paint (juce::Graphics& g)
{
    paintPanel (g, soundArea, tok, "Sound Macros");
    paintPanel (g, fxArea, tok, "FX Macros");
    paintPanel (g, sourcesArea, tok, "Other Sources");
    {
        static const char* names[] = { "XY Pad", "Playing", "Amp Envelope", "Filter Envelope" };
        g.setColour (col::textDim);
        g.setFont (font (12.0f));
        for (size_t i = 0; i < groupLabelAreas.size(); ++i) g.drawText (names[i], groupLabelAreas[i], juce::Justification::centredLeft);
    }
    paintPanel (g, routesArea, tok, "Targets");
}

void AssignPage::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    const int tileH = knobSize::M + knobSize::textH + 14;
    const int panelH = kPanelHeader + tileH + 6;
    auto place = [&] (juce::Rectangle<int> panel, int first) {
        auto c = panelContent (panel, 10, 4);
        const int w = c.getWidth() / 8;
        for (int i = 0; i < 8; ++i) tiles[first + i]->setBounds (c.withX (c.getX() + i * w).withWidth (w).withSizeKeepingCentre (juce::jmin (w - 4, 124), tileH));
    };
    soundArea = r.removeFromTop (panelH);
    place (soundArea, 0);
    r.removeFromTop (6);
    fxArea = r.removeFromTop (panelH);
    place (fxArea, 8);
    r.removeFromTop (6);
    // other sources: two fixed rows, each with two labelled groups (XY Pad | Playing, Amp Envelope | Filter Envelope).
    // The second group starts at the same x on both rows; the chips shrink with the width instead of wrapping.
    {
        constexpr int chipH = 24, rowGap = 4, gap = 5, groupGap = 28, labelGap = 12;
        sourcesArea = r.removeFromTop (kPanelHeader + 2 * chipH + rowGap + 8);
        auto c = panelContent (sourcesArea, 14, 4);
        const auto labelFont = font (12.0f);
        static const char* names[] = { "XY Pad", "Playing", "Amp Envelope", "Filter Envelope" };
        auto textW = [&] (const juce::String& t, const juce::Font& f) { return juce::roundToInt (juce::GlyphArrangement::getStringWidth (f, t)); };
        std::array<std::vector<juce::TextButton*>, 4> groups;
        for (auto* chip : chips) groups[(size_t) chipGroup (chip->source)].push_back (chip);
        auto natural = [&] (int g) { int w = 0; for (auto* b : groups[(size_t) g]) w += juce::jmax (52, textW (b->getButtonText(), font (13.0f)) + 22) + gap; return w - gap; };
        const int label0 = juce::jmax (textW (names[0], labelFont), textW (names[2], labelFont)) + labelGap;
        const int label1 = juce::jmax (textW (names[1], labelFont), textW (names[3], labelFont)) + labelGap;
        const int col0 = label0 + juce::jmax (natural (0), natural (2));
        const int col1 = label1 + juce::jmax (natural (1), natural (3));
        const float scale = juce::jmin (1.0f, (float) (c.getWidth() - groupGap - label0 - label1) / (float) (col0 + col1 - label0 - label1));
        for (int row = 0; row < 2; ++row)
        {
            const int y = c.getY() + row * (chipH + rowGap);
            for (int col = 0; col < 2; ++col)
            {
                const int g = row * 2 + col;
                int x = c.getX() + (col == 0 ? 0 : label0 + juce::roundToInt ((float) (col0 - label0) * scale) + groupGap);
                const int lw = col == 0 ? label0 : label1;
                groupLabelAreas[(size_t) g] = { x, y, lw, chipH }; // the text is narrower by labelGap: never elided
                x += lw;
                for (auto* b : groups[(size_t) g])
                {
                    const int w = juce::roundToInt ((float) juce::jmax (52, textW (b->getButtonText(), font (13.0f)) + 22) * scale);
                    b->setBounds (x, y, w, chipH);
                    x += w + gap;
                }
            }
        }
    }
    r.removeFromTop (6);
    routesArea = r;
    // the selected source's name, its display name and Show in Matrix sit in the panel's title row (more room for the rows)
    auto c = r.reduced (14, 0);
    auto top = c.removeFromTop (32).withTrimmedTop (4);
    c.removeFromBottom (6);
    const int titleW = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font (13.5f, true), "TARGETS")) + 12 + 28;
    top.removeFromLeft (titleW);
    inMatrix.setBounds (top.removeFromRight (130).reduced (0, 1));
    top.removeFromRight (10);
    nameEditor.setBounds (top.removeFromRight (220).reduced (0, 2));
    heading.setBounds (top);
    table->setBounds (c);
}
} // namespace ui
