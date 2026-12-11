#include "UI/AdvancedPages.h"

namespace ui
{
namespace
{
constexpr int rowGap = 10;
constexpr int panelChrome = kPanelHeader + 10; // header + content padding (panelContent (8, 6) minus the trim)
} // namespace

// ============================================================================ ParamSection
ParamSection::ParamSection (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, juce::String titleText)
    : state (apvts), tok (tokens), title (std::move (titleText))
{
}

void ParamSection::addRow (const std::vector<Item>& items)
{
    std::vector<juce::Component*> row;
    std::vector<float> w;
    for (const auto& item : items)
    {
        w.push_back (item.weight);
        std::unique_ptr<juce::Component> c;
        if (item.id.isEmpty())
        {
            auto label = std::make_unique<juce::Label>();
            label->setText (item.caption, juce::dontSendNotification);
            styleLabel (*label, 13.0f, col::text, juce::Justification::centred);
            label->setFont (font (13.0f, true));
            c = std::move (label);
        }
        else
        {
            c = makeControl (state, item.id, item.caption);
            byId.emplace_back (item.id, c.get());
        }
        addAndMakeVisible (*c);
        row.push_back (c.get());
        owned.push_back (std::move (c));
    }
    rows.push_back (row);
    weights.push_back (w);
}

void ParamSection::enableWhen (const juce::String& id, const juce::String& otherId, std::function<bool (float)> when)
{
    for (auto& [cid, c] : byId)
        if (cid == id)
            if (auto* other = state.getRawParameterValue (otherId))
            {
                conditions.push_back ({ c, other, std::move (when) });
                timerCallback();
                startTimerHz (8);
            }
}

void ParamSection::setControlEnabled (const juce::String& id, bool enabled)
{
    for (auto& [cid, c] : byId)
        if (cid == id && c->isEnabled() != enabled)
        {
            c->setEnabled (enabled);
            c->setAlpha (enabled ? 1.0f : 0.35f);
        }
}

void ParamSection::setControlTooltip (const juce::String& id, const juce::String& text)
{
    for (auto& [cid, c] : byId)
    {
        if (cid != id) continue;
        if (auto* combo = dynamic_cast<HostCombo*> (c)) combo->combo.setTooltip (text);
        else if (auto* knob = dynamic_cast<Knob*> (c)) knob->slider.setTooltip (text);
        else if (auto* client = dynamic_cast<juce::SettableTooltipClient*> (c)) client->setTooltip (text);
    }
}

void ParamSection::timerCallback()
{
    for (auto& c : conditions)
    {
        const bool on = c.when (c.other->load());
        if (c.control->isEnabled() != on)
        {
            c.control->setEnabled (on);
            c.control->setAlpha (on ? 1.0f : 0.35f);
        }
    }
}

void ParamSection::paint (juce::Graphics& g)
{
    if (drawPanel) paintPanel (g, getLocalBounds(), tok, title);
}

juce::Rectangle<int> ParamSection::contentArea() const { return drawPanel ? panelContent (getLocalBounds(), 8, 6) : getLocalBounds(); }

int ParamSection::rowsHeight() const
{
    const int n = (int) rows.size();
    return n == 0 ? 0 : n * (maxKnob + knobSize::textH) + (n - 1) * rowGap;
}

void ParamSection::resized()
{
    if (rows.empty()) return;
    auto area = reserve.subtractedFrom (contentArea()).withTrimmedBottom (bottomReserve);
    const int fixedRow = maxKnob + knobSize::textH;
    const int rowH = packTop ? fixedRow : juce::jmax (fixedRow, (area.getHeight() - rowGap * ((int) rows.size() - 1)) / (int) rows.size());
    for (size_t ri = 0; ri < rows.size(); ++ri)
    {
        auto& row = rows[ri];
        auto r = area.removeFromTop (rowH);
        area.removeFromTop (rowGap);
        float total = 0.0f;
        for (float w : weights[ri]) total += w;
        float x = (float) r.getX();
        for (size_t i = 0; i < row.size(); ++i)
        {
            const int cellW = juce::roundToInt ((float) r.getWidth() * weights[ri][i] / juce::jmax (0.001f, total));
            auto cell = r.withX (juce::roundToInt (x)).withWidth (cellW);
            x += (float) cellW;
            auto* c = row[i];
            if (dynamic_cast<HostCombo*> (c) != nullptr) c->setBounds (cell.withSizeKeepingCentre (juce::jmin (cellW - 8, 150), juce::jmin (46, cell.getHeight())));
            else if (dynamic_cast<juce::ToggleButton*> (c) != nullptr) c->setBounds (cell.withSizeKeepingCentre (juce::jmin (cellW - 4, 120), juce::jmin (26, cell.getHeight())));
            else if (dynamic_cast<juce::Label*> (c) != nullptr) c->setBounds (cell);
            else
            {
                // Fixed dial; the caption and the value are added around it. The component is wider than the
                // dial so the value text fits. It only shrinks when the cell is too small (a layout error the
                // UI test reports).
                const int s = juce::jmax (16, juce::jmin (maxKnob, cellW - 4, cell.getHeight() - knobSize::textH));
                const int w = juce::jmin (cellW - 2, juce::jmax (s + 24, 84));
                c->setBounds (cell.withSizeKeepingCentre (w, s + knobSize::textH));
            }
        }
    }
}

// ============================================================================ StepGrid
StepGrid::StepGrid (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, const juce::String& patternId, const juce::String& lengthId) : tok (tokens)
{
    pattern = apvts.getParameter (patternId);
    patternValue = apvts.getRawParameterValue (patternId);
    lengthValue = apvts.getRawParameterValue (lengthId);
    setTooltip ("Gate pattern: click a step to open / close it, drag to paint. Steps after the pattern length are not played.");
    startTimerHz (15);
}

int StepGrid::stepAt (juce::Point<int> p) const
{
    return juce::jlimit (0, 15, p.x * 16 / juce::jmax (1, getWidth()));
}

void StepGrid::setStep (int step, bool on)
{
    if (pattern == nullptr) return;
    int bits = (int) patternValue->load();
    bits = on ? (bits | (1 << step)) : (bits & ~(1 << step));
    pattern->setValueNotifyingHost (pattern->convertTo0to1 ((float) bits));
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    if (pattern == nullptr) return;
    pattern->beginChangeGesture();
    const int step = stepAt (e.getPosition());
    paintValue = (((int) patternValue->load() >> step) & 1) == 0;
    setStep (step, paintValue);
    lastStep = step;
}

void StepGrid::mouseDrag (const juce::MouseEvent& e)
{
    const int step = stepAt (e.getPosition());
    if (step != lastStep) { setStep (step, paintValue); lastStep = step; }
}

void StepGrid::mouseUp (const juce::MouseEvent&)
{
    if (pattern != nullptr) pattern->endChangeGesture();
    lastStep = -1;
}

void StepGrid::paint (juce::Graphics& g)
{
    const int bits = patternValue != nullptr ? (int) patternValue->load() : 0;
    const int length = lengthValue != nullptr ? (int) lengthValue->load() : 16;
    const float w = (float) getWidth() / 16.0f;
    for (int i = 0; i < 16; ++i)
    {
        auto cell = juce::Rectangle<float> ((float) i * w, 0.0f, w, (float) getHeight()).reduced (2.0f, 2.0f);
        const bool on = ((bits >> i) & 1) != 0, inPattern = i < length;
        g.setColour (on ? tok.accent.withAlpha (inPattern ? 0.9f : 0.25f) : col::bg);
        g.fillRoundedRectangle (cell, 3.0f);
        g.setColour (i % 4 == 0 ? col::textDim : col::outline);
        g.drawRoundedRectangle (cell, 3.0f, 1.0f);
        if (! on) // shape, not only colour (UI_GUIDELINES accessibility)
        {
            g.setColour (col::textDim.withAlpha (inPattern ? 0.6f : 0.25f));
            g.fillEllipse (cell.withSizeKeepingCentre (4.0f, 4.0f));
        }
    }
}

// ============================================================================ FmEditor
FmEditor::FmEditor (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, const juce::String& layerPrefix)
    : state (apvts), tok (tokens), prefix (layerPrefix), algo (apvts, tokens, layerPrefix), wave (apvts, tokens, layerPrefix), globals (apvts, tokens, {}),
      opEnv (apvts, tokens, layerPrefix + "fm.op1.", true)
{
    const auto p = prefix;
    algorithm = std::make_unique<AlgoPicker> (apvts, tokens, p);
    addAndMakeVisible (*algorithm);
    addAndMakeVisible (algo);
    addAndMakeVisible (wave);
    globals.drawPanel = false;
    globals.maxKnob = knobSize::S;
    globals.addRow ({ { p + "fm.feedback", "Feedback" }, { p + "fm.unison", "Unison" }, { p + "fm.detune", "Detune" }, { p + "fm.spread", "Spread" } });
    addAndMakeVisible (globals);
    for (int k = 0; k < 4; ++k)
    {
        const auto o = p + "fm.op" + juce::String (k + 1) + ".";
        auto section = std::make_unique<ParamSection> (apvts, tokens, juce::String());
        section->drawPanel = false;
        section->maxKnob = knobSize::M;
        section->addRow ({ { o + "ratio", "Ratio" }, { o + "detune", "Detune" }, { o + "level", "Level" }, { o + "index", "Index" },
                           { o + "attack", "Attack" }, { o + "decay", "Decay" }, { o + "sustain", "Sustain" }, { o + "release", "Release" } });
        addChildComponent (*section);
        ops[(size_t) k] = std::move (section);
    }
    addAndMakeVisible (opEnv);
    algo.onSelect = [this] (int op) { selectOperator (op); };
    selectOperator (1);
    startTimerHz (5);
}

void FmEditor::selectOperator (int op)
{
    selected = juce::jlimit (1, 4, op);
    algo.selected = selected;
    algo.repaint();
    for (int k = 0; k < 4; ++k) ops[(size_t) k]->setVisible (k + 1 == selected);
    opEnv.setBase (prefix + "fm.op" + juce::String (selected) + ".");
    updateTitle();
}

void FmEditor::updateTitle()
{
    shownAlgorithm = (int) state.getRawParameterValue (prefix + "fm.algorithm")->load();
    const auto& t = AlgoView::topology (shownAlgorithm);
    juce::String role = "not used in this algorithm";
    if (std::find (t.carriers.begin(), t.carriers.end(), selected) != t.carriers.end()) role = "carrier: heard. Level sets its loudness";
    for (const auto& [from, to] : t.edges)
        if (from == selected) role = "modulator of OP " + juce::String (to) + ". Index sets how much it colours it";
    opTitle = role;
    // only the knobs the engine uses are active (Engine.cpp fmUnison): a carrier's Level, a modulator's
    // Index, nothing of an operator the algorithm leaves out
    for (int k = 1; k <= 4; ++k)
    {
        const bool carrier = std::find (t.carriers.begin(), t.carriers.end(), k) != t.carriers.end();
        bool modulator = false;
        for (const auto& [from, to] : t.edges) if (from == k) modulator = true;
        const juce::String o = prefix + "fm.op" + juce::String (k) + ".";
        auto& section = *ops[(size_t) k - 1];
        for (const char* n : { "ratio", "detune", "attack", "decay", "sustain", "release" }) section.setControlEnabled (o + n, carrier || modulator);
        section.setControlEnabled (o + "level", carrier);
        section.setControlEnabled (o + "index", modulator);
        if (k == selected) { opEnv.setEnabled (carrier || modulator); opEnv.setAlpha (carrier || modulator ? 1.0f : 0.35f); }
    }
    repaint();
}

void FmEditor::timerCallback()
{
    if ((int) state.getRawParameterValue (prefix + "fm.algorithm")->load() != shownAlgorithm) updateTitle();
}

void FmEditor::paint (juce::Graphics& g)
{
    paintPanel (g, topPanel, tok, "FM / PM");
    paintPanel (g, opPanel, tok, "Operator " + juce::String (selected));
    g.setColour (col::textDim);
    g.setFont (font (12.0f));
    g.drawText (opTitle, opPanel.withHeight (kPanelHeader + 4).withTrimmedLeft (130).withTrimmedRight (12), juce::Justification::centredLeft);
}

void FmEditor::resized()
{
    auto r = getLocalBounds();
    const int opKnobs = knobSize::M + knobSize::textH;
    const int envH = juce::jlimit (70, 130, r.getHeight() - 380);
    opPanel = r.removeFromBottom (panelChrome + opKnobs + 8 + envH + 6);
    r.removeFromBottom (8);
    topPanel = r;
    {
        auto c = panelContent (topPanel, 10, 6);
        auto left = c.removeFromLeft (c.getWidth() * 42 / 100);
        algorithm->setBounds (left.removeFromTop (juce::jlimit (46, 62, left.getHeight() / 4)));
        left.removeFromTop (4);
        algo.setBounds (left);
        c.removeFromLeft (12);
        globals.setBounds (c.removeFromBottom (knobSize::S + knobSize::textH));
        c.removeFromBottom (6);
        wave.setBounds (c);
    }
    {
        auto c = panelContent (opPanel, 10, 6);
        const auto row = c.removeFromTop (opKnobs);
        for (auto& o : ops) o->setBounds (row);
        c.removeFromTop (8);
        opEnv.setBounds (c.removeFromTop (envH));
    }
}

// ============================================================================ LayerCard
LayerCard::LayerCard (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, int slotIndex)
    : state (apvts), tok (tokens), slot (slotIndex), prefix (juce::String ("layer.") + (char) ('a' + slotIndex) + "."),
      thumb (apvts, tokens, prefix), power (apvts, prefix + "enabled", {})
{
    thumb.compact = true;
    thumb.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (thumb);
    power.setTooltip ("Layer on / off");
    addAndMakeVisible (power);
    if (auto* p = apvts.getParameter (prefix + "level")) levelAttachment = std::make_unique<juce::SliderParameterAttachment> (*p, level);
    level.setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 18);
    level.setTooltip ("Layer level");
    level.setWantsKeyboardFocus (false); // keys belong to the host
    addAndMakeVisible (level);
    setTooltip ("Click to edit this layer");
    startTimerHz (8);
}

