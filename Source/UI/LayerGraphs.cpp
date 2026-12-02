#include "UI/LayerGraphs.h"

#include "DSP/Voice/Filter.h"
#include "DSP/Voice/Wavetables.h"

#include <complex>

namespace ui
{
namespace
{
constexpr float twoPi = juce::MathConstants<float>::twoPi;

void paintPlotBackground (juce::Graphics& g, juce::Rectangle<float> bounds)
{
    g.setColour (col::bg);
    g.fillRoundedRectangle (bounds, 6.0f);
    g.setColour (col::outline.withAlpha (0.45f));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 6.0f, 1.0f);
}

void caption (juce::Graphics& g, juce::Rectangle<float> bounds, const juce::String& text)
{
    if (bounds.getHeight() < 70.0f) return; // thumbnails: no caption
    g.setColour (col::textDim);
    g.setFont (font (11.0f, true));
    g.drawText (text, bounds.reduced (8.0f, 5.0f).removeFromTop (14.0f), juce::Justification::topLeft);
}

void setParam (juce::RangedAudioParameter* p, float normalised)
{
    if (p != nullptr) p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, normalised));
}
} // namespace

// ============================================================================ ParamWatch
ParamWatch::ParamWatch (juce::Component& c, juce::AudioProcessorValueTreeState& apvts) : owner (c), state (apvts) { startTimerHz (20); }

void ParamWatch::watch (const juce::String& id)
{
    if (auto* v = state.getRawParameterValue (id))
    {
        values.push_back (v);
        last.push_back (v->load());
    }
}

float ParamWatch::get (const juce::String& id) const
{
    auto* v = state.getRawParameterValue (id);
    return v != nullptr ? v->load() : 0.0f;
}

void ParamWatch::timerCallback()
{
    bool changed = false;
    for (size_t i = 0; i < values.size(); ++i)
    {
        const float now = values[i]->load();
        if (! juce::exactlyEqual (now, last[i])) { last[i] = now; changed = true; }
    }
    if (changed) owner.repaint();
}

// ============================================================================ EnvelopeGraph
namespace
{
// Each timed stage may take up to kStage of the width (FMLUME's EnvelopeView geometry); the sustain
// hold is a fixed part. Times are placed by their normalised (skewed) parameter value.
constexpr float kStage = 0.27f, kHold = 0.17f, kMinStage = 0.04f;
float stageWidth (float norm, float w) { return (kMinStage + (1.0f - kMinStage) * norm) * w * kStage; }
float stageNorm (float width, float w) { return (width / (w * kStage) - kMinStage) / (1.0f - kMinStage); }
double attackShape (double r, double c) { return r + c * r * (1.0 - r); } // dsp::Adsr::shape
} // namespace

EnvelopeGraph::EnvelopeGraph (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, juce::String b, bool partnerColour)
    : state (apvts), tok (tokens), partner (partnerColour), watcher (*this, apvts)
{
    setBase (b);
}

void EnvelopeGraph::setBase (const juce::String& b)
{
    base = b;
    watcher.clear();
    for (const char* n : { "attack", "attackCurve", "decay", "sustain", "release" }) watcher.watch (base + n);
    setTooltip (param ("attackCurve") != nullptr
                    ? "Drag the dots: attack time, decay time (sideways) and sustain level (up / down), release time. The small diamond bends the attack curve."
                    : "Drag the dots: attack time, decay time (sideways) and sustain level (up / down), release time.");
    repaint();
}

juce::RangedAudioParameter* EnvelopeGraph::param (const char* name) const { return state.getParameter (base + name); }

juce::Rectangle<float> EnvelopeGraph::plotArea() const { return getLocalBounds().toFloat().reduced (12.0f, 10.0f).withTrimmedTop (6.0f); }

void EnvelopeGraph::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    paintPlotBackground (g, bounds);
    g.setColour (col::outline.withAlpha (0.35f));
    for (int i = 1; i < 4; ++i) g.drawHorizontalLine (juce::roundToInt (bounds.getY() + bounds.getHeight() * (float) i / 4.0f), bounds.getX() + 4.0f, bounds.getRight() - 4.0f);

    auto norm = [this] (const char* n) { auto* p = param (n); return p != nullptr ? p->getValue() : 0.0f; };
    const auto r = plotArea();
    const float w = r.getWidth(), top = r.getY(), bottom = r.getBottom(), h = r.getHeight();
    const float x0 = r.getX();
    const float x1 = x0 + stageWidth (norm ("attack"), w);
    const float x2 = x1 + stageWidth (norm ("decay"), w);
    const float x3 = x2 + w * kHold;
    const float x4 = x3 + stageWidth (norm ("release"), w);
    const float sustain = juce::jlimit (0.0f, 1.0f, watcher.get (base + "sustain") / 100.0f);
    const double curve = param ("attackCurve") != nullptr ? juce::jlimit (-1.0, 1.0, (double) watcher.get (base + "attackCurve") / 100.0) : 0.0;
    const float ys = bottom - sustain * h;

    juce::Path p;
    p.startNewSubPath (x0, bottom);
    for (int i = 1; i <= 24; ++i) // attack: the engine's quadratic curve
    {
        const double t = (double) i / 24.0;
        p.lineTo (x0 + (x1 - x0) * (float) t, bottom - (float) attackShape (t, curve) * h);
    }
    for (int i = 1; i <= 24; ++i) // decay: exponential to the sustain level (-60 dB at the end of the stage)
    {
        const float t = (float) i / 24.0f;
        const float level = sustain + (1.0f - sustain) * std::exp (-6.9f * t);
        p.lineTo (x1 + (x2 - x1) * t, bottom - level * h);
    }
    p.lineTo (x3, ys);
    for (int i = 1; i <= 24; ++i) // release: exponential to silence
    {
        const float t = (float) i / 24.0f;
        p.lineTo (x3 + (x4 - x3) * t, bottom - sustain * std::exp (-6.9f * t) * h);
    }
    const juce::Colour c = partner ? tok.accentPartner : tok.accent;
    juce::Path fill (p);
    fill.lineTo (x4, bottom);
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (c.withAlpha (0.30f), 0.0f, top, c.withAlpha (0.03f), 0.0f, bottom, false));
    g.fillPath (fill);
    g.setColour (c);
    g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // sustain hold: dashed guide
    g.setColour (c.withAlpha (0.35f));
    const float dash[] = { 3.0f, 3.0f };
    g.drawDashedLine (juce::Line<float> (x2, ys, x3, ys), dash, 2, 1.0f);

    handles = { juce::Point<float> (x1, top), juce::Point<float> (x2, ys), juce::Point<float> (x4, bottom) };
    static const char* const names[3] = { "A", "D / S", "R" };
    for (int i = 0; i < 3; ++i)
    {
        const bool hot = i == dragging || i == hover;
        const auto pt = handles[(size_t) i];
        g.setColour (col::bg);
        g.fillEllipse (juce::Rectangle<float> (11.0f, 11.0f).withCentre (pt));
        g.setColour (hot ? col::text : c);
        g.drawEllipse (juce::Rectangle<float> (hot ? 12.0f : 10.0f, hot ? 12.0f : 10.0f).withCentre (pt), 2.0f);
        g.setColour (col::textDim);
        g.setFont (font (10.0f, true));
        if (i == 0) g.drawText (names[i], juce::Rectangle<float> (pt.x + 8.0f, pt.y - 3.0f, 20.0f, 12.0f), juce::Justification::centredLeft);
        else g.drawText (names[i], juce::Rectangle<float> (pt.x - 22.0f, juce::jmax (bounds.getY() + 2.0f, pt.y - 20.0f), 44.0f, 12.0f), juce::Justification::centred);
    }
    if (param ("attackCurve") != nullptr) // curve handle: the attack's midpoint
    {
        const juce::Point<float> mid (x0 + (x1 - x0) * 0.5f, bottom - (float) attackShape (0.5, curve) * h);
        const bool hot = dragging == 3 || hover == 3;
        juce::Path d;
        d.addPolygon (mid, 4, hot ? 6.0f : 5.0f, juce::MathConstants<float>::pi * 0.25f);
        g.setColour (hot ? col::text : c.withAlpha (0.8f));
        g.fillPath (d);
    }
}

