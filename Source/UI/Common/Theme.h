// Series look shared by POLYBRISK / FMLUME / SONOVEIL: the CheebowAudioKit UI (CheebowAudioKit::juce_ui,
// namespace cheebow::audio::ui) with SONOVEIL's tokens (stage 6E-1, docs/DECISIONS.md D-079). The Kit's Theme,
// LookAndFeel and paintPanel were extracted from this file (originally FMLUME's); SONOVEIL keeps here only what is
// its own:
//   - the tokens (rose quartz -> lilac, D-008) and the provisional logo mark (D-013),
//   - the modulation ring on knobs (SPEC 9.2): SeriesLookAndFeel derives from the Kit's LookAndFeel and adds it.
// The names the pages use (col::, ThemeTokens, font, paintPanel, panelContent, kPanelHeader) stay, so the pages
// are unchanged; they now refer to the Kit.
#pragma once
#include <cheebow/audio/ui/Theme.h>

#include <juce_gui_basics/juce_gui_basics.h>

namespace ui
{
namespace kit = cheebow::audio::ui;

// Series chassis palette = the Kit theme's defaults. Tests/UiKitTests.cpp checks that the two stay the same.
namespace col
{
const juce::Colour bg { 0xff12131c };
const juce::Colour panel { 0xff1b1d2b };
const juce::Colour panelHi { 0xff262940 };
const juce::Colour outline { 0xff34385a };
const juce::Colour text { 0xffe8e9f3 };
const juce::Colour textDim { 0xff9a9db8 };
const juce::Colour good { 0xff5fe0a0 };
const juce::Colour bad { 0xffff5470 };
const juce::Colour warn { 0xffffd23c };
const juce::Colour onAccent { 0xff0d0e17 }; // text on an accent-filled button
const juce::Colour devTag { 0xffff6a3c };   // DEV tag (series: orange, as in FMLUME)
} // namespace col

// The product tokens are the Kit's Theme (productName, accent, accentPartner and the series values).
using ThemeTokens = kit::Theme;

// SONOVEIL tokens: rose quartz #EBA2B8 -> lilac #C9A6E6 (docs/DECISIONS.md D-008).
// Chosen to differ from POLYBRISK (orange) and FMLUME (cyan -> violet).
const ThemeTokens& sonoveilTokens();
// Snapshot / colour-review tool only (Tests --palettes). Must be called before any editor exists.
void previewOverrideAccent (juce::Colour accent, juce::Colour partner);

// Logo mark on the series' rounded tile. SONOVEIL has no final artwork yet: this provisional mark
// (three soft veil curves in the accent gradient) is drawn in code (docs/DECISIONS.md D-013).
void drawLogoMark (juce::Graphics& g, juce::Rectangle<float> area, const ThemeTokens& tokens);

using kit::font;
using kit::paintPanel;
using kit::panelContent;
inline constexpr int kPanelHeader = kit::panelHeaderHeight;

// The Kit's series LookAndFeel plus SONOVEIL's modulation ring: a thin outer ring from base + modLo to base + modHi
// (the slider properties "modLo" / "modHi", set by HostKnob::refreshModulation); the per-note (Poly) part as a second
// arc ("modPolyLo" / "modPolyHi") and the live value as a dot ("modLive", normalised; D-090).
class SeriesLookAndFeel final : public kit::LookAndFeel
{
public:
    explicit SeriesLookAndFeel (const ThemeTokens& tokens) : kit::LookAndFeel (tokens) {}
    const ThemeTokens& tokens() const noexcept { return theme(); }

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
};
} // namespace ui
