#include "UI/ModPage.h"

#include "Core/ModData.h"
#include "Core/ParameterRegistry.h"

#include <map>
#include "Core/ModRouting.h"
#include "UI/ModAssign.h"

#include <algorithm>
#include <cmath>

namespace ui
{
namespace mod = sonoveil::mod;

namespace
{
juce::String jstr (std::string_view s) { return juce::String (juce::CharPointer_UTF8 (s.data()), s.size()); }
juce::String srcName (int s) { return jstr (mod::sourceName (s)); }
juce::String srcId (int s) { return jstr (mod::sourceId (s)); }

std::vector<std::vector<ParamSection::Item>> paramRows (int s)
{
    const auto p = juce::String (mod::modulatorPrefix (s));
    auto it = [&] (const char* key, const char* caption) { return ParamSection::Item { p + key, caption }; };
    if (s >= mod::lfo1 && s <= mod::lfo8)
        return { { it ("rate", "Rate"), it ("sync", "Sync"), it ("division", "Division"), it ("shape", "Shape") },
                 { it ("phase", "Phase"), it ("offset", "Offset"), it ("smooth", "Smooth"), it ("voicePhase", "Voice Phase") },
                 { it ("scope", "Scope"), it ("mode", "Mode"), it ("delay", "Delay"), it ("fade", "Fade In") } };
    if (s >= mod::mseg1 && s <= mod::mseg8)
        return { { it ("time", "Time"), it ("sync", "Sync"), it ("division", "Length") }, { it ("scope", "Scope"), it ("mode", "Mode") } };
    if (s >= mod::random1 && s <= mod::random4)
        return { { it ("type", "Type"), it ("rate", "Rate"), it ("sync", "Sync"), it ("division", "Division") },
                 { it ("scope", "Scope"), it ("mode", "Mode"), it ("smooth", "Smooth"), it ("seed", "Seed") } };
    if (s >= mod::seq1 && s <= mod::seq4)
        return { { it ("rate", "Rate"), it ("length", "Length"), it ("glide", "Glide") }, { it ("scope", "Scope"), it ("mode", "Mode") } };
    if (s >= mod::follower1 && s <= mod::follower2)
        return { { it ("input", "Input"), it ("gain", "Sensitivity") }, { it ("attack", "Attack"), it ("release", "Release") } };
    return { { it ("op", "Operation"), it ("amount", "Amount") }, { it ("inA", "Input A"), it ("inB", "Input B") } };
}

// the kinds of modulator, one group of cards each
struct Group
{
    const char* name;
    int first, last;
};
constexpr Group groups[ModPage::numGroups] = { { "LFO", mod::lfo1, mod::lfo8 },             { "MSEG", mod::mseg1, mod::mseg8 },
                                               { "Random", mod::random1, mod::random4 },    { "Step", mod::seq1, mod::seq4 },
                                               { "Follower", mod::follower1, mod::follower2 }, { "Math", mod::math1, mod::math8 } };
int groupOf (int source)
{
    for (int g = 0; g < ModPage::numGroups; ++g)
        if (source >= groups[g].first && source <= groups[g].last) return g;
    return 0;
}

// a value trace: bipolar around the middle, unipolar from the bottom
template <size_t N>
juce::Path tracePath (const std::array<float, N>& history, int head, juce::Rectangle<float> r, bool bipolar)
{
    juce::Path p;
    for (int i = 0; i < (int) N; ++i)
    {
        const float v = history[(size_t) ((head + i) % (int) N)];
        const float x = r.getX() + r.getWidth() * (float) i / (float) (N - 1);
        const float y = bipolar ? r.getCentreY() - juce::jlimit (-1.0f, 1.0f, v) * r.getHeight() * 0.5f : r.getBottom() - juce::jlimit (0.0f, 1.0f, v) * r.getHeight();
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    return p;
}
} // namespace

// ============================================================================ ModSourceDragger
ModSourceDragger::ModSourceDragger (const ThemeTokens& tokens) : tok (tokens)
{
    for (int s = 0; s < mod::numSources; ++s) source.addItem (srcName (s), s + 1);
    source.setSelectedId (mod::lfo1 + 1, juce::dontSendNotification);
    source.setTooltip ("Modulation source to assign");
    styleLabel (label, 12.0f);
    label.setText ("Modulate:", juce::dontSendNotification);
    addAndMakeVisible (label);
    addAndMakeVisible (source);
    setTooltip ("Drag the handle onto a knob to modulate it with the chosen source (25 %; edit it in MODULATION > Matrix).");
}

void ModSourceDragger::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromLeft (76));
    source.setBounds (r.removeFromLeft (170).reduced (0, 2));
    r.removeFromLeft (6);
    handle = r.removeFromLeft (r.getHeight() * 2).reduced (0, 2);
}

void ModSourceDragger::paint (juce::Graphics& g)
{
    g.setColour (tok.accent.withAlpha (0.25f));
    g.fillRoundedRectangle (handle.toFloat(), 4.0f);
    g.setColour (tok.accent);
    g.drawRoundedRectangle (handle.toFloat().reduced (0.5f), 4.0f, 1.0f);
    const auto c = handle.getCentre().toFloat();
    for (int i = -1; i <= 1; ++i)
        for (int j = -1; j <= 1; j += 2) g.fillEllipse (c.x + (float) j * 4.0f - 1.5f, c.y + (float) i * 4.0f - 1.5f, 3.0f, 3.0f);
}

void ModSourceDragger::mouseDrag (const juce::MouseEvent& e)
{
    if (! handle.contains (e.getMouseDownPosition())) return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
        if (! container->isDragAndDropActive())
            container->startDragging (juce::String (modSourceDragPrefix) + srcId (source.getSelectedId() - 1), this);
}