int EnvelopeGraph::handleAt (juce::Point<float> pos) const
{
    int best = -1;
    float bestD = 14.0f;
    for (int i = 0; i < 3; ++i)
        if (const float d = handles[(size_t) i].getDistanceFrom (pos); d < bestD) { bestD = d; best = i; }
    if (param ("attackCurve") != nullptr)
    {
        const auto r = plotArea();
        const float x1 = handles[0].x;
        const double c = (double) watcher.get (base + "attackCurve") / 100.0;
        const juce::Point<float> mid (r.getX() + (x1 - r.getX()) * 0.5f, r.getBottom() - (float) attackShape (0.5, c) * r.getHeight());
        if (mid.getDistanceFrom (pos) < bestD) best = 3;
    }
    return best;
}

void EnvelopeGraph::mouseMove (const juce::MouseEvent& e)
{
    const int h = handleAt (e.position);
    if (h != hover) { hover = h; repaint(); }
}

void EnvelopeGraph::mouseExit (const juce::MouseEvent&)
{
    if (hover != -1) { hover = -1; repaint(); }
}

void EnvelopeGraph::mouseDown (const juce::MouseEvent& e)
{
    dragging = handleAt (e.position);
    const char* names[][2] = { { "attack", nullptr }, { "decay", "sustain" }, { "release", nullptr }, { "attackCurve", nullptr } };
    if (dragging >= 0)
        for (const char* n : names[dragging])
            if (n != nullptr)
                if (auto* p = param (n)) p->beginChangeGesture();
    repaint();
}

void EnvelopeGraph::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    const auto r = plotArea();
    const float w = r.getWidth();
    switch (dragging)
    {
        case 0: setParam (param ("attack"), stageNorm (e.position.x - r.getX(), w)); break;
        case 1:
            setParam (param ("decay"), stageNorm (e.position.x - handles[0].x, w));
            if (auto* s = param ("sustain")) setParam (s, s->convertTo0to1 (100.0f * (r.getBottom() - e.position.y) / r.getHeight()));
            break;
        case 2: setParam (param ("release"), stageNorm (e.position.x - (handles[1].x + w * kHold), w)); break;
        case 3:
            if (auto* c = param ("attackCurve"))
            {
                // the midpoint sits at 0.5 + c / 4 of the height
                const float level = (r.getBottom() - e.position.y) / r.getHeight();
                setParam (c, c->convertTo0to1 (juce::jlimit (-100.0f, 100.0f, (level - 0.5f) * 400.0f)));
            }
            break;
        default: break;
    }
}

void EnvelopeGraph::mouseUp (const juce::MouseEvent&)
{
    const char* names[][2] = { { "attack", nullptr }, { "decay", "sustain" }, { "release", nullptr }, { "attackCurve", nullptr } };
    if (dragging >= 0)
        for (const char* n : names[dragging])
            if (n != nullptr)
                if (auto* p = param (n)) p->endChangeGesture();
    dragging = -1;
    repaint();
}

// ============================================================================ OscView
OscView::OscView (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, juce::String layerPrefix)
    : tok (tokens), prefix (std::move (layerPrefix)), watcher (*this, apvts)
{
    for (const char* n : { "engine", "va.osc1.wave", "va.osc1.pw", "va.osc2.wave", "va.osc2.pw", "va.osc2.semi", "va.osc2.fine", "va.mix",
                           "fm.algorithm", "fm.feedback", "wt.table", "wt.position", "wt.interpolation", "wt.warp", "wt.warpAmount",
                           "noise.type", "noise.color", "noise.resonance", "add.partials", "add.tilt", "add.oddEven", "add.inharmonicity", "add.octaveMix" })
        watcher.watch (prefix + n);
    for (int k = 1; k <= 4; ++k)
        for (const char* n : { "ratio", "level", "index", "sustain" }) watcher.watch (prefix + "fm.op" + juce::String (k) + "." + n);
    setInterceptsMouseClicks (false, false);
}

float OscView::v (const char* name) const { return watcher.get (prefix + name); }

