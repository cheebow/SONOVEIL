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
namespace
{
struct AssignColumns
{
    juce::Rectangle<int> dest, amount, curve, polarity, on, remove;
};
AssignColumns assignColumns (juce::Rectangle<int> row)
{
    AssignColumns c;
    auto r = row.reduced (8, 4);
    c.remove = r.removeFromRight (28);
    r.removeFromRight (10);
    c.on = r.removeFromRight (48);
    r.removeFromRight (10);
    c.polarity = r.removeFromRight (60);
    r.removeFromRight (10);
    c.curve = r.removeFromRight (104);
    r.removeFromRight (14);
    c.dest = r.removeFromLeft (r.getWidth() * 40 / 100);
    c.amount = r;
    return c;
}
constexpr int assignRowHeight = 38;
} // namespace

class AssignPage::RouteRow final : public juce::Component
{
public:
    RouteRow (AssignPage& o, int index, bool striped) : owner (o), routeIndex (index), stripe (striped)
    {
        const auto& r = owner.proc.getModRoutes()[(size_t) index];
        dest.setText (destinationName (r.destination), juce::dontSendNotification);
        dest.setTooltip (juce::String (r.destination));
        styleLabel (dest, 14.0f, col::text);
        amount.setSliderStyle (juce::Slider::LinearHorizontal);
        amount.setScrollWheelEnabled (false); // the wheel scrolls the list (it used to change the amount under the pointer)
        amount.setRange (-100.0, 100.0, 0.1);
        amount.setValue (r.amount * 100.0, juce::dontSendNotification);
        amount.getProperties().set ("bipolar", true);
        amount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 22);
        amount.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " %"; };
        amount.valueFromTextFunction = [this] (const juce::String& t) { return valueFromPlainText (t, "%", amount.getValue()); };
        amount.updateText(); // the value was set before the text function
        amount.onDragEnd = [this] { commit(); };
        amount.onValueChange = [this] { if (! amount.isMouseButtonDown()) commit(); };
        amount.setTooltip ("How far the full turn of the source moves this target (of its whole range). Negative: the other way");
        curve.addItemList ({ "Linear", "Exp", "Log", "S-Curve" }, 1);
        curve.setSelectedId (r.curve + 1, juce::dontSendNotification);
        curve.onChange = [this] { commit(); };
        curve.setTooltip ("Response curve");
        polarity.setClickingTogglesState (true);
        polarity.setButtonText (r.bipolar ? "Bi" : "Uni");
        polarity.setToggleState (r.bipolar, juce::dontSendNotification);
        polarity.setTooltip ("Uni: the target moves one way from its knob value as the source rises. Bi: it swings both ways around it (centre = no change)");
        polarity.onClick = [this] { commit(); };
        enabled.setButtonText ("");
        enabled.setToggleState (r.enabled, juce::dontSendNotification);
        enabled.setTooltip ("Enable / disable this target");
        enabled.onClick = [this] { commit(); };
        remove.setButtonText ("x");
        remove.setTooltip ("Remove this target");
        remove.onClick = [this] {
            auto routes = owner.proc.getModRoutes();
            if (routeIndex >= (int) routes.size()) return;
            routes.erase (routes.begin() + routeIndex);
            owner.applyRoutes (routes);
        };
        for (juce::Component* c : { (juce::Component*) &dest, (juce::Component*) &amount, (juce::Component*) &curve, (juce::Component*) &polarity,
                                    (juce::Component*) &enabled, (juce::Component*) &remove })
        {
            c->setWantsKeyboardFocus (false);
            addAndMakeVisible (c);
        }
        for (juce::Component* c : { (juce::Component*) &dest, (juce::Component*) &amount, (juce::Component*) &curve, (juce::Component*) &polarity })
            c->setAlpha (r.enabled ? 1.0f : 0.45f);
    }

    void paint (juce::Graphics& g) override
    {
        if (stripe) { g.setColour (col::panelHi.withAlpha (0.35f)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f); }
    }

    void resized() override
    {
        const auto c = assignColumns (getLocalBounds());
        dest.setBounds (c.dest);
        amount.setBounds (c.amount);
        curve.setBounds (c.curve.reduced (0, 2));
        polarity.setBounds (c.polarity.reduced (0, 2));
        enabled.setBounds (c.on);
        remove.setBounds (c.remove.reduced (0, 2));
    }