// ============================================================================ ShapeView
// LFO: one cycle of the shape. MSEG: point editor. Step: bar editor. Others: scope of the live value.
class ModPage::ShapeView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    ShapeView (SonoveilAudioProcessor& p, const ThemeTokens& t, int s) : proc (p), tok (t), source (s)
    {
        if (isMseg()) setTooltip ("Drag a point to move it. Double-click: add / remove a point. Right-click a point: step, sustain, loop start / end. "
                                  "Alt-drag between two points: curve.");
        else if (isSeq()) setTooltip ("Drag to draw step values (Alt-click: 0). Right-click a step: length 1-4 and glide.");
        else if (isLfo()) setTooltip ("One cycle of the LFO (above) and its live output (below). Drag sideways: phase; up / down: offset.");
        else setTooltip ("The live output of this modulator.");
    }
    bool isMseg() const { return source >= mod::mseg1 && source <= mod::mseg8; }
    bool isSeq() const { return source >= mod::seq1 && source <= mod::seq4; }
    bool isLfo() const { return source >= mod::lfo1 && source <= mod::lfo8; }

    void push (float v)
    {
        history[(size_t) head] = v;
        head = (head + 1) % (int) history.size();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        const auto r = area();
        g.setColour (col::bg);
        g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.0f);
        g.setColour (col::outline);
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.0f, 1.0f);
        if (isLfo())
        {
            // the shape above, what really comes out below (rate, delay, fade in, smoothing)
            auto top = r, strip = top.removeFromBottom (juce::jmax (36.0f, r.getHeight() * 0.3f));
            top.removeFromBottom (10.0f);
            g.drawHorizontalLine ((int) top.getCentreY(), top.getX(), top.getRight());
            paintLfo (g, top);
            g.setColour (col::outline.withAlpha (0.6f));
            g.drawHorizontalLine ((int) strip.getY() - 5, r.getX(), r.getRight());
            g.drawHorizontalLine ((int) strip.getCentreY(), strip.getX(), strip.getRight());
            g.setColour (tok.accentPartner);
            g.strokePath (tracePath (history, head, strip.withTrimmedLeft (64.0f), true), juce::PathStrokeType (1.6f));
            caption (g, top, "one cycle", juce::Justification::topLeft);
            caption (g, strip.withTrimmedTop (strip.getHeight() * 0.5f - 15.0f), "output", juce::Justification::topLeft);
            caption (g, strip.withTrimmedTop (strip.getHeight() * 0.5f + 1.0f), juce::String (live(), 2), juce::Justification::topLeft);
            return;
        }
        g.drawHorizontalLine ((int) r.getCentreY(), r.getX(), r.getRight());
        if (isMseg()) paintMseg (g, r);
        else if (isSeq()) paintSeq (g, r);
        else paintScope (g, r);
    }

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (isLfo())
        {
            // drag the curve: sideways = phase, up / down = offset (relative, one gesture)
            lfoParams[0] = proc.apvts.getParameter (juce::String (mod::modulatorPrefix (source)) + "phase");
            lfoParams[1] = proc.apvts.getParameter (juce::String (mod::modulatorPrefix (source)) + "offset");
            for (int k = 0; k < 2; ++k)
                if (lfoParams[k] != nullptr) { lfoStart[k] = lfoParams[k]->convertFrom0to1 (lfoParams[k]->getValue()); lfoParams[k]->beginChangeGesture(); }
            return;
        }
        if (! isMseg() && ! isSeq()) return;
        // one undo step per edit: not for the right-click menu (it records its own when an item is
        // chosen) nor for the second click of a double-click (msegDoubleClick records it)
        if (! e.mods.isPopupMenu() && e.getNumberOfClicks() < 2) proc.pushUndoPoint();
        data = proc.getModData();
        if (isMseg()) msegDown (e);
        else seqEdit (e, true);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (isLfo())
        {
            const auto r = area();
            // the curve follows the pointer: dragging right moves it right (an earlier phase)
            const float d[2] = { -(float) e.getDistanceFromDragStartX() / juce::jmax (1.0f, r.getWidth()) * 100.0f,
                                 -(float) e.getDistanceFromDragStartY() / juce::jmax (1.0f, r.getHeight() * 0.35f) * 100.0f };
            for (int k = 0; k < 2; ++k)
                if (lfoParams[k] != nullptr)
                {
                    const auto& range = lfoParams[k]->getNormalisableRange();
                    float v = lfoStart[k] + d[k];
                    if (k == 0) { const float span = range.end - range.start; v = range.start + std::fmod (std::fmod (v - range.start, span) + span, span); } // phase wraps
                    lfoParams[k]->setValueNotifyingHost (lfoParams[k]->convertTo0to1 (juce::jlimit (range.start, range.end, v)));
                }
            repaint();
            return;
        }
        if (isMseg()) msegDrag (e);
        else if (isSeq()) seqEdit (e, false);
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        for (auto*& lp : lfoParams)
            if (lp != nullptr) { lp->endChangeGesture(); lp = nullptr; }
        dragPoint = dragCurve = -1;
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override { if (isMseg()) msegDoubleClick (e); }

