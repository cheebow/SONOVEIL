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
}
} // namespace ui
