#include "UI/SpacePage.h"

#include "Presets/PresetLibrary.h"

namespace ui
{
// ============================================================================ SpacePresetBox
SpacePresetBox::SpacePresetBox (SonoveilAudioProcessor& processor, const ThemeTokens&, bool withCaption, sonoveil::presets::Kind k)
    : proc (processor), kind (k)
{
    using sonoveil::presets::Kind;
    const bool motion = kind == Kind::motion;
    if (kind == Kind::fx)
    {
        setTooltip ("FX preset: replaces the whole FX (Send A / B, Master, layer inserts and the send levels). "
                    "The sound, Space and Motion stay as they are. Undo restores the previous FX.");
        combo.setTextWhenNothingSelected ("Sound's own FX");
        applyMod.setToggleState (true, juce::dontSendNotification);
        applyMod.setTooltip ("On: the preset's FX macro assignments and its own modulation (e.g. an LFO used only by the FX) replace the current ones "
                             "into the FX. Off: the current macro assignments and modulators stay. The sound's own macros are never changed.");
        addAndMakeVisible (applyMod);
    }
    else setTooltip (motion ? "Motion preset: changes only the modulators (LFO, MSEG, Random, Step...) and their LFO / sequencer routes. "
                         "The sound, Space and FX stay as they are. Undo restores the previous motion."
                       : "Space preset: changes only the Space Designer (width, depth, elevation, imager). "
                         "The sound, Motion and FX stay as they are. Undo restores the previous space.");
    if (kind != Kind::fx) combo.setTextWhenNothingSelected (motion ? "Sound's own motion" : "Sound's own space");
    combo.onChange = [this] {
        if (combo.getSelectedId() == soundOwnId)
        {
            // also when no other preset was loaded: values changed by hand go back to the sound's own
            const bool ok = proc.restoreSoundsOwn (kind);
            shown = "?";
            const auto note = proc.getLastLoadWarning();
            if (onStatus) onStatus (ok ? "Back to the sound's own " + ownName() + " (the rest unchanged)." + (note.isNotEmpty() ? " " + note : juce::String())
                                       : "The sound's own " + ownName() + " is not known for this sound.", ! ok || note.isNotEmpty());
            return;
        }
        const int index = combo.getSelectedId() - 1;
        if (! juce::isPositiveAndBelow (index, (int) items.size())) return;
        const auto& p = items[(size_t) index];
        sonoveil::presets::PartTarget target;
        target.applyModulation = applyMod.getToggleState();
        const bool ok = proc.loadPreset (p, true, target);
        shown = "?";
        const juce::String what = kind == sonoveil::presets::Kind::motion ? "Motion" : kind == sonoveil::presets::Kind::fx ? "FX" : "Space";
        juce::String extra;
        if (kind == sonoveil::presets::Kind::fx)
            if (const auto carried = sonoveil::presets::modulationSummary (p); carried.isNotEmpty())
                extra = target.applyModulation ? " Applied: " + carried + "." : " Not applied (kept the current ones): " + carried + ".";
        const auto warning = proc.getLastLoadWarning();
        if (onStatus) onStatus (ok ? what + " \"" + p.name + "\" loaded (the rest unchanged)." + extra + (warning.isNotEmpty() ? " " + warning : juce::String())
                                   : what + " \"" + p.name + "\" could not be loaded.", ! ok || warning.isNotEmpty());
    };
    addAndMakeVisible (combo);
    if (withCaption)
    {
        styleLabel (caption, 12.0f, col::textDim, juce::Justification::centredLeft);
        caption.setText (kind == sonoveil::presets::Kind::motion ? "MOTION" : "SPACE", juce::dontSendNotification);
        caption.setFont (font (12.0f, true));
        addAndMakeVisible (caption);
    }
    rebuild();
}

void SpacePresetBox::rebuild()
{
    using sonoveil::presets::Kind;
    items.clear();
    combo.clear (juce::dontSendNotification);
    for (const auto& p : sonoveil::presets::factoryOf (kind)) items.push_back (p);
    const size_t factoryCount = items.size();
    for (const auto& p : proc.userLibrary().presets())
        if (p.kind == kind) items.push_back (p);
    combo.addItem ("Sound's own " + ownName(), soundOwnId);
    combo.setItemEnabled (soundOwnId, proc.hasSoundsOwn());
    combo.addSectionHeading ("Factory");
    for (size_t i = 0; i < items.size(); ++i)
    {
        if (i == factoryCount) combo.addSectionHeading ("User");
        juce::String text = items[i].name;
        if (kind == Kind::fx)
            if (const auto carried = sonoveil::presets::modulationSummary (items[i]); carried.isNotEmpty()) text << "   [" << carried << "]";
        combo.addItem (text, (int) i + 1);
    }
}

void SpacePresetBox::refresh()
{
    const auto name = proc.getCurrentPartName (kind);
    if (! combo.isPopupActive()) combo.setItemEnabled (soundOwnId, proc.hasSoundsOwn()); // a new sound may have none (Init)
    if (name == shown && ! combo.isPopupActive()) return;
    if (combo.isPopupActive()) return;
    if (name.isNotEmpty() && name != shown) rebuild(); // a user Space preset may have been saved
    shown = name;
    int id = 0;
    for (size_t i = 0; i < items.size(); ++i)
        if (items[i].name == name) { id = (int) i + 1; break; }
    combo.setItemEnabled (soundOwnId, proc.hasSoundsOwn());
    // none: the sound's own. Shown as text, not as the selected item, so that choosing "Sound's own"
    // from the list always acts (it brings the sound's values back after edits by hand)
    if (id > 0) combo.setSelectedId (id, juce::dontSendNotification);
    else
    {
        combo.setSelectedId (0, juce::dontSendNotification);
        combo.setText ("Sound's own " + ownName(), juce::dontSendNotification);
    }
}

juce::String SpacePresetBox::ownName() const
{
    return kind == sonoveil::presets::Kind::motion ? "motion" : kind == sonoveil::presets::Kind::fx ? "FX" : "space";
}

void SpacePresetBox::resized()
{
    auto r = getLocalBounds();
    if (caption.isVisible()) caption.setBounds (r.removeFromLeft (kind == sonoveil::presets::Kind::motion ? 62 : 52));
    if (applyMod.isVisible()) { applyMod.setBounds (r.removeFromRight (66)); r.removeFromRight (4); }
    combo.setBounds (r);
}

// ============================================================================ BandView
namespace
{
constexpr float minHz = 20.0f, maxHz = 20000.0f;
const char* xoverIds[3] = { "space.xover1", "space.xover2", "space.xover3" };
float value (juce::AudioProcessorValueTreeState& s, const juce::String& id) { return s.getRawParameterValue (id)->load(); }
} // namespace

BandView::BandView (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens) : tok (tokens), state (apvts)
{
    for (int i = 0; i < 3; ++i) xover[(size_t) i] = apvts.getParameter (xoverIds[i]);
    setTooltip ("Four bands of the stereo imager. Height = effective width (band x global, capped at 200 %); a flat band is mono. "
                "Click a band to select it and drag it up / down to change its width. Drag a crossover line to move it (Alt-click: default).");
}

namespace
{
// the crossovers as the imager uses them (ordered, each at least 1.25 x the one below: SpaceDesigner.h)
std::array<float, 3> effectiveCrossovers (juce::AudioProcessorValueTreeState& state)
{
    std::array<float, 3> x { value (state, xoverIds[0]), value (state, xoverIds[1]), value (state, xoverIds[2]) };
    x[0] = juce::jlimit (40.0f, 500.0f, x[0]);
    x[1] = juce::jlimit (150.0f, 4000.0f, juce::jmax (x[1], x[0] * 1.25f));
    x[2] = juce::jlimit (800.0f, 16000.0f, juce::jmax (x[2], x[1] * 1.25f));
    return x;
}

// one number that changes when any of the values does (the pictures repaint only then)
double signatureOf (juce::AudioProcessorValueTreeState& state, const juce::StringArray& ids)
{
    double sig = 0.0;
    for (const auto& id : ids) sig = sig * 1.000173 + (double) value (state, id) + 0.618;
    return sig;
}
} // namespace

void BandView::tick()
{
    static const juce::StringArray ids = [] {
        juce::StringArray a { "space.width", "space.lowMono", "space.elevation", "space.xover1", "space.xover2", "space.xover3" };
        for (int b = 1; b <= 4; ++b)
            for (const char* k : { ".width", ".mono", ".solo" }) a.add ("space.band" + juce::String (b) + k);
        return a;
    }();
    if (const double sig = signatureOf (state, ids); ! juce::exactlyEqual (sig, seen)) { seen = sig; repaint(); }
}

float BandView::xOf (float hz) const
{
    return (float) getWidth() * std::log (hz / minHz) / std::log (maxHz / minHz);
}

int BandView::bandAt (float x) const
{
    const float hz = hzOf (x);
    int b = 0;
    const auto xo = effectiveCrossovers (state); // where the bands are drawn (and heard)
    for (int i = 0; i < 3; ++i)
        if (hz > xo[(size_t) i]) b = i + 1;
    return b;
}

float BandView::hzOf (float x) const
{
    return minHz * std::pow (maxHz / minHz, juce::jlimit (0.0f, 1.0f, x / (float) juce::jmax (1, getWidth())));
}

void BandView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (col::bg.withAlpha (0.6f));
    g.fillRoundedRectangle (r, 6.0f);
    // decade grid
    g.setFont (font (10.5f));
    for (float hz : { 50.0f, 100.0f, 200.0f, 500.0f, 1000.0f, 2000.0f, 5000.0f, 10000.0f })
    {
        const float x = xOf (hz);
        g.setColour (col::outline.withAlpha (0.5f));
        g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
        g.setColour (col::textDim.withAlpha (0.7f));
        g.drawText (hz >= 1000.0f ? juce::String (hz / 1000.0f, 0) + "k" : juce::String ((int) hz), juce::Rectangle<float> (x + 2, r.getBottom() - 14, 30, 12), juce::Justification::left);
    }
    const float globalW = value (state, "space.width") * 0.01f, lowMono = value (state, "space.lowMono") * 0.01f;
    const float elevation = value (state, "space.elevation") * 0.01f;
    static constexpr float tilt[4] = { -0.3f, -0.1f, 0.15f, 0.3f };
    bool anySolo = false;
    for (int b = 1; b <= 4; ++b) anySolo = anySolo || value (state, "space.band" + juce::String (b) + ".solo") >= 0.5f;
    const auto xo = effectiveCrossovers (state);
    const float edges[5] = { minHz, xo[0], xo[1], xo[2], maxHz };
    const float baseY = r.getCentreY() + 8.0f, unit = (r.getHeight() - 30.0f) * 0.25f; // 100 % = unit
    for (int b = 0; b < 4; ++b)
    {
        const juce::String p = "space.band" + juce::String (b + 1) + ".";
        float w = globalW * value (state, p + "width") * 0.01f * (1.0f + tilt[b] * elevation);
        if (b == 0) w *= 1.0f - lowMono;
        const bool mono = value (state, p + "mono") >= 0.5f;
        if (mono) w = 0.0f;
        w = juce::jlimit (0.0f, 2.0f, w);
        const bool audible = ! anySolo || value (state, p + "solo") >= 0.5f;
        const float x0 = xOf (edges[b]), x1 = xOf (edges[b + 1]);
        auto band = juce::Rectangle<float> (x0 + 2, baseY - juce::jmax (2.0f, w * unit), x1 - x0 - 4, juce::jmax (4.0f, 2.0f * w * unit));
        const auto c = (b % 2 == 0 ? tok.accent : tok.accentPartner).withAlpha (audible ? (b == selected ? 0.75f : 0.45f) : 0.15f);
        g.setColour (c);
        g.fillRoundedRectangle (band, 4.0f);
        if (b == selected)
        {
            g.setColour (col::text.withAlpha (0.9f));
            g.drawRoundedRectangle (band.expanded (1.5f), 5.0f, 1.5f);
        }
        g.setColour (col::text.withAlpha (audible ? 0.9f : 0.4f));
        g.setFont (font (11.5f, true));
        const float gain = value (state, p + "gain");
        juce::String label = mono ? "MONO" : juce::String (juce::roundToInt (w * 100.0f)) + " %";
        if (std::abs (gain) > 0.05f) label << "  " << (gain > 0 ? "+" : "") << juce::String (gain, 1) << " dB";
        g.drawFittedText (label, juce::Rectangle<int> ((int) x0, (int) r.getY() + 4, (int) (x1 - x0), 14), juce::Justification::centred, 1);
    }
    // 100 % reference and crossover handles
    g.setColour (col::textDim.withAlpha (0.35f));
    g.drawHorizontalLine ((int) (baseY - unit), r.getX(), r.getRight());
    g.drawHorizontalLine ((int) (baseY + unit), r.getX(), r.getRight());
    for (int i = 0; i < 3; ++i)
    {
        const float x = xOf (edges[i + 1]);
        g.setColour (dragging == i ? tok.accent : col::text.withAlpha (0.8f));
        g.fillRect (x - 1.0f, r.getY() + 18.0f, 2.0f, r.getHeight() - 34.0f);
        g.fillEllipse (x - 4.0f, r.getY() + 16.0f, 8.0f, 8.0f);
    }
}