private:
    juce::Rectangle<float> area() const { return getLocalBounds().toFloat().reduced (12.0f, 10.0f); }
    void caption (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& text, juce::Justification j) const
    {
        g.setColour (col::textDim);
        g.setFont (font (11.0f));
        g.drawText (text, r.withHeight (14.0f), j);
    }
    float value (const char* key) const
    {
        auto* v = proc.apvts.getRawParameterValue (juce::String (mod::modulatorPrefix (source)) + key);
        return v != nullptr ? v->load() : 0.0f;
    }
    float live() const { return proc.sourceMeters[(size_t) source].load(); }
    void commit() { proc.setModData (data); repaint(); }

    // ---- LFO
    void paintLfo (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const int shapeIndex = (int) value ("shape");
        const float phase = value ("phase") * 0.01f, offset = value ("offset") * 0.01f;
        juce::Path p;
        for (int i = 0; i <= 200; ++i)
        {
            const double ph = std::fmod ((double) i / 200.0 + phase, 1.0);
            float v = 0.0f;
            switch (shapeIndex)
            {
                case 0: v = (float) std::sin (6.283185307179586 * ph); break;
                case 1: v = (float) (ph < 0.5 ? 4.0 * ph - 1.0 : 3.0 - 4.0 * ph); break;
                case 2: v = (float) (2.0 * ph - 1.0); break;
                case 3: v = ph < 0.5 ? 1.0f : -1.0f; break;
                default: v = (float) std::sin (37.0 * (double) (int) (ph * 8.0)); break; // S&H: an example staircase
            }
            v = juce::jlimit (-1.0f, 1.0f, v + offset);
            const float x = r.getX() + r.getWidth() * (float) i / 200.0f, y = r.getCentreY() - v * r.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (tok.accent.withAlpha (0.18f));
        g.strokePath (p, juce::PathStrokeType (7.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (tok.accent);
        g.strokePath (p, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void paintLiveLine (juce::Graphics& g, juce::Rectangle<float> r, bool bipolar)
    {
        const float v = live();
        const float y = bipolar ? r.getCentreY() - juce::jlimit (-1.0f, 1.0f, v) * r.getHeight() * 0.5f
                                : r.getBottom() - juce::jlimit (0.0f, 1.0f, v) * r.getHeight();
        g.setColour (tok.accentPartner.withAlpha (0.8f));
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        g.setFont (font (11.0f));
        g.drawText ("now " + juce::String (v, 2), r.removeFromTop (14.0f), juce::Justification::topRight);
    }

    // ---- scope (Random, Follower, Math)
    void paintScope (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const bool bip = mod::isBipolarSource (source);
        const juce::Path p = tracePath (history, head, r, bip);
        g.setColour (tok.accent);
        g.strokePath (p, juce::PathStrokeType (2.0f));
        paintLiveLine (g, r, bip);
    }

    // ---- MSEG
    const mod::Mseg& mseg() const { return proc.getModData().msegs[(size_t) (source - mod::mseg1)]; }
    juce::Point<float> toScreen (const mod::MsegPoint& p, juce::Rectangle<float> r) const
    {
        return { r.getX() + p.time * r.getWidth(), r.getBottom() - p.value * r.getHeight() };
    }
    void paintMseg (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto& m = mseg();
        if (m.loop != mod::MsegLoop::off)
        {
            const float x0 = r.getX() + m.points[(size_t) m.loopStart].time * r.getWidth(), x1 = r.getX() + m.points[(size_t) m.loopEnd].time * r.getWidth();
            g.setColour (tok.accentPartner.withAlpha (0.12f));
            g.fillRect (juce::Rectangle<float> (x0, r.getY(), x1 - x0, r.getHeight()));
        }
        juce::Path p;
        for (int i = 0; i <= 300; ++i)
        {
            const double t = (double) i / 300.0;
            const float v = mod::evalMseg (m, t);
            const float x = r.getX() + (float) t * r.getWidth(), y = r.getBottom() - v * r.getHeight();
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (tok.accent);
        g.strokePath (p, juce::PathStrokeType (2.0f));
        for (int k = 0; k < m.count; ++k)
        {
            const auto c = toScreen (m.points[(size_t) k], r);
            const bool sus = k == m.sustain;
            g.setColour (sus ? tok.accentPartner : col::text);
            g.fillEllipse (c.x - 4.5f, c.y - 4.5f, 9.0f, 9.0f);
            if (m.points[(size_t) k].step) { g.setColour (col::warn); g.drawRect (c.x - 6.0f, c.y - 6.0f, 12.0f, 12.0f, 1.0f); }
            if (sus) { g.setFont (font (10.5f)); g.drawText ("S", juce::Rectangle<float> (c.x - 6.0f, r.getY(), 12.0f, 12.0f), juce::Justification::centred); }
        }
        paintLiveLine (g, r, false);
    }
    int pointAt (juce::Point<float> pos) const
    {
        const auto r = area();
        const auto& m = mseg();
        for (int k = 0; k < m.count; ++k)
            if (toScreen (m.points[(size_t) k], r).getDistanceFrom (pos) < 8.0f) return k;
        return -1;
    }
    void msegDown (const juce::MouseEvent& e)
    {
        dragPoint = pointAt (e.position);
        dragCurve = -1;
        auto& m = data.msegs[(size_t) (source - mod::mseg1)];
        if (e.mods.isPopupMenu() && dragPoint >= 0)
        {
            const int k = dragPoint;
            dragPoint = -1;
            juce::PopupMenu menu;
            menu.addItem (1, "Step (jump to this value)", true, m.points[(size_t) k].step);
            menu.addItem (2, "Sustain point", true, m.sustain == k);
            menu.addItem (3, "Loop start", k < m.count - 1, m.loop != mod::MsegLoop::off && m.loopStart == k);
            menu.addItem (4, "Loop end", k > 0, m.loop != mod::MsegLoop::off && m.loopEnd == k);
            menu.addItem (5, "Straighten the segment");
            juce::Component::SafePointer<ShapeView> safe (this);
            showMenuFor (*this, std::move (menu), juce::PopupMenu::Options(), [safe, k] (int r) {
                if (safe == nullptr || r == 0) return;
                auto d = safe->proc.getModData();
                auto& mm = d.msegs[(size_t) (safe->source - mod::mseg1)];
                if (r == 1) mm.points[(size_t) k].step = ! mm.points[(size_t) k].step;
                if (r == 2) mm.sustain = mm.sustain == k ? -1 : k;
                if (r == 3) { mm.loopStart = k; if (mm.loopEnd <= k) mm.loopEnd = mm.count - 1; if (mm.loop == mod::MsegLoop::off) mm.loop = mod::MsegLoop::loop; }
                if (r == 4) { mm.loopEnd = k; if (mm.loopStart >= k) mm.loopStart = 0; if (mm.loop == mod::MsegLoop::off) mm.loop = mod::MsegLoop::loop; }
                if (r == 5) mm.points[(size_t) k].curve = 0.0f;
                if (mod::validate (d).empty()) { safe->proc.pushUndoPoint(); safe->data = d; safe->commit(); }
            });
            return;
        }
        if (dragPoint < 0 && e.mods.isAltDown())
        {
            // curve of the segment under the pointer
            const auto r = area();
            const float t = (e.position.x - r.getX()) / r.getWidth();
            for (int k = 1; k < m.count; ++k)
                if (t <= m.points[(size_t) k].time) { dragCurve = k; break; }
            curveStart = dragCurve >= 0 ? m.points[(size_t) dragCurve].curve : 0.0f;
        }
    }
    void msegDrag (const juce::MouseEvent& e)
    {
        auto& m = data.msegs[(size_t) (source - mod::mseg1)];
        const auto r = area();
        if (dragCurve >= 0)
        {
            m.points[(size_t) dragCurve].curve = juce::jlimit (-1.0f, 1.0f, curveStart + (float) e.getDistanceFromDragStartY() / 120.0f);
            commit();
            return;
        }
        if (dragPoint < 0) return;
        auto& p = m.points[(size_t) dragPoint];
        const float lo = dragPoint == 0 ? 0.0f : m.points[(size_t) dragPoint - 1].time;
        const float hi = dragPoint == m.count - 1 ? 1.0f : m.points[(size_t) dragPoint + 1].time;
        if (dragPoint > 0 && dragPoint < m.count - 1) p.time = juce::jlimit (lo, hi, (e.position.x - r.getX()) / r.getWidth());
        p.value = juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight());
        commit();
    }
    void msegDoubleClick (const juce::MouseEvent& e)
    {
        proc.pushUndoPoint();
        data = proc.getModData();
        auto& m = data.msegs[(size_t) (source - mod::mseg1)];
        const int k = pointAt (e.position);
        dragPoint = dragCurve = -1; // the second click's mouseDown grabbed point k: a move before the release must not drag its neighbour
        if (k > 0 && k < m.count - 1)
        {
            for (int i = k; i < m.count - 1; ++i) m.points[(size_t) i] = m.points[(size_t) i + 1];
            --m.count;
            auto fix = [&] (int& idx) { if (idx > k) --idx; else if (idx == k) idx = -1; };
            fix (m.sustain);
            fix (m.loopStart);
            fix (m.loopEnd);
            if (m.loopStart < 0 || m.loopEnd < 0 || m.loopStart >= m.loopEnd) { m.loop = mod::MsegLoop::off; m.loopStart = 0; m.loopEnd = 0; }
        }
        else if (k < 0 && m.count < mod::maxMsegPoints)
        {
            const auto r = area();
            const float t = juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX()) / r.getWidth());
            int at = 1;
            while (at < m.count && m.points[(size_t) at].time < t) ++at;
            for (int i = m.count; i > at; --i) m.points[(size_t) i] = m.points[(size_t) i - 1];
            m.points[(size_t) at] = { t, juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight()), 0.0f, false };
            ++m.count;
            if (m.sustain >= at) ++m.sustain;
            if (m.loop != mod::MsegLoop::off) { if (m.loopStart >= at) ++m.loopStart; if (m.loopEnd >= at) ++m.loopEnd; }
        }
        if (mod::validate (data).empty()) commit();
    }

    // ---- Step sequencer
    int seqLength() const { return juce::jlimit (1, mod::maxSeqSteps, (int) value ("length")); }
    void paintSeq (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto& s = proc.getModData().seqs[(size_t) (source - mod::seq1)];
        const int n = seqLength();
        const float w = r.getWidth() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const auto& st = s.steps[(size_t) i];
            const float x = r.getX() + w * (float) i;
            const float y = r.getCentreY() - st.value * r.getHeight() * 0.5f;
            g.setColour (tok.accent.withAlpha (0.75f));
            g.fillRect (juce::Rectangle<float> (x + 1.0f, juce::jmin (y, r.getCentreY()), w - 2.0f, std::abs (y - r.getCentreY()) + 1.0f));
            if (st.length > 1 || st.glide)
            {
                g.setColour (col::textDim);
                g.setFont (font (9.5f));
                g.drawText ((st.length > 1 ? "x" + juce::String (st.length) : juce::String()) + (st.glide ? "~" : ""),
                            juce::Rectangle<float> (x, r.getBottom() - 12.0f, w, 12.0f), juce::Justification::centred);
            }
        }
        paintLiveLine (g, r, true);
    }
    void seqEdit (const juce::MouseEvent& e, bool down)
    {
        const auto r = area();
        const int n = seqLength();
        const int i = juce::jlimit (0, n - 1, (int) ((e.position.x - r.getX()) / (r.getWidth() / (float) n)));
        auto& st = data.seqs[(size_t) (source - mod::seq1)].steps[(size_t) i];
        if (down && e.mods.isPopupMenu())
        {
            juce::PopupMenu menu;
            for (int len = 1; len <= 4; ++len) menu.addItem (len, "Length " + juce::String (len), true, st.length == len);
            menu.addSeparator();
            menu.addItem (10, "Glide into this step", true, st.glide);
            juce::Component::SafePointer<ShapeView> safe (this);
            showMenuFor (*this, std::move (menu), juce::PopupMenu::Options(), [safe, i] (int res) {
                if (safe == nullptr || res == 0) return;
                auto d = safe->proc.getModData();
                auto& s2 = d.seqs[(size_t) (safe->source - mod::seq1)].steps[(size_t) i];
                if (res <= 4) s2.length = res; else s2.glide = ! s2.glide;
                safe->data = d;
                safe->commit();
            });
            return;
        }
        st.value = e.mods.isAltDown() ? 0.0f : juce::jlimit (-1.0f, 1.0f, (r.getCentreY() - e.position.y) / (r.getHeight() * 0.5f));
        commit();
    }

    SonoveilAudioProcessor& proc;
    const ThemeTokens& tok;
    int source;
    mod::ModData data;
    int dragPoint = -1, dragCurve = -1;
    float curveStart = 0.0f;
    std::array<float, 240> history {};
    int head = 0;
    juce::RangedAudioParameter* lfoParams[2] {}; // phase, offset while the LFO curve is dragged
    float lfoStart[2] {};
};

