// SONOVEIL — the modulation editing parts every entrance shares (D-090, PS-002 R18-R23 / R30):
//   modui::      names and groups of the sources and destinations, starting a drag of a source
//   SourceGrip   a small handle: drag it onto a knob to modulate that knob (MACROS tiles, Simple macros)
//   SourceBar    the sources as chips, one group at a time, at the right of the Advanced tab row (every Advanced tab
//                has knobs to drop on; the Simple page has none of it and uses the grips)
//   RouteTable   routes as rows of a fixed number per page (no scrolling): on / off, source, via, destination, amount,
//                polarity, curve, smoothing, duplicate, delete and why a route does nothing; search and filters
//                (source, destination area, Voice / Global), pages, the count. MODULATION's Matrix, the routes of the
//                modulator being edited and MACROS' targets are three RouteTables over the one route list
//                (the processor's modRoutes): any edit in one shows in the others, and every edit is one undo step.
#pragma once

#include "PluginProcessor.h"
#include "UI/Common/Widgets.h"

namespace ui
{
namespace modui
{
// Groups of sources (the bar's groups, the filters, the Add menus).
enum Kind { kindLfo = 0, kindMseg, kindRandom, kindStep, kindFollower, kindMath, kindPlayed, kindEnvelope, kindSoundMacro, kindFxMacro, kindXy, numKinds };
int kindOf (int source);
juce::String kindName (int kind);
std::vector<int> sourcesOf (int kind);
// Names: the sound's own macro / XY names where it has them.
juce::String sourceName (const SonoveilAudioProcessor& proc, int source);       // "LFO 1", "Brightness", "XY 1 X - Character"
juce::String shortSourceName (const SonoveilAudioProcessor& proc, int source);  // for chips and narrow cells
// Destination areas (filter): layers, FX, Space, modulators, macros and XY, the rest.
enum Area { areaLayerA = 0, areaLayerB, areaLayerC, areaLayerD, areaFx, areaSpace, areaModulators, areaMacros, areaOther, numAreas };
int areaOf (const std::string& destinationId);
juce::String areaName (int area);
juce::String noteName (int note);                    // "C4" (60 = C4)
juce::String amountText (float amount);               // "+25 %"
// Starts dragging a source ("modsrc:<id>") from `from` (once the pointer has moved a little).
void startSourceDrag (juce::Component& from, int source);
// A menu of every source, grouped (item id = source + 1), with the ones `disabled` marks greyed out.
juce::PopupMenu sourceMenu (const SonoveilAudioProcessor& proc, std::function<juce::String (int)> problemOf = {}, int ticked = -1);
} // namespace modui

// A drag handle for one source.
class SourceGrip final : public juce::Component, public juce::SettableTooltipClient
{
public:
    SourceGrip (const SonoveilAudioProcessor& processor, int source);
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }
    void refreshTooltip();
    int getSource() const noexcept { return source; }
    static constexpr int size = 16;

private:
    const SonoveilAudioProcessor& proc;
    int source;
};