void BandView::mouseDown (const juce::MouseEvent& e)
{
    dragging = -1;
    widthDrag = -1;
    float best = 8.0f;
    const auto xo = effectiveCrossovers (state); // the lines as drawn
    for (int i = 0; i < 3; ++i)
    {
        const float d = std::abs (xOf (xo[(size_t) i]) - (float) e.x);
        if (d < best) { best = d; dragging = i; }
    }
    if (dragging < 0)
    {
        // a band: select it, then drag up / down for its width
        selected = bandAt ((float) e.x);
        if (onSelect) onSelect (selected);
        const juce::String id = "space.band" + juce::String (selected + 1) + ".width";
        if (auto* p = state.getParameter (id))
        {
            widthDrag = selected;
            widthStart = value (state, id);
            p->beginChangeGesture();
        }
        repaint();
        return;
    }
    auto* p = xover[(size_t) dragging];
    if (e.mods.isAltDown())
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
        dragging = -1;
        repaint();
        return;
    }
    p->beginChangeGesture();
    mouseDrag (e);
}

void BandView::mouseDrag (const juce::MouseEvent& e)
{
    if (widthDrag >= 0)
    {
        const float unit = ((float) getHeight() - 30.0f) * 0.25f; // 100 % = unit (half height)
        auto* p = state.getParameter ("space.band" + juce::String (widthDrag + 1) + ".width");
        const float w = juce::jlimit (0.0f, 200.0f, widthStart - (float) e.getDistanceFromDragStartY() * 100.0f / juce::jmax (8.0f, unit));
        p->setValueNotifyingHost (p->convertTo0to1 (w));
        repaint();
        return;
    }
    if (dragging < 0) return;
    auto* p = xover[(size_t) dragging];
    p->setValueNotifyingHost (p->convertTo0to1 (hzOf ((float) e.x)));
    repaint();
}

