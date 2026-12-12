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
            if (! container->isDragAndDropActive()) container->startDragging (kit::modSourceDrag::description (modSourceDragPrefix, srcId (source)), this);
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
    static const char* viewNames[] = { "SOURCES", "MATRIX" };
    for (int v = 0; v < 2; ++v)
    {
        auto& b = viewButtons[(size_t) v];
        b.setButtonText (viewNames[v]);
        b.setClickingTogglesState (true);
        b.setRadioGroupId (7303);
        b.setWantsKeyboardFocus (false);
        b.onClick = [this, v] { if (viewButtons[(size_t) v].getToggleState()) showView (v); };
        addAndMakeVisible (b);
    }
    viewButtons[0].setTooltip ("The modulators: their settings and pictures, and the routes of the one being edited");
    viewButtons[1].setTooltip ("Every route of the sound in pages, with search and filters");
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
    routesOfSelected = std::make_unique<RouteTable> (proc, tok, RouteTable::Options { false, false });
    routesOfSelected->fixedSource = [this] { return selected; };
    routesOfSelected->emptyText = "This modulator moves nothing yet. Drag its card (or its chip at the top right) onto any knob, or use Add.";
    matrix = std::make_unique<RouteTable> (proc, tok, RouteTable::Options { true, true });
    for (auto* t : { routesOfSelected.get(), matrix.get() })
    {
        t->onStatus = [this] (const juce::String& text, bool e) { if (onStatus) onStatus (text, e); };
        t->onOpenSource = [this] (int s) { openSource (s); };
        addChildComponent (*t);
    }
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
    msegShapes.setTooltip ("Start this MSEG from a shape: envelopes with a sustain point (held while the key is down, then the release), "
                           "a swell, a fade or a ramp. Edit the points afterwards; Undo takes it back");
    msegShapes.setWantsKeyboardFocus (false);
    msegShapes.onClick = [this] {
        juce::PopupMenu menu;
        menu.addSectionHeader ("Envelope (sustain point: holds while the key is down)");
        menu.addItem (1, "ADSR: pad (slow attack, long release)");
        menu.addItem (2, "ADSR: pluck (fast attack, short decay)");
        menu.addItem (3, "ADSR: swell (slow rise, full sustain)");
        menu.addItem (4, "AD: one shot (no sustain)");
        menu.addSectionHeader ("Shapes");
        menu.addItem (5, "Fade out");
        menu.addItem (6, "Ramp up");
        juce::Component::SafePointer<ModPage> safe (this);
        showMenuFor (msegShapes, std::move (menu), juce::PopupMenu::Options().withTargetComponent (&msegShapes), [safe] (int r) {
            if (safe != nullptr && r > 0) safe->applyMsegTemplate (r);
        });
    };
    addChildComponent (msegShapes);
    styleLabel (error, 12.0f, col::warn);
    addAndMakeVisible (error);
    selected = -1;
    updateCounts();
    select (mod::lfo1);
    showView (viewSources);
    startTimerHz (30); // always ticking: a parent's visibility change does not reach this page; the work is skipped while hidden
}

ModPage::~ModPage() { stopTimer(); }

void ModPage::showView (int v)
{
    view = juce::jlimit (0, 1, v);
    viewButtons[(size_t) view].setToggleState (true, juce::dontSendNotification);
    const bool sources = view == viewSources;
    for (auto& b : groupButtons) b.setVisible (sources);
    for (auto* c : cards) c->setVisible (sources && groupOf (c->sourceIndex()) == group);
    if (params != nullptr) params->setVisible (sources);
    if (shape != nullptr) shape->setVisible (sources);
    const bool isMseg = selected >= mod::mseg1 && selected <= mod::mseg8;
    loopMode.setVisible (sources && isMseg);
    msegShapes.setVisible (sources && isMseg);
    routesOfSelected->setVisible (sources);
    matrix->setVisible (! sources);
    resized();
    repaint();
    (sources ? routesOfSelected : matrix)->rebuild();
}

void ModPage::showRoute (int index)
{
    showView (viewMatrix);
    matrix->highlight (index);
}

void ModPage::showDestination (const juce::String& paramId)
{
    showView (viewMatrix);
    matrix->clearFilters();
    matrix->setDestinationFilter (paramId);
}

void ModPage::showSourceInMatrix (int source)
{
    showView (viewMatrix);
    matrix->clearFilters();
    matrix->setSourceFilter (source);
}

void ModPage::openSource (int s)
{
    if (mod::isModulator (s))
    {
        showView (viewSources);
        select (s);
    }
    else if (onOpenOtherSource)
        onOpenOtherSource (s);
}

