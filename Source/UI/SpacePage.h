// SONOVEIL — SPACE page (SPEC §7, §11; UI_GUIDELINES: width / distance / floating, meters; 2ch only,
// no 3D display: Elevation is shown as Grounded <-> Floating, Width and Depth independently).
//   Space preset box (also on the Simple page) | MONO listening
//   STAGE (drag the sound and the layers; the Global values as small knobs below) | METERS
//   BANDS (band view: crossovers and band widths draggable; the selected band's controls)
//   (The per-layer Pan / Width / Depth / Elevation / Diffusion are on LAYERS > LAYER; Phase 7 UI.)
// Every control is a real host parameter; the meters read the processor's lock-free snapshots.
#pragma once

#include "PluginProcessor.h"
#include "UI/AdvancedPages.h"
#include "UI/Common/Widgets.h"

namespace ui
{
// Lists the factory and user Space presets; loading one changes only space.* (D-031), with undo.
// Also used for Motion presets and whole-FX presets (kind fx: with the "+ Mod" switch, D-054).
class SpacePresetBox final : public juce::Component, public juce::SettableTooltipClient
{
public:
    SpacePresetBox (SonoveilAudioProcessor& processor, const ThemeTokens& tokens, bool withCaption,
                    sonoveil::presets::Kind kind = sonoveil::presets::Kind::space);
    void resized() override;
    void refresh(); // shows the current Space preset name (call from a UI timer)
    std::function<void (const juce::String&, bool)> onStatus;

private:
    void rebuild();
    SonoveilAudioProcessor& proc;
    sonoveil::presets::Kind kind;
    juce::ComboBox combo;
    juce::Label caption;
    juce::ToggleButton applyMod { "+ Mod" }; // FX: apply the preset's macro assignments / modulation (D-054)
    std::vector<sonoveil::presets::Preset> items;
    juce::String shown = "?";
    static constexpr int soundOwnId = 100000; // the "Sound's own ..." item
    juce::String ownName() const;
};

// Frequency ruler 20 Hz - 20 kHz with the four bands: height = effective width, flat = mono.
// Crossovers draggable (Alt-click = default); click a band to select it, drag it up / down to set its
// width (Phase 7 UI: direct editing instead of a knob per band).
class BandView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    BandView (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    int selected = 0;                    // band 0..3
    std::function<void (int)> onSelect;

private:
    float xOf (float hz) const;
    float hzOf (float x) const;
    int bandAt (float x) const;
    const ThemeTokens& tok;
    juce::AudioProcessorValueTreeState& state;
    std::array<juce::RangedAudioParameter*, 3> xover {};
    int dragging = -1;          // crossover 0..2
    int widthDrag = -1;         // band whose width is being dragged
    float widthStart = 0.0f;
    double seen = -1.0; // signature of the values last painted
public:
    void tick(); // UI timer: repaints when a value it shows has changed
private:
};

// The stage (Phase 7 UI): left-right = stereo width, bottom-top = near-far. The sound is a soft cloud:
// drag its centre (pan, depth) or its edges (width); Diffusion blurs it, Elevation lifts it (glow above)
// or grounds it (shadow below), Size draws the room, Motion makes it drift. Layers A-D are dots at their
// own pan and depth, draggable. Plain stereo: an impression, not a 3D position (SPEC §7).
class StageView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    StageView (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void tick(); // UI timer: drift animation

private:
    enum Target { none = -1, centre = 0, leftEdge, rightEdge, layerA, layerB, layerC, layerD };
    struct Geometry
    {
        juce::Rectangle<float> area;
        float cx = 0, cy = 0, halfW = 0, halfH = 0; // the cloud
        std::array<juce::Point<float>, 4> layers {};
        std::array<bool, 4> layerOn {};
    };
    Geometry geometry() const;
    float xOfPan (float pan) const;
    float yOfDepth (float depth) const;
    int targetAt (juce::Point<float>) const;
    void begin (std::initializer_list<const char*> ids);
    void set (const juce::String& id, float physical);
    juce::AudioProcessorValueTreeState& state;
    const ThemeTokens& tok;
    int hover = none, dragging = none;
    std::vector<juce::RangedAudioParameter*> gesture;
    float phase = 0.0f;
    float startPan = 0.0f, startDepth = 0.0f; // values when the drag started (drags are relative)
    float startWidth = 0.0f;
    double seen = -1.0; // signature of the values last painted
};

// Vectorscope (mid up, side across), correlation bar and L/R peaks with a mono-compatibility hint.
class SpaceMeterView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    SpaceMeterView (SonoveilAudioProcessor& processor, const ThemeTokens& tokens);
    void paint (juce::Graphics&) override;
    void tick(); // UI timer

private:
    SonoveilAudioProcessor& proc;
    const ThemeTokens& tok;
    std::array<sonoveil::dsp::space::StereoMeter::Point, 1024> points {};
    int numPoints = 0;
    float corr = 1.0f, peak[2] {}, hold[2] {};
    bool silent = true;
    int negativeFrames = 0;
};

class SpacePage final : public juce::Component, private juce::Timer
{
public:
    SpacePage (SonoveilAudioProcessor& processor, const ThemeTokens& tokens);
    ~SpacePage() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void visibilityChanged() override;
    std::function<void (const juce::String&, bool)> onStatus;
    void refreshNow(); // one UI update (the timer calls it while shown; snapshots call it directly)
    void selectBand (int band); // which band's controls are shown (the view only)

private:
    void timerCallback() override;
    SonoveilAudioProcessor& proc;
    const ThemeTokens& tok;
    SpacePresetBox presets;
    juce::TextButton mono { "MONO" };
    StageView stage;
    ParamSection global;
    std::array<std::unique_ptr<ParamSection>, 4> bandControls; // the selected band's width, gain, mono, solo
    BandView bands;
    SpaceMeterView meter;
    juce::Rectangle<int> stageArea, meterArea, bandArea;
    float seenCrossovers = -1.0f;
};
} // namespace ui