void LayerCard::timerCallback()
{
    const bool on = state.getRawParameterValue (prefix + "enabled")->load() >= 0.5f;
    const juce::String now = juce::String ((int) state.getRawParameterValue (prefix + "engine")->load()) + (on ? "1" : "0")
                             + (state.getRawParameterValue (prefix + "arp.enabled")->load() >= 0.5f ? "a" : "")
                             + (state.getRawParameterValue (prefix + "gate.enabled")->load() >= 0.5f ? "g" : "");
    if (now != shown)
    {
        shown = now;
        thumb.setAlpha (on ? 1.0f : 0.3f);
        level.setAlpha (on ? 1.0f : 0.45f);
        repaint();
    }
}

void LayerCard::paint (juce::Graphics& g)
{
    static const char* const engineNames[] = { "VA", "FM", "Wavetable", "Noise", "Additive" };
    const auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool on = state.getRawParameterValue (prefix + "enabled")->load() >= 0.5f;
    g.setColour (selected ? col::panelHi : col::panel);
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (selected ? tok.accent : col::outline.withAlpha (0.7f));
    g.drawRoundedRectangle (b, 8.0f, selected ? 2.0f : 1.0f);
    if (selected) // accent bar on the left (shape, not only colour)
    {
        g.setColour (tok.accent);
        g.fillRoundedRectangle (b.withWidth (4.0f).reduced (0.0f, 10.0f), 2.0f);
    }
    auto top = getLocalBounds().reduced (12, getHeight() < 104 ? 5 : 8).removeFromTop (22); // as resized()
    g.setColour (on ? (selected ? tok.accent : col::text) : col::textDim);
    g.setFont (font (18.0f, true));
    g.drawText (juce::String::charToString ((juce::juce_wchar) ('A' + slot)), top.removeFromLeft (20), juce::Justification::centredLeft);
    g.setColour (on ? col::text : col::textDim);
    g.setFont (font (13.0f, true));
    const int e = juce::jlimit (0, 4, (int) state.getRawParameterValue (prefix + "engine")->load());
    g.drawText (juce::String (engineNames[e]) + (on ? "" : "   off"), top.removeFromLeft (on ? 76 : 110), juce::Justification::centredLeft);
    if (! on) return; // (the badges would not fit beside "off", and say nothing for a silent layer)
    g.setFont (font (10.0f, true));
    for (const auto& [id, text] : { std::pair<const char*, const char*> { "arp.enabled", "ARP" }, { "gate.enabled", "GATE" } })
        if (state.getRawParameterValue (prefix + id)->load() >= 0.5f)
        {
            auto badge = top.removeFromLeft (35).reduced (2, 3).toFloat(); // 20 + 76 + 2 x 35 = 166: clear of the on / off switch
            g.setColour (tok.accentPartner.withAlpha (0.25f));
            g.fillRoundedRectangle (badge, 4.0f);
            g.setColour (tok.accentPartner);
            g.drawText (text, badge, juce::Justification::centred);
        }
}

