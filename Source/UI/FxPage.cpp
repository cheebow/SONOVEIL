#include "UI/FxPage.h"
#include "UI/SavePrompt.h"

#include "Core/FxData.h"
#include "Core/FxTypes.h"
#include "Presets/PresetLibrary.h"

namespace ui
{
namespace fxr = sonoveil::fx;

namespace
{
juce::String jstr (std::string_view s) { return juce::String (juce::CharPointer_UTF8 (s.data()), s.size()); }
} // namespace

// Combo bound to a slot parameter P_k whose type parameter is a choice (Delay Sync, Imager Mono Bass).
struct FxPage::ChoiceParam final : public juce::Component, private juce::AudioProcessorParameter::Listener, private juce::AsyncUpdater
{
    ChoiceParam (juce::RangedAudioParameter& p, const sonoveil::ParameterDescriptor& d, const juce::String& captionText) : param (p)
    {
        for (int i = 0; i < (int) d.choices.size(); ++i) combo.addItem (jstr (d.choices[(size_t) i]), i + 1);
        steps = juce::jmax (1, (int) d.choices.size() - 1);
        combo.onChange = [this] {
            const int index = combo.getSelectedItemIndex();
            if (index >= 0) setHostParam (param, (float) index / (float) steps);
        };
        caption.setText (captionText, juce::dontSendNotification);
        styleLabel (caption, 12.0f, col::textDim, juce::Justification::centred);
        addAndMakeVisible (caption);
        addAndMakeVisible (combo);
        param.addListener (this);
        update();
    }
    ~ChoiceParam() override { param.removeListener (this); cancelPendingUpdate(); }
    void resized() override
    {
        auto r = getLocalBounds();
        caption.setBounds (r.removeFromTop (18));
        combo.setBounds (r.withSizeKeepingCentre (juce::jmin (r.getWidth() - 4, 110), 26));
    }
    void update() { combo.setSelectedItemIndex (juce::roundToInt (param.getValue() * (float) steps), juce::dontSendNotification); }
    void parameterValueChanged (int, float) override { triggerAsyncUpdate(); }
    void parameterGestureChanged (int, bool) override {}
    void handleAsyncUpdate() override { update(); }
    juce::RangedAudioParameter& param;
    juce::ComboBox combo;
    juce::Label caption;
    int steps = 1;
};

// Step pattern of a Trance Gate / Volume Shaper slot. Shows the steps in use (the slot's Steps
// parameter); dragging draws values (one undo point per gesture). Editing a never-edited slot starts
// from its type's default pattern. Volume Shaper also draws the curve through the steps.
struct FxPage::PatternEditor final : public juce::Component, public juce::SettableTooltipClient
{
    PatternEditor (SonoveilAudioProcessor& p, const ThemeTokens& t, int slotIndex) : proc (p), tok (t), slot (slotIndex)
    {
        setTooltip ("Drag to draw the steps (top = open). Right-click: reset, fill, clear or invert. "
                    "Steps in use and their length are the Steps and Rate controls above.");
    }
    fxr::Type type() const
    {
        auto* v = proc.apvts.getRawParameterValue (jstr (fxr::slotParamId (slot, "type")));
        return (fxr::Type) juce::jlimit (0, fxr::numTypes - 1, v != nullptr ? juce::roundToInt (v->load()) : 0);
    }
    int length() const
    {
        auto* prm = proc.apvts.getParameter (jstr (fxr::slotParamId (slot, "p2")));
        const float n = prm != nullptr ? fxr::physical (type(), 1, prm->getValue()) : 16.0f;
        return juce::jlimit (1, fxr::maxPatternSteps, juce::roundToInt (n));
    }
    std::array<float, fxr::maxPatternSteps> steps() const { return fxr::stepsFor (&proc.getFxData().slots[(size_t) slot], type()); }
    void write (const std::array<float, fxr::maxPatternSteps>& s)
    {
        auto d = proc.getFxData();
        d.slots[(size_t) slot].custom = true;
        d.slots[(size_t) slot].steps = s;
        proc.setFxData (d);
        repaint();
    }
    juce::Rectangle<float> plot() const { return getLocalBounds().toFloat().reduced (4.0f, 6.0f); }
    void paint (juce::Graphics& g) override
    {
        const auto r = plot();
        g.setColour (col::panelHi);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
        const int n = length();
        const auto s = steps();
        const float w = r.getWidth() / (float) n;
        const bool shaper = type() == fxr::Type::volumeShaper;
        for (int k = 0; k < n; ++k)
        {
            const float x = r.getX() + (float) k * w;
            if (k % 4 == 0)
            {
                g.setColour (col::outline.withAlpha (k % 16 == 0 ? 0.9f : 0.45f));
                g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
            }
            const float h = r.getHeight() * s[(size_t) k];
            g.setColour (tok.accent.withAlpha (shaper ? 0.35f : 0.85f));
            g.fillRoundedRectangle (x + 1.5f, r.getBottom() - h, juce::jmax (1.0f, w - 3.0f), h, 2.0f);
        }
        if (shaper)
        {
            juce::Path curve;
            for (int k = 0; k <= n; ++k)
            {
                const float x = r.getX() + (float) k * w, y = r.getBottom() - r.getHeight() * s[(size_t) (k % n)];
                if (k == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
            }
            g.setColour (tok.accent);
            g.strokePath (curve, juce::PathStrokeType (2.0f));
        }
        g.setColour (col::textDim);
        g.setFont (font (11.0f));
        g.drawText (juce::String (n) + (n == 1 ? " step" : " steps"), getLocalBounds().reduced (8, 4), juce::Justification::topRight);
    }
    void paintAt (juce::Point<float> p)
    {
        const auto r = plot();
        const int n = length();
        const int k = juce::jlimit (0, n - 1, (int) ((p.x - r.getX()) / r.getWidth() * (float) n));
        auto s = steps();
        float v = juce::jlimit (0.0f, 1.0f, (r.getBottom() - p.y) / r.getHeight());
        if (type() == fxr::Type::tranceGate && ! juce::ModifierKeys::getCurrentModifiers().isShiftDown())
            v = std::round (v * 4.0f) / 4.0f; // gate levels snap to quarters (Shift: free)
        if (std::abs (s[(size_t) k] - v) < 1.0e-4f && proc.getFxData().slots[(size_t) slot].custom) return;
        s[(size_t) k] = v;
        write (s);
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu())
        {
            juce::PopupMenu m;
            m.addItem (1, "Reset to default");
            m.addItem (2, "Fill (all open)");
            m.addItem (3, "Clear (all closed)");
            m.addItem (4, "Invert");
            m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<PatternEditor> (this)] (int r) {
                if (safe == nullptr || r == 0) return;
                safe->proc.pushUndoPoint();
                if (r == 1)
                {
                    auto d = safe->proc.getFxData();
                    d.slots[(size_t) safe->slot] = {};
                    safe->proc.setFxData (d);
                    safe->repaint();
                    return;
                }
                auto s = safe->steps();
                for (auto& v : s) v = r == 2 ? 1.0f : r == 3 ? 0.0f : 1.0f - v;
                safe->write (s);
            });
            return;
        }
        proc.pushUndoPoint();
        paintAt (e.position);
    }
    void mouseDrag (const juce::MouseEvent& e) override { paintAt (e.position); }
    SonoveilAudioProcessor& proc;
    const ThemeTokens& tok;
    const int slot;
};

