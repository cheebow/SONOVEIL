// Series look shared by POLYBRISK / FMLUME / SONOVEIL.
// Adapted from FMLUME Source/UI/Common/Theme.{h,cpp} (commit d8359369, AGPL-3.0, (c) CHEEBOW);
// see docs/REUSE_LOG.md. Change vs. FMLUME: the product accent is no longer a hard-coded constant
// but injected through ThemeTokens (COMMON_ARCHITECTURE.md: product differences as tokens).
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ui
{
// Series chassis palette (identical in POLYBRISK and FMLUME).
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

// Product-specific tokens. Only these differ between the products of the series.
struct ThemeTokens
{
    juce::String productName;
    juce::Colour accent;        // hero colour
    juce::Colour accentPartner; // gradient partner of the hero colour
};

// SONOVEIL tokens: rose quartz #EBA2B8 -> lilac #C9A6E6 (docs/DECISIONS.md D-008).
// Chosen to differ from POLYBRISK (orange) and FMLUME (cyan -> violet).
const ThemeTokens& sonoveilTokens();
// Snapshot / colour-review tool only (Tests --palettes). Must be called before any editor exists.
void previewOverrideAccent (juce::Colour accent, juce::Colour partner);

// Logo mark on the series' rounded tile. SONOVEIL has no final artwork yet: this provisional mark
// (three soft veil curves in the accent gradient) is drawn in code (docs/DECISIONS.md D-013).
void drawLogoMark (juce::Graphics& g, juce::Rectangle<float> area, const ThemeTokens& tokens);

inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

class SeriesLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    explicit SeriesLookAndFeel (const ThemeTokens& tokens);
    const ThemeTokens& tokens() const noexcept { return tok; }

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override { return font (juce::jmin (13.0f, (float) h * 0.6f), true); }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (13.0f); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
    juce::Font getPopupMenuFont() override { return font (13.5f); }
    void drawTabButton (juce::TabBarButton&, juce::Graphics&, bool over, bool down) override;
    int getTabButtonBestWidth (juce::TabBarButton&, int) override;

private:
    ThemeTokens tok;
};

// Rounded panel with the series' section header (accent bar + bold caps title).
void paintPanel (juce::Graphics& g, juce::Rectangle<int> area, const ThemeTokens& tokens, const juce::String& title = {});
constexpr int kPanelHeader = 26;
inline juce::Rectangle<int> panelContent (juce::Rectangle<int> area, int padX, int padY, int headerTrim = 4)
{
    return area.reduced (padX, padY).withTrimmedTop (kPanelHeader - headerTrim);
}
} // namespace ui