void OscView::strokeWave (juce::Graphics& g, juce::Rectangle<float> r, const std::vector<float>& ys, juce::Colour a, juce::Colour b, float thickness)
{
    if (ys.size() < 2) return;
    juce::Path p;
    for (size_t i = 0; i < ys.size(); ++i)
    {
        const juce::Point<float> pt (r.getX() + r.getWidth() * (float) i / (float) (ys.size() - 1), r.getCentreY() - juce::jlimit (-1.0f, 1.0f, ys[i]) * r.getHeight() * 0.45f);
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    g.setGradientFill (juce::ColourGradient (a, r.getX(), 0.0f, b, r.getRight(), 0.0f, false));
    g.strokePath (p, juce::PathStrokeType (thickness, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void OscView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    paintPlotBackground (g, bounds);
    const auto r = compact ? bounds.reduced (6.0f, 5.0f) : bounds.reduced (10.0f, 8.0f).withTrimmedTop (14.0f);
    switch (juce::jlimit (0, 4, (int) v ("engine")))
    {
        case 0: paintVa (g, r); break;
        case 1: paintFm (g, r); break;
        case 2: paintWavetable (g, r); break;
        case 3: paintNoise (g, r); break;
        default: paintAdditive (g, r); break;
    }
}

namespace
{
// The VA shapes without band-limiting (phase 0 = rising zero crossing, as osc::saw / triangle).
float vaWave (int wave, double ph, double pw)
{
    ph -= std::floor (ph);
    switch (wave)
    {
        case 0: return std::sin (twoPi * (float) ph);
        case 1: { double t = ph + 0.75; t -= std::floor (t); return (float) (4.0 * std::abs (t - 0.5) - 1.0); }
        case 3: return (ph < pw ? 1.0f : -1.0f) - (float) (2.0 * pw - 1.0); // osc::pulse removes the DC
        default: { double t = ph + 0.5; t -= std::floor (t); return (float) (2.0 * t - 1.0); }
    }
}
const char* const vaNames[] = { "Sine", "Triangle", "Saw", "Pulse" };
} // namespace

void OscView::paintVa (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int w1 = (int) v ("va.osc1.wave"), w2 = (int) v ("va.osc2.wave");
    const double pw1 = v ("va.osc1.pw") / 100.0, pw2 = v ("va.osc2.pw") / 100.0;
    const double ratio = std::pow (2.0, (v ("va.osc2.semi") + v ("va.osc2.fine") / 100.0) / 12.0);
    const float mix = juce::jlimit (0.0f, 1.0f, v ("va.mix") / 100.0f);
    const int n = juce::jmax (128, (int) r.getWidth() * 2);
    std::vector<float> a ((size_t) n + 1), b ((size_t) n + 1), m ((size_t) n + 1);
    float peak = 0.0f;
    for (int i = 0; i <= n; ++i)
    {
        const double ph = 2.0 * (double) i / (double) n; // two cycles of OSC 1
        a[(size_t) i] = vaWave (w1, ph, pw1);
        b[(size_t) i] = vaWave (w2, ph * ratio, pw2);
        m[(size_t) i] = (1.0f - mix) * a[(size_t) i] + mix * b[(size_t) i];
        peak = juce::jmax (peak, std::abs (m[(size_t) i]));
    }
    if (peak > 1.0f) for (auto& x : m) x /= peak;
    g.setColour (col::outline.withAlpha (0.6f));
    g.drawHorizontalLine (juce::roundToInt (r.getCentreY()), r.getX(), r.getRight());
    if (mix > 0.001f && mix < 0.999f) // the two oscillators, faint, behind the mix
    {
        strokeWave (g, r, a, tok.accent.withAlpha (0.18f), tok.accent.withAlpha (0.18f), 1.2f);
        strokeWave (g, r, b, tok.accentPartner.withAlpha (0.22f), tok.accentPartner.withAlpha (0.22f), 1.2f);
    }
    strokeWave (g, r, m, tok.accent, tok.accentPartner, 2.2f);
    juce::String text = juce::String ("OSC 1 ") + vaNames[juce::jlimit (0, 3, w1)];
    if (mix > 0.001f)
    {
        const float semi = v ("va.osc2.semi");
        text << "  +  OSC 2 " << vaNames[juce::jlimit (0, 3, w2)] << (semi != 0.0f ? "  " + juce::String (semi > 0 ? "+" : "") + juce::String ((int) semi) + " st" : juce::String())
             << "   mix " << juce::String (juce::roundToInt (mix * 100.0f)) << " %";
    }
    caption (g, getLocalBounds().toFloat(), text);
}

void OscView::paintFm (juce::Graphics& g, juce::Rectangle<float> r)
{
    // The held tone: every operator at its sustain level, the engine's phase modulation (Engine.cpp
    // fmUnison) over two cycles of operator 1, after one cycle to settle the feedback.
    const int algo = juce::jlimit (0, 4, (int) v ("fm.algorithm"));
    float ratio[4], level[4], index[4], env[4];
    for (int k = 0; k < 4; ++k)
    {
        const juce::String o = "fm.op" + juce::String (k + 1) + ".";
        ratio[k] = watcher.get (prefix + o + "ratio");
        level[k] = watcher.get (prefix + o + "level") / 100.0f;
        index[k] = watcher.get (prefix + o + "index");
        env[k] = watcher.get (prefix + o + "sustain") / 100.0f;
        if (env[k] < 0.02f) env[k] = 1.0f; // decays to nothing: drawn at its peak (the start of the note) instead of a flat line
    }
    const float fbHalf = juce::jlimit (0.0f, 1.0f, v ("fm.feedback") / 100.0f) * 1.2f * 0.5f;
    const int perCycle = juce::jmax (128, (int) r.getWidth());
    const int n = perCycle * 2;
    std::vector<float> out ((size_t) n + 1);
    float f1 = 0.0f, f2 = 0.0f, peak = 1.0e-6f;
    auto op = [&] (int k, double t, float mod) { return std::sin (twoPi * (float) (t * ratio[k] - std::floor (t * ratio[k])) + mod) * env[k]; };
    for (int i = -perCycle; i <= n; ++i)
    {
        const double t = (double) i / (double) perCycle / juce::jmax (0.125f, ratio[0]); // cycles of the note
        float c = 0.0f;
        switch (algo)
        {
            case 0: { const float o2 = op (1, t, fbHalf * (f1 + f2)); f2 = f1; f1 = o2; c = level[0] * op (0, t, index[1] * o2); break; }
            case 1: { const float o3 = op (2, t, fbHalf * (f1 + f2)); f2 = f1; f1 = o3; const float o2 = op (1, t, index[2] * o3); c = level[0] * op (0, t, index[1] * o2); break; }
            case 2:
            {
                const float o4 = op (3, t, fbHalf * (f1 + f2)); f2 = f1; f1 = o4;
                const float o3 = op (2, t, index[3] * o4);
                const float o2 = op (1, t, index[2] * o3);
                c = level[0] * op (0, t, index[1] * o2);
                break;
            }
            case 3:
            {
                const float fb = fbHalf * (f1 + f2);
                const float o4 = op (3, t, fb), o2 = op (1, t, fb);
                f2 = f1; f1 = o2;
                c = level[0] * op (0, t, index[1] * o2) + level[2] * op (2, t, index[3] * o4);
                break;
            }
            default:
            {
                const float fb = fbHalf * (f1 + f2);
                const float o3 = op (2, t, fb), o2 = op (1, t, fb);
                f2 = f1; f1 = o2;
                c = level[0] * op (0, t, index[1] * o2 + index[2] * o3);
                break;
            }
        }
        if (i >= 0) { out[(size_t) i] = c; peak = juce::jmax (peak, std::abs (c)); }
    }
    for (auto& x : out) x /= peak;
    g.setColour (col::outline.withAlpha (0.6f));
    g.drawHorizontalLine (juce::roundToInt (r.getCentreY()), r.getX(), r.getRight());
    strokeWave (g, r, out, tok.accent, tok.accentPartner, 2.2f);
    caption (g, getLocalBounds().toFloat(), "FM output  (held tone, two cycles; operators that decay away are drawn at their peak)");
}

void OscView::paintWavetable (juce::Graphics& g, juce::Rectangle<float> r)
{
    using dsp = sonoveil::dsp::WavetableBank;
    const auto& bank = dsp::get();
    const int table = juce::jlimit (0, dsp::numTables - 1, (int) v ("wt.table"));
    const float pos = juce::jlimit (0.0f, 1.0f, v ("wt.position") / 100.0f);
    const bool stepped = v ("wt.interpolation") >= 0.5f;
    const int warp = (int) v ("wt.warp");
    const double amount = juce::jlimit (0.0, 1.0, (double) v ("wt.warpAmount") / 100.0);
    const int level = dsp::levels - 1;
    auto sample = [&] (int frame, double ph) {
        const float* d = bank.frame (table, frame, level);
        const double t = (ph - std::floor (ph)) * dsp::size;
        const int i = (int) t & (dsp::size - 1);
        const float f = (float) (t - std::floor (t));
        return d[i] + f * (d[i + 1] - d[i]);
    };
    // the frames as a stack going back to the upper right; the current position in front
    const float depthX = compact ? 0.0f : r.getWidth() * 0.18f, depthY = compact ? 0.0f : r.getHeight() * 0.32f;
    auto plane = [&] (float z) { return juce::Rectangle<float> (r.getX() + depthX * z, r.getY() + depthY * (1.0f - z), r.getWidth() - depthX, r.getHeight() - depthY); };
    const int n = juce::jmax (96, (int) (r.getWidth() - depthX));
    for (int f = dsp::frames - 1; f >= 0 && ! compact; --f)
    {
        const float z = (float) f / (float) (dsp::frames - 1);
        std::vector<float> ys ((size_t) n + 1);
        for (int i = 0; i <= n; ++i) ys[(size_t) i] = sample (f, (double) i / n);
        strokeWave (g, plane (z), ys, col::textDim.withAlpha (0.18f), col::textDim.withAlpha (0.10f), 1.0f);
    }
    const float fp = pos * (float) (dsp::frames - 1);
    int f0 = juce::jmin ((int) fp, dsp::frames - 2);
    float fr = fp - (float) f0;
    if (stepped) { f0 = juce::jmin (juce::roundToInt (fp), dsp::frames - 1); fr = 0.0f; }
    std::vector<float> ys ((size_t) n + 1);
    for (int i = 0; i <= n; ++i)
    {
        double ph = (double) i / n;
        if (warp == 1) ph = ph - amount * 0.15 / 3.14159265 * std::sin (6.283185307 * ph);
        auto read = [&] (double p) { float y = sample (f0, p); if (fr > 0.0f) y += fr * (sample (f0 + 1, p) - y); return y; };
        float x = read (ph);
        if (warp == 2) x += (float) amount * (read (ph < 0.5 ? 2.0 * ph : 2.0 - 2.0 * ph) - x); // Mirror: as Engine::renderWavetable
        ys[(size_t) i] = x;
    }
    const float shownFrame = stepped ? (float) f0 : fp; // Stepped plays whole frames
    strokeWave (g, plane (shownFrame / (float) (dsp::frames - 1)), ys, tok.accent, tok.accentPartner, 2.2f);
    static const char* const tables[] = { "Soft Morph", "Glass", "Vocal", "Organ", "Pulse Sweep" };
    caption (g, getLocalBounds().toFloat(), juce::String (tables[table]) + "   frame " + juce::String (shownFrame + 1.0f, stepped ? 0 : 1) + " / " + juce::String (dsp::frames));
}

void OscView::paintNoise (juce::Graphics& g, juce::Rectangle<float> r)
{
    using cplx = std::complex<double>;
    const int type = juce::jlimit (0, 2, (int) v ("noise.type"));
    const double color = juce::jlimit (-1.0, 1.0, (double) v ("noise.color") / 100.0);
    const double reso = juce::jlimit (0.0, 1.0, (double) v ("noise.resonance") / 100.0);
    const double slope = type == 0 ? 0.0 : (type == 1 ? -3.0 : -6.0); // dB / octave
    const double noteHz = 261.6;                                         // drawn for C4
    auto dbAt = [=] (double f) {
        const cplx lp = 1.0 / cplx (1.0, f / 1200.0);                    // the colour tilt's one-pole
        cplx h = color < 0.0 ? (1.0 + color) + (-color) * lp : (1.0 + color) - color * lp;
        if (reso > 0.0)
        {
            const cplx s (0.0, f / noteHz);
            const double k = 1.0 / 12.0;
            h = (1.0 - reso) * h + reso * 3.5 * k * s / (s * s + k * s + 1.0) * h;
        }
        return slope * std::log2 (f / 1000.0) + 20.0 * std::log10 (std::max (1.0e-9, std::abs (h)));
    };
    // the waveform: a short stretch of noise with this spectrum (random-phase partials every 25 Hz,
    // fixed seed), so a darker colour looks smoother and the resonance shows as a wobble
    auto wave = compact ? r : r.removeFromTop (r.getHeight() * 0.5f);
    if (! compact) r.removeFromTop (10.0f);
    {
        const double seconds = 0.03, df = 25.0;
        const int samples = juce::jmax (200, (int) wave.getWidth() * 2);
        std::vector<double> x ((size_t) samples, 0.0);
        juce::Random rnd (2024);
        for (double f = df; f < 16000.0; f += df)
        {
            const double a = std::pow (10.0, dbAt (f) / 20.0), ph = rnd.nextDouble() * juce::MathConstants<double>::twoPi;
            const double w = juce::MathConstants<double>::twoPi * f * seconds / (double) samples;
            // rotate a phasor instead of calling cos per sample
            cplx z = std::polar (a, ph);
            const cplx step = std::polar (1.0, w);
            for (auto& xi : x) { xi += z.real(); z *= step; }
        }
        double peak = 1.0e-9;
        for (double xi : x) peak = std::max (peak, std::abs (xi));
        juce::Path p;
        const float mid = wave.getCentreY(), amp = wave.getHeight() * 0.46f;
        for (int i = 0; i < samples; ++i)
        {
            const juce::Point<float> pt (wave.getX() + wave.getWidth() * (float) i / (float) (samples - 1), mid - amp * (float) (x[(size_t) i] / peak));
            if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.setColour (col::outline.withAlpha (0.6f));
        g.drawHorizontalLine (juce::roundToInt (mid), wave.getX(), wave.getRight());
        g.setGradientFill (juce::ColourGradient (tok.accent, wave.getX(), 0.0f, tok.accentPartner, wave.getRight(), 0.0f, false));
        g.strokePath (p, juce::PathStrokeType (compact ? 1.2f : 1.4f));
    }
    static const char* const types[] = { "White", "Pink", "Brown" };
    if (compact) return;

    // the spectrum below it
    const int n = juce::jmax (96, (int) r.getWidth());
    std::vector<double> db ((size_t) n + 1);
    double top = -200.0;
    for (int i = 0; i <= n; ++i)
    {
        db[(size_t) i] = dbAt (20.0 * std::pow (1000.0, (double) i / n));
        top = std::max (top, db[(size_t) i]);
    }
    const double range = 48.0;
    juce::Path p;
    for (int i = 0; i <= n; ++i)
    {
        const float y = r.getY() + (float) juce::jlimit (0.0, 1.0, (top - db[(size_t) i]) / range) * r.getHeight();
        const float x = r.getX() + r.getWidth() * (float) i / (float) n;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    juce::Path fill (p);
    fill.lineTo (r.getRight(), r.getBottom());
    fill.lineTo (r.getX(), r.getBottom());
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (tok.accent.withAlpha (0.35f), 0.0f, r.getY(), tok.accentPartner.withAlpha (0.05f), 0.0f, r.getBottom(), false));
    g.fillPath (fill);
    g.setGradientFill (juce::ColourGradient (tok.accent, r.getX(), 0.0f, tok.accentPartner, r.getRight(), 0.0f, false));
    g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::textDim.withAlpha (0.7f));
    g.setFont (font (10.0f));
    for (const auto& [hz, label] : { std::pair<double, const char*> { 100.0, "100" }, { 1000.0, "1k" }, { 10000.0, "10k" } })
    {
        const float x = r.getX() + r.getWidth() * (float) (std::log (hz / 20.0) / std::log (1000.0));
        g.drawText (label, juce::Rectangle<float> (x - 16.0f, r.getBottom() - 12.0f, 32.0f, 12.0f), juce::Justification::centred);
    }
    g.drawText ("spectrum", juce::Rectangle<float> (r.getX() + 4.0f, r.getY(), 100.0f, 12.0f), juce::Justification::centredLeft);
    caption (g, getLocalBounds().toFloat(), juce::String (types[type]) + " noise   (30 ms of it, and its spectrum" + (reso > 0.0 ? "; resonance drawn for C4)" : ")"));
}

void OscView::paintAdditive (juce::Graphics& g, juce::Rectangle<float> r)
{
    const int partials = juce::jlimit (16, 32, (int) v ("add.partials"));
    const float tilt = v ("add.tilt"), oddEven = v ("add.oddEven") / 100.0f, octaveMix = v ("add.octaveMix") / 100.0f;
    const double b = (double) v ("add.inharmonicity") / 100.0 * 0.0004;
    std::vector<std::pair<double, float>> bars;
    float peak = 1.0e-9f;
    for (int h = 1; h <= partials; ++h) // Engine.cpp "additive spectrum"
    {
        float a = std::pow (10.0f, tilt * std::log2 ((float) h) / 20.0f);
        const bool even = h % 2 == 0;
        if (even) a *= 1.0f + juce::jmin (0.0f, oddEven);
        else if (h > 1) a *= 1.0f - juce::jmax (0.0f, oddEven) * 0.6f;
        const bool octave = (h & (h - 1)) == 0;
        a *= octave ? 1.0f + 2.0f * octaveMix : 1.0f - 0.7f * octaveMix;
        bars.push_back ({ (double) h * std::sqrt (1.0 + b * h * h), a });
        peak = juce::jmax (peak, a);
    }
    const double maxRatio = 40.0; // fixed: 32 partials at full inharmonicity reach about 38 (an axis that followed them would hide the stretch)
    const float barW = juce::jmax (2.0f, r.getWidth() / (float) maxRatio * 0.55f);
    for (const auto& [ratio, a] : bars)
    {
        const float db = 20.0f * std::log10 (juce::jmax (1.0e-6f, a / peak));
        const float hNorm = juce::jlimit (0.0f, 1.0f, 1.0f + db / 48.0f);
        const float x = r.getX() + r.getWidth() * (float) (ratio / maxRatio);
        auto bar = juce::Rectangle<float> (x - barW * 0.5f, r.getBottom() - hNorm * r.getHeight(), barW, hNorm * r.getHeight());
        g.setGradientFill (juce::ColourGradient (tok.accent, 0.0f, bar.getY(), tok.accentPartner.withAlpha (0.4f), 0.0f, r.getBottom(), false));
        g.fillRoundedRectangle (bar, juce::jmin (2.0f, barW * 0.5f));
    }
    caption (g, getLocalBounds().toFloat(), juce::String (partials) + " partials   (height in dB, 48 dB range)");
}

// ============================================================================ AlgoView
const AlgoView::Topology& AlgoView::topology (int algorithm)
{
    static const std::array<Topology, 5> t { {
        { 2, { { 2, 1 } }, { 2 }, { 1 } },                       // 2>1
        { 3, { { 3, 2 }, { 2, 1 } }, { 3 }, { 1 } },             // 3>2>1
        { 4, { { 4, 3 }, { 3, 2 }, { 2, 1 } }, { 4 }, { 1 } },   // 4>3>2>1
        { 4, { { 2, 1 }, { 4, 3 } }, { 2, 4 }, { 1, 3 } },       // 2>1 + 4>3
        { 3, { { 2, 1 }, { 3, 1 } }, { 2, 3 }, { 1 } },          // 2+3>1
    } };
    return t[(size_t) juce::jlimit (0, 4, algorithm)];
}

AlgoView::AlgoView (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, juce::String layerPrefix)
    : tok (tokens), prefix (std::move (layerPrefix)), watcher (*this, apvts)
{
    watcher.watch (prefix + "fm.algorithm");
    watcher.watch (prefix + "fm.feedback");
    for (int k = 1; k <= 4; ++k)
        for (const char* n : { "ratio", "index", "level" }) watcher.watch (prefix + "fm.op" + juce::String (k) + "." + n);
    setTooltip ("FM algorithm: the upper operators (modulators) shape the tone of the ones below them; the carriers at the bottom are heard. "
                "The number on a line is the modulation index. Click an operator to edit it.");
}

const float (*AlgoView::cells (int algorithm))[2]
{
    static const float table[numAlgorithms][4][2] = {
        { { 0, 1 }, { 0, 0 }, { -1, 0 }, { -1, 0 } },
        { { 0, 2 }, { 0, 1 }, { 0, 0 }, { -1, 0 } },
        { { 0, 3 }, { 0, 2 }, { 0, 1 }, { 0, 0 } },
        { { 0, 1 }, { 0, 0 }, { 1, 1 }, { 1, 0 } },
        { { 0.5f, 1 }, { 0, 0 }, { 1, 0 }, { -1, 0 } },
    };
    return table[juce::jlimit (0, numAlgorithms - 1, algorithm)];
}

// ============================================================================ AlgoPicker
AlgoPicker::AlgoPicker (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, juce::String layerPrefix)
    : tok (tokens), id (layerPrefix + "fm.algorithm"), watcher (*this, apvts)
{
    param = apvts.getParameter (id);
    watcher.watch (id);
    setTooltip ("FM algorithm: click a diagram to choose it. Filled boxes are carriers (heard), outlined boxes are modulators above them.");
}

juce::Rectangle<float> AlgoPicker::cell (int algorithm) const
{
    const auto r = getLocalBounds().toFloat();
    const float gap = 6.0f, w = (r.getWidth() - gap * (float) (AlgoView::numAlgorithms - 1)) / (float) AlgoView::numAlgorithms;
    return { r.getX() + (float) algorithm * (w + gap), r.getY(), w, r.getHeight() };
}

void AlgoPicker::paint (juce::Graphics& g)
{
    const int current = juce::jlimit (0, AlgoView::numAlgorithms - 1, (int) watcher.get (id));
    for (int a = 0; a < AlgoView::numAlgorithms; ++a)
    {
        const auto b = cell (a).reduced (1.0f);
        const bool sel = a == current, hot = a == hover;
        g.setColour (sel ? col::panelHi : (hot ? col::panelHi.withAlpha (0.6f) : col::bg));
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (sel ? tok.accent : col::outline.withAlpha (hot ? 1.0f : 0.7f));
        g.drawRoundedRectangle (b, 6.0f, sel ? 2.0f : 1.0f);
        // the diagram: operators on a grid, modulators above their targets
        const auto& t = AlgoView::topology (a);
        const auto* c = AlgoView::cells (a);
        float cols = 1.0f, rows = 1.0f;
        for (int k = 0; k < 4; ++k)
            if (c[k][0] >= 0.0f) { cols = juce::jmax (cols, c[k][0] + 1.0f); rows = juce::jmax (rows, c[k][1] + 1.0f); }
        const auto area = b.reduced (6.0f, 5.0f);
        const float step = juce::jmin (area.getHeight() / 4.0f, area.getWidth() / 3.0f); // the tallest chain (4) sets the scale for all
        const float box = step * 0.62f;
        const float x0 = area.getCentreX() - step * (cols - 1.0f) * 0.5f, y0 = area.getCentreY() - step * (rows - 1.0f) * 0.5f;
        auto centre = [&] (int op) { return juce::Point<float> (x0 + step * c[op - 1][0], y0 + step * c[op - 1][1]); };
        g.setColour ((sel ? col::text : col::textDim).withAlpha (0.8f));
        for (const auto& [from, to] : t.edges) g.drawLine ({ centre (from), centre (to) }, 1.2f);
        for (int op = 1; op <= 4; ++op)
        {
            if (c[op - 1][0] < 0.0f) continue;
            const auto r = juce::Rectangle<float> (box, box).withCentre (centre (op));
            const bool carrier = std::find (t.carriers.begin(), t.carriers.end(), op) != t.carriers.end();
            const auto colour = (carrier ? tok.accent : tok.accentPartner).withAlpha (sel || hot ? 1.0f : 0.7f);
            g.setColour (carrier ? colour : col::bg);
            g.fillRoundedRectangle (r, 2.0f);
            g.setColour (colour);
            g.drawRoundedRectangle (r, 2.0f, 1.2f);
        }
    }
}

void AlgoPicker::mouseDown (const juce::MouseEvent& e)
{
    if (param == nullptr) return;
    for (int a = 0; a < AlgoView::numAlgorithms; ++a)
        if (cell (a).contains (e.position)) setHostParam (*param, param->convertTo0to1 ((float) a));
    repaint();
}

void AlgoPicker::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int a = 0; a < AlgoView::numAlgorithms; ++a)
        if (cell (a).contains (e.position)) h = a;
    if (h != hover)
    {
        hover = h;
        setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void AlgoPicker::mouseExit (const juce::MouseEvent&)
{
    if (hover >= 0) { hover = -1; repaint(); }
}

std::array<juce::Rectangle<float>, 4> AlgoView::layout (int algorithm, juce::Rectangle<float> area) const
{
    // Unused operators go to a column on the right.
    const auto* c = cells (algorithm);
    float cols = 1.0f, rows = 1.0f;
    bool unused = false;
    for (int k = 0; k < 4; ++k)
    {
        if (c[k][0] < 0.0f) { unused = true; continue; }
        cols = juce::jmax (cols, c[k][0] + 1.0f);
        rows = juce::jmax (rows, c[k][1] + 1.0f);
    }
    auto main = area.withTrimmedBottom (20.0f); // the output bus
    auto side = unused ? main.removeFromRight (juce::jmin (90.0f, main.getWidth() * 0.26f)) : juce::Rectangle<float>();
    const float cellH = main.getHeight() / rows, cellW = main.getWidth() / juce::jmax (cols, 2.0f);
    const float bh = juce::jmin (cellH * 0.66f, 40.0f), bw = juce::jmin (cellW * 0.7f, bh * 1.7f);
    const float gridW = cellW * cols, x0 = main.getCentreX() - gridW * 0.5f;
    std::array<juce::Rectangle<float>, 4> out {};
    int spare = 0;
    for (int k = 0; k < 4; ++k)
    {
        if (c[k][0] < 0.0f)
        {
            out[(size_t) k] = juce::Rectangle<float> (bw * 0.8f, bh * 0.8f).withCentre ({ side.getCentreX(), side.getY() + bh * 0.6f + (float) spare * (bh * 0.8f + 18.0f) });
            ++spare;
            continue;
        }
        out[(size_t) k] = juce::Rectangle<float> (bw, bh).withCentre ({ x0 + cellW * (c[k][0] + 0.5f), main.getY() + cellH * (c[k][1] + 0.5f) });
    }
    return out;
}

void AlgoView::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    paintPlotBackground (g, bounds);
    const int algo = juce::jlimit (0, 4, (int) watcher.get (prefix + "fm.algorithm"));
    const auto& t = topology (algo);
    const auto area = bounds.reduced (10.0f, 8.0f).withTrimmedTop (12.0f); // below the legend line (a 4-high chain reached into it)
    boxes = layout (algo, area);
    auto isUsed = [&] (int op) {
        if (std::find (t.carriers.begin(), t.carriers.end(), op) != t.carriers.end()) return true;
        for (const auto& e : t.edges) if (e.first == op) return true;
        return false;
    };
    auto isCarrier = [&] (int op) { return std::find (t.carriers.begin(), t.carriers.end(), op) != t.carriers.end(); };
    const float fb = watcher.get (prefix + "fm.feedback");

    // output bus
    const float busY = area.getBottom() - 8.0f;
    float busL = 1.0e9f, busR = -1.0e9f;
    for (int op : t.carriers)
    {
        const auto& b = boxes[(size_t) op - 1];
        busL = juce::jmin (busL, b.getCentreX());
        busR = juce::jmax (busR, b.getCentreX());
        g.setColour (tok.accent.withAlpha (0.8f));
        g.drawLine (b.getCentreX(), b.getBottom(), b.getCentreX(), busY, 2.0f);
    }
    g.setColour (tok.accent.withAlpha (0.8f));
    g.drawLine (busL - 14.0f, busY, busR + 14.0f, busY, 2.5f);
    g.setFont (font (10.5f, true));
    g.drawText ("OUT", juce::Rectangle<float> (busR + 18.0f, busY - 7.0f, 36.0f, 14.0f), juce::Justification::centredLeft);

    // modulation paths, labelled with the modulator's index
    for (const auto& [from, to] : t.edges)
    {
        const auto& a = boxes[(size_t) from - 1];
        const auto& b = boxes[(size_t) to - 1];
        const float index = watcher.get (prefix + "fm.op" + juce::String (from) + ".index");
        const juce::Line<float> line (a.getCentreX(), a.getBottom(), b.getCentreX(), b.getY());
        g.setColour (tok.accentPartner.withAlpha (index > 0.0f ? 0.85f : 0.3f));
        g.drawArrow (line, 1.8f, 7.0f, 7.0f);
        g.setColour (index > 0.0f ? col::text : col::textDim);
        g.setFont (font (10.0f));
        const auto mid = line.getPointAlongLineProportionally (0.45f);
        g.drawText (juce::String (index, 2), juce::Rectangle<float> (mid.x + 5.0f, mid.y - 7.0f, 40.0f, 14.0f), juce::Justification::centredLeft);
    }
    // feedback loops (shared amount)
    for (int op : t.feedback)
    {
        const auto& b = boxes[(size_t) op - 1];
        juce::Path loop;
        const float x = b.getRight(), y0 = b.getY() + b.getHeight() * 0.25f, y1 = b.getY() + b.getHeight() * 0.75f;
        loop.startNewSubPath (x, y1);
        loop.cubicTo (x + 18.0f, y1, x + 18.0f, y0, x, y0);
        g.setColour (col::warn.withAlpha (fb > 0.0f ? 0.85f : 0.25f));
        g.strokePath (loop, juce::PathStrokeType (1.6f));
        if (fb > 0.0f)
        {
            g.setFont (font (9.5f));
            g.drawText ("fb " + juce::String (juce::roundToInt (fb)) + "%", juce::Rectangle<float> (x + 18.0f, b.getCentreY() - 7.0f, 46.0f, 14.0f), juce::Justification::centredLeft);
        }
    }
    // operator boxes
    for (int k = 1; k <= 4; ++k)
    {
        const auto& b = boxes[(size_t) k - 1];
        const bool used = isUsed (k), carrier = isCarrier (k), sel = k == selected, hot = k - 1 == hover;
        const juce::Colour role = ! used ? col::textDim : (carrier ? tok.accent : tok.accentPartner);
        g.setColour (sel ? col::panelHi : col::panel);
        g.fillRoundedRectangle (b, 6.0f);
        g.setColour (role.withAlpha (used ? 1.0f : 0.5f));
        g.drawRoundedRectangle (b, 6.0f, sel ? 2.6f : (hot ? 2.0f : 1.4f));
        if (sel)
        {
            g.setColour (col::text.withAlpha (0.8f));
            g.drawRoundedRectangle (b.expanded (3.0f), 8.0f, 1.0f);
        }
        g.setColour (used ? col::text : col::textDim);
        g.setFont (font (juce::jmin (15.0f, b.getHeight() * 0.42f), true));
        auto inner = b.reduced (4.0f, 2.0f);
        g.drawText (juce::String (k), inner.removeFromTop (inner.getHeight() * 0.55f), juce::Justification::centredBottom);
        g.setColour (col::textDim);
        g.setFont (font (juce::jmin (10.5f, b.getHeight() * 0.3f)));
        g.drawText (used ? juce::String::fromUTF8 ("\xc3\x97") + juce::String (watcher.get (prefix + "fm.op" + juce::String (k) + ".ratio"), 2) : juce::String ("not used"),
                    inner, juce::Justification::centredTop);
    }
    // legend
    g.setFont (font (10.0f));
    auto legend = bounds.reduced (10.0f, 6.0f).removeFromTop (12.0f);
    g.setColour (tok.accent);
    g.drawText ("carrier (heard)", legend.removeFromLeft (90.0f), juce::Justification::centredLeft);
    g.setColour (tok.accentPartner);
    g.drawText ("modulator", legend.removeFromLeft (70.0f), juce::Justification::centredLeft);
}

int AlgoView::opAt (juce::Point<float> p) const
{
    for (int k = 0; k < 4; ++k)
        if (boxes[(size_t) k].expanded (4.0f).contains (p)) return k;
    return -1;
}

void AlgoView::mouseDown (const juce::MouseEvent& e)
{
    const int k = opAt (e.position);
    if (k < 0) return;
    selected = k + 1;
    repaint();
    if (onSelect) onSelect (selected);
}

void AlgoView::mouseMove (const juce::MouseEvent& e)
{
    const int k = opAt (e.position);
    if (k != hover) { hover = k; setMouseCursor (k >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor); repaint(); }
}

void AlgoView::mouseExit (const juce::MouseEvent&)
{
    if (hover != -1) { hover = -1; repaint(); }
}

// ============================================================================ FilterCurve
namespace
{
constexpr double fMin = 20.0, fMax = 20000.0, dbTop = 24.0, dbBottom = -36.0;
}

FilterCurve::FilterCurve (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, juce::String layerPrefix)
    : state (apvts), tok (tokens), prefix (std::move (layerPrefix)), watcher (*this, apvts)
{
    for (const char* n : { "filter.type", "filter.cutoff", "filter.resonance", "filter.drive" }) watcher.watch (prefix + n);
    setTooltip ("Filter response. Drag the dot: sideways = cutoff, up / down = resonance.");
}

juce::Rectangle<float> FilterCurve::plotArea() const { return getLocalBounds().toFloat().reduced (8.0f, 8.0f).withTrimmedTop (10.0f); }

void FilterCurve::paint (juce::Graphics& g)
{
    using namespace sonoveil::dsp;
    using cplx = std::complex<double>;
    const auto bounds = getLocalBounds().toFloat();
    paintPlotBackground (g, bounds);
    const auto r = plotArea();
    const int mode = juce::jlimit (0, 6, (int) watcher.get (prefix + "filter.type"));
    const double cutoff = juce::jlimit (20.0, 20000.0, (double) watcher.get (prefix + "filter.cutoff"));
    const float res = watcher.get (prefix + "filter.resonance") / 100.0f, drive = watcher.get (prefix + "filter.drive") / 100.0f;
    const auto s = FilterSettings::make (FilterCharacter::clean, (FilterMode) mode, res, drive); // as Engine.cpp
    const bool twoStages = mode == 1 || mode == 3 || mode == 6;
    const double k1 = twoStages ? s.k1 : s.k2, k2 = s.k2;
    auto stage = [mode] (cplx x, double k) {
        const cplx den = x * x + k * x + 1.0;
        switch (mode)
        {
            case 0: case 1: return 1.0 / den;
            case 4: return x / den;
            case 5: case 6: return (x * x + 1.0) / den;
            default: return x * x / den;
        }
    };
    auto xOf = [&] (double f) { return r.getX() + r.getWidth() * (float) (std::log (f / fMin) / std::log (fMax / fMin)); };
    auto yOf = [&] (double db) { return r.getY() + r.getHeight() * (float) ((dbTop - juce::jlimit (dbBottom, dbTop, db)) / (dbTop - dbBottom)); };

    g.setColour (col::outline.withAlpha (0.4f));
    g.drawHorizontalLine (juce::roundToInt (yOf (0.0)), r.getX(), r.getRight());
    g.setFont (font (9.5f));
    for (double f : { 100.0, 1000.0, 10000.0 })
    {
        g.setColour (col::outline.withAlpha (0.3f));
        g.drawVerticalLine (juce::roundToInt (xOf (f)), r.getY(), r.getBottom());
        g.setColour (col::textDim.withAlpha (0.7f));
        g.drawText (f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f), juce::Rectangle<float> (xOf (f) + 2.0f, r.getBottom() - 11.0f, 30.0f, 11.0f),
                    juce::Justification::centredLeft);
    }
    const int n = juce::jmax (96, (int) r.getWidth());
    juce::Path p;
    float yCut = yOf (0.0);
    for (int i = 0; i <= n; ++i)
    {
        const double f = fMin * std::pow (fMax / fMin, (double) i / n);
        const cplx x (0.0, f / cutoff);
        cplx h = stage (x, k1);
        if (twoStages) h *= stage (x, k2);
        const double db = 20.0 * std::log10 (std::max (1.0e-9, std::abs (h) * s.preGain * s.postGain));
        const juce::Point<float> pt (r.getX() + r.getWidth() * (float) i / (float) n, yOf (db));
        if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
    }
    {
        const cplx x (0.0, 1.0);
        cplx h = stage (x, k1);
        if (twoStages) h *= stage (x, k2);
        yCut = yOf (20.0 * std::log10 (std::max (1.0e-9, std::abs (h) * s.preGain * s.postGain)));
    }
    if (mode == 5 || mode == 6) yCut = yOf (20.0 * std::log10 ((double) s.preGain * s.postGain)); // notch: the response at the cutoff is zero; keep the dot on the pass level

    juce::Path fill (p);
    fill.lineTo (r.getRight(), r.getBottom());
    fill.lineTo (r.getX(), r.getBottom());
    fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (tok.accent.withAlpha (0.28f), 0.0f, r.getY(), tok.accent.withAlpha (0.02f), 0.0f, r.getBottom(), false));
    g.fillPath (fill);
    g.setColour (tok.accent);
    g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const juce::Point<float> dot (xOf (cutoff), juce::jlimit (r.getY() + 5.0f, r.getBottom() - 5.0f, yCut));
    g.setColour (col::bg);
    g.fillEllipse (juce::Rectangle<float> (11.0f, 11.0f).withCentre (dot));
    g.setColour (dragging ? col::text : tok.accent);
    g.drawEllipse (juce::Rectangle<float> (10.0f, 10.0f).withCentre (dot), 2.0f);
    static const char* const modes[] = { "LP 12", "LP 24", "HP 12", "HP 24", "BP 12", "Notch 12", "Notch 24" };
    caption (g, bounds, juce::String (modes[mode]) + "   " + (cutoff >= 1000.0 ? juce::String (cutoff / 1000.0, 2) + " kHz" : juce::String (juce::roundToInt (cutoff)) + " Hz"));
}