FxPage::FxPage (SonoveilAudioProcessor& processor, const ThemeTokens& tokens)
    : proc (processor), apvts (processor.apvts), tok (tokens),
      bypassAll (processor.apvts, "fx.bypassAll", "Bypass All"),
      spillover (processor.apvts, "fx.spillover", "Tail Spillover"), viz (processor.apvts, tokens)
{
    for (int b = 0; b < fxr::numBuses; ++b)
    {
        auto& btn = busButtons[(size_t) b];
        btn.setButtonText (jstr (fxr::busName (b)));
        btn.setClickingTogglesState (false);
        btn.setRadioGroupId (4701);
        btn.onClick = [this, b] { selectBus (b); };
        addAndMakeVisible (btn);
    }
    bypassAll.setTooltip ("Bypass every FX slot (Tail Spillover lets reverbs and delays ring out).");
    spillover.setTooltip ("When a reverb or delay is turned off, let its tail ring out instead of cutting it.");
    addAndMakeVisible (bypassAll);
    addAndMakeVisible (spillover);
    panicButton.setTooltip ("Panic: silence every voice and FX tail now and release every Freeze.");
    panicButton.onClick = [this] { proc.panic(); };
    addAndMakeVisible (panicButton);
    chainButton.setTooltip ("Chain presets for this bus: load a template (Bloom, Dissolve, Halo, Drift, Freeze) or one of your chains "
                            "(it replaces the whole chain of this bus), save this chain, or save the whole FX.");
    chainButton.onClick = [this] { showChainMenu(); };
    addAndMakeVisible (chainButton);

    styleLabel (title, 16.0f, col::text);
    styleLabel (busNote, 12.0f);
    styleLabel (emptyNote, 13.0f, col::textDim, juce::Justification::centred);
    emptyNote.setText ("Empty slot: choose an effect type to add it.", juce::dontSendNotification);
    styleLabel (hint, 12.0f);
    hint.setJustificationType (juce::Justification::topLeft);
    hint.setText ("Signal runs top to bottom. Drag a row to reorder (the chain fades briefly to stay click free). "
                  "Right-click a row to duplicate, clear or move it, or to save / load it as a slot preset; Chain loads a template. Sends are post-fader and 100 % wet; "
                  "Send A also receives the layers' Space Depth.", juce::dontSendNotification);
    for (auto* l : { &title, &busNote, &emptyNote }) addAndMakeVisible (l);
    addChildComponent (hint); // the explanation is a tooltip of the chain now (Phase 7 UI)
    setTooltip (hint.getText());
    addChildComponent (viz);

    // type list grouped by category (index = Type)
    juce::String lastCategory;
    typeBox.addItem ("Off (empty)", 1);
    for (const int t : fxr::menuOrder())
    {
        const auto& ti = fxr::info (t);
        if (jstr (ti.category) != lastCategory) { typeBox.addSectionHeading (jstr (ti.category)); lastCategory = jstr (ti.category); }
        typeBox.addItem (jstr (ti.name), t + 1);
    }
    typeBox.onChange = [this] {
        const int t = typeBox.getSelectedId() - 1;
        if (selected >= 0 && t >= 0 && t != slotType (selected)) applyType (selected, t);
    };
    typeBox.setTooltip ("Effect type of this slot. Choosing a type loads its default settings; Off empties the slot.");
    addAndMakeVisible (typeBox);

    selectBus (fxr::busMaster);
}