private:
    void commit()
    {
        auto routes = owner.proc.getModRoutes();
        if (routeIndex >= (int) routes.size()) return;
        auto& r = routes[(size_t) routeIndex];
        r.amount = (float) amount.getValue() / 100.0f;
        r.curve = curve.getSelectedId() - 1;
        r.bipolar = polarity.getToggleState();
        r.enabled = enabled.getToggleState();
        owner.applyRoutes (routes);
    }

    AssignPage& owner;
    int routeIndex;
    bool stripe;
    juce::Label dest;
    SeriesSlider amount;
    juce::ComboBox curve;
    juce::TextButton polarity;
    juce::ToggleButton enabled;
    juce::TextButton remove;
};

// A macro as a dial that selects itself when touched; the number of its targets in the corner.
class AssignPage::Tile final : public juce::Component
{
public:
    Tile (AssignPage& o, int s, const juce::String& paramId) : source (s), knob (o.proc.apvts, paramId, {}), owner (o)
    {
        addAndMakeVisible (knob);
        knob.addMouseListener (this, true); // touching the dial selects the macro (and turns it)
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
        if (count <= 0) return;
        const auto badge = juce::Rectangle<float> (18.0f, 16.0f).withPosition ((float) getWidth() - 23.0f, 5.0f);
        g.setColour (owner.tok.accent);
        g.fillRoundedRectangle (badge, 8.0f);
        g.setColour (col::bg);
        g.setFont (font (11.0f, true));
        g.drawText (juce::String (count), badge, juce::Justification::centred);
    }
    void resized() override { knob.setBounds (getLocalBounds().reduced (3, 0).withSizeKeepingCentre (getWidth() - 6, knobSize::M + knobSize::textH)); } // the dial is exactly M
    void mouseDown (const juce::MouseEvent&) override { owner.selectSource (source); }
    void mouseEnter (const juce::MouseEvent&) override { if (! hot) { hot = true; repaint(); } }
    void mouseExit (const juce::MouseEvent& e) override
    {
        if (hot && ! getLocalBounds().contains (e.getEventRelativeTo (this).getPosition())) { hot = false; repaint(); }
    }
    int source;
    int count = 0;
    HostKnob knob;

private:
    AssignPage& owner;
    bool hot = false;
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
        auto* b = chips.add (new juce::TextButton());
        b->setClickingTogglesState (true);
        b->setRadioGroupId (7302);
        b->setWantsKeyboardFocus (false);
        b->onClick = [this, s, b] { if (b->getToggleState()) selectSource (s); };
        b->setTooltip (str (mod::sourceName (s)) + ": show and edit what it moves");
        addAndMakeVisible (b);
    }
    styleLabel (heading, 16.0f, col::text);
    heading.setFont (font (16.0f, true));
    styleLabel (empty, 13.5f, col::textDim, juce::Justification::centred);
    empty.setText ("No targets yet. Add Target... chooses a knob for this source; in the other pages, drag the Modulate handle (top right) onto a knob.",
                   juce::dontSendNotification);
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
    addTarget.onClick = [this] { addRoute(); };
    addTarget.setWantsKeyboardFocus (false);
    addTarget.setTooltip ("Add a knob this source moves");
    rowsView.setViewedComponent (&rowsHolder, false);
    rowsView.setScrollBarsShown (true, false);
    for (auto* c : std::initializer_list<juce::Component*> { &heading, &nameEditor, &addTarget, &rowsView, &empty }) addAndMakeVisible (c);
    selectSource (mod::macroSound1);
}

AssignPage::~AssignPage() { rows.clear(); }

int AssignPage::chipGroup (int s)
{
    if (s >= mod::xy1x && s <= mod::xy2y) return 0;
    if (s >= mod::ampEnvA && s <= mod::ampEnvD) return 2;
    if (s >= mod::filterEnvA && s <= mod::filterEnvD) return 3;
    return 1; // wheel, aftertouch, velocity, key, note random
}