// The source chips of one group at a time (a group menu on the left). Drag a chip onto a knob; double-click it to edit
// the source (onOpenSource). A click selects the source (the source focus, PS-002 R32: its routes' knobs, rings and
// handles are strong, the handles change its routes only); the same chip again, ALL or Esc releases it.
// A chip of a source with routes carries their number (every route it is the source or the Via of, off ones too, on any
// tab): a click on the number lists them (onShowRoutes). While the selected source is of another group than the one
// shown, its chip stays in the row, first and marked, so that what is selected and how to release it are always in view.
class SourceBar final : public juce::Component, private juce::Timer
{
public:
    SourceBar (SonoveilAudioProcessor& processor, const ThemeTokens& tokens);
    ~SourceBar() override;
    void resized() override;
    void paint (juce::Graphics&) override;
    void showKind (int kind);
    int shownKind() const noexcept { return kind; }
    std::function<void (int source)> onOpenSource;
    std::function<void (int source, juce::Component& chip)> onShowRoutes; // the number on a chip was clicked
    class Chip;
    int numChips() const;
    Chip* chip (int i) const;
    // How many routes the source is in (as the source or the Via; off ones too), whatever group is shown.
    int routeCount (int source) const;
    void clickBadge (int source);                 // the number on the chip, as the mouse does it (also for tests)
    juce::Rectangle<int> badgeArea (int source) const; // where a click counts as the number's (in the chip; empty: none)
    int pinnedSource() const noexcept;            // the selected source kept in the row (-1: its group is shown, or none)
    void refreshNow();                            // the numbers and the kept chip, now (the timer does it while shown)
    // A chip's click and ALL, as the mouse does them (also for tests). The focus is the ModulationHost's above.
    void clickSource (int source);
    void clickAll();
    juce::TextButton& allButton() noexcept { return all; }
    juce::Component* chipFor (int source) const;
    void refreshFocus(); // the source focus changed: ALL is lit while nothing is selected, the selected chip is marked

private:
    void timerCallback() override;
    SonoveilAudioProcessor& proc;
    const ThemeTokens& tok;
    juce::ComboBox group;
    juce::TextButton all { "ALL" };
    juce::OwnedArray<Chip> chips;
    std::unique_ptr<Chip> pinned;                 // the selected source's chip while its group is not the one shown
    std::array<int, sonoveil::mod::numSources> counts {};
    void updatePinned();
    void updateCounts();
    void updateChip (Chip&);
    int kind = modui::kindLfo;
    int seenRoutes = -1, seenGeneration = -1;
    juce::String seenFocus;
};

class RouteTable final : public juce::Component, private juce::Timer
{
public:
    struct Options
    {
        bool sourceColumn = true;  // false: the table of one source (its name is the heading)
        bool filters = true;       // search, source / destination / scope filters
    };
    RouteTable (SonoveilAudioProcessor& processor, const ThemeTokens& tokens, Options options);
    ~RouteTable() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void refresh();                        // rebuilds when the routes / the sound changed (call from a timer or after an edit)
    void rebuild();
    // Shows route `index`: clears the filters that hide it, turns to its page and marks it for a moment.
    void highlight (int index);
    void clearFilters();
    void setSourceFilter (int source);     // one source (-1: all)
    void setDestinationFilter (const juce::String& paramId); // one destination (empty: all)
    // The table of one source (MACROS, the modulator being edited): only its routes; Add asks for the destination only.
    std::function<int()> fixedSource;
    std::function<void (int source)> onOpenSource;            // the source name was clicked
    std::function<void (const juce::String&, bool)> onStatus;
    juce::String emptyText;
    // tests / snapshots
    int numShown() const noexcept { return (int) shown.size(); }
    int numPages() const noexcept;
    int currentPage() const noexcept { return page; }
    int rowsPerPage() const noexcept { return juce::jmax (1, (int) rows.size()); }
    void showPage (int p);
    std::vector<int> routesOnPage() const;
    juce::String countText() const { return count.getText(); }
    juce::TextEditor& searchBox() { return search; }
    juce::ComboBox& sourceFilterBox() { return sourceFilter; }
    juce::ComboBox& areaFilterBox() { return areaFilter; }
    juce::ComboBox& scopeFilterBox() { return scopeFilter; }
    juce::TextButton& addButton() { return add; }
    class Row;
    Row* rowFor (int routeIndex) const;    // the row showing that route on this page (or null)
    void apply (std::vector<sonoveil::mod::Route> routes, int highlightAfter = -1); // one undo step

    static constexpr int rowHeight = 38, toolbarHeight = 28, captionHeight = 16;

private:
    void timerCallback() override;
    void layoutToolbar();
    void fillRows();
    void addRoute();
    bool passesFilters (int index) const;
    bool filtersActive() const;
    SonoveilAudioProcessor& proc;
    const ThemeTokens& tok;
    Options options;
    juce::TextEditor search;
    juce::ComboBox sourceFilter, areaFilter, scopeFilter;
    juce::TextButton clear { "Show all" }, prev { "<" }, next { ">" }, add { "Add..." };
    juce::Label count, pageLabel;
    std::vector<std::unique_ptr<Row>> rows;
    std::vector<int> shown;                // indices into the processor's routes, in order
    int page = 0;
    int captionY = 0;
    juce::String destinationOnly;          // setDestinationFilter
    int flashIndex = -1;
    juce::uint32 flashUntil = 0;
    int seenVersion = -1, seenGeneration = -1;
};
} // namespace ui
