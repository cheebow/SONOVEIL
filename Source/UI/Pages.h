// SONOVEIL pages, laid out like FMLUME's Simple page (panels with series section headers):
//   MACROS (sound macros 1-4, large) | MORE MACROS (5-8)
//   FX (FX macros 1-8)
//   info line (preset category | tags - description), as in POLYBRISK / FMLUME
// All 16 macros and the XY axes are real host parameters. One that moves nothing in the current sound
// (no enabled route: mod::sourceInUse) is shown dimmed; a click on it opens Advanced > MACROS. The grip at a macro's
// dial drags the macro onto a knob (another macro here, D-090); the Matrix itself stays in Advanced.
#pragma once
#include "UI/AdvancedPages.h"
#include "UI/ModAssign.h"
#include "UI/FxPage.h"
#include "UI/ModPage.h"
#include "UI/SpacePage.h"
#include "UI/SimpleViews.h"
#include "PluginProcessor.h"
#include "Presets/PresetLibrary.h"
#include "UI/Common/Widgets.h"

namespace ui
{
class SimplePage final : public juce::Component
{
public:
    SimplePage (SonoveilAudioProcessor& processor, const ThemeTokens& tokens);
    SpacePresetBox space;  // Space preset access from Simple (SPEC §11)
    SpacePresetBox motion; // Motion preset access from Simple (SPEC §11, Phase 4B)
    SpacePresetBox fx;     // FX preset access from Simple (SPEC §8 / §11, Phase 5-8)
    void paint (juce::Graphics&) override;
    void resized() override;

    void setInfo (const juce::String& firstLine, const juce::String& secondLine);
    // Macro captions and XY axis names of the current sound (empty = default names).
    void setNames (const sonoveil::presets::Preset& preset);
    // Dims the macros / XY pads no enabled route uses (after the routes changed).
    void refreshAssigned (const std::vector<sonoveil::mod::Route>& routes);
    void refreshGrips(); // the macros' names in the grips' tooltips
    std::function<void (int source)> onAssignRequested; // a click on a dimmed control: mod source index

private:
    const ThemeTokens& tok;
    std::vector<std::unique_ptr<HostKnob>> soundKnobs, fxKnobs;
    std::vector<std::unique_ptr<SourceGrip>> grips; // drag a macro onto a knob (D-090): one per macro, at its dial
    std::unique_ptr<XYPad> xy1, xy2;
    juce::Rectangle<int> soundArea, macroArea, fxArea, xyArea;
    int dividerY = 0;

public:
    SoundView sound; // the sound as it plays, its info and its layers (Phase 7 UI)
};

class AdvancedPage final : public juce::Component
{
public:
    AdvancedPage (SonoveilAudioProcessor& processor, const ThemeTokens& tokens, std::function<juce::String()> routesText);
    void resized() override;
    void refresh(); // UI timer: engine choice / routes may change from presets or the host
    juce::TabbedComponent tabs { juce::TabbedButtonBar::TabsAtTop };
    void showSourceInMacros (int source);
    // Route `index` on its page, marked: in MACROS (preferMacros: a macro / XY / played source) or MODULATION > Matrix.
    void showRoute (int index, bool preferMacros);

private:
    const ThemeTokens& tok;
    LayersPage* layers = nullptr;

public:
    ModPage* modulation = nullptr;   // MODULATION tab (Phase 4B)
    MotionPage* motionPage = nullptr; // MOTION tab (Phase 4B)
    SourceBar sourceBar;             // the source chips at the right of the tab row (every tab has knobs to drop on)
    SpacePage* space = nullptr;
    FxPage* fx = nullptr;         // owned by the tabs

public:
    AssignPage* assign = nullptr;
};
} // namespace ui