juce::String AssignPage::shortName (int s) const
{
    const auto& meta = proc.getCurrentSound();
    if (s >= mod::macroSound1 && s <= mod::macroSound8)
    {
        const auto n = meta.macroNames[(size_t) (s - mod::macroSound1)];
        return n.isNotEmpty() ? n : str (sonoveil::params::defaultSoundMacroNames[(size_t) (s - mod::macroSound1)]);
    }
    if (s >= mod::macroFx1 && s <= mod::macroFx8)
    {
        const auto n = meta.macroNames[(size_t) (8 + s - mod::macroFx1)];
        return n.isNotEmpty() ? n : str (sonoveil::params::defaultFxMacroNames[(size_t) (s - mod::macroFx1)]);
    }
    if (s >= mod::xy1x && s <= mod::xy2y)
    {
        static const char* axes[] = { "XY 1 X", "XY 1 Y", "XY 2 X", "XY 2 Y" };
        return axes[s - mod::xy1x];
    }
    if (s >= mod::ampEnvA && s <= mod::ampEnvD) return "Amp " + juce::String::charToString ((juce::juce_wchar) ('A' + s - mod::ampEnvA));       // chips: short
    if (s >= mod::filterEnvA && s <= mod::filterEnvD) return "Filter " + juce::String::charToString ((juce::juce_wchar) ('A' + s - mod::filterEnvA));
    return str (mod::sourceName (s));
}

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
        t->count = n[(size_t) t->source];
        t->repaint();
    }
    for (int i = 0; i < chips.size(); ++i)
    {
        const int s = chipSources[(size_t) i];
        chips[i]->setButtonText (shortName (s) + (n[(size_t) s] > 0 ? "  " + juce::String (n[(size_t) s]) : juce::String()));
        chips[i]->setToggleState (s == selectedSource, juce::dontSendNotification);
    }
}

std::vector<int> AssignPage::routeIndices() const
{
    std::vector<int> out;
    const auto& routes = proc.getModRoutes();
    for (size_t i = 0; i < routes.size(); ++i)
        if (routes[i].source == std::string (mod::sourceId (selectedSource))) out.push_back ((int) i);
    return out;
}

void AssignPage::selectSource (int s)
{
    selectedSource = s;
    // light the chip of the selected source (none while a macro is selected)
    for (int i = 0; i < chips.size(); ++i) chips[i]->setToggleState (chipSources[(size_t) i] == s, juce::dontSendNotification);
    heading.setText (sourceLabel (s), juce::dontSendNotification);
    const bool named = (s >= mod::macroSound1 && s <= mod::macroFx8) || (s >= mod::xy1x && s <= mod::xy2y);
    nameEditor.setVisible (named);
    const auto& meta = proc.getCurrentSound();
    if (s >= mod::macroSound1 && s <= mod::macroFx8) nameEditor.setText (meta.macroNames[(size_t) (s - mod::macroSound1)], false);
    else if (s >= mod::xy1x && s <= mod::xy2y) nameEditor.setText (meta.xyNames[(size_t) (s - mod::xy1x)], false);
    rows.clear();
    int k = 0;
    for (int i : routeIndices())
    {
        auto* row = rows.add (new RouteRow (*this, i, k++ % 2 == 1));
        rowsHolder.addAndMakeVisible (row);
    }
    empty.setVisible (rows.isEmpty());
    updateTiles();
    resized();
    repaint();
}

void AssignPage::applyRoutes (std::vector<Route> routes)
{
    proc.pushUndoPoint(); // as the Matrix and a drop on a knob do: Undo takes back this edit, not an earlier action
    const auto error = proc.setModRoutes (std::move (routes));
    if (error.isNotEmpty() && onStatus) onStatus ("Assignment not applied: " + error, true);
    // rebuild asynchronously: a row may be the caller
    juce::Component::SafePointer<AssignPage> safe (this);
    juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->selectSource (safe->selectedSource); });
}

