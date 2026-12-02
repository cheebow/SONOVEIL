// Series header. Layout and drawing follow FMLUME Source/UI/Common/Header.{h,cpp} (commit d8359369,
// "same header as POLYBRISK"): logo mark + wordmark (+ DEV tag), preset stepper + name, Save,
// SIMPLE / ADVANCED, OUT slider with a slim stereo meter and LIMIT indicator.
// Phase 1: < > step through the factory presets and the name opens a preset menu (the series opens
// its browser here; SONOVEIL's browser is Phase 2). Save is disabled until user presets exist.
// OUT is the real master.outputGainDb parameter.
#pragma once
#include "UI/Common/Widgets.h"

namespace ui
{
class Header final : public juce::Component
{
public:
    Header (juce::AudioProcessorValueTreeState& apvts, const juce::String& outputGainId, const ThemeTokens& tokens, bool devBuild);
    void paint (juce::Graphics&) override;
    void resized() override;

    void setPresetName (const juce::String& name) { presetName = name; repaint (nameArea); }
    void setDirty (bool d) { if (d != dirty) { dirty = d; repaint (nameArea); } } // " *" after the name, as FMLUME
    // Linear peaks since the last call (30 Hz).
    void tick (float peakL, float peakR);
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    juce::Slider& outputSlider() noexcept { return out; } // tests

    std::function<void (int)> onStep;      // -1 / +1
    std::function<void()> onNameClicked;
    std::function<void()> onSave;
    bool browserOpen = false;

    juce::TextButton simpleBtn { "SIMPLE" }, advancedBtn { "ADVANCED" };
    static constexpr int height = 54;

private:
    const ThemeTokens& tok;
    const bool dev;
    juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    SeriesSlider out;
    std::unique_ptr<juce::SliderParameterAttachment> outAttachment;
    juce::String presetName { "Init" };
    bool dirty = false;
    bool overName = false;
    float peak[2] {};
    juce::Rectangle<int> logoArea, nameArea, outLabelArea, outValueArea, meterArea;
};
} // namespace ui
