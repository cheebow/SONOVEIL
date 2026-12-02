// FX slot visualisation (Phase 7 UI, docs/UI_REDESIGN.md): a picture of what the selected effect does,
// drawn from its parameters, with the main values draggable on the picture.
//   Reverbs     direct sound, early reflections, the decaying tail (pre-delay and decay draggable;
//               tone = colour, diffusion = grain; Reverse swells, Freeze holds)
//   Delays      the echoes, L above and R below (first echo: sideways = time, up / down = feedback)
//   EQ          the response curve (Parametric: low / mid / high points; Tilt: pivot and tilt)
//   Dynamics    Compressor / Limiter transfer curve (threshold or ceiling draggable)
//   Texture     saturation transfer curves (drive)
//   Modulation  the LFO moving (rate, depth)
//   the rest  FxVizMore.cpp (stereo width over frequency, filter responses, level over time, ...)
#pragma once
#include "UI/LayerGraphs.h"

#include "Core/FxTypes.h"

namespace ui
{
class FxViz final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    FxViz (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens);
    void setSlot (int slot, int type); // global slot index, FX type (0 = empty)
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void visibilityChanged() override;

    enum class Kind { none, reverb, delay, parametricEq, tiltEq, compressor, limiter, saturation, modulation, special, other };
    static Kind kindOf (int type);
    // Trance Gate / Volume Shaper: the slot's step pattern (FX data, not a parameter)
    std::function<std::array<float, 64>()> patternSource;
    // where the draggable dots are, as of the last paint (for tests)
    std::vector<juce::Point<float>> handlePositions() const
    {
        std::vector<juce::Point<float>> v;
        for (const auto& h : handles) v.push_back (h.pos);
        return v;
    }

private:
    void timerCallback() override;
    void updateTimer();
    std::array<float, 64> lastPattern {};
    int key (const char* k) const;               // index of the type's parameter with this key, or -1
    float get (int k) const;                     // physical value of P(k+1)
    void set (int k, float physical);
    juce::RangedAudioParameter* paramOf (int k) const;
    juce::Rectangle<float> plot() const;
    void paintReverb (juce::Graphics&, juce::Rectangle<float>);
    void paintDelay (juce::Graphics&, juce::Rectangle<float>);
    void paintEq (juce::Graphics&, juce::Rectangle<float>);
    void paintDynamics (juce::Graphics&, juce::Rectangle<float>);
    void paintSaturation (juce::Graphics&, juce::Rectangle<float>);
    void paintModulation (juce::Graphics&, juce::Rectangle<float>);
    void paintOther (juce::Graphics&, juce::Rectangle<float>);
    // FxVizMore.cpp: the other types
    void paintSpecial (juce::Graphics&, juce::Rectangle<float>);
    void paintWidth (juce::Graphics&, juce::Rectangle<float>);
    void paintImagerFan (juce::Graphics&, juce::Rectangle<float>);
    void paintMicroPitch (juce::Graphics&, juce::Rectangle<float>);
    void paintFreqShift (juce::Graphics&, juce::Rectangle<float>);
    void paintExciter (juce::Graphics&, juce::Rectangle<float>);
    void paintBitCrusher (juce::Graphics&, juce::Rectangle<float>);
    void paintLofi (juce::Graphics&, juce::Rectangle<float>);
    void paintResonant (juce::Graphics&, juce::Rectangle<float>);
    void paintBlur (juce::Graphics&, juce::Rectangle<float>);
    void paintTransient (juce::Graphics&, juce::Rectangle<float>);
    void paintPattern (juce::Graphics&, juce::Rectangle<float>);
    void paintDucker (juce::Graphics&, juce::Rectangle<float>);
    void paintEnvFilter (juce::Graphics&, juce::Rectangle<float>);
    void paintMsEq (juce::Graphics&, juce::Rectangle<float>);
    void paintDepth (juce::Graphics&, juce::Rectangle<float>);
    void paintMultiTap (juce::Graphics&, juce::Rectangle<float>);
    void handle (juce::Graphics&, juce::Point<float>, int index, const juce::String& label);

    juce::AudioProcessorValueTreeState& state;
    const ThemeTokens& tok;
    int slot = -1, type = 0;
    Kind kind = Kind::none;
    ParamWatch watcher;

    // draggable points of the current picture: position and what a drag does
    struct Handle
    {
        juce::Point<float> pos;
        int kx = -1, ky = -1;    // parameter dragged by x / y (-1 = none)
        std::function<float (juce::Point<float>)> fx, fy; // mouse position -> physical value
        float perPixelX = 0.0f; // non-zero: x is a relative drag (value change per pixel) instead of fx
        float perPixelY = 0.0f; // the same for y
    };
    std::vector<Handle> handles;
    juce::Point<float> grabOffset;
    Handle grabbed;
    float grabbedValueX = 0.0f, grabbedValueY = 0.0f; // the handle being dragged, kept from mouseDown (paint() rebuilds `handles`)
    int hover = -1, dragging = -1;
    double animation = 0.0;
    float reverbSpan = 0.0f; // seconds across the reverb picture
    float axisSpan = 0.0f;   // Hz across the comb filter picture
    std::vector<float> runKey, runOut; // the last unit run of a picture and what it depended on (FxVizMore.cpp)
};
} // namespace ui
