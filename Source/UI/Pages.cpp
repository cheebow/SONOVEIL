#include "UI/Pages.h"
#include "UI/FxPage.h"

#include "Core/ParameterRegistry.h"

namespace ui
{
namespace
{
juce::String str (std::string_view s) { return juce::String (juce::CharPointer_UTF8 (s.data()), s.size()); }

// Content of an Advanced tab that is not implemented yet: a titled panel stating the phase.
class PendingTab final : public juce::Component
{
public:
    PendingTab (const ThemeTokens& t, juce::String titleText, juce::String bodyText)
        : tok (t), title (std::move (titleText)), body (std::move (bodyText)) {}
    void paint (juce::Graphics& g) override
    {
        const auto area = getLocalBounds().reduced (12);
        paintPanel (g, area, tok, title);
        g.setColour (col::textDim);
        g.setFont (font (14.0f));
        g.drawFittedText (body, panelContent (area, 16, 10), juce::Justification::centred, 3);
    }

private:
    const ThemeTokens& tok;
    juce::String title, body;
};
} // namespace

SimplePage::SimplePage (SonoveilAudioProcessor& processor, const ThemeTokens& tokens)
    : space (processor, tokens, true), motion (processor, tokens, true, sonoveil::presets::Kind::motion),
      fx (processor, tokens, false, sonoveil::presets::Kind::fx), tok (tokens), sound (processor, tokens)
{
    addAndMakeVisible (sound);
    auto& apvts = processor.apvts;
    addAndMakeVisible (space);
    addAndMakeVisible (motion);
    addAndMakeVisible (fx);
    using namespace sonoveil::params;
    for (int i = 0; i < numSoundMacros; ++i)
    {
        auto k = std::make_unique<HostKnob> (apvts, juce::String (soundMacroId (i + 1)), str (defaultSoundMacroNames[(size_t) i]));
        k->large = i < 4; // the first four are the page's main controls (L), the others M
        k->onUnassignedClick = [this, i] { if (onAssignRequested) onAssignRequested (sonoveil::mod::macroSound1 + i); };
        addAndMakeVisible (*k);
        soundKnobs.push_back (std::move (k));
    }
    for (int i = 0; i < numFxMacros; ++i)
    {
        auto k = std::make_unique<HostKnob> (apvts, juce::String (fxMacroId (i + 1)), str (defaultFxMacroNames[(size_t) i]));
        k->onUnassignedClick = [this, i] { if (onAssignRequested) onAssignRequested (sonoveil::mod::macroFx1 + i); };
        addAndMakeVisible (*k);
        fxKnobs.push_back (std::move (k));
    }
    xy1 = std::make_unique<XYPad> (apvts, tok, 1);
    xy2 = std::make_unique<XYPad> (apvts, tok, 2);
    xy1->onUnassignedClick = [this] { if (onAssignRequested) onAssignRequested (sonoveil::mod::xy1x); };
    xy2->onUnassignedClick = [this] { if (onAssignRequested) onAssignRequested (sonoveil::mod::xy2x); };
    addAndMakeVisible (*xy1);
    addAndMakeVisible (*xy2);
}

void SimplePage::refreshAssigned (const std::vector<sonoveil::mod::Route>& routes)
{
    namespace mod = sonoveil::mod;
    auto used = [&routes] (int source) { return mod::sourceInUse (routes, mod::sourceId (source)); };
    for (size_t i = 0; i < soundKnobs.size(); ++i) soundKnobs[i]->setUnassigned (! used (mod::macroSound1 + (int) i));
    for (size_t i = 0; i < fxKnobs.size(); ++i) fxKnobs[i]->setUnassigned (! used (mod::macroFx1 + (int) i));
    xy1->setAssigned (used (mod::xy1x), used (mod::xy1y));
    xy2->setAssigned (used (mod::xy2x), used (mod::xy2y));
}

void SimplePage::setInfo (const juce::String& firstLine, const juce::String& secondLine)
{
    sound.setInfo (firstLine, secondLine);
}

void SimplePage::setNames (const sonoveil::presets::Preset& preset)
{
    using namespace sonoveil::params;
    for (int i = 0; i < numSoundMacros; ++i)
    {
        const auto& n = preset.macroNames[(size_t) i];
        soundKnobs[(size_t) i]->setCaption (n.isNotEmpty() ? n : str (defaultSoundMacroNames[(size_t) i]));
    }
    for (int i = 0; i < numFxMacros; ++i)
    {
        const auto& n = preset.macroNames[(size_t) (8 + i)];
        fxKnobs[(size_t) i]->setCaption (n.isNotEmpty() ? n : str (defaultFxMacroNames[(size_t) i]));
    }
    xy1->setAxisNames (preset.xyNames[0], preset.xyNames[1]);
    xy2->setAxisNames (preset.xyNames[2], preset.xyNames[3]);
}

void SimplePage::paint (juce::Graphics& g)
{
    paintPanel (g, soundArea, tok, "Sound");
    paintPanel (g, macroArea, tok, "Macros");
    paintPanel (g, fxArea, tok, "FX");
    paintPanel (g, xyArea, tok, "XY");
    // a quiet line between the four main macros and the four more
    const auto c = panelContent (macroArea, 14, 10);
    g.setColour (col::outline.withAlpha (0.3f));
    g.drawHorizontalLine (dividerY, (float) c.getX() + 30.0f, (float) c.getRight() - 30.0f);
}

void SimplePage::resized()
{
    // Phase 7 UI (docs/UI_REDESIGN.md): the sound and the macros on top (macros: four L, four M);
    // FX and XY below. Dials keep their size (knobSize); the pictures take the rest.
    auto r = getLocalBounds().reduced (10, 8);
    const int macroRows = (knobSize::XL + 40) + 24 + (knobSize::M + knobSize::textH);
    auto top = r.removeFromTop (juce::jmax (macroRows + 50, r.getHeight() * 55 / 100));
    soundArea = top.removeFromLeft (top.getWidth() * 42 / 100);
    top.removeFromLeft (10);
    macroArea = top;
    r.removeFromTop (10);
    fxArea = r.removeFromLeft (r.getWidth() * 52 / 100);
    r.removeFromLeft (10);
    xyArea = r;

    auto place = [] (juce::Rectangle<int> row, const std::vector<juce::Component*>& items, int dial, bool large) {
        if (items.empty()) return;
        const int cellW = row.getWidth() / (int) items.size();
        for (size_t i = 0; i < items.size(); ++i)
            items[i]->setBounds (row.withX (row.getX() + (int) i * cellW).withWidth (cellW)
                                    .withSizeKeepingCentre (juce::jmin (cellW - 4, juce::jmax (dial + 30, 90)), dial + (large ? 40 : knobSize::textH)));
    };
    {
        auto s = panelContent (soundArea, 10, 8);
        auto boxes = s.removeFromBottom (60);
        motion.setBounds (boxes.removeFromTop (28));
        boxes.removeFromTop (4);
        space.setBounds (boxes.removeFromTop (28));
        s.removeFromBottom (6);
        sound.setBounds (s);
    }
    {
        auto m = panelContent (macroArea, 14, 10);
        const int spare = m.getHeight() - macroRows;
        m.removeFromTop (spare / 3);
        std::vector<juce::Component*> row1, row2;
        for (size_t i = 0; i < 4; ++i) row1.push_back (soundKnobs[i].get());
        for (size_t i = 4; i < 8; ++i) row2.push_back (soundKnobs[i].get());
        place (m.removeFromTop (knobSize::XL + 40), row1, knobSize::XL, true);
        m.removeFromTop (24 + spare / 3);
        dividerY = m.getY() - 12 - spare / 6;
        place (m.removeFromTop (knobSize::M + knobSize::textH), row2, knobSize::M, false);
    }
    {
        // the FX preset box sits in the panel's title row, right-aligned
        const int boxW = juce::jmin (330, fxArea.getWidth() - 90);
        fx.setBounds (fxArea.getRight() - 10 - boxW, fxArea.getY() + 4, boxW, 24);
        auto f = panelContent (fxArea, 10, 8);
        const int rowH = knobSize::M + knobSize::textH, gap = juce::jmax (6, (f.getHeight() - 2 * rowH) / 3);
        std::vector<juce::Component*> a, b;
        for (size_t i = 0; i < fxKnobs.size(); ++i) (i < 4 ? a : b).push_back (fxKnobs[i].get());
        f.removeFromTop (gap);
        place (f.removeFromTop (rowH), a, knobSize::M, false);
        f.removeFromTop (gap);
        place (f.removeFromTop (rowH), b, knobSize::M, false);
    }
    {
        auto pads = panelContent (xyArea, 10, 8);
        const int side = juce::jmin (pads.getHeight(), (pads.getWidth() - 16) / 2);
        auto left = pads.removeFromLeft (pads.getWidth() / 2);
        xy1->setBounds (left.withSizeKeepingCentre (side, side));
        xy2->setBounds (pads.withSizeKeepingCentre (side, side));
    }
}

AdvancedPage::AdvancedPage (SonoveilAudioProcessor& processor, const ThemeTokens& tokens, std::function<juce::String()> routesText) : proc (processor), tok (tokens), sourceBar (processor, tokens)
{
    auto& apvts = processor.apvts;
    // SPEC §11: LAYERS, MODULATION, MOTION, SPACE, FX, MACROS.
    tabs.setTabBarDepth (38);
    tabs.setOutline (0);
    auto* l = new LayersPage (apvts, tok);
    (void) routesText;
    auto* m = new ModPage (processor, tok);
    layers = l;
    modulation = m;
    tabs.addTab ("LAYERS", juce::Colours::transparentBlack, l, true);
    tabs.addTab ("MODULATION", juce::Colours::transparentBlack, m, true);
    motionPage = new MotionPage (processor, tok);
    tabs.addTab ("MOTION", juce::Colours::transparentBlack, motionPage, true);
    motionPage->onOpenSource = [this] (int source) { // a lane: edit that modulator
        tabs.setCurrentTabIndex (1);
        if (modulation != nullptr) modulation->select (source);
    };
    space = new SpacePage (processor, tok);
    tabs.addTab ("SPACE", juce::Colours::transparentBlack, space, true);
    fx = new FxPage (processor, tok);
    tabs.addTab ("FX", juce::Colours::transparentBlack, fx, true);
    assign = new AssignPage (processor, tok);
    tabs.addTab ("MACROS", juce::Colours::transparentBlack, assign, true);
    addAndMakeVisible (tabs);
    addAndMakeVisible (sourceBar);
    // the tables' links between the two route screens (the same routes)
    m->onOpenOtherSource = [this] (int source) { showSourceInMacros (source); };
    assign->onShowInMatrix = [this] (int source) {
        tabs.setCurrentTabIndex (1);
        modulation->showSourceInMatrix (source);
    };
    sourceBar.onOpenSource = [this] (int source) {
        if (sonoveil::mod::isModulator (source)) { tabs.setCurrentTabIndex (1); modulation->showView (ModPage::viewSources); modulation->select (source); }
        else showSourceInMacros (source);
    };
}

void AdvancedPage::showSourceInMacros (int source)
{
    tabs.setCurrentTabIndex (tabs.getTabNames().indexOf ("MACROS"));
    if (assign != nullptr) assign->selectSource (source);
}

void AdvancedPage::showRoute (int index, bool preferMacros)
{
    if (preferMacros && assign != nullptr)
    {
        tabs.setCurrentTabIndex (tabs.getTabNames().indexOf ("MACROS"));
        assign->showRoute (index);
        return;
    }
    tabs.setCurrentTabIndex (1);
    if (modulation != nullptr) modulation->showRoute (index);
}

// ---- going to a destination's knob (from a source's list of routes)
namespace
{
// the FX slot a parameter id belongs to ("fx.master.3.mix" -> its global slot index), or -1
int fxSlotOf (const juce::String& id)
{
    namespace fxr = sonoveil::fx;
    for (int slot = 0; slot < fxr::numSlots; ++slot)
    {
        const auto mix = juce::String (fxr::slotParamId (slot, "mix"));
        if (id.startsWith (mix.upToLastOccurrenceOf (".", true, false))) return slot;
    }
    return -1;
}
// the modulator a parameter id belongs to ("mod.lfo1.rate" -> lfo1), or -1
int modulatorOf (const juce::String& id)
{
    namespace m = sonoveil::mod;
    for (int s = m::lfo1; s <= m::math8; ++s)
    {
        const auto prefix = juce::String (std::string (m::modulatorPrefix (s)));
        if (prefix.isNotEmpty() && id.startsWith (prefix.endsWithChar ('.') ? prefix : prefix + ".")) return s;
    }
    return -1;
}
bool knobExists (juce::Component& root, const juce::String& id)
{
    std::vector<HostKnob*> knobs;
    collectHostKnobs (root, knobs);
    for (auto* k : knobs)
        if (k->getParameter() != nullptr && k->getParameter()->getParameterID() == id) return true;
    return false;
}
} // namespace

HostKnob* AdvancedPage::shownKnob (const juce::String& id)
{
    auto* page = tabs.getCurrentContentComponent();
    if (page == nullptr) return nullptr;
    std::vector<HostKnob*> knobs;
    collectHostKnobs (*page, knobs);
    for (auto* k : knobs)
    {
        if (k->getParameter() == nullptr || k->getParameter()->getParameterID() != id || k->getBounds().isEmpty()) continue;
        bool shown = true;
        for (juce::Component* c = k; c != nullptr && c != page && shown; c = c->getParentComponent()) shown = c->isVisible();
        if (shown) return k;
    }
    return nullptr;
}

bool AdvancedPage::hasKnobFor (const juce::String& id) const
{
    auto& self = const_cast<AdvancedPage&> (*this);
    const int area = modui::areaOf (id.toStdString());
    if (area >= modui::areaLayerA && area <= modui::areaLayerD) return layers != nullptr && knobExists (*self.layers, id);
    if (area == modui::areaSpace) return space != nullptr && knobExists (*self.space, id);
    if (area == modui::areaFx)
    {
        // a slot's knobs are built when the slot is selected: an empty slot has none
        if (const int slot = fxSlotOf (id); slot >= 0)
            if (auto* type = proc.apvts.getRawParameterValue (juce::String (sonoveil::fx::slotParamId (slot, "type")))) return juce::roundToInt (type->load()) != 0;
        return true; // a bus's own controls
    }
    if (area == modui::areaModulators) return modulatorOf (id) >= 0;
    for (int t = 0; t < tabs.getNumTabs(); ++t) // the pages that are not shown are not the tabs' children
        if (auto* page = self.tabs.getTabContentComponent (t); page != nullptr && knobExists (*page, id)) return true;
    return false;
}

juce::String AdvancedPage::placeOf (const juce::String& id) const
{
    if (! hasKnobFor (id)) return "Matrix only";
    const int area = modui::areaOf (id.toStdString());
    return area == modui::areaOther ? juce::String ("Global") : modui::areaName (area);
}

HostKnob* AdvancedPage::revealKnob (const juce::String& id)
{
    if (auto* k = shownKnob (id)) return k; // already in view
    const auto tab = [this] (const char* name) { tabs.setCurrentTabIndex (tabs.getTabNames().indexOf (name)); };
    const int area = modui::areaOf (id.toStdString());
    if (area >= modui::areaLayerA && area <= modui::areaLayerD && layers != nullptr)
    {
        tab ("LAYERS");
        layers->select (area - modui::areaLayerA);
        layers->refresh();
        for (int view = 0; view < 4; ++view)
        {
            layers->showView (view);
            if (auto* k = shownKnob (id)) return k;
        }
        layers->showView (0);
        return nullptr; // a knob of an engine the layer does not use: the engine is not changed for it
    }
    if (area == modui::areaFx && fx != nullptr)
    {
        tab ("FX");
        if (const int slot = fxSlotOf (id); slot >= 0)
        {
            fx->selectBus (sonoveil::fx::busOfSlot (slot));
            fx->selectSlot (slot);
            return shownKnob (id);
        }
        for (int bus = 0; bus < sonoveil::fx::numBuses; ++bus)
        {
            fx->selectBus (bus);
            fx->refreshNow();
            if (auto* k = shownKnob (id)) return k;
        }
        return nullptr;
    }
    if (area == modui::areaSpace && space != nullptr)
    {
        tab ("SPACE");
        if (auto* k = shownKnob (id)) return k;
        for (int band = 0; band < 4; ++band)
        {
            space->selectBand (band);
            if (auto* k = shownKnob (id)) return k;
        }
        return nullptr;
    }
    if (area == modui::areaModulators && modulation != nullptr)
    {
        if (const int s = modulatorOf (id); s >= 0)
        {
            tab ("MODULATION");
            modulation->showView (ModPage::viewSources);
            modulation->select (s);
            return shownKnob (id);
        }
        return nullptr;
    }
    // macros, XY and the rest: whichever tab shows the knob
    for (int t = 0; t < tabs.getNumTabs(); ++t)
    {
        if (auto* page = tabs.getTabContentComponent (t); page != nullptr && knobExists (*page, id))
        {
            tabs.setCurrentTabIndex (t);
            if (auto* k = shownKnob (id)) return k;
        }
    }
    return nullptr;
}

void AdvancedPage::refresh()
{
    if (layers != nullptr && layers->isShowing()) layers->refresh();
    if (modulation != nullptr && modulation->isShowing()) modulation->refresh();
    if (assign != nullptr && assign->isShowing()) assign->refresh();
}

void AdvancedPage::resized()
{
    // The modulation sources sit at the right end of the tab row (Phase 7 UI: no strip under every page; D-090: chips)
    auto r = getLocalBounds().reduced (10, 6);
    tabs.setBounds (r);
    const int tabsRight = tabs.getTabbedButtonBar().getNumTabs() > 0
                              ? tabs.getTabbedButtonBar().getTabButton (tabs.getTabbedButtonBar().getNumTabs() - 1)->getRight() + r.getX() + 16
                              : r.getX() + 560;
    sourceBar.setBounds (juce::Rectangle<int> (tabsRight, r.getY() + 4, r.getRight() - tabsRight, 28));
    sourceBar.toFront (false);
}
} // namespace ui
