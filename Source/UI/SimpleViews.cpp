#include "UI/SimpleViews.h"

#include <cmath>

namespace ui
{
namespace
{
const char* const engineNames[] = { "VA", "FM", "WT", "Noise", "Add" }; // short: the chip also holds ARP / GATE
}

SoundView::SoundView (SonoveilAudioProcessor& processor, const ThemeTokens& tokens) : proc (processor), tok (tokens)
{
    setTooltip ("The sound as it plays: left-right is the stereo spread (a mono sound is a vertical line), "
                "up-down follows the waveform. Click a layer below to edit it.");
    // always ticking: a parent's visibility change (Simple / Advanced, the window opening) does not
    // reach this component, so tick() itself skips the work while it is not on screen
    startTimerHz (30);
}

float SoundView::value (const juce::String& id) const
{
    auto* v = proc.apvts.getRawParameterValue (id);
    return v != nullptr ? v->load() : 0.0f;
}

void SoundView::setInfo (const juce::String& firstLine, const juce::String& secondLine)
{
    info1 = firstLine;
    info2 = secondLine;
    repaint();
}

void SoundView::visibilityChanged() {}

void SoundView::timerCallback()
{
    if (isShowing()) tick();
}

void SoundView::tick()
{
    newest = (newest + 1) % frames;
    auto& m = proc.spaceMeter;
    trailCount[(size_t) newest] = m.readPoints (trail[(size_t) newest].data(), perFrame);
    silent = m.isSilent();
    // level and spread of this frame: mid / side power of the points
    double mid = 0.0, side = 0.0, peak = 0.0;
    for (int i = 0; i < trailCount[(size_t) newest]; ++i)
    {
        const auto p = trail[(size_t) newest][(size_t) i];
        const double mm = 0.5 * (p.l + p.r), ss = 0.5 * (p.l - p.r);
        mid += mm * mm;
        side += ss * ss;
        peak = std::max ({ peak, std::abs ((double) p.l), std::abs ((double) p.r) });
    }
    const int n = juce::jmax (1, trailCount[(size_t) newest]);
    const float rms = (float) std::sqrt ((mid + side) / n);
    const float sp = (mid + side) > 1.0e-12 ? (float) std::sqrt (side / (mid + side)) : 0.0f;
    level += ((silent ? 0.0f : juce::jlimit (0.0f, 1.0f, rms * 4.0f)) - level) * 0.15f;
    spread += (sp - spread) * 0.1f;
    // the picture keeps a readable size for quiet and loud sounds alike (slow auto-scale)
    if (peak > 1.0e-4) scale += ((float) (0.9 / peak) - scale) * (0.9 / peak < scale ? 0.3f : 0.03f);
    scale = juce::jlimit (1.0f, 200.0f, scale);
    phase += 0.02f;
    // silent and settled: the idle glow only breathes slowly, 5 repaints a second are enough
    const bool idle = silent && level < 0.005f;
    if (! idle || ++idleTicks >= 6) { idleTicks = 0; repaint(); }
}

juce::Rectangle<float> SoundView::chipsArea() const { return getLocalBounds().toFloat().removeFromBottom (40.0f); }

juce::Rectangle<float> SoundView::chip (int layer) const
{
    auto r = chipsArea().reduced (0.0f, 3.0f);
    const float w = (r.getWidth() - 18.0f) / 4.0f;
    return { r.getX() + (float) layer * (w + 6.0f), r.getY(), w, r.getHeight() };
}

void SoundView::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    auto stage = b.withTrimmedBottom (46.0f);
    // background: a dark room with a soft floor light
    g.setColour (col::bg);
    g.fillRoundedRectangle (stage, 8.0f);
    const auto c = stage.getCentre().translated (0.0f, 8.0f);
    const float w = stage.getWidth(), h = stage.getHeight();