void ModPage::applyMsegTemplate (int which)
{
    if (selected < mod::mseg1 || selected > mod::mseg8) return;
    auto d = proc.getModData();
    auto& m = d.msegs[(size_t) (selected - mod::mseg1)];
    struct P { float t, v, c; };
    std::vector<P> pts;
    int sustain = -1;
    switch (which)
    {
        case 1: pts = { { 0.0f, 0.0f, 0.0f }, { 0.25f, 1.0f, 0.3f }, { 0.45f, 0.75f, -0.3f }, { 1.0f, 0.0f, -0.4f } }; sustain = 2; break;   // pad
        case 2: pts = { { 0.0f, 0.0f, 0.0f }, { 0.02f, 1.0f, 0.0f }, { 0.25f, 0.2f, -0.6f }, { 1.0f, 0.0f, -0.5f } }; sustain = 2; break;   // pluck
        case 3: pts = { { 0.0f, 0.0f, 0.0f }, { 0.55f, 1.0f, 0.5f }, { 1.0f, 0.0f, -0.3f } }; sustain = 1; break;                           // swell
        case 4: pts = { { 0.0f, 0.0f, 0.0f }, { 0.08f, 1.0f, 0.0f }, { 1.0f, 0.0f, -0.5f } }; break;                                        // one shot
        case 5: pts = { { 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, -0.3f } }; break;                                                               // fade out
        case 6: pts = { { 0.0f, 0.0f, 0.0f }, { 1.0f, 1.0f, 0.0f } }; break;                                                                // ramp up
        default: return;
    }
    m = mod::Mseg {};
    for (size_t i = 0; i < pts.size(); ++i) m.points[i] = { pts[i].t, pts[i].v, pts[i].c, false };
    m.count = (int) pts.size();
    m.sustain = sustain;
    m.loop = mod::MsegLoop::off;
    m.loopStart = m.loopEnd = 0;
    if (! mod::validate (d).empty()) return;
    proc.pushUndoPoint();
    proc.setModData (d);
    loopMode.setSelectedId (1, juce::dontSendNotification);
    if (shape != nullptr) shape->repaint();
    if (onStatus) onStatus (srcName (selected) + ": shape replaced (the MSEG's Mode decides when it restarts: Note Trigger for an envelope). Undo takes it back.", false);
}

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
    for (auto* c : cards) c->setVisible (view == viewSources && groupOf (c->sourceIndex()) == group);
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
    if (routesOfSelected != nullptr) { routesOfSelected->showPage (0); routesOfSelected->rebuild(); }
}

void ModPage::rebuildEditor()
{
    params = std::make_unique<ParamSection> (proc.apvts, tok, srcName (selected));
    params->maxKnob = knobSize::M;
    for (const auto& row : paramRows (selected)) params->addRow (row);
    const auto prefix = juce::String (mod::modulatorPrefix (selected));
    params->setControlTooltip (prefix + "scope", "Global: one value for all notes. Poly: one per note (targets: level, pan, pitch, filter, oscillator shape, FM, wavetable, noise)");
    params->setControlTooltip (prefix + "mode", "Free: runs on from the start. Note Trigger: restarts with the note. Transport: follows the song position while synced. One Shot: runs once");
    addChildComponent (*params);
    params->setVisible (view == viewSources);
    shape = std::make_unique<ShapeView> (proc, tok, selected);
    addChildComponent (*shape);
    shape->setVisible (view == viewSources);
    const bool isMseg = selected >= mod::mseg1 && selected <= mod::mseg8;
    loopMode.setVisible (isMseg && view == viewSources);
    msegShapes.setVisible (isMseg && view == viewSources);
    if (isMseg) loopMode.setSelectedId ((int) proc.getModData().msegs[(size_t) (selected - mod::mseg1)].loop + 1, juce::dontSendNotification);
    loopMode.toFront (false);
    msegShapes.toFront (false);
    resized();
}

void ModPage::refresh()
{
    const int gen = proc.presetGeneration.load(), rv = proc.routesVersion.load();
    if (gen != seenGeneration || rv != seenRoutes)
    {
        seenGeneration = gen;
        seenRoutes = rv;
        matrix->refresh();
        routesOfSelected->refresh();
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
    if (shape != nullptr && shape->isVisible()) shape->push (proc.sourceMeters[(size_t) selected].load());
    // the Loop box follows the data (the right-click menu, presets and Undo change it)
    if (selected >= mod::mseg1 && selected <= mod::mseg8 && ! loopMode.isPopupActive())
        if (const int id = (int) proc.getModData().msegs[(size_t) (selected - mod::mseg1)].loop + 1; id != loopMode.getSelectedId())
            loopMode.setSelectedId (id, juce::dontSendNotification);
}

void ModPage::paint (juce::Graphics& g)
{
    if (view == viewSources) paintPanel (g, routesArea, tok, "Routes of " + srcName (selected));
    else paintPanel (g, matrixArea, tok, "Matrix");
}

void ModPage::resized()
{
    auto r = getLocalBounds().reduced (10, 6);
    // the sub-tabs, as the LAYERS page's views
    {
        auto top = r.removeFromTop (28);
        for (auto& b : viewButtons) { b.setBounds (top.removeFromLeft (118)); top.removeFromLeft (6); }
        error.setBounds (top.reduced (8, 0));
        r.removeFromTop (8);
    }
    if (view == viewMatrix)
    {
        matrixArea = r;
        matrix->setBounds (panelContent (matrixArea, 12, 10));
        return;
    }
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

    // right: the editor (picture left, dials right) above the routes of the selected modulator
    const int rowsNeeded = 3 * (knobSize::M + knobSize::textH) + 2 * 10 + kPanelHeader + 16;
    editorArea = r.removeFromTop (juce::jlimit (rowsNeeded, 380, r.getHeight() * 54 / 100));
    r.removeFromTop (8);
    routesArea = r;
    routesOfSelected->setBounds (panelContent (routesArea, 12, 8));
    if (params != nullptr)
    {
        const int pictureW = editorArea.getWidth() * 56 / 100;
        params->reserve = juce::BorderSize<int> (0, pictureW, 0, 0);
        params->setBounds (editorArea);
        shapeArea = panelContent (editorArea, 10, 8).removeFromLeft (pictureW - 10);
        if (loopMode.isVisible())
        {
            loopMode.setBounds (editorArea.getRight() - 152, editorArea.getY() + 3, 140, 22);
            msegShapes.setBounds (loopMode.getX() - 96, editorArea.getY() + 3, 88, 22);
        }
        if (shape != nullptr) { shape->setBounds (shapeArea); shape->toFront (false); }
    }
}
} // namespace ui