FxPage::~FxPage() { stopTimer(); }

juce::RangedAudioParameter* FxPage::param (const std::string& id) const { return apvts.getParameter (jstr (id)); }

float FxPage::value (const std::string& id) const
{
    auto* p = apvts.getRawParameterValue (jstr (id));
    return p != nullptr ? p->load() : 0.0f;
}

void FxPage::set (const std::string& id, float physical)
{
    if (auto* p = param (id)) setHostParam (*p, p->convertTo0to1 (physical));
}

int FxPage::slotType (int slot) const { return juce::jlimit (0, fxr::numTypes - 1, juce::roundToInt (value (fxr::slotParamId (slot, "type")))); }

int FxPage::count() const { return fxr::slotsPerBus[(size_t) bus]; }

void FxPage::readOrder() { fxr::decodeOrder (juce::roundToInt (value (fxr::busParamId (bus, "order"))), count(), order); }

void FxPage::writeOrder (const int* newOrder)
{
    proc.pushUndoPoint();
    set (fxr::busParamId (bus, "order"), (float) fxr::encodeOrder (newOrder, count()));
    readOrder();
    repaint();
}

void FxPage::applyType (int slot, int type)
{
    proc.pushUndoPoint();
    const auto t = (fxr::Type) type;
    const auto& ti = fxr::info (t);
    const int b = fxr::busOfSlot (slot);
    const bool send = b == fxr::busSendA || b == fxr::busSendB;
    set (fxr::slotParamId (slot, "type"), (float) type);
    resetPattern (slot); // a new type starts from its own default pattern
    set (fxr::slotParamId (slot, "on"), 1.0f);
    set (fxr::slotParamId (slot, "mix"), type == 0 ? 100.0f : (send ? 100.0f : ti.defaultMix * 100.0f));
    set (fxr::slotParamId (slot, "in"), 0.0f);
    set (fxr::slotParamId (slot, "out"), 0.0f);
    for (int k = 0; k < fxr::numSlotParams; ++k)
        set (fxr::slotParamId (slot, "p" + std::to_string (k + 1)), k < ti.numParams ? fxr::normalised (t, k, ti.params[(size_t) k].defaultValue) : 0.5f);
    proc.syncFx();
    refreshNow();
}

void FxPage::duplicate (int slot)
{
    readOrder();
    int pos = -1, target = -1;
    for (int i = 0; i < count(); ++i)
    {
        const int s = fxr::firstSlot[(size_t) bus] + order[i];
        if (s == slot) pos = i;
    }
    for (int i = 0; i < count() && target < 0; ++i)
        if (slotType (fxr::firstSlot[(size_t) bus] + order[i]) == 0) target = i;
    if (pos < 0 || target < 0)
    {
        busNote.setText ("No empty slot left on this bus.", juce::dontSendNotification);
        return;
    }
    proc.pushUndoPoint();
    const int to = fxr::firstSlot[(size_t) bus] + order[target];
    for (const char* k : { "type", "on", "mix", "in", "out", "p1", "p2", "p3", "p4", "p5", "p6", "p7", "p8" })
        set (fxr::slotParamId (to, k), value (fxr::slotParamId (slot, k)));
    {
        auto d = proc.getFxData(); // the copy keeps the step pattern
        d.slots[(size_t) to] = d.slots[(size_t) slot];
        proc.setFxData (d);
    }
    // place the copy right after the original
    int newOrder[8];
    int n = 0;
    for (int i = 0; i < count(); ++i)
    {
        if (i == target) continue;
        newOrder[n++] = order[i];
        if (i == pos) newOrder[n++] = order[target];
    }
    set (fxr::busParamId (bus, "order"), (float) fxr::encodeOrder (newOrder, count()));
    proc.syncFx();
    readOrder();
    selectSlot (to);
}

