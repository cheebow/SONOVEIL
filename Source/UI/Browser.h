// SONOVEIL preset browser (SPEC §5, UI_GUIDELINES §2-3). Layout follows FMLUME's browser
// (Source/UI/Browser/PresetBrowser.*): title + counts, search, filters, tag chips, list with stars,
// detail panel and file actions on the right. SONOVEIL additions: weighted tag chips by category
// (click: include -> exclude -> off), AND / OR, match %, approximate results, Sound Family
// variants, similar sounds, tag editing, Revert.
// Clicking a row auditions the sound (loads it); Close keeps it (one undo step), Revert restores
// the sound from before the browser was opened. Message thread only.
// Explore (SPEC §6, Phase 6-2): the chosen include tags drive the Sound Explorer; Generate builds eight
// candidates on a worker thread (new seed each time), the list shows them, a click auditions one, Save As
// keeps it. Locks keep layers / Motion / Space / FX of the current sound.
// The worker (ExploreWorker) belongs to the browser: it is stopped and joined before the browser goes,
// so no thread and no queued callback of it outlives the editor or the plug-in module.
#pragma once

#include "PluginProcessor.h"
#include "Presets/Explorer.h"
#include "Presets/Search.h"
#include "UI/Common/Widgets.h"

namespace ui
{
// One worker thread that builds the candidates of one Generate. It works on copies of its input, never
// touches the UI or the processor and never waits for the message thread: it leaves its result in a
// slot, and its owner fetches it from there (a timer on the message thread). stop() asks it to end
// and waits until it has (it looks at the request between the candidates and between the render
// blocks of the level match, so that is a matter of milliseconds).
class ExploreWorker final : private juce::Thread
{
public:
    struct Result
    {
        int ticket = 0;
        std::uint32_t seed = 0;
        std::vector<sonoveil::presets::Preset> candidates;
    };
    ExploreWorker() : juce::Thread ("SONOVEIL Explore") {}
    ~ExploreWorker() override { stop(); }
    // Stops what is running, then starts this job. False when the thread could not be started.
    bool start (sonoveil::presets::ExploreRequest request, sonoveil::presets::Preset currentSound, int ticket);
    void stop();                              // cancel and join; a result not fetched yet is dropped
    bool busy() const { return isThreadRunning(); }
    std::optional<Result> takeResult();       // the finished job's result, once

    // tests
    static std::atomic<int> running;                         // workers inside run() at this moment, all browsers
    static std::atomic<bool> failNextStart;                  // the next start() behaves as if the thread did not start
    static std::function<void (int index)> beforeCandidate;  // called on the worker before each candidate

private:
    void run() override;
    std::atomic<bool> cancelled { false };
    std::mutex slotLock;                      // job, result
    sonoveil::presets::ExploreRequest jobRequest;
    sonoveil::presets::Preset jobSound;
    int jobTicket = 0;
    std::optional<Result> result;
};

class PresetBrowser final : public juce::Component, private juce::ListBoxModel, private juce::Timer
{
public:
    PresetBrowser (SonoveilAudioProcessor& processor, const ThemeTokens& tokens);
    ~PresetBrowser() override;
    void open();   // call when shown: snapshot for Revert, rescan user presets
    void closing(); // call when hidden, however it was closed: records the undo step for the auditions
    void libraryChanged() { refresh(); } // the user library was rescanned elsewhere (e.g. the header's Save): rebuild the rows, which point into it
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onClose;
    std::function<void (const juce::String&, bool)> onStatus;

    // for tests / snapshots
    int numRows() const { return (int) rows.size(); }
    void setQuery (const sonoveil::presets::Query& q) { query = q; rebuildChips(); resized(); refresh(); }
    juce::String rowName (int i) const;
    void setExploreMode (bool on);
    void generateNow (std::uint32_t seed); // synchronous (tests / snapshots)
    void generateAsync() { generate(); }    // what the Generate button does (tests)
    bool pollExplore();                     // fetches a finished Generate (the timer does this; tests call it). True: nothing is pending any more
    bool isExploreMode() const { return exploreMode; }
    bool generateEnabled() const { return generateBtn.isEnabled(); }
    int numExplored() const { return (int) explored.size(); }
    std::uint32_t exploredSeed() const { return shownSeed; }

private:
    // ListBoxModel
    int getNumRows() override { return (int) rows.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void listBoxItemDoubleClicked (int row, const juce::MouseEvent&) override;
    void selectedRowsChanged (int lastRowSelected) override;
    void returnKeyPressed (int row) override;

    void refresh();
    void rebuildChips();
    void audition (int row);
    void showDetails (const sonoveil::presets::Preset* p);
    void saveAs();
    void editTags();
    void exportSound();
    void importSound();
    std::vector<const sonoveil::presets::Preset*> allSounds() const;
    const sonoveil::presets::Preset* current() const;

    SonoveilAudioProcessor& proc;
    const ThemeTokens& tok;
    sonoveil::presets::Query query;
    std::vector<sonoveil::presets::Result> rows;
    bool showingSimilar = false;
    bool selecting = false; // refresh() is moving the selection (not the user)
    juce::MemoryBlock beforeOpen;

    juce::Label title, counts, approxNote, detailName, detailMeta, detailTags, detailDesc;
    juce::TextEditor search;
    juce::ComboBox source, category; // source: the main category ("All categories" + Search.h soundCategories); category: the tag group
    juce::TextButton favourites { "Favorites" }, andOr { "AND" }, clear { "Clear" };
    juce::OwnedArray<juce::TextButton> chips;
    juce::Label selection;
    juce::ListBox list { "presets", this };
    juce::TextButton close { "Close" }, revert { "Revert" }, undo { "Undo" }, redo { "Redo" };
    juce::TextButton similar { "Similar Sounds" }, familyPrev { "<" }, familyNext { ">" };
    juce::Label familyLabel;
    juce::TextButton init { "Init..." }, saveAsBtn { "Save As..." }, remove { "Delete" }, tags { "Edit Tags..." },
        importBtn { "Import..." }, exportBtn { "Export..." }, showFolder { "Show Folder" }, rescan { "Rescan" };
    std::unique_ptr<juce::FileChooser> chooser;

    // Sound Explorer
    void generate();
    void showExplored (std::vector<sonoveil::presets::Preset> candidates, std::uint32_t seed);
    sonoveil::presets::ExploreRequest exploreRequest() const;
    bool exploreMode = false;
    std::vector<sonoveil::presets::Preset> explored;
    std::uint32_t exploreSeed = 0;
    int generation = 0;                       // one counter for every Generate, synchronous or not, and for leaving Explore: only the newest counts
    bool awaitingExplore = false;             // a worker job of this generation is under way
    std::uint32_t shownSeed = 0;              // the seed of the candidates in the list
    ExploreWorker worker;
    void timerCallback() override { pollExplore(); }
    juce::TextButton exploreBtn { "Explore" }, generateBtn { "Generate 8" };
    juce::ToggleButton practical { "Practical (Background / Support)" };
    juce::OwnedArray<juce::ToggleButton> locks; // Layer A..D, Motion, Space, FX
    juce::Label exploreInfo;
    juce::Rectangle<int> detailArea;
    kit::DialogOwner dialogs { *this }; // Save As, Edit Tags, Replace Preset: closed with the browser (declared last: goes first)
};
} // namespace ui