void BandView::mouseUp (const juce::MouseEvent&)
{
    if (widthDrag >= 0)
    {
        state.getParameter ("space.band" + juce::String (widthDrag + 1) + ".width")->endChangeGesture();
        widthDrag = -1;
    }
    if (dragging >= 0) xover[(size_t) dragging]->endChangeGesture();
    dragging = -1;
    repaint();
}

// ============================================================================ StageView
StageView::StageView (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens) : state (apvts), tok (tokens)
{
    setTooltip ("Drag the sound: its centre = pan (sideways) and depth (up = farther), its edges = width. "
                "Drag a layer's dot (A-D) to set that layer's pan and depth. Plain stereo: an impression, not a 3D position.");
}

float StageView::xOfPan (float pan) const
{
    const auto r = getLocalBounds().toFloat();
    return r.getCentreX() + juce::jlimit (-1.0f, 1.0f, pan / 100.0f) * r.getWidth() * 0.36f;
}

float StageView::yOfDepth (float depth) const
{
    const auto r = getLocalBounds().toFloat();
    const float nearY = r.getBottom() - r.getHeight() * 0.22f, farY = r.getY() + r.getHeight() * 0.16f;
    return juce::jmap (juce::jlimit (-100.0f, 100.0f, depth), -100.0f, 100.0f, nearY, farY);
}