// ============================================================================ Matrix
namespace
{
// the columns of a matrix row (shared by the rows and the caption line above them)
struct MatrixColumns
{
    juce::Rectangle<int> on, source, dest, amount, polarity, curve, smooth, dup, del;
};
MatrixColumns matrixColumns (juce::Rectangle<int> row)
{
    MatrixColumns c;
    auto r = row.reduced (6, 4);
    c.on = r.removeFromLeft (44);
    c.del = r.removeFromRight (28);
    r.removeFromRight (2);
    c.dup = r.removeFromRight (28);
    r.removeFromRight (8);
    const bool narrow = row.getWidth() < 760; // the minimum window: the fixed columns give way to the amount slider
    c.smooth = r.removeFromRight (narrow ? 96 : 124);
    r.removeFromRight (6);
    c.curve = r.removeFromRight (narrow ? 76 : 84);
    r.removeFromRight (6);
    c.polarity = r.removeFromRight (narrow ? 46 : 56);
    r.removeFromRight (6);
    const int w = r.getWidth();
    c.source = r.removeFromLeft (w * (narrow ? 19 : 22) / 100);
    c.dest = r.removeFromLeft (w * (narrow ? 33 : 36) / 100);
    c.amount = r;
    return c;
}
} // namespace

class ModPage::Matrix final : public juce::Component, public juce::SettableTooltipClient, private juce::ListBoxModel
{
public:
    static constexpr int rowHeight = 36, captionHeight = 18;
    Matrix (SonoveilAudioProcessor& p, ModPage& o) : proc (p), owner (o)
    {
        list.setRowHeight (rowHeight);
        list.setColour (juce::ListBox::backgroundColourId, col::bg);
        list.setColour (juce::ListBox::outlineColourId, col::outline);
        list.setOutlineThickness (1);
        addAndMakeVisible (list);
        search.setTextToShowWhenEmpty ("Search source / destination", col::textDim);
        search.onTextChange = [this] { rebuild(); };
        addAndMakeVisible (search);
        setTooltip ("Click the heading Source, Destination or Amount to sort the routes by it; click it again for the order they were added in.");
        onlySelected.setButtonText ("Selected only");
        onlySelected.setTooltip ("Show only the routes of the modulator being edited above");
        onlySelected.onClick = [this] { rebuild(); };
        addAndMakeVisible (onlySelected);
        add.onClick = [this] { addRoute(); };
        add.setTooltip ("Add a route: choose the source, then the destination");
        addAndMakeVisible (add);
        styleLabel (count, 12.0f);
        addAndMakeVisible (count);
        rebuild();
    }

    bool showsSelectedOnly() const { return onlySelected.getToggleState(); }

    void rebuild()
    {
        const auto& routes = proc.getModRoutes();
        visible.clear();
        const auto q = search.getText().trim();
        const auto selectedId = std::string (mod::sourceId (owner.selectedSource()));
        for (int i = 0; i < (int) routes.size(); ++i)
        {
            const auto& r = routes[(size_t) i];
            if (onlySelected.getToggleState() && r.source != selectedId && r.via != selectedId) continue;
            const int s = mod::sourceFromId (r.source);
            const auto text = (s >= 0 ? srcName (s) : juce::String (r.source)) + " " + destinationName (r.destination) + " " + juce::String (r.destination);
            if (q.isEmpty() || text.containsIgnoreCase (q)) visible.push_back (i);
        }
        const int mode = sortMode;
        auto key = [&] (int i) -> juce::String {
            const auto& r = routes[(size_t) i];
            if (mode == 2) { const int s = mod::sourceFromId (r.source); return s >= 0 ? juce::String (s).paddedLeft ('0', 3) : juce::String ("999"); }
            if (mode == 3) return destinationName (r.destination);
            return {};
        };
        if (mode == 2 || mode == 3) std::stable_sort (visible.begin(), visible.end(), [&] (int a, int b) { return key (a) < key (b); });
        if (mode == 4) std::stable_sort (visible.begin(), visible.end(), [&] (int a, int b) { return std::abs (routes[(size_t) a].amount) > std::abs (routes[(size_t) b].amount); });
        count.setText ((visible.size() != routes.size() ? juce::String ((int) visible.size()) + " of " : juce::String()) + juce::String ((int) routes.size()) + " routes",
                       juce::dontSendNotification);
        list.updateContent();
        list.repaint();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        // column captions, aligned with the rows
        const auto c = matrixColumns (juce::Rectangle<int> (list.getX(), captionY, list.getVisibleRowWidth(), rowHeight));
        g.setColour (col::textDim);
        g.setFont (font (11.0f));
        auto text = [&] (const char* t, juce::Rectangle<int> r, juce::Justification j = juce::Justification::centredLeft) {
            g.drawText (t, r.withY (captionY).withHeight (captionHeight), j);
        };
        // the sortable headings look like buttons: a small arrow, brighter when active or under the pointer
        auto heading = [&] (const char* t, juce::Rectangle<int> r, int mode) {
            const bool active = sortMode == mode, hot = hoverHeading == mode;
            g.setColour (active ? owner.tok.accent : (hot ? col::text : col::textDim));
            g.setFont (font (11.0f, active));
            g.drawText (juce::String (t) + juce::String::fromUTF8 (active ? "  \xe2\x96\xbc" : "  \xe2\x96\xbd"), r.withY (captionY).withHeight (captionHeight), juce::Justification::centredLeft);
            g.setColour (col::textDim);
            g.setFont (font (11.0f));
        };
        text ("On", c.on);
        heading ("Source", c.source, 2);
        heading ("Destination", c.dest, 3);
        heading ("Amount", c.amount, 4);
        text ("Polarity", c.polarity);
        text ("Curve", c.curve);
        text ("Smoothing", c.smooth);
        if (visible.empty())
        {
            g.setFont (font (13.0f));
            g.drawText (proc.getModRoutes().empty() ? "No routes yet. Drag a modulator card onto any knob, or use Add."
                                                    : (onlySelected.getToggleState() ? "This modulator has no routes yet. Drag its card onto any knob, or use Add." : "No route matches the search."),
                        list.getBounds().reduced (12), juce::Justification::centred);
        }
    }

    void resized() override
    {
        auto r = getLocalBounds();
        auto top = r.removeFromTop (28);
        add.setBounds (top.removeFromRight (84).reduced (0, 1));
        top.removeFromRight (8);
        onlySelected.setBounds (top.removeFromRight (124));
        top.removeFromRight (8);
        count.setBounds (top.removeFromRight (110));
        search.setBounds (top.reduced (0, 1));
        r.removeFromTop (4);
        captionY = r.getY();
        r.removeFromTop (captionHeight);
        list.setBounds (r);
    }

    // the headings Source / Destination / Amount sort; the active one again = the order added
    int headingAt (juce::Point<int> p) const
    {
        if (p.y < captionY || p.y >= captionY + captionHeight) return 0;
        const auto c = matrixColumns (juce::Rectangle<int> (list.getX(), captionY, list.getVisibleRowWidth(), rowHeight));
        if (p.x >= c.source.getX() && p.x < c.source.getRight()) return 2;
        if (p.x >= c.dest.getX() && p.x < c.dest.getRight()) return 3;
        if (p.x >= c.amount.getX() && p.x < c.amount.getRight()) return 4;
        return 0;
    }
    void mouseMove (const juce::MouseEvent& e) override
    {
        const int h = headingAt (e.getPosition());
        if (h != hoverHeading)
        {
            hoverHeading = h;
            setMouseCursor (h > 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }
    }
    void mouseExit (const juce::MouseEvent&) override { if (hoverHeading != 0) { hoverHeading = 0; repaint(); } }
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (const int h = headingAt (e.getPosition()); h > 0) sortBy (sortMode == h ? 1 : h);
    }
    void sortBy (int mode) { sortMode = juce::jlimit (1, 4, mode); rebuild(); }
    int sortedBy() const { return sortMode; }

    void apply (std::vector<mod::Route> routes)
    {
        proc.pushUndoPoint();
        const auto problem = proc.setModRoutes (std::move (routes));
        if (problem.isNotEmpty() && owner.onStatus) owner.onStatus ("Route not applied: " + problem, true);
        juce::Component::SafePointer<Matrix> safe (this);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->rebuild(); });
    }