void FilterCurve::mouseDown (const juce::MouseEvent&)
{
    dragging = true;
    for (const char* n : { "filter.cutoff", "filter.resonance" })
        if (auto* p = state.getParameter (prefix + n)) p->beginChangeGesture();
    // relative drag from the current values (a click does not jump)
    startCutoff = std::log (juce::jlimit (fMin, fMax, (double) watcher.get (prefix + "filter.cutoff")) / fMin) / std::log (fMax / fMin);
    startResonance = watcher.get (prefix + "filter.resonance") / 100.0f;
    repaint();
}

void FilterCurve::mouseDrag (const juce::MouseEvent& e)
{
    const auto r = plotArea();
    const double t = juce::jlimit (0.0, 1.0, startCutoff + (double) e.getDistanceFromDragStartX() / r.getWidth());
    if (auto* p = state.getParameter (prefix + "filter.cutoff")) setParam (p, p->convertTo0to1 ((float) (fMin * std::pow (fMax / fMin, t))));
    if (auto* p = state.getParameter (prefix + "filter.resonance"))
        setParam (p, p->convertTo0to1 (100.0f * juce::jlimit (0.0f, 1.0f, startResonance - (float) e.getDistanceFromDragStartY() / r.getHeight())));
}

void FilterCurve::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
    for (const char* n : { "filter.cutoff", "filter.resonance" })
        if (auto* p = state.getParameter (prefix + n)) p->endChangeGesture();
    repaint();
}
} // namespace ui