void LayerCard::resized()
{
    // at the minimum window height the card is about 90 px: the margins give way so the waveform keeps ~30 px
    const bool tight = getHeight() < 104;
    auto r = getLocalBounds().reduced (12, tight ? 5 : 8);
    auto top = r.removeFromTop (22);
    power.setBounds (top.removeFromRight (46).withSizeKeepingCentre (46, 22));
    r.removeFromTop (tight ? 3 : 6);
    level.setBounds (r.removeFromBottom (22));
    r.removeFromBottom (tight ? 3 : 6);
    thumb.setBounds (r);
}

void LayerCard::mouseDown (const juce::MouseEvent&)
{
    if (onSelect) onSelect();
}

// ============================================================================ SlotEditor
SlotEditor::SlotEditor (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, char slot)
    : state (apvts), prefix (juce::String ("layer.") + slot + "."),
      filter (apvts, tokens, "Filter"), fenv (apvts, tokens, "Filter Envelope"), amp (apvts, tokens, "Amp Envelope"),
      arp (apvts, tokens, "Arpeggiator (this layer only)"), gate (apvts, tokens, "Rhythm Gate (this layer only)"),
      tuning (apvts, tokens, "Pitch & Stereo"), range (apvts, tokens, "Key & Velocity Range"), space (apvts, tokens, "Space (this layer)"),
      gateSteps (apvts, tokens, prefix + "gate.pattern", prefix + "gate.length"),
      osc (apvts, tokens, prefix), filterCurve (apvts, tokens, prefix), fenvGraph (apvts, tokens, prefix + "fenv.", true), ampGraph (apvts, tokens, prefix + "amp.")
{
    const auto p = prefix;
    filter.addRow ({ { p + "filter.type", "Type", 1.3f }, { p + "filter.cutoff", "Cutoff" }, { p + "filter.resonance", "Resonance" } });
    filter.addRow ({ { p + "filter.drive", "Drive", 1.3f }, { p + "filter.keytrack", "Keytrack" }, { p + "filter.envAmount", "Env Amount" } });
    fenv.addRow ({ { p + "fenv.attack", "Attack" }, { p + "fenv.attackCurve", "Curve" }, { p + "fenv.decay", "Decay" }, { p + "fenv.sustain", "Sustain" }, { p + "fenv.release", "Release" } });
    amp.addRow ({ { p + "amp.attack", "Attack" }, { p + "amp.attackCurve", "Curve" }, { p + "amp.decay", "Decay" }, { p + "amp.sustain", "Sustain" },
                  { p + "amp.release", "Release" }, { p + "amp.velocity", "Velocity" } });
    arp.addRow ({ { p + "arp.enabled", "Arp" }, { p + "arp.mode", "Mode" }, { p + "arp.rate", "Rate" }, { p + "arp.octaves", "Octaves" },
                  { p + "arp.gate", "Gate" }, { p + "arp.swing", "Swing" } });
    gate.addRow ({ { p + "gate.enabled", "Gate" }, { p + "gate.rate", "Rate" }, { p + "gate.length", "Steps" }, { p + "gate.depth", "Depth" }, { p + "gate.smooth", "Smooth" } });
    tuning.addRow ({ { p + "pan", "Pan" }, { p + "width", "Width" }, { p + "transpose", "Transpose" }, { p + "fine", "Fine" } });
    range.maxKnob = knobSize::S;
    range.addRow ({ { p + "keyLow", "Key Low" }, { p + "keyHigh", "Key High" }, { p + "velLow", "Velocity Low" }, { p + "velHigh", "Velocity High" } });
    space.addRow ({ { p + "depth", "Depth" }, { p + "elevation", "Elevation" }, { p + "diffusion", "Diffusion" } });

    auto va = std::make_unique<ParamSection> (apvts, tokens, "Oscillator  -  VA");
    va->addRow ({ { "", "OSC 1" }, { p + "va.osc1.wave", "Wave" }, { p + "va.osc1.pw", "Pulse Width" }, { "", "OSC 2" }, { p + "va.osc2.wave", "Wave" },
                  { p + "va.osc2.pw", "Pulse Width" }, { p + "va.osc2.semi", "Semi" }, { p + "va.osc2.fine", "Fine" } });
    for (const char* o : { "va.osc1.", "va.osc2." }) // Pulse Width acts on the Pulse wave only (as the engine)
        va->enableWhen (p + o + "pw", p + o + "wave", [] (float wave) { return juce::roundToInt (wave) == 3; });
    va->addRow ({ { p + "va.mix", "Osc Mix" }, { p + "va.unison", "Unison" }, { p + "va.detune", "Detune" }, { p + "va.spread", "Spread" }, { p + "va.drift", "Drift" } });

    fmEditor = std::make_unique<FmEditor> (apvts, tokens, p);

    auto wt = std::make_unique<ParamSection> (apvts, tokens, "Oscillator  -  Wavetable");
    wt->addRow ({ { p + "wt.table", "Table" }, { p + "wt.position", "Position" }, { p + "wt.interpolation", "Frames" }, { p + "wt.warp", "Warp" }, { p + "wt.warpAmount", "Warp Amount" } });
    wt->addRow ({ { p + "wt.unison", "Unison" }, { p + "wt.detune", "Detune" }, { p + "wt.spread", "Spread" } });

    auto noise = std::make_unique<ParamSection> (apvts, tokens, "Oscillator  -  Noise");
    noise->addRow ({ { p + "noise.type", "Type" }, { p + "noise.color", "Color" }, { p + "noise.resonance", "Resonance" }, { p + "noise.decorrelation", "Stereo" },
                     { p + "noise.variation", "Variation" }, { p + "noise.variationRate", "Var. Rate" } });

    auto add = std::make_unique<ParamSection> (apvts, tokens, "Oscillator  -  Additive");
    add->addRow ({ { p + "add.partials", "Partials" }, { p + "add.tilt", "Tilt" }, { p + "add.oddEven", "Odd / Even" }, { p + "add.inharmonicity", "Inharmonic" }, { p + "add.octaveMix", "Octaves" } });
    add->addRow ({ { p + "add.unison", "Unison" }, { p + "add.detune", "Detune" }, { p + "add.spread", "Spread" } });

    engines = { std::move (va), nullptr, std::move (wt), std::move (noise), std::move (add) };
    for (auto& e : engines) if (e != nullptr) addChildComponent (*e);
    addChildComponent (*fmEditor);
    for (juce::Component* c : { (juce::Component*) &osc, (juce::Component*) &filter, (juce::Component*) &fenv, (juce::Component*) &amp,
                                (juce::Component*) &filterCurve, (juce::Component*) &fenvGraph, (juce::Component*) &ampGraph, (juce::Component*) &arp,
                                (juce::Component*) &gate, (juce::Component*) &gateSteps, (juce::Component*) &tuning, (juce::Component*) &range,
                                (juce::Component*) &space })
        addChildComponent (c);
    refresh();
    updateVisibility();
}