void FxPage::clear (int slot) { applyType (slot, 0); }

void FxPage::resetPattern (int slot)
{
    auto d = proc.getFxData();
    if (! d.slots[(size_t) slot].custom) return;
    d.slots[(size_t) slot] = {};
    proc.setFxData (d);
}

void FxPage::move (int fromPos, int toPos)
{
    if (fromPos == toPos || fromPos < 0 || toPos < 0 || fromPos >= count() || toPos >= count()) return;
    int o[8];
    std::copy (order, order + count(), o);
    const int moving = o[fromPos];
    if (fromPos < toPos) for (int i = fromPos; i < toPos; ++i) o[i] = o[i + 1];
    else for (int i = fromPos; i > toPos; --i) o[i] = o[i - 1];
    o[toPos] = moving;
    writeOrder (o);
}

void FxPage::showMenu (int pos)
{
    const int slot = fxr::firstSlot[(size_t) bus] + order[pos];
    juce::PopupMenu types;
    juce::String lastCategory;
    for (const int t : fxr::menuOrder())
    {
        const auto& ti = fxr::info (t);
        if (jstr (ti.category) != lastCategory) { types.addSectionHeader (jstr (ti.category)); lastCategory = jstr (ti.category); }
        types.addItem (100 + t, jstr (ti.name), true, slotType (slot) == t);
    }
    juce::PopupMenu m;
    m.addSubMenu ("Type", types);
    m.addItem (1, "Duplicate", slotType (slot) != 0);
    m.addItem (2, "Clear", slotType (slot) != 0);
    m.addSeparator();
    m.addItem (3, "Move Up", pos > 0);
    m.addItem (4, "Move Down", pos < count() - 1);
    // slot presets (D-054): the user's saved slots, loaded into this slot
    std::vector<sonoveil::presets::Preset> slotPresets;
    for (const auto& p : sonoveil::presets::factoryOf (sonoveil::presets::Kind::fxSlot)) slotPresets.push_back (p);
    for (const auto& p : proc.userLibrary().presets())
        if (p.kind == sonoveil::presets::Kind::fxSlot) slotPresets.push_back (p);
    juce::PopupMenu load;
    for (size_t i = 0; i < slotPresets.size(); ++i) load.addItem (1000 + (int) i, slotPresets[i].name);
    m.addSeparator();
    m.addSubMenu ("Load Slot Preset", load, ! slotPresets.empty());
    m.addItem (5, "Save Slot Preset...", slotType (slot) != 0);
    m.showMenuAsync (juce::PopupMenu::Options(), [safe = juce::Component::SafePointer<FxPage> (this), slot, pos, slotPresets] (int r) {
        if (safe == nullptr || r == 0) return;
        if (r >= 1000) safe->loadPart (slotPresets[(size_t) (r - 1000)], slot);
        else if (r == 5)
            safe->askName ("Save Slot Preset", jstr (fxr::info (safe->slotType (slot)).name), [safe, slot] (const juce::String& name) {
                if (safe == nullptr) return;
                saveWithOverwriteCheck (safe.getComponent(), safe->proc, name, sonoveil::presets::Kind::fxSlot,
                    [safe, slot, name] (const juce::String* revision) { return safe != nullptr ? safe->proc.saveUserPart (safe->proc.captureFxSlot (slot, name), revision) : juce::String(); },
                    [safe, name] (const juce::String& error, bool cancelled) {
                        if (safe != nullptr && ! cancelled && safe->onStatus) safe->onStatus (error.isEmpty() ? "Saved slot preset \"" + name + "\"." : "Save failed: " + error, error.isNotEmpty());
                    });
            });
        else if (r >= 100) safe->applyType (slot, r - 100);
        else if (r == 1) safe->duplicate (slot);
        else if (r == 2) safe->clear (slot);
        else if (r == 3) safe->move (pos, pos - 1);
        else if (r == 4) safe->move (pos, pos + 1);
    });
}

void FxPage::askName (const juce::String& heading, const juce::String& suggestion, std::function<void (const juce::String&)> done)
{
    auto* w = new juce::AlertWindow (heading, "Saved to your user preset folder.", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", suggestion, "Name");
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, done] (int result) {
        const auto name = w->getTextEditorContents ("name").trim();
        if (result == 1 && name.isNotEmpty()) done (name);
    }), true);
}

