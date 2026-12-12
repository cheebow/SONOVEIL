// SONOVEIL — MODULATION and MOTION pages (SPEC §9, §9.2; Phase 7 UI redesign, docs/UI_REDESIGN.md).
// MODULATION (two sub-tabs, no scrolling: D-090, PS-002 R30)
//   SOURCES   left: the modulators as cards, one kind at a time (LFO / MSEG / Random / Step / Follower / Math):
//             name, live trace, number of routes. Click = edit, drag onto any knob = assign.
//             right: the selected modulator (a large picture of its shape - LFO curve + live output, MSEG point
//             editor with shape templates, Step bars, a scope for Random / Follower / Math - and its parameters as
//             M dials), and below it the routes of that modulator (UI/ModRoutes.h RouteTable)
//   MATRIX    every route (RouteTable): on / off, source, via, destination, amount, polarity, curve, smoothing,
//             duplicate, delete, why a route does nothing; search, filters (source, destination area,
//             Voice / Global), pages and the count
// MOTION      what moves the sound now: a lane per active modulator (live trace, its targets; click =
//             edit it in MODULATION), the Motion preset, Speed and the Motion macro
// The UI never touches the audio thread: values come from the processor's meters (lock-free) and edits
// go through the processor (routes compiled there; MSEG / Step data published lock-free).
#pragma once

#include "PluginProcessor.h"
#include "UI/AdvancedPages.h"
#include "UI/SpacePage.h"
#include "UI/Common/Widgets.h"
#include "UI/ModRoutes.h"

namespace ui
{
// MOTION tab (SPEC §9.2): Motion presets (only the modulators and their LFO / sequencer routes change),
// the global Motion Speed and the Motion macro (depth), and what the current motion moves.
class MotionPage final : public juce::Component, private juce::Timer
{
public:
    MotionPage (SonoveilAudioProcessor& processor, const ThemeTokens& tokens);
    ~MotionPage() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    SpacePresetBox presets;
    std::function<void (int source)> onOpenSource; // a lane was clicked: edit that modulator
    void tick();                                   // 30 Hz while showing (public for the snapshot tool)

    class Lanes;

private:
    void timerCallback() override;
    SonoveilAudioProcessor& proc;
    const ThemeTokens& tok;
    HostKnob speed, depth;
    std::unique_ptr<Lanes> lanes;
    juce::Label title, description;
    juce::Rectangle<int> lanesPanel, knobPanel;
    juce::String shownName = "?";
    int shownRoutes = -1, shownGeneration = -1, ticks = 0;
};

class ModPage final : public juce::Component, private juce::Timer
{
public:
    ModPage (SonoveilAudioProcessor& processor, const ThemeTokens& tokens);
    ~ModPage() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();                          // after presets / undo (editor timer)
    void select (int source);                // a modulator (mod::Source); shows the Sources sub-tab's editor
    int selectedSource() const { return selected; }
    void tick();                             // 30 Hz while showing (public for the snapshot tool)
    std::function<void (const juce::String&, bool)> onStatus;
    std::function<void (int source)> onOpenOtherSource; // a macro / XY / played source was clicked in a table: MACROS

    enum View { viewSources = 0, viewMatrix };
    void showView (int view);
    int currentView() const noexcept { return view; }
    // The Matrix with route `index` on its page, marked (filters that hide it are cleared).
    void showRoute (int index);
    // The Matrix showing only the routes into one parameter / of one source.
    void showDestination (const juce::String& paramId);
    void showSourceInMatrix (int source);
    RouteTable& matrixTable() { return *matrix; }
    RouteTable& selectedTable() { return *routesOfSelected; }
    void applyMsegTemplate (int which);      // the Shapes menu (also tests): writes points of the existing MSEG data

    class ShapeView;
    class SourceCard;
    static constexpr int numGroups = 6;

private:
    void timerCallback() override;
    void rebuildEditor();
    void showGroup (int group);
    void updateCounts();
    void openSource (int source);

    SonoveilAudioProcessor& proc;
    const ThemeTokens& tok;
    std::array<juce::TextButton, 2> viewButtons;
    int view = viewSources;
    std::array<juce::TextButton, numGroups> groupButtons;
    juce::OwnedArray<SourceCard> cards;      // one per modulator; the current group's are visible
    int group = 0;
    int selected = -1;                       // mod::Source of the editor
    std::unique_ptr<ParamSection> params;
    std::unique_ptr<ShapeView> shape;
    std::unique_ptr<RouteTable> routesOfSelected, matrix;
    juce::ComboBox loopMode;                 // MSEG loop (data)
    juce::TextButton msegShapes { "Shapes..." }; // MSEG templates (ADSR, ...): the existing points and sustain, no new data
    juce::Label error;
    juce::Rectangle<int> editorArea, routesArea, matrixArea, shapeArea;
    int seenGeneration = -1, seenRoutes = -1;
};
} // namespace ui
