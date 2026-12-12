#include "UI/Common/Theme.h"

// The series drawing is the Kit's (cheebow::audio::ui::LookAndFeel). Here: SONOVEIL's tokens, logo mark and
// modulation ring (see Theme.h / docs/REUSE_LOG.md).

namespace ui
{
void drawLogoMark (juce::Graphics& g, juce::Rectangle<float> area, const ThemeTokens& tok)
{
    // Tile as in FMLUME's drawLogoMark; the curves are SONOVEIL's own (provisional).
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const auto box = area.withSizeKeepingCentre (size, size);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2d4a), box.getX(), box.getY(), col::bg, box.getRight(), box.getBottom(), false));
    g.fillRoundedRectangle (box, size * 0.22f);
    const auto inner = box.reduced (size * 0.17f);
    const auto stroke = juce::PathStrokeType (size * 0.05f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    for (int i = 0; i < 3; ++i)
    {
        // a gently sagging veil line; lower lines sag more and fade
        const float y = inner.getY() + inner.getHeight() * (0.28f + 0.24f * (float) i);
        const float sag = size * (0.06f + 0.05f * (float) i);
        juce::Path p;
        p.startNewSubPath (inner.getX(), y);
        p.cubicTo (inner.getX() + inner.getWidth() * 0.3f, y + sag, inner.getX() + inner.getWidth() * 0.7f, y + sag, inner.getRight(), y);
        g.setGradientFill (juce::ColourGradient (tok.accent.withAlpha (1.0f - 0.25f * (float) i), inner.getX(), 0.0f,
                                                 tok.accentPartner.withAlpha (1.0f - 0.25f * (float) i), inner.getRight(), 0.0f, false));
        g.strokePath (p, stroke);
    }
}

namespace
{
ThemeTokens& sonoveilTokenStorage()
{
    static ThemeTokens t = kit::Theme::series ("SONOVEIL", juce::Colour (0xffeba2b8), juce::Colour (0xffc9a6e6)); // rose quartz -> lilac (D-008)
    return t;
}
} // namespace

const ThemeTokens& sonoveilTokens() { return sonoveilTokenStorage(); }

void previewOverrideAccent (juce::Colour accent, juce::Colour partner)
{
    sonoveilTokenStorage().accent = accent;
    sonoveilTokenStorage().accentGradientStart = accent;
    sonoveilTokenStorage().accentPartner = partner;
}

void SeriesLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider& s)
{
    kit::LookAndFeel::drawRotarySlider (g, x, y, w, h, pos, startAngle, endAngle, s);

    // Modulation range (SPEC 9.2): a thin outer ring from base + lo to base + hi, outside the dial (same geometry as before
    // the Kit: radius + 2.5 px, 2 px wide).
    if (! s.getProperties().contains ("modLo")) return;
    const auto& tok = theme();
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float alpha = s.isEnabled() ? 1.0f : tok.disabledAlpha;
    const float lo = juce::jlimit (0.0f, 1.0f, pos + (float) s.getProperties()["modLo"]);
    const float hi = juce::jlimit (0.0f, 1.0f, pos + (float) s.getProperties()["modHi"]);
    juce::Path ring;
    const float rr = radius + 2.5f;
    ring.addCentredArc (centre.x, centre.y, rr, rr, 0.0f, startAngle + lo * (endAngle - startAngle), startAngle + hi * (endAngle - startAngle), true);
    g.setColour (tok.accentPartner.withAlpha (0.9f * alpha));
    g.strokePath (ring, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    auto angleAt = [&] (float proportion) { return startAngle + juce::jlimit (0.0f, 1.0f, proportion) * (endAngle - startAngle); };
    // the part that moves each note on its own (Poly routes, D-090): a second arc just outside, in the accent
    if (s.getProperties().contains ("modPolyLo"))
    {
        const float plo = pos + (float) s.getProperties()["modPolyLo"], phi = pos + (float) s.getProperties()["modPolyHi"];
        juce::Path poly;
        const float pr = radius + 5.5f;
        poly.addCentredArc (centre.x, centre.y, pr, pr, 0.0f, angleAt (plo), juce::jmax (angleAt (phi), angleAt (plo) + 0.02f), true);
        g.setColour (tok.accent.withAlpha (0.85f * alpha));
        g.strokePath (poly, juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    // the value sounding now (read from the audio thread: knob + every route, PS-002 R20 / R21)
    if (s.getProperties().contains ("modLive"))
    {
        const float a = angleAt ((float) s.getProperties()["modLive"]) - juce::MathConstants<float>::halfPi;
        const juce::Point<float> dot { centre.x + rr * std::cos (a), centre.y + rr * std::sin (a) };
        // a small filled dot (not a handle: the handles, PS-002 R31, are larger rings drawn by HostKnob)
        // with a rim of the background, so that it shows on the arc and on a handle (PS-002 R20)
        const auto box = juce::Rectangle<float> (4.4f, 4.4f).withCentre (dot);
        g.setColour (col::bg);
        g.fillEllipse (box.expanded (1.0f));
        g.setColour (col::text.withAlpha (alpha));
        g.fillEllipse (box);
    }
}
} // namespace ui
