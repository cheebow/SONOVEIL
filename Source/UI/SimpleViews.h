// Simple page pictures (Phase 7 UI redesign, docs/UI_REDESIGN.md).
//   SoundView   the sound as it plays: the output's stereo picture as a cloud of light (left-right =
//               the difference of L and R, up-down = their sum, so a mono sound is a vertical line
//               and a wide one spreads sideways), the sound's info lines, and the four layers as
//               chips (engine, level, ARP / GATE; click = open the layer in Advanced)
#pragma once
#include "PluginProcessor.h"
#include "UI/Common/Widgets.h"

namespace ui
{
class SoundView final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    SoundView (SonoveilAudioProcessor& processor, const ThemeTokens& tokens);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void visibilityChanged() override;
    void setInfo (const juce::String& firstLine, const juce::String& secondLine);
    std::function<void (int layer)> onLayerClicked;
    void tick(); // reads the output meter (30 Hz while showing)
    juce::Rectangle<float> chipsArea() const;  // the layer chips, along the bottom

private:
    void timerCallback() override;
    juce::Rectangle<float> chip (int layer) const;
    float value (const juce::String& id) const;
    SonoveilAudioProcessor& proc;
    const ThemeTokens& tok;
    juce::String info1, info2;
    static constexpr int frames = 4, perFrame = 400;
    std::array<std::array<sonoveil::dsp::space::StereoMeter::Point, perFrame>, frames> trail {};
    std::array<int, frames> trailCount {};
    int newest = 0;
    float level = 0.0f, spread = 0.0f, scale = 4.0f, phase = 0.0f;
    bool silent = true;
    int hoverChip = -1, idleTicks = 0;
};
} // namespace ui
