// SONOVEIL — XY pad and the MACROS page (SPEC §6, §9.2; Phase 7 UI redesign, docs/UI_REDESIGN.md).
//  XYPad        two host parameters (xy.N.x / xy.N.y) dragged together, axis names from the preset.
//  AssignPage   MACROS tab: the 8 Sound and 8 FX macros as dials (turn them here; touching one selects
//               it), the XY axes and the played sources (wheel, aftertouch, velocity, key, envelopes) as
//               chips in an "Other Sources" panel, grouped in two fixed rows; the selected one is lit. Below: the selected source's name and its targets (destination, amount, curve,
//               polarity, on / off, delete, add). The modulators (LFO ...) are edited in MODULATION.
//               Routes are compiled by the processor; errors (e.g. a cycle) are shown and the previous
//               routes are kept.
#pragma once

#include "PluginProcessor.h"
#include "UI/Common/Widgets.h"

namespace ui
{
// Readable destination name (the parameter's host name) and the hierarchical menu of all
// modulatable parameters (item id = index + 1 into idsOut). Shared by MACROS and MODULATION.
juce::String destinationName (const std::string& id);
void addDestinations (juce::PopupMenu& root, std::vector<std::string>& idsOut);

class XYPad final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    XYPad (juce::AudioProcessorValueTreeState& apvts, const ThemeTokens& tokens, int pad);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void setAxisNames (const juce::String& x, const juce::String& y) { xName = x; yName = y; repaint(); }
    // Whether each axis moves anything (mod::sourceInUse). With neither, the pad is dimmed and not dragged;
    // a click calls onUnassignedClick. With one, the pad works and the other axis says "no target".
    void setAssigned (bool x, bool y);
    std::function<void()> onUnassignedClick;

private:
    void timerCallback() override { repaint(); }
    void moveTo (juce::Point<float>);
    const ThemeTokens& tok;
    juce::RangedAudioParameter *px = nullptr, *py = nullptr;
    bool centring = false; // between the second mouseDown of a double-click and its mouseUp
    bool hasX = true, hasY = true;
    bool inert = false;    // this press began on an unassigned pad: no gesture, no move
    juce::String xName, yName, title;
};

class AssignPage final : public juce::Component
{
public:
    AssignPage (SonoveilAudioProcessor& processor, const ThemeTokens& tokens);
    ~AssignPage() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();
    void selectSource (int source);
    std::function<void (const juce::String&, bool)> onStatus;

private:
    std::vector<int> routeIndices() const; // routes of the selected source (indices into the processor's routes)
    void applyRoutes (std::vector<sonoveil::mod::Route> routes);
    void addRoute();
    juce::String sourceLabel (int source) const;
    juce::String shortName (int source) const;
    void updateTiles();

    SonoveilAudioProcessor& proc;
    const ThemeTokens& tok;
    int selectedSource = 0;
    class Tile;
    class RouteRow;
    juce::OwnedArray<Tile> tiles;             // 16 macros
    juce::OwnedArray<juce::TextButton> chips; // XY axes and played sources
    std::vector<int> chipSources;
    // the chips in fixed groups (two rows: XY Pad | Playing, Amp Envelope | Filter Envelope): never re-wrapped by the width
    static int chipGroup (int source);
    std::array<juce::Rectangle<int>, 4> groupLabelAreas;
    juce::Label heading, empty;
    juce::TextEditor nameEditor;
    juce::TextButton addTarget { "Add Target..." };
    juce::Viewport rowsView;
    juce::Component rowsHolder;
    juce::OwnedArray<RouteRow> rows;
    juce::Rectangle<int> soundArea, fxArea, sourcesArea, routesArea, captionArea;
    size_t seenRoutes = (size_t) -1;
    int seenGeneration = -1, seenVersion = -1;
};
} // namespace ui