void SlotEditor::showView (int v)
{
    view = juce::jlimit (0, 3, v);
    updateVisibility();
    resized();
}

void SlotEditor::refresh()
{
    const int e = juce::jlimit (0, 4, (int) state.getRawParameterValue (prefix + "engine")->load());
    if (e == engine) return;
    engine = e;
    updateVisibility();
    resized();
}

void SlotEditor::updateVisibility()
{
    for (int i = 0; i < 5; ++i)
        if (engines[(size_t) i] != nullptr) engines[(size_t) i]->setVisible (view == View::viewOsc && i == engine);
    fmEditor->setVisible (view == View::viewOsc && engine == 1);
    osc.setVisible (view == View::viewOsc && engine != 1);
    for (juce::Component* c : { (juce::Component*) &filter, (juce::Component*) &fenv, (juce::Component*) &amp, (juce::Component*) &filterCurve,
                                (juce::Component*) &fenvGraph, (juce::Component*) &ampGraph })
        c->setVisible (view == View::viewFilterEnv);
    for (juce::Component* c : { (juce::Component*) &arp, (juce::Component*) &gate, (juce::Component*) &gateSteps }) c->setVisible (view == View::viewRhythm);
    for (juce::Component* c : { (juce::Component*) &tuning, (juce::Component*) &range, (juce::Component*) &space }) c->setVisible (view == View::viewLayer);
}