private:
    class Row;
    int getNumRows() override { return (int) visible.size(); }
    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool) override
    {
        if (row % 2 == 1) { g.setColour (col::panel.withAlpha (0.55f)); g.fillRect (0, 0, w, h); }
    }
    juce::Component* refreshComponentForRow (int row, bool, juce::Component* existing) override;

    void addRoute()
    {
        juce::PopupMenu menu;
        juce::PopupMenu sub[6];
        const char* names[] = { "LFO", "MSEG", "Random", "Step Seq", "Follower / Math", "Controllers / Note" };
        for (int s = 0; s < mod::numSources; ++s)
        {
            const int gi = s <= mod::lfo8 ? 0 : s <= mod::mseg8 ? 1 : s <= mod::random4 ? 2 : s <= mod::seq4 ? 3 : s <= mod::math8 ? 4 : 5;
            sub[gi].addItem (s + 1, srcName (s), true, s == owner.selectedSource());
        }
        for (int i = 0; i < 6; ++i) menu.addSubMenu (names[i], sub[i]);
        menu.addSeparator();
        menu.addItem (1000, srcName (owner.selectedSource()) + " (the one being edited)");
        juce::Component::SafePointer<Matrix> safe (this);
        showMenuFor (*this, std::move (menu), juce::PopupMenu::Options().withTargetComponent (&add), [safe] (int picked) {
            if (safe == nullptr || picked <= 0) return;
            const int s = picked == 1000 ? safe->owner.selectedSource() + 1 : picked;
            juce::PopupMenu dests;
            auto ids = std::make_shared<std::vector<std::string>>();
            addDestinations (dests, *ids);
            showMenuFor (*safe, std::move (dests), juce::PopupMenu::Options().withTargetComponent (&safe->add), [safe, ids, s] (int d) {
                if (safe == nullptr || d <= 0 || d > (int) ids->size()) return;
                const auto problem = safe->proc.addModRoute (srcId (s - 1), juce::String ((*ids)[(size_t) d - 1]));
                if (problem.isNotEmpty() && safe->owner.onStatus) safe->owner.onStatus ("Route not added: " + problem, true);
                safe->rebuild();
            });
        });
    }

    SonoveilAudioProcessor& proc;
    ModPage& owner;
    juce::ListBox list { "routes", this };
    juce::TextEditor search;
    int sortMode = 1, hoverHeading = 0; // 1 order added, 2 source, 3 destination, 4 amount
    juce::ToggleButton onlySelected;
    juce::TextButton add { "Add..." };
    juce::Label count;
    int captionY = 0;
    std::vector<int> visible; // indices into the processor's routes
};

class ModPage::Matrix::Row final : public juce::Component
{
public:
    explicit Row (Matrix& m) : owner (m)
    {
        styleLabel (src, 13.5f, col::text);
        src.setFont (font (13.5f, true));
        styleLabel (dest, 13.5f, col::text);
        amount.setSliderStyle (juce::Slider::LinearHorizontal);
        amount.setRange (-100.0, 100.0, 0.1);
        amount.getProperties().set ("bipolar", true);
        amount.setTextBoxStyle (juce::Slider::TextBoxRight, false, 60, 22);
        amount.textFromValueFunction = [] (double v) { return juce::String (v, 1) + " %"; };
        amount.valueFromTextFunction = [this] (const juce::String& t) { return valueFromPlainText (t, "%", amount.getValue()); };
        amount.onDragEnd = [this] { commit(); };
        amount.onValueChange = [this] { if (! amount.isMouseButtonDown()) commit(); };
        amount.setTooltip ("How far this route moves the destination (of its whole range). Negative: the other way");
        smooth.setSliderStyle (juce::Slider::LinearHorizontal);
        smooth.setRange (0.0, 100.0, 1.0);
        smooth.setTextBoxStyle (juce::Slider::TextBoxRight, false, 44, 22);
        smooth.textFromValueFunction = [] (double v) { return juce::String ((int) v) + " %"; };
        smooth.valueFromTextFunction = [this] (const juce::String& t) { return valueFromPlainText (t, "%", smooth.getValue()); };
        smooth.onDragEnd = [this] { commit(); };
        smooth.onValueChange = [this] { if (! smooth.isMouseButtonDown()) commit(); };
        smooth.setTooltip ("Smoothing of this route (100 % = 0.5 s)");
        curve.addItemList ({ "Linear", "Exp", "Log", "S" }, 1);
        curve.onChange = [this] { commit(); };
        curve.setTooltip ("Response curve of this route");
        polarity.setClickingTogglesState (true);
        polarity.setTooltip ("Bi: the source swings both ways around the knob. Uni: it pushes one way from the knob");
        polarity.onClick = [this] { commit(); };
        on.setButtonText ("");
        on.setTooltip ("Enable / disable this route");
        on.onClick = [this] { commit(); };
        dup.setButtonText ("+");
        dup.setTooltip ("Duplicate this route");
        dup.onClick = [this] {
            auto routes = owner.proc.getModRoutes();
            if (index < (int) routes.size()) { routes.insert (routes.begin() + index + 1, routes[(size_t) index]); owner.apply (routes); }
        };
        del.setButtonText ("x");
        del.setTooltip ("Delete this route");
        del.onClick = [this] {
            auto routes = owner.proc.getModRoutes();
            if (index < (int) routes.size()) { routes.erase (routes.begin() + index); owner.apply (routes); }
        };
        for (juce::Component* c : { (juce::Component*) &on, (juce::Component*) &src, (juce::Component*) &dest, (juce::Component*) &amount, (juce::Component*) &polarity,
                                    (juce::Component*) &curve, (juce::Component*) &smooth, (juce::Component*) &dup, (juce::Component*) &del })
        {
            c->setWantsKeyboardFocus (false);
            addAndMakeVisible (c);
        }
        setInterceptsMouseClicks (false, true);
    }
    void set (int routeIndex)
    {
        index = routeIndex;
        const auto& routes = owner.proc.getModRoutes();
        if (index >= (int) routes.size()) return;
        const auto& r = routes[(size_t) index];
        const int s = mod::sourceFromId (r.source);
        juce::String sname = s >= 0 ? srcName (s) : juce::String (r.source);
        if (! r.via.empty()) { const int v = mod::sourceFromId (r.via); sname << " x " << (v >= 0 ? srcName (v) : juce::String (r.via)); }
        src.setText (sname, juce::dontSendNotification);
        dest.setText (destinationName (r.destination), juce::dontSendNotification);
        dest.setTooltip (juce::String (r.destination));
        amount.setValue (r.amount * 100.0, juce::dontSendNotification);
        smooth.setValue (r.smoothing * 100.0, juce::dontSendNotification);
        curve.setSelectedId (r.curve + 1, juce::dontSendNotification);
        polarity.setToggleState (r.bipolar, juce::dontSendNotification);
        polarity.setButtonText (r.bipolar ? "Bi" : "Uni");
        on.setToggleState (r.enabled, juce::dontSendNotification);
        for (juce::Component* c : { (juce::Component*) &src, (juce::Component*) &dest, (juce::Component*) &amount, (juce::Component*) &polarity, (juce::Component*) &curve, (juce::Component*) &smooth })
            c->setAlpha (r.enabled ? 1.0f : 0.45f);
    }
    void resized() override
    {
        const auto c = matrixColumns (getLocalBounds());
        on.setBounds (c.on);
        src.setBounds (c.source);
        dest.setBounds (c.dest);
        amount.setBounds (c.amount);
        polarity.setBounds (c.polarity.reduced (0, 2));
        curve.setBounds (c.curve.reduced (0, 2));
        smooth.setBounds (c.smooth);
        dup.setBounds (c.dup.reduced (0, 2));
        del.setBounds (c.del.reduced (0, 2));
    }

private:
    void commit()
    {
        auto routes = owner.proc.getModRoutes();
        if (index >= (int) routes.size()) return;
        auto& r = routes[(size_t) index];
        r.amount = (float) amount.getValue() / 100.0f;
        r.smoothing = (float) smooth.getValue() / 100.0f;
        r.curve = curve.getSelectedId() - 1;
        r.bipolar = polarity.getToggleState();
        r.enabled = on.getToggleState();
        owner.apply (routes);
    }
    Matrix& owner;
    int index = 0;
    juce::ToggleButton on;
    juce::TextButton polarity;
    juce::Label src, dest;
    SeriesSlider amount, smooth;
    juce::ComboBox curve;
    juce::TextButton dup, del;
};

