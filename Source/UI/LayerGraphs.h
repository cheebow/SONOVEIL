// Graphs of the LAYERS page (Phase 7 UI polish): what the knobs do, drawn from the same formulas as the
// engine. Every graph reads the parameters directly and repaints only when one of them changes.
//   EnvelopeGraph  ADSR (with the attack curve) of an Amp / Filter envelope or an FM operator; draggable
//   OscView        the selected layer's oscillator: VA / FM waveform, wavetable frames, noise spectrum,
//                  additive partials
//   AlgoView       FM algorithm: operators, modulation paths, feedback, carriers to the output; click = select
//   FilterCurve    magnitude response of the layer filter; drag = cutoff (x) and resonance (y)
// Style and interaction follow FMLUME's operator graphs (docs/REUSE_LOG.md).
#pragma once
#include "UI/Common/Widgets.h"

#include <functional>

namespace ui
{
// Repaints a component when any of the watched parameter values changes (polled at 20 Hz on the
// message thread; never touches the audio thread).
class ParamWatch : private juce::Timer
{
public:
    ParamWatch (juce::Component& owner, juce::AudioProcessorValueTreeState& apvts);
    void watch (const juce::String& id);
    void clear() { values.clear(); last.clear(); }
    float get (const juce::String& id) const;

private:
    void timerCallback() override;
    juce::Component& owner;
    juce::AudioProcessorValueTreeState& state;
    std::vector<std::atomic<float>*> values;
    std::vector<float> last;
};

class EnvelopeGraph final : public juce::Component, public juce::SettableTooltipClient
{
public:
    // base: "layer.a.amp." / "layer.a.fenv." / "layer.b.fm.op2." (attack, decay, sustain, release, and
    // attackCurve when the envelope has one)
    EnvelopeGraph (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, juce::String base, bool partnerColour = false);
    void setBase (const juce::String& base);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    juce::RangedAudioParameter* param (const char* name) const;
    int handleAt (juce::Point<float>) const;
    juce::Rectangle<float> plotArea() const;
    juce::AudioProcessorValueTreeState& state;
    const ThemeTokens& tok;
    juce::String base;
    bool partner;
    ParamWatch watcher;
    std::array<juce::Point<float>, 3> handles {};
    int dragging = -1, hover = -1;
};

class OscView final : public juce::Component
{
public:
    OscView (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, juce::String layerPrefix);
    void paint (juce::Graphics&) override;
    bool compact = false; // thumbnail (layer cards): no caption, no axis labels, current frame only

private:
    float v (const char* name) const;
    void paintVa (juce::Graphics&, juce::Rectangle<float>);
    void paintFm (juce::Graphics&, juce::Rectangle<float>);
    void paintWavetable (juce::Graphics&, juce::Rectangle<float>);
    void paintNoise (juce::Graphics&, juce::Rectangle<float>);
    void paintAdditive (juce::Graphics&, juce::Rectangle<float>);
    void strokeWave (juce::Graphics&, juce::Rectangle<float>, const std::vector<float>&, juce::Colour, juce::Colour, float thickness);
    const ThemeTokens& tok;
    juce::String prefix;
    ParamWatch watcher;
};

class AlgoView final : public juce::Component, public juce::SettableTooltipClient
{
public:
    AlgoView (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, juce::String layerPrefix);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    int selected = 1;                    // operator 1..4
    std::function<void (int)> onSelect;  // called with the clicked operator

    // The five algorithms of the engine (Engine.cpp fmUnison): who modulates whom.
    struct Topology
    {
        int used;                        // operators in use (1..n)
        std::vector<std::pair<int, int>> edges; // modulator -> target
        std::vector<int> feedback, carriers;
    };
    static const Topology& topology (int algorithm);
    static constexpr int numAlgorithms = 5;
    // grid cell (column, row; row 0 = top) of operator 1..4 in the diagram; column < 0: not used
    static const float (*cells (int algorithm))[2];

private:
    std::array<juce::Rectangle<float>, 4> layout (int algorithm, juce::Rectangle<float> area) const;
    int opAt (juce::Point<float>) const;
    const ThemeTokens& tok;
    juce::String prefix;
    ParamWatch watcher;
    std::array<juce::Rectangle<float>, 4> boxes {};
    int hover = -1;
};

// The FM algorithms as small diagrams in a row: click one to choose it (the layer's fm.algorithm).
class AlgoPicker final : public juce::Component, public juce::SettableTooltipClient
{
public:
    AlgoPicker (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, juce::String layerPrefix);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    juce::Rectangle<float> cell (int algorithm) const;

private:
    const ThemeTokens& tok;
    juce::RangedAudioParameter* param = nullptr;
    juce::String id;
    ParamWatch watcher;
    int hover = -1;
};

class FilterCurve final : public juce::Component, public juce::SettableTooltipClient
{
public:
    FilterCurve (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, juce::String layerPrefix);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> plotArea() const;
    juce::AudioProcessorValueTreeState& state;
    const ThemeTokens& tok;
    juce::String prefix;
    ParamWatch watcher;
    bool dragging = false;
    double startCutoff = 0.0; // 0..1 on the log axis
    float startResonance = 0.0f;
};
} // namespace ui