StageView::Geometry StageView::geometry() const
{
    Geometry g;
    g.area = getLocalBounds().toFloat();
    const float motion = value (state, "space.motion") / 100.0f;
    const float depth = value (state, "space.depth");
    const float perspective = 1.0f - 0.35f * (depth + 100.0f) / 200.0f; // farther = smaller
    const float restX = xOfPan (value (state, "space.pan")), restY = yOfDepth (depth);
    g.cx = restX + std::sin (phase * 0.7f) * motion * g.area.getWidth() * 0.025f;
    g.cy = restY + std::sin (phase * 0.43f + 1.0f) * motion * g.area.getHeight() * 0.015f;
    g.halfW = (0.03f + 0.17f * value (state, "space.width") / 100.0f) * g.area.getWidth() * perspective * (1.0f + std::sin (phase * 0.31f) * motion * 0.06f);
    g.halfH = (0.07f + 0.05f * value (state, "space.diffusion") / 100.0f) * g.area.getHeight() * perspective;
    for (int l = 0; l < 4; ++l)
    {
        const juce::String p = juce::String ("layer.") + (char) ('a' + l) + ".";
        g.layerOn[(size_t) l] = value (state, p + "enabled") >= 0.5f;
        g.layers[(size_t) l] = { xOfPan (value (state, p + "pan")), yOfDepth (value (state, p + "depth")) };
    }
    // dots that would sit on each other are spread sideways; dots on the cloud's centre handle move
    // below it (display only: drags are relative, so the offset never jumps a value)
    for (int l = 0; l < 4; ++l)
    {
        if (! g.layerOn[(size_t) l]) continue;
        auto& pt = g.layers[(size_t) l];
        // (measured from the cloud's resting place: the Motion sway must not flip a dot in and out of this)
        if (pt.getDistanceFrom ({ restX, restY }) < 16.0f) pt.y = restY + 26.0f;
        for (int guard = 0; guard < 4; ++guard)
        {
            bool clash = false;
            for (int o = 0; o < l; ++o)
                if (g.layerOn[(size_t) o] && g.layers[(size_t) o].getDistanceFrom (pt) < 20.0f) clash = true;
            if (! clash) break;
            pt.x += 24.0f;
        }
    }
    return g;
}

void StageView::tick()
{
    static const juce::StringArray ids = [] {
        juce::StringArray a { "space.pan", "space.depth", "space.width", "space.diffusion", "space.size", "space.elevation", "space.motion", "space.lowMono" };
        for (char l : { 'a', 'b', 'c', 'd' })
            for (const char* k : { ".enabled", ".pan", ".depth", ".engine" }) a.add (juce::String ("layer.") + l + k);
        return a;
    }();
    const bool moving = value (state, "space.motion") > 0.0f;
    if (moving) phase += 1.0f / 30.0f * (0.6f + 2.0f * value (state, "space.motion") / 100.0f);
    // still picture: repaint only when a value it shows has changed
    const double sig = signatureOf (state, ids);
    if (moving || ! juce::exactlyEqual (sig, seen)) { seen = sig; repaint(); }
}