void FxPage::loadPart (const sonoveil::presets::Preset& p, int slot)
{
    sonoveil::presets::PartTarget target;
    target.bus = bus;
    target.slot = slot;
    target.applyModulation = applyModulation;
    const bool ok = proc.loadPreset (p, true, target);
    juce::String extra;
    if (const auto carried = sonoveil::presets::modulationSummary (p); carried.isNotEmpty())
        extra = applyModulation ? " Applied: " + carried + "." : " Not applied (kept the current ones): " + carried + ".";
    const auto warning = proc.getLastLoadWarning();
    const juce::String where = slot >= 0 ? "slot" : jstr (fxr::busName (bus));
    if (onStatus)
        onStatus (ok ? "\"" + p.name + "\" loaded into " + where + "." + extra + (warning.isNotEmpty() ? " " + warning : juce::String())
                     : "\"" + p.name + "\" could not be loaded: " + warning, ! ok || warning.isNotEmpty());
    refreshNow();
}

void FxPage::showChainMenu()
{
    using sonoveil::presets::Kind;
    std::vector<sonoveil::presets::Preset> chains;
    for (const auto& p : sonoveil::presets::factoryOf (Kind::fxChain)) chains.push_back (p);
    const size_t factoryCount = chains.size();
    for (const auto& p : proc.userLibrary().presets())
        if (p.kind == Kind::fxChain) chains.push_back (p);
    juce::PopupMenu load;
    load.addSectionHeader ("Templates");
    for (size_t i = 0; i < chains.size(); ++i)
    {
        if (i == factoryCount) load.addSectionHeader ("Your chains");
        juce::String text = chains[i].name;
        if (const auto carried = sonoveil::presets::modulationSummary (chains[i]); carried.isNotEmpty()) text << "   [" << carried << "]";
        load.addItem (1000 + (int) i, text);
    }
    juce::PopupMenu m;
    m.addSubMenu ("Load Chain into " + jstr (fxr::busName (bus)), load);
    m.addItem (3, "+ Mod: also apply the chain's macro assignments and modulation", true, applyModulation);
    m.addSeparator();
    m.addItem (1, "Save This Chain...", count() > 0);
    m.addItem (2, "Save Whole FX as FX Preset...");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&chainButton), [safe = juce::Component::SafePointer<FxPage> (this), chains] (int r) {
        if (safe == nullptr || r == 0) return;
        if (r >= 1000) safe->loadPart (chains[(size_t) (r - 1000)], -1);
        else if (r == 3) safe->applyModulation = ! safe->applyModulation;
        else if (r == 1)
            safe->askName ("Save Chain", jstr (fxr::busName (safe->bus)) + " Chain", [safe] (const juce::String& name) {
                if (safe == nullptr) return;
                saveWithOverwriteCheck (safe.getComponent(), safe->proc, name, Kind::fxChain,
                    [safe, name] (const juce::String* revision) { return safe != nullptr ? safe->proc.saveUserPart (safe->proc.captureFxChain (safe->bus, name), revision) : juce::String(); },
                    [safe, name] (const juce::String& error, bool cancelled) {
                        if (safe != nullptr && ! cancelled && safe->onStatus) safe->onStatus (error.isEmpty() ? "Saved chain \"" + name + "\"." : "Save failed: " + error, error.isNotEmpty());
                    });
            });
        else if (r == 2)
            safe->askName ("Save FX Preset", "My FX", [safe] (const juce::String& name) {
                if (safe == nullptr) return;
                saveWithOverwriteCheck (safe.getComponent(), safe->proc, name, Kind::fx,
                    [safe, name] (const juce::String* revision) { return safe != nullptr ? safe->proc.saveUserPreset (name, Kind::fx, revision) : juce::String(); },
                    [safe, name] (const juce::String& error, bool cancelled) {
                        if (safe != nullptr && ! cancelled && safe->onStatus) safe->onStatus (error.isEmpty() ? "Saved FX preset \"" + name + "\"." : "Save failed: " + error, error.isNotEmpty());
                    });
            });
    });
}

void FxPage::selectBus (int newBus)
{
    bus = juce::jlimit (0, fxr::numBuses - 1, newBus);
    for (int b = 0; b < fxr::numBuses; ++b) busButtons[(size_t) b].setToggleState (b == bus, juce::dontSendNotification);
    readOrder();
    rowOn.clear();
    for (int i = 0; i < count(); ++i)
    {
        auto t = std::make_unique<HostToggle> (apvts, jstr (fxr::slotParamId (fxr::firstSlot[(size_t) bus] + i, "on")), "");
        t->setTooltip ("Turn this effect on or off (a reverb or delay rings out when Tail Spillover is on).");
        addChildComponent (*t);
        rowOn.push_back (std::move (t));
    }
    busBypass = std::make_unique<HostToggle> (apvts, jstr (fxr::busParamId (bus, "bypass")), "Bypass");
    busBypass->setTooltip ("Bypass this bus.");
    addAndMakeVisible (*busBypass);
    busNote.setText ({}, juce::dontSendNotification);
    rebuildBusControls();
    selectSlot (fxr::firstSlot[(size_t) bus] + order[0]);
}