juce::Component* ModPage::Matrix::refreshComponentForRow (int row, bool, juce::Component* existing)
{
    auto* r = dynamic_cast<Row*> (existing);
    if (row < 0 || row >= (int) visible.size()) { delete existing; return nullptr; }
    if (r == nullptr) { delete existing; r = new Row (*this); }
    r->set (visible[(size_t) row]);
    return r;
}

// ============================================================================ MotionPage
// One lane per modulator that moves something now: its name, its targets and its live trace.
class MotionPage::Lanes final : public juce::Component, public juce::SettableTooltipClient
{
public:
    Lanes (SonoveilAudioProcessor& p, const ThemeTokens& t) : proc (p), tok (t)
    {
        setTooltip ("What moves the sound now. Each lane is a modulator with its live output and the knobs it moves. Click a lane to edit that modulator.");
    }
    std::function<void (int)> onOpen;

    void rebuild()
    {
        std::vector<Lane> next;
        others.clear();
        std::map<int, juce::StringArray> targets;
        std::map<int, int> otherCount;
        for (const auto& r : proc.getModRoutes())
        {
            const int s = mod::sourceFromId (r.source);
            if (s < 0 || ! r.enabled) continue;
            if (mod::isModulator (s)) targets[s].addIfNotAlreadyThere (destinationName (r.destination));
            else if (! (s >= mod::macroSound1 && s <= mod::xy2y)) ++otherCount[s]; // wheel, aftertouch, velocity, key, envelopes
        }
        for (const auto& [s, names] : targets)
        {
            Lane lane;
            lane.source = s;
            juce::StringArray shown;
            for (int i = 0; i < names.size() && i < 4; ++i) shown.add (names[i]);
            lane.targets = shown.joinIntoString (",  ") + (names.size() > 4 ? "  + " + juce::String (names.size() - 4) + " more" : juce::String());
            lane.count = names.size();
            for (const auto& old : lanes)
                if (old.source == s) { lane.history = old.history; lane.head = old.head; }
            next.push_back (lane);
        }
        lanes = std::move (next);
        juce::StringArray o;
        for (const auto& [s, c] : otherCount) o.add (srcName (s) + " x" + juce::String (c));
        others = o.joinIntoString (",  ");
        // the layers' own rhythm (part of a Motion preset)
        juce::StringArray rh;
        for (char l : { 'a', 'b', 'c', 'd' })
        {
            const auto p = juce::String ("layer.") + l + ".";
            if (proc.apvts.getRawParameterValue (p + "enabled")->load() < 0.5f) continue;
            const bool arp = proc.apvts.getRawParameterValue (p + "arp.enabled")->load() >= 0.5f, gate = proc.apvts.getRawParameterValue (p + "gate.enabled")->load() >= 0.5f;
            if (arp || gate) rh.add ("Layer " + juce::String::charToString ((juce::juce_wchar) (l - 'a' + 'A')) + (arp ? " arpeggiator" : "") + (arp && gate ? " +" : "") + (gate ? " gate" : ""));
        }
        rhythm = rh.joinIntoString (",  ");
        repaint();
    }