void StageView::paint (juce::Graphics& g)
{
    const auto geo = geometry();
    const auto r = geo.area;
    g.setColour (col::bg);
    g.fillRoundedRectangle (r, 8.0f);

    // the room: its size frames the sound; floor lines in perspective towards the far wall
    const float size = value (state, "space.size") / 100.0f;
    const float roomW = r.getWidth() * (0.55f + 0.42f * size), farW = roomW * 0.55f;
    const float nearY = r.getBottom() - 8.0f, farY = r.getY() + r.getHeight() * (0.10f - 0.04f * size);
    juce::Path room;
    room.startNewSubPath (r.getCentreX() - roomW * 0.5f, nearY);
    room.lineTo (r.getCentreX() - farW * 0.5f, farY);
    room.lineTo (r.getCentreX() + farW * 0.5f, farY);
    room.lineTo (r.getCentreX() + roomW * 0.5f, nearY);
    g.setColour (col::panel.withAlpha (0.7f));
    g.fillPath (room);
    g.setColour (col::outline.withAlpha (0.7f));
    g.strokePath (room, juce::PathStrokeType (1.2f));
    for (int i = 1; i < 5; ++i) // floor lines
    {
        const float t = (float) i / 5.0f, y = juce::jmap (t, nearY, farY), w = juce::jmap (t, roomW, farW);
        g.setColour (col::outline.withAlpha (0.25f));
        g.drawHorizontalLine (juce::roundToInt (y), r.getCentreX() - w * 0.5f, r.getCentreX() + w * 0.5f);
    }
    g.setColour (col::outline.withAlpha (0.25f));
    g.drawLine (r.getCentreX(), nearY, r.getCentreX(), farY, 1.0f);

    // the sound
    const float elevation = value (state, "space.elevation") / 100.0f, diffusion = value (state, "space.diffusion") / 100.0f;
    const auto tint = tok.accent.interpolatedWith (tok.accentPartner, 0.5f + 0.5f * elevation);
    if (elevation < 0.0f) // grounded: a shadow on the floor
    {
        g.setColour (juce::Colours::black.withAlpha (-elevation * 0.45f));
        g.fillEllipse (juce::Rectangle<float> (geo.halfW * 2.0f, geo.halfH * 0.7f).withCentre ({ geo.cx, geo.cy + geo.halfH * 0.9f }));
    }
    if (elevation > 0.0f) // floating: air above
    {
        g.setGradientFill (juce::ColourGradient (tint.withAlpha (elevation * 0.35f), geo.cx, geo.cy - geo.halfH, tint.withAlpha (0.0f), geo.cx, geo.cy - geo.halfH * 3.2f, false));
        g.fillEllipse (juce::Rectangle<float> (geo.halfW * 1.6f, geo.halfH * 3.0f).withCentre ({ geo.cx, geo.cy - geo.halfH * 1.4f }));
    }
    const int layers = 3 + juce::roundToInt (diffusion * 5.0f); // more diffusion = softer edge
    for (int i = layers; i >= 1; --i)
    {
        const float k = (float) i / (float) layers;
        const auto e = juce::Rectangle<float> (geo.halfW * 2.0f * (0.55f + 0.45f * k + diffusion * 0.25f * k), geo.halfH * 2.0f * (0.6f + 0.4f * k + diffusion * 0.3f * k))
                           .withCentre ({ geo.cx, geo.cy });
        g.setColour (tint.withAlpha (0.10f + 0.5f * (1.0f - k) * (1.0f - 0.4f * diffusion)));
        g.fillEllipse (e);
    }
    g.setColour (tint.brighter (0.4f).withAlpha (0.9f));
    g.fillEllipse (juce::Rectangle<float> (6.0f, 6.0f).withCentre ({ geo.cx, geo.cy }));

    // handles: centre and the two edges
    const juce::Point<float> handles[3] = { { geo.cx, geo.cy }, { geo.cx - geo.halfW, geo.cy }, { geo.cx + geo.halfW, geo.cy } };
    for (int i = 0; i < 3; ++i)
    {
        const bool hot = hover == i || dragging == i;
        g.setColour (col::bg.withAlpha (0.8f));
        g.fillEllipse (juce::Rectangle<float> (hot ? 15.0f : 12.0f, hot ? 15.0f : 12.0f).withCentre (handles[i]));
        g.setColour (hot ? col::text : tint.brighter (0.3f));
        g.drawEllipse (juce::Rectangle<float> (hot ? 14.0f : 11.0f, hot ? 14.0f : 11.0f).withCentre (handles[i]), 2.0f);
    }

    // layers
    for (int l = 0; l < 4; ++l)
    {
        if (! geo.layerOn[(size_t) l]) continue;
        const auto pt = geo.layers[(size_t) l];
        const bool hot = hover == layerA + l || dragging == layerA + l;
        const float w = value (state, juce::String ("layer.") + (char) ('a' + l) + ".width") / 200.0f * r.getWidth() * 0.06f;
        g.setColour (col::text.withAlpha (0.35f));
        g.drawLine (pt.x - w, pt.y, pt.x + w, pt.y, 2.0f);
        g.setColour (hot ? col::text : col::panelHi);
        g.fillEllipse (juce::Rectangle<float> (20.0f, 20.0f).withCentre (pt));
        g.setColour (l % 2 == 0 ? tok.accent : tok.accentPartner);
        g.drawEllipse (juce::Rectangle<float> (20.0f, 20.0f).withCentre (pt), 1.8f);
        g.setColour (hot ? col::bg : col::text);
        g.setFont (font (11.5f, true));
        g.drawText (juce::String::charToString ((juce::juce_wchar) ('A' + l)), juce::Rectangle<float> (20.0f, 20.0f).withCentre (pt), juce::Justification::centred);
        if (hot) // the layer's engine beside the dot under the mouse
            if (auto* engine = state.getParameter (juce::String ("layer.") + (char) ('a' + l) + ".engine"))
            {
                g.setColour (col::text);
                g.setFont (font (10.5f, true));
                g.drawText ("Layer " + juce::String::charToString ((juce::juce_wchar) ('A' + l)) + "  " + engine->getCurrentValueAsText(),
                            juce::Rectangle<float> (pt.x - 60.0f, pt.y + 12.0f, 120.0f, 13.0f), juce::Justification::centred);
            }
    }
    // legend: the letters are the layers
    {
        juce::String legend;
        for (int l = 0; l < 4; ++l)
            if (geo.layerOn[(size_t) l])
                if (auto* engine = state.getParameter (juce::String ("layer.") + (char) ('a' + l) + ".engine"))
                    legend << (legend.isEmpty() ? "" : "   ") << juce::String::charToString ((juce::juce_wchar) ('A' + l)) << " = Layer " << juce::String::charToString ((juce::juce_wchar) ('A' + l))
                           << " (" << engine->getCurrentValueAsText() << ")";
        g.setColour (col::textDim.withAlpha (0.8f));
        g.setFont (font (10.5f));
        g.drawText (legend, juce::Rectangle<float> (r.getX() + 6.0f, r.getBottom() - 16.0f, r.getWidth() * 0.45f, 14.0f), juce::Justification::centredLeft);
    }

    // the listener and the axis names
    const juce::Point<float> you (r.getCentreX(), r.getBottom() - 14.0f);
    g.setColour (col::textDim.withAlpha (0.8f));
    g.fillEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre ({ you.x, you.y - 6.0f }));
    juce::Path shoulders;
    shoulders.addCentredArc (you.x, you.y + 8.0f, 13.0f, 8.0f, 0.0f, -1.4f, 1.4f, true);
    g.strokePath (shoulders, juce::PathStrokeType (2.0f));
    g.setFont (font (11.0f, true));
    g.setColour (col::textDim);
    g.drawText ("L", r.reduced (10.0f, 0.0f).withTrimmedBottom (r.getHeight() * 0.5f - 8.0f).removeFromBottom (16.0f), juce::Justification::centredLeft);
    g.drawText ("R", r.reduced (10.0f, 0.0f).withTrimmedBottom (r.getHeight() * 0.5f - 8.0f).removeFromBottom (16.0f), juce::Justification::centredRight);
    g.drawText ("far", r.reduced (8.0f, 4.0f).removeFromTop (14.0f), juce::Justification::centred);
    g.setFont (font (11.0f));
    const juce::String readout = "Width " + juce::String (juce::roundToInt (value (state, "space.width"))) + " %    Depth "
                                 + juce::String (juce::roundToInt (value (state, "space.depth"))) + "    Pan " + juce::String (juce::roundToInt (value (state, "space.pan")));
    g.drawText (readout, r.reduced (10.0f, 6.0f).removeFromTop (14.0f), juce::Justification::centredLeft);
}