void FxPage::selectSlot (int slot)
{
    selected = slot;
    shownType = -1;
    refreshNow();
}

void FxPage::rebuildBusControls()
{
    busControls.clear();
    auto knob = [this] (const std::string& id, const juce::String& caption, const juce::String& tip) {
        auto k = std::make_unique<HostKnob> (apvts, jstr (id), caption);
        k->slider.setTooltip (tip);
        addAndMakeVisible (*k);
        busControls.push_back (std::move (k));
    };
    if (bus < fxr::busSendA)
    {
        knob (fxr::sendParamId (0, bus), "Send A", "Post-fader send of this layer to Send A.");
        knob (fxr::sendParamId (1, bus), "Send B", "Post-fader send of this layer to Send B.");
    }
    else if (bus == fxr::busSendA || bus == fxr::busSendB)
    {
        const int send = bus - fxr::busSendA;
        knob (fxr::busParamId (bus, "return"), "Return", "Return level of this send (100 % wet). Send A is also scaled by the Space Depth.");
        for (int l = 0; l < 4; ++l)
            knob (fxr::sendParamId (send, l), juce::String ("From ") + (char) ('A' + l), "Post-fader send from this layer.");
    }
    resized();
}

void FxPage::rebuildSlotEditor()
{
    slotControls.clear();
    patternEditor.reset();
    viz.setVisible (false);
    if (selected < 0) return;
    const int type = slotType (selected);
    shownType = type;
    if (type == (int) fxr::Type::tranceGate || type == (int) fxr::Type::volumeShaper)
        viz.patternSource = [this, slot = selected, t = (fxr::Type) type] { return fxr::stepsFor (&proc.getFxData().slots[(size_t) slot], t); };
    else
        viz.patternSource = nullptr;
    viz.setSlot (selected, type);
    viz.setVisible (type != 0);
    if (type == 0) return;
    const auto& ti = fxr::info (type);
    auto add = [this] (std::unique_ptr<juce::Component> c) { addAndMakeVisible (*c); slotControls.push_back (std::move (c)); };
    add (std::make_unique<HostKnob> (apvts, jstr (fxr::slotParamId (selected, "mix")), "Mix"));
    add (std::make_unique<HostKnob> (apvts, jstr (fxr::slotParamId (selected, "in")), "Input"));
    add (std::make_unique<HostKnob> (apvts, jstr (fxr::slotParamId (selected, "out")), "Output"));
    for (int k = 0; k < ti.numParams; ++k)
    {
        const auto& d = ti.params[(size_t) k];
        const auto id = fxr::slotParamId (selected, "p" + std::to_string (k + 1));
        if (d.kind == sonoveil::ParamKind::choice)
        {
            if (auto* p = param (id)) add (std::make_unique<ChoiceParam> (*p, d, jstr (d.name)));
        }
        else
            add (std::make_unique<HostKnob> (apvts, jstr (id), jstr (d.name)));
    }
    if (type == (int) fxr::Type::tranceGate || type == (int) fxr::Type::volumeShaper)
    {
        patternEditor = std::make_unique<PatternEditor> (proc, tok, selected);
        addAndMakeVisible (*patternEditor);
    }
    resized();
}

void FxPage::refreshNow()
{
    readOrder();
    const int type = selected >= 0 ? slotType (selected) : 0;
    if (type != shownType) rebuildSlotEditor();
    typeBox.setSelectedId (type + 1, juce::dontSendNotification);
    emptyNote.setVisible (selected >= 0 && type == 0);
    if (selected >= 0)
    {
        const int number = selected - fxr::firstSlot[(size_t) bus] + 1;
        title.setText (jstr (fxr::busName (bus)) + " " + juce::String (number) + "  -  " + (type == 0 ? juce::String ("Empty") : jstr (fxr::info (type).name)),
                       juce::dontSendNotification);
    }
    const bool on = selected >= 0 && value (fxr::slotParamId (selected, "on")) >= 0.5f;
    for (auto& c : slotControls) c->setAlpha (on ? 1.0f : 0.5f);
    if (patternEditor != nullptr) { patternEditor->setAlpha (on ? 1.0f : 0.5f); patternEditor->repaint(); } // Steps / undo / presets
    for (int pos = 0; pos < count(); ++pos)
    {
        auto& t = rowOn[(size_t) order[pos]];
        t->setVisible (slotType (fxr::firstSlot[(size_t) bus] + order[pos]) != 0);
        t->setBounds (rowBounds (pos).reduced (6, 0).removeFromLeft (40).withSizeKeepingCentre (40, 22));
    }
    repaint (listArea);
}