void AssignPage::addRoute()
{
    juce::PopupMenu menu;
    auto ids = std::make_shared<std::vector<std::string>>();
    addDestinations (menu, *ids);
    juce::Component::SafePointer<AssignPage> safe (this);
    showMenuFor (*this, std::move (menu), juce::PopupMenu::Options().withTargetComponent (&addTarget), [safe, ids] (int r) {
        if (safe == nullptr || r <= 0 || r > (int) ids->size()) return;
        auto routes = safe->proc.getModRoutes();
        Route route;
        route.source = std::string (mod::sourceId (safe->selectedSource));
        route.destination = (*ids)[(size_t) (r - 1)];
        route.amount = 0.25f;
        route.bipolar = mod::defaultRouteBipolar (safe->selectedSource); // the source's own polarity (the same rule as drag and drop)
        routes.push_back (route);
        safe->applyRoutes (routes);
    });
}

void AssignPage::refresh()
{
    // presets / undo can replace the routes: rebuild when they change
    // (any change: an edit in the Matrix keeps the count but changes amounts and may shift the indices
    // the rows hold; a stale row would write its old values back or edit another route)
    if (proc.getModRoutes().size() != seenRoutes || proc.presetGeneration.load() != seenGeneration || proc.routesVersion.load() != seenVersion)
    {
        seenVersion = proc.routesVersion.load();
        seenRoutes = proc.getModRoutes().size();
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
    if (! rows.isEmpty())
    {
        const auto c = assignColumns (captionArea.withHeight (assignRowHeight));
        g.setColour (col::textDim);
        g.setFont (font (11.0f));
        auto text = [&] (const char* t, juce::Rectangle<int> r) { g.drawText (t, r.withY (captionArea.getY()).withHeight (captionArea.getHeight()), juce::Justification::centredLeft); };
        text ("Target", c.dest);
        text ("Amount", c.amount);
        text ("Curve", c.curve);
        text ("Polarity", c.polarity);
        text ("On", c.on);
    }
}

void AssignPage::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    const int tileH = knobSize::M + knobSize::textH + 10;
    const int panelH = kPanelHeader + tileH + 8;
    auto place = [&] (juce::Rectangle<int> panel, int first) {
        auto c = panelContent (panel, 10, 6);
        const int w = c.getWidth() / 8;
        for (int i = 0; i < 8; ++i) tiles[first + i]->setBounds (c.withX (c.getX() + i * w).withWidth (w).withSizeKeepingCentre (juce::jmin (w - 4, 124), tileH));
    };
    soundArea = r.removeFromTop (panelH);
    place (soundArea, 0);
    r.removeFromTop (8);
    fxArea = r.removeFromTop (panelH);
    place (fxArea, 8);
    r.removeFromTop (8);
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
        for (int i = 0; i < chips.size(); ++i) groups[(size_t) chipGroup (chipSources[(size_t) i])].push_back (chips[i]);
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
    r.removeFromTop (8);
    routesArea = r;
    // the selected source's name, its display name and Add Target sit in the panel's title row (more room for the rows)
    auto c = r.reduced (14, 0);
    auto top = c.removeFromTop (34).withTrimmedTop (4);
    c.removeFromBottom (8);
    const int titleW = juce::roundToInt (juce::GlyphArrangement::getStringWidth (font (13.5f, true), "TARGETS")) + 12 + 28;
    top.removeFromLeft (titleW);
    addTarget.setBounds (top.removeFromRight (130).reduced (0, 1));
    top.removeFromRight (10);
    nameEditor.setBounds (top.removeFromRight (220).reduced (0, 2));
    heading.setBounds (top);
    c.removeFromTop (2);
    captionArea = c.removeFromTop (18);
    rowsView.setBounds (c);
    empty.setBounds (c.reduced (20, 0));
    const int w = c.getWidth() - (rows.size() * assignRowHeight > c.getHeight() ? rowsView.getScrollBarThickness() : 0);
    rowsHolder.setSize (w, juce::jmax (1, rows.size() * assignRowHeight));
    for (int i = 0; i < rows.size(); ++i) rows[i]->setBounds (0, i * assignRowHeight, w, assignRowHeight);
    captionArea.setWidth (w);
}
} // namespace ui