void SlotEditor::resized()
{
    const auto bounds = getLocalBounds();
    // OSC: the oscillator view takes what the knob rows leave
    for (auto& e : engines)
        if (e != nullptr)
        {
            e->setBounds (bounds);
            const auto c = e->contentArea();
            e->reserve = juce::BorderSize<int> (juce::jmax (0, c.getHeight() - e->rowsHeight() - 8), 0, 0, 0);
            e->packTop = true;
            e->resized();
        }
    if (engine >= 0 && engines[(size_t) engine] != nullptr)
    {
        auto c = engines[(size_t) engine]->contentArea() + bounds.getPosition();
        osc.setBounds (c.removeFromTop (juce::jmax (40, c.getHeight() - engines[(size_t) engine]->rowsHeight() - 16)));
    }
    fmEditor->setBounds (bounds);

    // FILTER / ENV: filter (curve | 2 x 3 knobs) above, the two envelopes (graph over a knob row) below
    {
        auto r = bounds;
        auto top = r.removeFromTop (juce::jmax (panelChrome + filter.rowsHeight() + 10, r.getHeight() * 40 / 100));
        filter.setBounds (top);
        auto c = filter.contentArea();
        const int knobsW = juce::jmin (380, c.getWidth() / 2);
        filter.reserve = juce::BorderSize<int> (0, c.getWidth() - knobsW, 0, 0);
        filter.resized();
        filterCurve.setBounds ((c.withWidth (c.getWidth() - knobsW - 12) + top.getPosition()).reduced (0, 2));
        r.removeFromTop (8);
        auto place = [] (ParamSection& section, juce::Component& graph, juce::Rectangle<int> area) {
            section.setBounds (area);
            auto cc = section.contentArea();
            section.reserve = juce::BorderSize<int> (juce::jmax (0, cc.getHeight() - section.rowsHeight()), 0, 0, 0);
            section.packTop = true;
            section.resized();
            graph.setBounds ((cc.withHeight (juce::jmax (40, cc.getHeight() - section.rowsHeight() - 10)) + area.getPosition()));
        };
        place (fenv, fenvGraph, r.removeFromLeft ((r.getWidth() - 8) * 46 / 100));
        r.removeFromLeft (8);
        place (amp, ampGraph, r);
    }

    // RHYTHM: arpeggiator above, gate with its step grid below
    {
        auto rr = bounds;
        arp.setBounds (rr.removeFromTop (panelChrome + arp.rowsHeight() + 12));
        rr.removeFromTop (8);
        const int gridH = juce::jlimit (60, 110, rr.getHeight() - panelChrome - gate.rowsHeight() - 30);
        gate.bottomReserve = gridH + 12;
        gate.packTop = true;
        const auto area = rr.removeFromTop (panelChrome + gate.rowsHeight() + 12 + gridH + 14);
        gate.setBounds (area);
        auto c = gate.contentArea() + area.getPosition();
        gateSteps.setBounds (c.removeFromBottom (gridH + 4).reduced (8, 0).withTrimmedBottom (4));
    }

    // LAYER: pitch & stereo and this layer's space side by side, the ranges below
    {
        auto r = bounds;
        auto top = r.removeFromTop (panelChrome + tuning.rowsHeight() + 16);
        tuning.setBounds (top.removeFromLeft (top.getWidth() * 56 / 100));
        top.removeFromLeft (8);
        space.setBounds (top);
        r.removeFromTop (8);
        range.setBounds (r.removeFromTop (panelChrome + range.rowsHeight() + 16));
    }
}