void FxPage::visibilityChanged()
{
    // runs while visible; skips the work while a parent hides it (Simple / Advanced, the window opening)
    if (isShowing()) refreshNow();
    if (isVisible()) startTimerHz (10);
    else stopTimer();
}

juce::Rectangle<int> FxPage::rowBounds (int pos) const
{
    auto r = listArea.reduced (8).withTrimmedTop (kPanelHeader + 2);
    r.removeFromBottom (routingArea.getHeight() + 4);
    const int h = juce::jmin (40, r.getHeight() / juce::jmax (1, count()));
    return { r.getX(), r.getY() + pos * h, r.getWidth(), h - 4 };
}

int FxPage::rowAt (juce::Point<int> p) const
{
    for (int pos = 0; pos < count(); ++pos)
        if (rowBounds (pos).contains (p)) return pos;
    return -1;
}

void FxPage::paint (juce::Graphics& g)
{
    paintPanel (g, listArea, tok, "Chain");
    paintPanel (g, slotArea, tok, "Slot");
    const bool reordering = dragging && dragPos >= 0;
    auto drawRow = [&] (juce::Rectangle<int> r, int pos, float alpha, bool lifted) {
        const int slot = fxr::firstSlot[(size_t) bus] + order[pos];
        const int type = slotType (slot);
        const bool sel = slot == selected;
        const bool on = value (fxr::slotParamId (slot, "on")) >= 0.5f;
        g.setColour ((sel ? tok.accent.withAlpha (0.18f) : col::panelHi).withMultipliedAlpha (type == 0 ? alpha * 0.5f : alpha));
        g.fillRoundedRectangle (r.toFloat(), 5.0f);
        g.setColour ((sel || lifted ? tok.accent : col::outline).withMultipliedAlpha (alpha));
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 5.0f, sel || lifted ? 1.6f : 1.0f);
        g.setColour ((type != 0 && on ? col::text : col::textDim).withMultipliedAlpha (alpha));
        g.setFont (font (14.0f, sel));
        const juce::String name = type == 0 ? juce::String ("-  empty  -") : jstr (fxr::info (type).name) + (on ? "" : "  (off)");
        g.drawText (juce::String (pos + 1) + ".  " + name, r.withTrimmedLeft (52).withTrimmedRight (34), juce::Justification::centredLeft);
        g.setColour (col::textDim.withMultipliedAlpha (alpha * (lifted ? 1.0f : 0.7f)));
        const auto grip = r.withTrimmedLeft (r.getWidth() - 30).withSizeKeepingCentre (14, 12).toFloat();
        for (int i = 0; i < 3; ++i) g.fillRoundedRectangle (grip.getX(), grip.getY() + (float) i * 5.0f, grip.getWidth(), 2.0f, 1.0f);
    };
    for (int pos = 0; pos < count(); ++pos)
        drawRow (rowBounds (pos), pos, reordering && pos == dragPos ? 0.35f : 1.0f, false);
    if (reordering)
    {
        const auto target = rowBounds (dragTarget);
        if (dragTarget != dragPos)
        {
            g.setColour (tok.accentPartner);
            g.fillRoundedRectangle ((float) target.getX(), (float) (dragTarget > dragPos ? target.getBottom() + 1 : target.getY() - 3), (float) target.getWidth(), 3.0f, 1.5f);
        }
        const auto home = rowBounds (dragPos);
        drawRow (home.withY (juce::jlimit (rowBounds (0).getY(), rowBounds (count() - 1).getY(), dragY - home.getHeight() / 2)), dragPos, 0.92f, true);
    }
    if (! routingArea.isEmpty())
    {
        g.setColour (col::outline);
        g.drawHorizontalLine (routingArea.getY() - 2, (float) routingArea.getX(), (float) routingArea.getRight());
    }
}