int StageView::targetAt (juce::Point<float> p) const
{
    const auto geo = geometry();
    for (int l = 3; l >= 0; --l)
        if (geo.layerOn[(size_t) l] && geo.layers[(size_t) l].getDistanceFrom (p) < 12.0f) return layerA + l;
    // (a narrow cloud keeps its middle for the centre drag: the edges take the outer third at most)
    const float edgeReach = juce::jlimit (5.0f, 12.0f, geo.halfW * 0.35f);
    if (std::abs (p.y - geo.cy) < 12.0f && std::abs (p.x - (geo.cx - geo.halfW)) < edgeReach) return leftEdge;
    if (std::abs (p.y - geo.cy) < 12.0f && std::abs (p.x - (geo.cx + geo.halfW)) < edgeReach) return rightEdge;
    const float dx = (p.x - geo.cx) / juce::jmax (1.0f, geo.halfW), dy = (p.y - geo.cy) / juce::jmax (1.0f, geo.halfH);
    if (dx * dx + dy * dy <= 1.2f) return centre;
    return none;
}

void StageView::mouseMove (const juce::MouseEvent& e)
{
    const int t = targetAt (e.position);
    if (t != hover)
    {
        hover = t;
        setMouseCursor (t == leftEdge || t == rightEdge ? juce::MouseCursor::LeftRightResizeCursor
                                                        : (t == none ? juce::MouseCursor::NormalCursor : juce::MouseCursor::DraggingHandCursor));
        repaint();
    }
}

void StageView::mouseExit (const juce::MouseEvent&)
{
    if (hover != none) { hover = none; repaint(); }
}

void StageView::begin (std::initializer_list<const char*> ids)
{
    gesture.clear();
    for (const char* id : ids)
        if (auto* p = state.getParameter (id)) { p->beginChangeGesture(); gesture.push_back (p); }
}

void StageView::set (const juce::String& id, float physical)
{
    if (auto* p = state.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (physical));
}

void StageView::mouseDown (const juce::MouseEvent& e)
{
    dragging = targetAt (e.position);
    if (dragging == centre)
    {
        begin ({ "space.pan", "space.depth" });
        startPan = value (state, "space.pan");
        startDepth = value (state, "space.depth");
    }
    else if (dragging == leftEdge || dragging == rightEdge)
    {
        begin ({ "space.width" });
        startWidth = value (state, "space.width");
    }
    else if (dragging >= layerA)
    {
        static const char* ids[4][2] = { { "layer.a.pan", "layer.a.depth" }, { "layer.b.pan", "layer.b.depth" }, { "layer.c.pan", "layer.c.depth" }, { "layer.d.pan", "layer.d.depth" } };
        begin ({ ids[dragging - layerA][0], ids[dragging - layerA][1] });
        startPan = value (state, ids[dragging - layerA][0]);
        startDepth = value (state, ids[dragging - layerA][1]);
    }
    repaint();
}

void StageView::mouseDrag (const juce::MouseEvent& e)
{
    const auto r = getLocalBounds().toFloat();
    // relative: 0.36 of the width = 100 % pan; the near-far span = 200 depth units
    const float dPan = (float) e.getDistanceFromDragStartX() / (r.getWidth() * 0.36f) * 100.0f;
    const float span = (r.getBottom() - r.getHeight() * 0.22f) - (r.getY() + r.getHeight() * 0.16f);
    const float dDepth = -(float) e.getDistanceFromDragStartY() / juce::jmax (1.0f, span) * 200.0f;
    if (dragging == centre)
    {
        set ("space.pan", juce::jlimit (-100.0f, 100.0f, startPan + dPan));
        set ("space.depth", juce::jlimit (-100.0f, 100.0f, startDepth + dDepth));
    }
    else if (dragging == leftEdge || dragging == rightEdge)
    {
        // relative to where the edge was grabbed (no jump): outwards = wider
        const float perspective = 1.0f - 0.35f * (value (state, "space.depth") + 100.0f) / 200.0f;
        const float outwards = (float) e.getDistanceFromDragStartX() * (dragging == rightEdge ? 1.0f : -1.0f);
        set ("space.width", juce::jlimit (0.0f, 200.0f, startWidth + outwards / (r.getWidth() * perspective) / 0.17f * 100.0f));
    }
    else if (dragging >= layerA)
    {
        const juce::String p = juce::String ("layer.") + (char) ('a' + dragging - layerA) + ".";
        set (p + "pan", juce::jlimit (-100.0f, 100.0f, startPan + dPan));
        set (p + "depth", juce::jlimit (0.0f, 100.0f, startDepth + dDepth)); // a layer's depth goes back only
    }
    repaint();
}

void StageView::mouseUp (const juce::MouseEvent&)
{
    for (auto* p : gesture) p->endChangeGesture();
    gesture.clear();
    dragging = none;
    repaint();
}