// ============================================================================ LayersPage
LayersPage::LayersPage (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens)
{
    static const char* const viewNames[] = { "OSC", "FILTER / ENV", "RHYTHM", "LAYER" };
    static const char* const viewTips[] = { "Oscillator: the engine of the selected layer", "Filter, filter envelope and amp envelope",
                                            "Arpeggiator and rhythm gate of the selected layer", "Pitch, stereo, key / velocity range and space of the selected layer" };
    for (int i = 0; i < 4; ++i)
    {
        cards[(size_t) i] = std::make_unique<LayerCard> (apvts, tokens, i);
        cards[(size_t) i]->onSelect = [this, i] { select (i); };
        addAndMakeVisible (*cards[(size_t) i]);
        editors[(size_t) i] = std::make_unique<SlotEditor> (apvts, tokens, (char) ('a' + i));
        addChildComponent (*editors[(size_t) i]);

        auto& b = viewButtons[(size_t) i];
        b.setButtonText (viewNames[i]);
        b.setTooltip (viewTips[i]);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (7102);
        b.setWantsKeyboardFocus (false);
        b.onClick = [this, i] { if (viewButtons[(size_t) i].getToggleState()) showView (i); };
        addAndMakeVisible (b);

        const juce::String p = juce::String ("layer.") + (char) ('a' + i) + ".";
        if (auto* e = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (p + "engine")))
        {
            engineBoxes[(size_t) i].addItemList (e->choices, 1);
            engineAttachments[(size_t) i] = std::make_unique<juce::ComboBoxParameterAttachment> (*e, engineBoxes[(size_t) i]);
        }
        engineBoxes[(size_t) i].setTooltip ("Synthesis engine of this layer (the values of the other engines are kept)");
        engineBoxes[(size_t) i].setWantsKeyboardFocus (false); // keys belong to the host
        addChildComponent (engineBoxes[(size_t) i]);
    }
    engineCaption.setText ("Engine", juce::dontSendNotification);
    styleLabel (engineCaption, 12.0f, col::textDim, juce::Justification::centredRight);
    addAndMakeVisible (engineCaption);

    polyCaption.setText ("Voices", juce::dontSendNotification);
    styleLabel (polyCaption, 12.0f, col::textDim);
    addAndMakeVisible (polyCaption);
    if (auto* poly = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter ("voice.polyphony")))
    {
        polyBox.addItemList (poly->choices, 1);
        polyAttachment = std::make_unique<juce::ComboBoxParameterAttachment> (*poly, polyBox);
    }
    polyBox.setTooltip ("Polyphony: how many notes can sound at once (16 / 32 / 64). The oldest quiet note is replaced when full.");
    polyBox.setWantsKeyboardFocus (false);
    addAndMakeVisible (polyBox);
    chordSmooth = std::make_unique<HostToggle> (apvts, "voice.chordSmooth", "Chord Smoothing");
    chordSmooth->setTooltip ("Chord Smoothing: when a new chord starts, notes you have already released that are not in the new chord "
                             "fade out within the time below, so long releases do not blur the change. Held keys, the sustain pedal, "
                             "common tones (any octave) and the FX tails are not affected. The new chord is never delayed. Off by default.");
    addAndMakeVisible (*chordSmooth);
    if (auto* t = apvts.getParameter ("voice.chordSmoothTime"))
        chordTimeAttachment = std::make_unique<juce::SliderParameterAttachment> (*t, chordTime);
    chordTime.setTextBoxStyle (juce::Slider::TextBoxRight, false, 66, 20);
    chordTime.setTooltip ("Chord Smoothing time: how fast the released notes that are not in the new chord fade out (to -60 dB).");
    chordTime.setWantsKeyboardFocus (false);
    addAndMakeVisible (chordTime);

    // Preset Level, as in POLYBRISK / FMLUME / KAWAIIWAVE: a series knob for the level of the whole sound.
    // Grows from the 0 dB centre; a double-click puts it back to 0 dB (as the header's OUT), the value is
    // typed from the right-click menu.
    presetLevel = std::make_unique<HostKnob> (apvts, "preset.level", "Preset Level");
    if (auto* level = presetLevel->getParameter())
    {
        auto& s = presetLevel->slider;
        kit::setBipolar (s);
        s.onDoubleClick = [level] { setHostParam (*level, level->convertTo0to1 (0.0f)); };
        s.setTooltip ("Preset Level: the level of this sound (-24 .. +24 dB), saved with the sound and the project. It scales the finished sound "
                      "after the effects, so the balance of the layers and the effects do not change. Use it to match your sounds to each other; "
                      "OUT in the header is the level in the mix and is not part of the sound. Motion, Space and FX presets keep it. "
                      "Host automatable. Double-click: 0 dB, Alt-click: default, right-click: type a value.");
    }
    presetLevel->setName ("Preset Level");
    addAndMakeVisible (*presetLevel);
    viewButtons[0].setToggleState (true, juce::dontSendNotification);
    select (0);
}