    void tick()
    {
        for (auto& l : lanes)
        {
            l.history[(size_t) l.head] = proc.sourceMeters[(size_t) l.source].load();
            l.head = (l.head + 1) % (int) l.history.size();
        }
        if (! lanes.empty()) repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        auto foot = r.removeFromBottom (footHeight());
        if (lanes.empty())
        {
            g.setColour (col::textDim);
            g.setFont (font (15.0f));
            g.drawText ("Nothing moves by itself: this sound stands still.", r.withTrimmedBottom (r.getHeight() * 0.5f), juce::Justification::centredBottom);
            g.setFont (font (12.5f));
            g.drawText ("Choose a Motion preset above, or drag a modulator onto a knob in MODULATION. Macros and XY still work.",
                        r.withTrimmedTop (r.getHeight() * 0.5f + 6.0f), juce::Justification::centredTop);
        }
        for (int i = 0; i < (int) lanes.size(); ++i)
        {
            const auto& l = lanes[(size_t) i];
            auto row = laneBounds (i).toFloat();
            if (row.getBottom() > r.getBottom() + 1.0f) break;
            const bool hot = i == hover;
            g.setColour (hot ? col::panelHi : col::bg.withAlpha (0.6f));
            g.fillRoundedRectangle (row, 6.0f);
            g.setColour ((hot ? tok.accent : col::outline).withAlpha (hot ? 0.9f : 0.6f));
            g.drawRoundedRectangle (row.reduced (0.5f), 6.0f, 1.0f);
            auto text = row.reduced (12.0f, 4.0f);
            auto left = text.removeFromLeft (juce::jmin (300.0f, row.getWidth() * 0.36f));
            const bool poly = mod::hasScope (l.source) && proc.apvts.getRawParameterValue (juce::String (mod::modulatorPrefix (l.source)) + "scope")->load() >= 0.5f;
            g.setColour (col::text);
            g.setFont (font (15.0f, true));
            auto nameRow = left.removeFromTop (juce::jmin (22.0f, left.getHeight() * 0.5f));
            g.drawText (srcName (l.source) + (poly ? "   per note" : ""), nameRow, juce::Justification::centredLeft);
            g.setColour (col::textDim);
            g.setFont (font (12.0f));
            g.drawFittedText (juce::String::fromUTF8 ("\xe2\x86\x92  ") + l.targets, left.toNearestInt(), juce::Justification::topLeft, 2);
            // live trace
            auto scope = text.reduced (4.0f, 4.0f);
            const bool bip = mod::isBipolarSource (l.source);
            g.setColour (col::outline.withAlpha (0.5f));
            g.drawHorizontalLine ((int) (bip ? scope.getCentreY() : scope.getBottom()), scope.getX(), scope.getRight());
            const auto path = tracePath (l.history, l.head, scope, bip);
            g.setColour ((i % 2 == 0 ? tok.accent : tok.accentPartner).withAlpha (0.2f));
            g.strokePath (path, juce::PathStrokeType (6.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (i % 2 == 0 ? tok.accent : tok.accentPartner);
            g.strokePath (path, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            const float v = l.history[(size_t) ((l.head + (int) l.history.size() - 1) % (int) l.history.size())];
            const float y = bip ? scope.getCentreY() - juce::jlimit (-1.0f, 1.0f, v) * scope.getHeight() * 0.5f : scope.getBottom() - juce::jlimit (0.0f, 1.0f, v) * scope.getHeight();
            g.setColour (col::text);
            g.fillEllipse (juce::Rectangle<float> (7.0f, 7.0f).withCentre ({ scope.getRight(), y }));
        }
        const int hidden = (int) lanes.size() - visibleLanes();
        g.setColour (col::textDim);
        g.setFont (font (12.0f));
        juce::StringArray notes;
        if (hidden > 0) notes.add ("+ " + juce::String (hidden) + " more modulators (see MODULATION)");
        if (rhythm.isNotEmpty()) notes.add ("Rhythm: " + rhythm);
        if (others.isNotEmpty()) notes.add ("Played: " + others);
        g.drawFittedText (notes.joinIntoString ("        "), foot.reduced (4.0f, 0.0f).toNearestInt(), juce::Justification::centredLeft, 2);
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        int h = -1;
        for (int i = 0; i < visibleLanes(); ++i)
            if (laneBounds (i).contains (e.getPosition())) h = i;
        if (h != hover)
        {
            hover = h;
            setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
            repaint();
        }
    }
    void mouseExit (const juce::MouseEvent&) override { if (hover >= 0) { hover = -1; repaint(); } }
    void mouseUp (const juce::MouseEvent& e) override
    {
        for (int i = 0; i < visibleLanes(); ++i)
            if (laneBounds (i).contains (e.getPosition()) && onOpen) { onOpen (lanes[(size_t) i].source); return; }
    }
    int numLanes() const { return (int) lanes.size(); }

private:
    struct Lane
    {
        int source = 0, count = 0;
        juce::String targets;
        std::array<float, 200> history {};
        int head = 0;
    };
    float footHeight() const { return 34.0f; }
    int laneHeight() const
    {
        const int avail = getHeight() - (int) footHeight();
        const int n = juce::jmax (1, (int) lanes.size());
        return juce::jlimit (52, 132, (avail - (n - 1) * 8) / n);
    }
    int visibleLanes() const
    {
        const int avail = getHeight() - (int) footHeight();
        return juce::jmin ((int) lanes.size(), juce::jmax (0, (avail + 8) / (laneHeight() + 8)));
    }
    juce::Rectangle<int> laneBounds (int i) const { return { 0, i * (laneHeight() + 8), getWidth(), laneHeight() }; }

    SonoveilAudioProcessor& proc;
    const ThemeTokens& tok;
    std::vector<Lane> lanes;
    juce::String others, rhythm;
    int hover = -1;
};

MotionPage::MotionPage (SonoveilAudioProcessor& p, const ThemeTokens& tokens)
    : presets (p, tokens, false, sonoveil::presets::Kind::motion), proc (p), tok (tokens),
      speed (p.apvts, "mod.speed", "Speed"), depth (p.apvts, sonoveil::params::soundMacroId (7), "Motion")
{
    addAndMakeVisible (presets);
    addAndMakeVisible (speed);
    addAndMakeVisible (depth);
    speed.slider.setTooltip ("Motion Speed: time scale of the free-running modulators (tempo-synced ones keep the tempo)");
    depth.slider.setTooltip ("Motion macro: depth of the motion (routes use it as their Via)");
    lanes = std::make_unique<Lanes> (p, tokens);
    lanes->onOpen = [this] (int s) { if (onOpenSource) onOpenSource (s); };
    addAndMakeVisible (*lanes);
    styleLabel (title, 16.0f, col::text);
    title.setFont (font (16.0f, true));
    styleLabel (description, 12.5f, col::textDim);
    for (auto* l : { &title, &description }) addAndMakeVisible (l);
    presets.setTooltip ("Motion preset: replaces the modulators (LFO, MSEG, Random, Step, Follower, Math), their shapes, the layers' arpeggiator / gate "
                        "and the LFO / sequencer routes. The sound, its macro assignments, Space and FX stay. Save your own with Save > Motion.");
    startTimerHz (30); // always ticking: a parent's visibility change does not reach this page; the work is skipped while hidden
}

MotionPage::~MotionPage() { stopTimer(); }

void MotionPage::timerCallback()
{
    if (isShowing()) tick();
}

void MotionPage::tick()
{
    lanes->tick();
    if (++ticks % 6 != 0) return; // the rest five times a second
    presets.refresh();
    const auto name = proc.getCurrentPartName (sonoveil::presets::Kind::motion);
    const int rv = proc.routesVersion.load(), gen = proc.presetGeneration.load();
    if (ticks % 30 == 0) lanes->rebuild(); // the arpeggiator / gate switches and scopes are parameters: once a second
    if (name == shownName && rv == shownRoutes && gen == shownGeneration) return;
    shownName = name;
    shownRoutes = rv;
    shownGeneration = gen;
    lanes->rebuild();
    title.setText (name.isEmpty() ? juce::String ("The sound's own motion") : name, juce::dontSendNotification);
    juce::String desc;
    for (const auto& m : sonoveil::presets::factoryOf (sonoveil::presets::Kind::motion))
        if (m.name == name) desc = m.description;
    description.setText (desc, juce::dontSendNotification);
}

void MotionPage::paint (juce::Graphics& g)
{
    paintPanel (g, lanesPanel, tok, "What moves");
    paintPanel (g, knobPanel, tok, "Motion");
}

void MotionPage::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    auto top = r.removeFromTop (30);
    presets.setBounds (top.removeFromLeft (juce::jmin (340, top.getWidth() / 2)).reduced (0, 1));
    top.removeFromLeft (14);
    title.setBounds (top.removeFromLeft (juce::jmin (260, top.getWidth() / 2)));
    description.setBounds (top);
    r.removeFromTop (8);
    knobPanel = r.removeFromRight (170);
    r.removeFromRight (10);
    lanesPanel = r;
    lanes->setBounds (panelContent (lanesPanel, 12, 10));
    auto k = panelContent (knobPanel, 8, 10);
    const int cell = knobSize::L + knobSize::textH;
    const int gap = juce::jlimit (8, 40, (k.getHeight() - 2 * cell) / 3);
    k.removeFromTop (gap);
    speed.setBounds (k.removeFromTop (cell).withSizeKeepingCentre (juce::jmin (k.getWidth(), 110), cell));
    k.removeFromTop (gap);
    depth.setBounds (k.removeFromTop (cell).withSizeKeepingCentre (juce::jmin (k.getWidth(), 110), cell));
}

// ============================================================================ ModPage
// A modulator as a card: name, live trace, routes. Click = edit; drag onto a knob = assign.
class ModPage::SourceCard final : public juce::Component, public juce::SettableTooltipClient
{
public:
    SourceCard (ModPage& o, int s) : owner (o), source (s)
    {
        setTooltip (srcName (s) + ": click to edit it, drag it onto any knob to modulate that knob.");
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    void push (float v)
    {
        history[(size_t) head] = v;
        head = (head + 1) % (int) history.size();
        repaint();
    }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (1.0f);
        const bool sel = owner.selected == source;
        g.setColour (sel ? col::panelHi : col::panel);
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (sel ? owner.tok.accent : col::outline.withAlpha (0.7f));
        g.drawRoundedRectangle (b, 8.0f, sel ? 2.0f : 1.0f);
        if (sel)
        {
            g.setColour (owner.tok.accent);
            g.fillRoundedRectangle (b.withWidth (4.0f).reduced (0.0f, 8.0f), 2.0f);
        }
        auto r = b.reduced (12.0f, 5.0f);
        const bool used = routes > 0;
        auto top = r.removeFromTop (juce::jmin (20.0f, r.getHeight() * 0.5f));
        const bool poly = mod::hasScope (source) && owner.proc.apvts.getRawParameterValue (juce::String (mod::modulatorPrefix (source)) + "scope")->load() >= 0.5f;
        g.setFont (font (11.0f));
        g.setColour (used ? owner.tok.accent : col::textDim.withAlpha (0.6f));
        g.drawText (used ? juce::String (routes) + (routes == 1 ? " route" : " routes") : juce::String ("not used"), top.removeFromRight (62.0f), juce::Justification::centredRight);
        g.setColour (used || sel ? col::text : col::textDim);
        g.setFont (font (14.0f, true));
        g.drawText (srcName (source), top.removeFromLeft (86.0f), juce::Justification::centredLeft);
        if (poly)
        {
            g.setColour (owner.tok.accentPartner);
            g.setFont (font (10.0f, true));
            g.drawText ("POLY", top, juce::Justification::centredLeft);
        }
        // live trace
        r.removeFromTop (2.0f);
        const bool bip = mod::isBipolarSource (source);
        g.setColour (col::outline.withAlpha (0.45f));
        g.drawHorizontalLine ((int) (bip ? r.getCentreY() : r.getBottom() - 1.0f), r.getX(), r.getRight());
        g.setColour ((used ? owner.tok.accent : col::textDim).withAlpha (used ? 0.95f : 0.5f));
        g.strokePath (tracePath (history, head, r.reduced (0.0f, 2.0f), bip), juce::PathStrokeType (1.5f));
    }
    void mouseDown (const juce::MouseEvent&) override { owner.select (source); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (e.getDistanceFromDragStart() < 6) return;
        if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
            if (! container->isDragAndDropActive()) container->startDragging (juce::String (modSourceDragPrefix) + srcId (source), this);
    }
    int sourceIndex() const { return source; }
    int routes = 0;

private:
    ModPage& owner;
    int source;
    std::array<float, 90> history {};
    int head = 0;
};

ModPage::ModPage (SonoveilAudioProcessor& p, const ThemeTokens& tokens) : proc (p), tok (tokens)
{
    for (int g = 0; g < numGroups; ++g)
    {
        auto& b = groupButtons[(size_t) g];
        b.setClickingTogglesState (true);
        b.setRadioGroupId (7301);
        b.setWantsKeyboardFocus (false);
        b.setTooltip (juce::String (groups[g].name) + " modulators (the number: how many of them are in use)");
        b.onClick = [this, g] { if (groupButtons[(size_t) g].getToggleState()) showGroup (g); };
        addAndMakeVisible (b);
    }
    for (int s = mod::lfo1; s <= mod::math8; ++s) addChildComponent (cards.add (new SourceCard (*this, s)));
    matrix = std::make_unique<Matrix> (proc, *this);
    addAndMakeVisible (*matrix);
    loopMode.addItemList ({ "No loop", "Loop", "Ping-pong" }, 1);
    loopMode.setTooltip ("MSEG loop between the loop start / end points while the note is held");
    loopMode.onChange = [this] {
        if (selected < mod::mseg1 || selected > mod::mseg8) return;
        proc.pushUndoPoint();
        auto d = proc.getModData();
        auto& m = d.msegs[(size_t) (selected - mod::mseg1)];
        m.loop = (mod::MsegLoop) (loopMode.getSelectedId() - 1);
        if (m.loop != mod::MsegLoop::off && (m.loopStart >= m.loopEnd || m.loopEnd >= m.count)) { m.loopStart = 0; m.loopEnd = m.count - 1; }
        if (mod::validate (d).empty()) proc.setModData (d);
        if (shape != nullptr) shape->repaint();
    };
    addChildComponent (loopMode);
    styleLabel (error, 12.0f, col::warn);
    addAndMakeVisible (error);
    selected = -1;
    updateCounts();
    select (mod::lfo1);
    startTimerHz (30); // always ticking: a parent's visibility change does not reach this page; the work is skipped while hidden
}

ModPage::~ModPage() { stopTimer(); }

void ModPage::updateCounts()
{
    std::array<int, mod::numSources> n {};
    for (const auto& r : proc.getModRoutes())
        for (const auto& id : { r.source, r.via })
            if (const int s = mod::sourceFromId (id); s >= 0) ++n[(size_t) s];
    for (auto* c : cards)
        if (c->routes != n[(size_t) c->sourceIndex()]) { c->routes = n[(size_t) c->sourceIndex()]; c->repaint(); }
    for (int g = 0; g < numGroups; ++g)
    {
        int used = 0;
        for (int s = groups[g].first; s <= groups[g].last; ++s) used += n[(size_t) s] > 0 ? 1 : 0;
        groupButtons[(size_t) g].setButtonText (juce::String (groups[g].name) + (used > 0 ? " (" + juce::String (used) + ")" : juce::String())); // "LFO (2)": two in use, not "LFO 2"
    }
}

void ModPage::showGroup (int g)
{
    group = juce::jlimit (0, numGroups - 1, g);
    groupButtons[(size_t) group].setToggleState (true, juce::dontSendNotification);
    for (auto* c : cards) c->setVisible (groupOf (c->sourceIndex()) == group);
    // the editor follows the group: its first modulator in use, else its first
    if (groupOf (selected) != group)
    {
        int pick = groups[group].first;
        for (int s = groups[group].last; s >= groups[group].first; --s)
            if (cards[s - mod::lfo1]->routes > 0) pick = s;
        select (pick);
    }
    resized();
}

void ModPage::select (int source)
{
    const int s = juce::jlimit ((int) mod::lfo1, (int) mod::math8, source);
    if (s == selected && params != nullptr) return;
    selected = s;
    if (groupOf (s) != group || ! cards[s - mod::lfo1]->isVisible()) showGroup (groupOf (s));
    for (auto* c : cards) c->repaint();
    rebuildEditor();
    if (matrix != nullptr && matrix->showsSelectedOnly()) matrix->rebuild();
}

void ModPage::rebuildEditor()
{
    params = std::make_unique<ParamSection> (proc.apvts, tok, srcName (selected));
    params->maxKnob = knobSize::M;
    for (const auto& row : paramRows (selected)) params->addRow (row);
    const auto prefix = juce::String (mod::modulatorPrefix (selected));
    params->setControlTooltip (prefix + "scope", "Global: one value for all notes. Poly: one per note (targets: level, pan, pitch, filter, oscillator shape, FM, wavetable, noise)");
    params->setControlTooltip (prefix + "mode", "Free: runs on from the start. Note Trigger: restarts with the note. Transport: follows the song position while synced. One Shot: runs once");
    addAndMakeVisible (*params);
    shape = std::make_unique<ShapeView> (proc, tok, selected);
    addAndMakeVisible (*shape);
    const bool isMseg = selected >= mod::mseg1 && selected <= mod::mseg8;
    loopMode.setVisible (isMseg);
    if (isMseg) loopMode.setSelectedId ((int) proc.getModData().msegs[(size_t) (selected - mod::mseg1)].loop + 1, juce::dontSendNotification);
    loopMode.toFront (false);
    resized();
}

void ModPage::refresh()
{
    const int gen = proc.presetGeneration.load(), rv = proc.routesVersion.load();
    if (gen != seenGeneration || rv != seenRoutes)
    {
        seenGeneration = gen;
        seenRoutes = rv;
        matrix->rebuild();
        updateCounts();
        if (shape != nullptr) shape->repaint();
    }
    error.setText (proc.getModError(), juce::dontSendNotification);
}

void ModPage::timerCallback()
{
    if (isShowing()) tick();
}

void ModPage::tick()
{
    for (auto* c : cards)
        if (c->isVisible()) c->push (proc.sourceMeters[(size_t) c->sourceIndex()].load());
    if (shape != nullptr) shape->push (proc.sourceMeters[(size_t) selected].load());
    // the Loop box follows the data (the right-click menu, presets and Undo change it)
    if (selected >= mod::mseg1 && selected <= mod::mseg8 && ! loopMode.isPopupActive())
        if (const int id = (int) proc.getModData().msegs[(size_t) (selected - mod::mseg1)].loop + 1; id != loopMode.getSelectedId())
            loopMode.setSelectedId (id, juce::dontSendNotification);
}

void ModPage::paint (juce::Graphics& g)
{
    paintPanel (g, matrixArea, tok, "Matrix");
}

void ModPage::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    // left: the kinds (two rows of three), then the cards of the chosen kind
    auto column = r.removeFromLeft (236);
    r.removeFromLeft (10);
    for (int row = 0; row < 2; ++row)
    {
        auto line = column.removeFromTop (28);
        const int w = (line.getWidth() - 8) / 3;
        for (int k = 0; k < 3; ++k)
        {
            groupButtons[(size_t) (row * 3 + k)].setBounds (line.removeFromLeft (w));
            line.removeFromLeft (4);
        }
        column.removeFromTop (4);
    }
    column.removeFromTop (4);
    const int count = groups[group].last - groups[group].first + 1;
    const int cardH = juce::jlimit (40, 76, (column.getHeight() - (count - 1) * 6) / count);
    for (auto* c : cards)
    {
        if (groupOf (c->sourceIndex()) != group) continue;
        c->setBounds (column.removeFromTop (cardH));
        column.removeFromTop (6);
    }

    // right: the editor (picture left, dials right) above the matrix
    const int rowsNeeded = 3 * (knobSize::M + knobSize::textH) + 2 * 10 + kPanelHeader + 16;
    editorArea = r.removeFromTop (juce::jlimit (rowsNeeded, 380, r.getHeight() * 54 / 100));
    r.removeFromTop (8);
    matrixArea = r;
    auto m = panelContent (matrixArea, 12, 10);
    error.setBounds (m.removeFromBottom (proc.getModError().isNotEmpty() ? 18 : 0));
    if (matrix != nullptr) matrix->setBounds (m);
    if (params != nullptr)
    {
        const int pictureW = editorArea.getWidth() * 56 / 100;
        params->reserve = juce::BorderSize<int> (0, pictureW, 0, 0);
        params->setBounds (editorArea);
        shapeArea = panelContent (editorArea, 10, 8).removeFromLeft (pictureW - 10);
        if (loopMode.isVisible()) loopMode.setBounds (editorArea.getRight() - 152, editorArea.getY() + 3, 140, 22);
        if (shape != nullptr) { shape->setBounds (shapeArea); shape->toFront (false); }
    }
}
} // namespace ui