// ============================================================================ SpaceMeterView
SpaceMeterView::SpaceMeterView (SonoveilAudioProcessor& processor, const ThemeTokens& tokens) : proc (processor), tok (tokens)
{
    setTooltip ("Output meters. Left: vectorscope (mono = vertical line, wide = spread sideways). "
                "Bar: L/R correlation (+1 mono, 0 unrelated, below 0 = out of phase: the mono sum loses level). "
                "Right: L / R peaks. The warning is a hint from the meter, not a guarantee of how it sounds in mono.");
}

void SpaceMeterView::tick()
{
    auto& m = proc.spaceMeter;
    numPoints = m.readPoints (points.data(), (int) points.size());
    corr = m.getCorrelation();
    silent = m.isSilent();
    for (int ch = 0; ch < 2; ++ch)
    {
        peak[ch] = m.takePeak (ch);
        hold[ch] = juce::jmax (peak[ch], hold[ch] * 0.92f);
    }
    negativeFrames = (! silent && corr < 0.0f) ? negativeFrames + 1 : 0;
    repaint();
}

void SpaceMeterView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    // vectorscope
    auto scope = r.removeFromLeft (juce::jmin (r.getHeight(), r.getWidth() * 0.45f)).reduced (2.0f);
    g.setColour (col::bg.withAlpha (0.6f));
    g.fillRoundedRectangle (scope, 6.0f);
    g.setColour (col::outline.withAlpha (0.6f));
    g.drawLine (scope.getCentreX(), scope.getY() + 4, scope.getCentreX(), scope.getBottom() - 4, 1.0f);
    g.drawLine (scope.getX() + 4, scope.getCentreY(), scope.getRight() - 4, scope.getCentreY(), 1.0f);
    g.setColour (col::textDim);
    g.setFont (font (10.0f));
    g.drawText ("M", scope.withHeight (12).translated (4, 2), juce::Justification::centredTop);
    g.drawText ("L", scope.withTrimmedTop (scope.getHeight() * 0.5f - 6).withHeight (12).translated (4, 0), juce::Justification::left);
    g.drawText ("R", scope.withTrimmedTop (scope.getHeight() * 0.5f - 6).withHeight (12).translated (-4, 0), juce::Justification::right);
    float maxAbs = 0.02f;
    for (int i = 0; i < numPoints; ++i) maxAbs = juce::jmax (maxAbs, std::abs (points[(size_t) i].l), std::abs (points[(size_t) i].r));
    const float radius = scope.getWidth() * 0.45f, scale = radius / maxAbs; // auto-scaled: shape, not level
    g.setColour (tok.accent.withAlpha (0.55f));
    for (int i = 0; i < numPoints; ++i)
    {
        const auto& p = points[(size_t) i];
        const float mid = 0.5f * (p.l + p.r), side = 0.5f * (p.l - p.r);
        g.fillRect (scope.getCentreX() - side * scale, scope.getCentreY() - mid * scale, 1.5f, 1.5f);
    }
    r.removeFromLeft (10);
    // peaks on the right
    auto peaks = r.removeFromRight (34);
    for (int ch = 0; ch < 2; ++ch)
    {
        auto bar = peaks.removeFromLeft (14).withTrimmedBottom (14).reduced (2, 2);
        g.setColour (col::bg.withAlpha (0.7f));
        g.fillRoundedRectangle (bar, 3.0f);
        const float db = juce::Decibels::gainToDecibels (hold[ch], -60.0f);
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        g.setColour (db > -3.0f ? col::bad : tok.accentPartner);
        g.fillRoundedRectangle (bar.withTop (bar.getBottom() - bar.getHeight() * frac), 3.0f);
        g.setColour (col::textDim);
        g.setFont (font (10.0f));
        g.drawText (ch == 0 ? "L" : "R", juce::Rectangle<float> (bar.getX(), bar.getBottom() + 1, bar.getWidth(), 12), juce::Justification::centred);
        peaks.removeFromLeft (2);
    }
    r.removeFromRight (8);
    // correlation bar
    g.setColour (col::text);
    g.setFont (font (12.0f, true));
    g.drawText ("CORRELATION", r.removeFromTop (18), juce::Justification::left);
    auto bar = r.removeFromTop (16);
    g.setColour (col::bg.withAlpha (0.7f));
    g.fillRoundedRectangle (bar, 4.0f);
    const float cx = bar.getX() + bar.getWidth() * 0.5f;
    const float pos = bar.getX() + bar.getWidth() * (corr + 1.0f) * 0.5f;
    const auto c = silent ? col::textDim : corr < 0.0f ? col::bad : corr < 0.3f ? col::warn : col::good;
    g.setColour (c.withAlpha (0.8f));
    g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (cx, pos), bar.getY() + 3, std::abs (pos - cx) + 2.0f, bar.getHeight() - 6), 3.0f);
    g.setColour (col::textDim);
    g.drawVerticalLine ((int) cx, bar.getY(), bar.getBottom());
    g.setFont (font (10.5f));
    auto labels = r.removeFromTop (14);
    g.drawText ("-1", labels, juce::Justification::left);
    g.drawText ("0", labels, juce::Justification::centred);
    g.drawText ("+1", labels, juce::Justification::right);
    r.removeFromTop (6);
    g.setFont (font (13.0f, true));
    g.setColour (c);
    g.drawText (silent ? "--" : juce::String (corr, 2), r.removeFromTop (20), juce::Justification::left);
    g.setFont (font (11.5f));
    if (negativeFrames > 30)
    {
        g.setColour (col::warn);
        g.drawFittedText ("Out-of-phase content: the mono sum may lose level. Check with MONO (meter hint, not a guarantee).", r.toNearestInt(), juce::Justification::topLeft, 3);
    }
    else
    {
        g.setColour (col::textDim);
        g.drawFittedText (silent ? "Play some notes to see the stereo image." : "Mono-compatible range (correlation above 0).", r.toNearestInt(), juce::Justification::topLeft, 3);
    }
}