void FxPage::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto top = r.removeFromTop (30);
    spillover.setBounds (top.removeFromRight (150).reduced (2));
    bypassAll.setBounds (top.removeFromRight (130).reduced (2));
    panicButton.setBounds (top.removeFromRight (80).reduced (2));
    top.removeFromRight (10);
    const int bw = juce::jmin (96, top.getWidth() / fxr::numBuses);
    for (int b = 0; b < fxr::numBuses; ++b)
    {
        if (b == fxr::busSendA || b == fxr::busMaster) top.removeFromLeft (8);
        busButtons[(size_t) b].setBounds (top.removeFromLeft (bw).reduced (2));
    }
    r.removeFromTop (8);
    listArea = r.removeFromLeft (juce::jlimit (280, 380, r.getWidth() * 34 / 100));
    r.removeFromLeft (10);
    slotArea = r;
    // routing knobs at the bottom of the chain panel
    const bool hasRouting = ! busControls.empty();
    routingArea = hasRouting ? listArea.reduced (10, 8).removeFromBottom (110) : juce::Rectangle<int>();
    if (hasRouting)
    {
        std::vector<juce::Component*> items;
        for (auto& c : busControls) items.push_back (c.get());
        layoutKnobRow (routingArea, items, 84);
    }
    {
        auto head = listArea.reduced (10, 4).removeFromTop (22);
        if (busBypass != nullptr) busBypass->setBounds (head.removeFromRight (96));
        head.removeFromRight (6);
        chainButton.setBounds (head.removeFromRight (78));
        busNote.setBounds (head.withTrimmedLeft (70));
    }

    auto s = panelContent (slotArea, 14, 10);
    auto head = s.removeFromTop (30);
    typeBox.setBounds (head.removeFromRight (juce::jmin (220, head.getWidth() / 2)));
    title.setBounds (head);
    s.removeFromTop (8);
    emptyNote.setBounds (s.withHeight (40));
    // Phase 7 UI: the picture on top; below it the type's parameters (M, up to five per row) and, on the
    // right, Mix / Input / Output (S). Dials keep their size; the picture takes what is left.
    const int rowM = knobSize::M + knobSize::textH, rowS = knobSize::S + knobSize::textH;
    const int numType = juce::jmax (0, (int) slotControls.size() - 3);
    const int typeRows = (numType + 4) / 5;
    auto knobs = s.removeFromBottom (juce::jmax (rowS, typeRows * rowM + juce::jmax (0, typeRows - 1) * 10));
    s.removeFromBottom (10);
    if (patternEditor != nullptr)
    {
        patternEditor->setBounds (s.removeFromBottom (juce::jlimit (80, 130, s.getHeight() / 3)));
        s.removeFromBottom (8);
    }
    viz.setBounds (s);
    auto place = [] (juce::Rectangle<int> row, const std::vector<juce::Component*>& items, int dial) {
        if (items.empty()) return;
        const int cellW = row.getWidth() / (int) items.size();
        for (size_t i = 0; i < items.size(); ++i)
        {
            auto cell = row.withX (row.getX() + (int) i * cellW).withWidth (cellW);
            if (dynamic_cast<Knob*> (items[i]) != nullptr)
                items[i]->setBounds (cell.withSizeKeepingCentre (juce::jmin (cellW - 2, juce::jmax (dial + 24, 84)), dial + knobSize::textH));
            else
                items[i]->setBounds (cell.withSizeKeepingCentre (juce::jmin (cellW - 8, 150), 46));
        }
    };
    if (slotControls.size() >= 3)
    {
        auto levels = knobs.removeFromRight (juce::jmin (300, knobs.getWidth() * 30 / 100));
        place (levels.removeFromTop (rowS), { slotControls[0].get(), slotControls[1].get(), slotControls[2].get() }, knobSize::S);
        knobs.removeFromRight (10);
        size_t i = 3;
        while (i < slotControls.size())
        {
            std::vector<juce::Component*> row;
            for (int c = 0; c < 5 && i < slotControls.size(); ++c) row.push_back (slotControls[i++].get());
            auto rr = knobs.removeFromTop (rowM);
            knobs.removeFromTop (10);
            place (rr.withWidth (rr.getWidth() * (int) row.size() / 5), row, knobSize::M);
        }
    }
    for (int pos = 0; pos < count() && pos < (int) rowOn.size(); ++pos)
        rowOn[(size_t) order[pos]]->setBounds (rowBounds (pos).reduced (6, 0).removeFromLeft (40).withSizeKeepingCentre (40, 22));
}

void FxPage::mouseMove (const juce::MouseEvent& e)
{
    setMouseCursor (rowAt (e.getPosition()) >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void FxPage::mouseDown (const juce::MouseEvent& e)
{
    dragging = false;
    dragPos = dragTarget = rowAt (e.getPosition());
    if (dragPos < 0) return;
    selectSlot (fxr::firstSlot[(size_t) bus] + order[dragPos]);
    if (e.mods.isPopupMenu())
    {
        showMenu (dragPos);
        dragPos = dragTarget = -1;
    }
}

void FxPage::mouseDrag (const juce::MouseEvent& e)
{
    if (dragPos < 0) return;
    if (! dragging && e.getDistanceFromDragStart() < 5) return;
    dragging = true;
    dragY = e.y;
    const auto first = rowBounds (0);
    const int h = count() > 1 ? rowBounds (1).getY() - first.getY() : first.getHeight();
    dragTarget = juce::jlimit (0, count() - 1, (e.y - first.getY()) / juce::jmax (1, h));
    repaint (listArea);
}

void FxPage::mouseUp (const juce::MouseEvent&)
{
    if (dragging && dragPos >= 0 && dragTarget >= 0 && dragTarget != dragPos) move (dragPos, dragTarget);
    dragging = false;
    dragPos = dragTarget = -1;
    refreshNow();
}
} // namespace ui