    // the glow: size from the level, width from the stereo spread
    const float idle = 0.06f + 0.02f * std::sin (phase);
    const float glow = juce::jmax (idle, level);
    const float gw = w * (0.12f + 0.38f * spread + 0.1f * glow), gh = h * (0.18f + 0.3f * glow);
    for (int i = 3; i >= 1; --i)
    {
        const float k = (float) i / 3.0f;
        g.setGradientFill (juce::ColourGradient (tok.accent.withAlpha (juce::jmin (0.5f, 0.3f * glow / k)), c, tok.accentPartner.withAlpha (0.0f), c.translated (gw * k, 0.0f), true));
        g.fillEllipse (juce::Rectangle<float> (gw * 2.0f * k, gh * 2.0f * k).withCentre (c));
    }
    // the points: older frames fainter
    for (int age = frames - 1; age >= 0; --age)
    {
        const int f = (newest - age + frames) % frames;
        const float alpha = (0.55f - 0.12f * (float) age) * juce::jmin (1.0f, 0.3f + glow * 2.0f);
        g.setColour ((age == 0 ? tok.accent.interpolatedWith (col::text, 0.35f) : tok.accent).withAlpha (alpha));
        for (int i = 0; i < trailCount[(size_t) f]; ++i)
        {
            const auto p = trail[(size_t) f][(size_t) i];
            const float x = c.x + 0.5f * (p.r - p.l) * scale * w * 0.42f, y = c.y - 0.5f * (p.l + p.r) * scale * h * 0.4f;
            if (stage.contains (x, y)) g.fillRect (x - 0.9f, y - 0.9f, 1.8f, 1.8f);
        }
    }
    g.setColour (col::outline.withAlpha (0.4f));
    g.drawRoundedRectangle (stage.reduced (0.5f), 8.0f, 1.0f);
    // info lines (tags / family / status, and the description)
    g.setColour (col::textDim);
    g.setFont (font (12.0f));
    g.drawText (info1, stage.reduced (12.0f, 8.0f).removeFromTop (16.0f), juce::Justification::centredLeft);
    g.setColour (col::textDim.withAlpha (0.8f));
    g.setFont (font (11.5f));
    g.drawFittedText (info2, stage.reduced (12.0f, 8.0f).withTrimmedTop (18.0f).removeFromTop (30.0f).toNearestInt(), juce::Justification::topLeft, 2);
    if (silent && level < 0.02f)
    {
        g.setColour (col::textDim.withAlpha (0.5f));
        g.setFont (font (12.0f));
        g.drawText ("play a chord", stage.withTrimmedTop (h * 0.55f).withHeight (20.0f), juce::Justification::centred);
    }
    g.setColour (col::textDim.withAlpha (0.45f));
    g.setFont (font (10.0f));
    g.drawText ("L", stage.reduced (10.0f, 6.0f).removeFromBottom (14.0f), juce::Justification::centredLeft);
    g.drawText ("R", stage.reduced (10.0f, 6.0f).removeFromBottom (14.0f), juce::Justification::centredRight);

    // layer chips
    for (int l = 0; l < 4; ++l)
    {
        const juce::String p = juce::String ("layer.") + (char) ('a' + l) + ".";
        const bool on = value (p + "enabled") >= 0.5f;
        const auto r = chip (l);
        g.setColour (hoverChip == l ? col::panelHi.brighter (0.1f) : col::panelHi);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour ((l % 2 == 0 ? tok.accent : tok.accentPartner).withAlpha (on ? 0.9f : 0.25f));
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, on ? 1.4f : 1.0f);
        auto t = r.reduced (8.0f, 3.0f);
        g.setColour (on ? col::text : col::textDim.withAlpha (0.6f));
        g.setFont (font (13.0f, true));
        g.drawText (juce::String::charToString ((juce::juce_wchar) ('A' + l)), t.removeFromLeft (14.0f), juce::Justification::centredLeft);
        const int engine = juce::jlimit (0, 4, juce::roundToInt (value (p + "engine")));
        g.setFont (font (11.5f));
        auto top = t.removeFromTop (t.getHeight() * 0.55f);
        juce::String badge;
        if (value (p + "arp.enabled") >= 0.5f) badge << "ARP ";
        if (value (p + "gate.enabled") >= 0.5f) badge << "GATE";
        g.drawText (on ? juce::String (engineNames[engine]) : juce::String (engineNames[engine]) + "  off", top, juce::Justification::centredLeft);
        if (badge.isNotEmpty() && on)
        {
            g.setColour (tok.accentPartner);
            g.setFont (font (9.5f, true));
            g.drawText (badge.trim(), top, juce::Justification::centredRight);
        }
        // level bar (-60 .. +6 dB)
        const float lv = juce::jlimit (0.0f, 1.0f, (value (p + "level") + 60.0f) / 66.0f);
        auto bar = t.reduced (0.0f, t.getHeight() * 0.3f);
        g.setColour (col::outline.withAlpha (0.5f));
        g.fillRoundedRectangle (bar, 2.0f);
        g.setColour ((l % 2 == 0 ? tok.accent : tok.accentPartner).withAlpha (on ? 0.9f : 0.3f));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * lv), 2.0f);
    }
}

void SoundView::mouseMove (const juce::MouseEvent& e)
{
    int h = -1;
    for (int l = 0; l < 4; ++l) if (chip (l).contains (e.position)) h = l;
    if (h != hoverChip)
    {
        hoverChip = h;
        setMouseCursor (h >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
}

void SoundView::mouseExit (const juce::MouseEvent&)
{
    if (hoverChip >= 0) { hoverChip = -1; repaint(); }
}

void SoundView::mouseDown (const juce::MouseEvent& e)
{
    for (int l = 0; l < 4; ++l)
        if (chip (l).contains (e.position) && onLayerClicked) onLayerClicked (l);
}
} // namespace ui