// ============================================================================ SpacePage
SpacePage::SpacePage (SonoveilAudioProcessor& processor, const ThemeTokens& tokens)
    : proc (processor), tok (tokens), presets (processor, tokens, true), stage (processor.apvts, tokens),
      global (processor.apvts, tokens, {}), bands (processor.apvts, tokens), meter (processor, tokens)
{
    startTimerHz (30); // see visibilityChanged
    presets.onStatus = [this] (const juce::String& t, bool e) { if (onStatus) onStatus (t, e); };
    addAndMakeVisible (presets);
    mono.setClickingTogglesState (true);
    mono.setTooltip ("Listen in mono (L+R). A monitoring aid only: not saved, not sent to the host as a parameter.");
    mono.onClick = [this] { proc.monitorMono.store (mono.getToggleState()); };
    addAndMakeVisible (mono);

    global.drawPanel = false;
    global.maxKnob = knobSize::S;
    global.addRow ({ { "space.width", "Width" }, { "space.depth", "Depth" }, { "space.pan", "Pan" }, { "space.elevation", "Elevation" },
                     { "space.diffusion", "Diffusion" }, { "space.size", "Size" }, { "space.motion", "Motion" }, { "space.lowMono", "Low Mono" } });
    for (int b = 0; b < 4; ++b)
    {
        const juce::String p = "space.band" + juce::String (b + 1) + ".";
        auto c = std::make_unique<ParamSection> (processor.apvts, tokens, juce::String());
        c->drawPanel = false;
        c->maxKnob = knobSize::M;
        c->addRow ({ { p + "width", "Width" }, { p + "gain", "Gain" } });
        c->addRow ({ { p + "mono", "Mono" }, { p + "solo", "Solo" } });
        addChildComponent (*c);
        bandControls[(size_t) b] = std::move (c);
    }
    bands.onSelect = [this] (int b) { selectBand (b); };
    for (auto* c : std::initializer_list<juce::Component*> { &stage, &global, &bands, &meter }) addAndMakeVisible (c);
    selectBand (0);
}

void SpacePage::selectBand (int band)
{
    bands.selected = juce::jlimit (0, 3, band);
    for (int b = 0; b < 4; ++b) bandControls[(size_t) b]->setVisible (b == bands.selected);
    repaint();
}

SpacePage::~SpacePage() { stopTimer(); }

void SpacePage::visibilityChanged()
{
    // the timer keeps running: a parent's visibility change (Simple / Advanced, the window opening)
    // does not reach this page; the work is skipped while it is not on screen (SPEC §11)
    startTimerHz (30);
}

void SpacePage::timerCallback()
{
    if (isShowing()) refreshNow();
}

void SpacePage::refreshNow()
{
    presets.refresh();
    // the selected band's title shows its frequency range: repaint it when a crossover moved
    if (const float x = value (proc.apvts, "space.xover1") + value (proc.apvts, "space.xover2") * 1.0e-3f + value (proc.apvts, "space.xover3") * 1.0e-7f;
        ! juce::exactlyEqual (x, seenCrossovers))
    {
        seenCrossovers = x;
        repaint (bandArea);
    }
    meter.tick();
    stage.tick();
    bands.tick();
    if (mono.getToggleState() != proc.monitorMono.load()) mono.setToggleState (proc.monitorMono.load(), juce::dontSendNotification);
}

void SpacePage::paint (juce::Graphics& g)
{
    paintPanel (g, stageArea, tok, "Stage");
    paintPanel (g, meterArea, tok, "Meters");
    paintPanel (g, bandArea, tok, "Bands");
    static const char* const names[] = { "Low", "Low-Mid", "High-Mid", "High" };
    const float edges[5] = { 20.0f, value (proc.apvts, "space.xover1"), value (proc.apvts, "space.xover2"), value (proc.apvts, "space.xover3"), 20000.0f };
    auto hz = [] (float f) { return f >= 1000.0f ? juce::String (f / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (f)) + " Hz"; };
    const int b = bands.selected;
    g.setColour (col::text);
    g.setFont (font (13.0f, true));
    auto title = bandControls[(size_t) b]->getBounds().withHeight (18).translated (0, -22);
    g.drawText (juce::String (names[b]) + "   " + hz (edges[b]) + " - " + hz (edges[b + 1]), title, juce::Justification::centredLeft);
}

void SpacePage::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto top = r.removeFromTop (28);
    presets.setBounds (top.removeFromLeft (300));
    top.removeFromLeft (10);
    mono.setBounds (top.removeFromLeft (70));
    r.removeFromTop (8);

    // stage + meters on top, bands below
    auto row1 = r.removeFromTop (r.getHeight() * 60 / 100);
    meterArea = row1.removeFromRight (juce::jmin (380, row1.getWidth() * 33 / 100));
    row1.removeFromRight (10);
    stageArea = row1;
    {
        auto c = panelContent (stageArea, 10, 6);
        global.setBounds (c.removeFromBottom (knobSize::S + knobSize::textH));
        c.removeFromBottom (6);
        stage.setBounds (c);
    }
    meter.setBounds (panelContent (meterArea, 10, 8));
    r.removeFromTop (8);
    bandArea = r;
    {
        auto c = panelContent (bandArea, 10, 6);
        auto side = c.removeFromRight (240);
        side.removeFromTop (24);
        for (auto& b : bandControls) b->setBounds (side);
        c.removeFromRight (12);
        bands.setBounds (c);
    }
}
} // namespace ui