void LayersPage::showView (int v)
{
    view = juce::jlimit (0, 3, v);
    for (int i = 0; i < 4; ++i) viewButtons[(size_t) i].setToggleState (i == view, juce::dontSendNotification);
    for (auto& e : editors) e->showView (view);
}

void LayersPage::select (int slot)
{
    selected = juce::jlimit (0, 3, slot);
    for (int i = 0; i < 4; ++i)
    {
        cards[(size_t) i]->selected = i == selected;
        cards[(size_t) i]->repaint();
        editors[(size_t) i]->setVisible (i == selected);
        engineBoxes[(size_t) i].setVisible (i == selected);
    }
}

void LayersPage::refresh()
{
    for (auto& e : editors) e->refresh();
}

void LayersPage::paint (juce::Graphics& g)
{
    // shared settings: a plain area under the cards (not a card: it cannot be selected)
    g.setColour (col::outline.withAlpha (0.6f));
    g.drawHorizontalLine (voicePanel.getY(), (float) voicePanel.getX(), (float) voicePanel.getRight());
    g.setColour (col::textDim);
    g.setFont (font (11.0f, true));
    g.drawText ("ALL LAYERS", voicePanel.withHeight (22).translated (0, 6), juce::Justification::centredLeft);
}

void LayersPage::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto column = r.removeFromLeft (236);
    r.removeFromLeft (10);
    voicePanel = column.removeFromBottom (122);
    {
        auto c = voicePanel.withTrimmedTop (30);
        // Preset Level: an S dial at the right of the panel, beside Voices and the Chord Smoothing switch
        // (the Chord Smoothing time below keeps the whole width)
        const int knobW = 84, knobH = knobSize::S + Knob::dialMargin + knobSize::textH;
        presetLevel->setBounds (voicePanel.getRight() - knobW, voicePanel.getY() + 6, knobW, knobH);
        auto row = c.removeFromTop (26);
        polyCaption.setBounds (row.removeFromLeft (60));
        polyBox.setBounds (row.removeFromLeft (80));
        c.removeFromTop (8);
        chordSmooth->setBounds (c.removeFromTop (24).withTrimmedRight (knobW + 4));
        c.removeFromTop (6);
        chordTime.setBounds (c.removeFromTop (22));
    }
    column.removeFromBottom (10);
    const int cardH = (column.getHeight() - 3 * 8) / 4;
    for (auto& card : cards)
    {
        card->setBounds (column.removeFromTop (cardH));
        column.removeFromTop (8);
    }
    auto bar = r.removeFromTop (30);
    for (auto& b : viewButtons) // separate buttons with air between them
    {
        b.setBounds (bar.removeFromLeft (118));
        bar.removeFromLeft (8);
    }
    const auto box = bar.removeFromRight (160).reduced (0, 2);
    for (auto& e : engineBoxes) e.setBounds (box);
    engineCaption.setBounds (bar.removeFromRight (70));
    r.removeFromTop (8);
    for (auto& e : editors) e->setBounds (r);
}

} // namespace ui
