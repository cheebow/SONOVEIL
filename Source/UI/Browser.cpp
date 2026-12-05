#include "UI/Browser.h"
#include "UI/SavePrompt.h"

namespace ui
{
using namespace sonoveil::presets;

PresetBrowser::PresetBrowser (SonoveilAudioProcessor& p, const ThemeTokens& tokens) : proc (p), tok (tokens)
{
    styleLabel (title, 20.0f, col::text);
    title.setFont (font (20.0f, true));
    title.setText ("PRESETS", juce::dontSendNotification);
    styleLabel (counts, 13.5f, col::textDim);
    styleLabel (approxNote, 13.0f, col::warn);
    styleLabel (selection, 12.5f, col::textDim);
    for (auto* l : { &detailName, &detailMeta, &detailTags, &detailDesc }) styleLabel (*l, 13.5f, col::text, juce::Justification::topLeft);
    detailName.setFont (font (16.0f, true));
    detailMeta.setColour (juce::Label::textColourId, col::textDim);
    styleLabel (familyLabel, 13.0f, col::textDim, juce::Justification::centred);
    for (auto* c : std::initializer_list<juce::Component*> { &title, &counts, &approxNote, &selection, &detailName, &detailMeta, &detailTags, &detailDesc, &familyLabel, &list })
        addAndMakeVisible (c);

    search.setTextToShowWhenEmpty ("Search name, tag, family, description...", col::textDim);
    search.setFont (font (14.0f));
    search.onTextChange = [this] { query.text = search.getText(); showingSimilar = false; refresh(); };
    addAndMakeVisible (search);

    // The category drop-down, as in FMLUME: "All categories" + the main categories (one per sound; a
    // category is not a tag). Factory and user sounds are listed together; the list says "(User)".
    source.addItem ("All categories", 1);
    for (const auto& c : soundCategories()) source.addItem (c.name, source.getNumItems() + 1);
    source.setSelectedId (1, juce::dontSendNotification);
    source.setTooltip ("Show the sounds of one category");
    source.onChange = [this] {
        const int index = source.getSelectedId() - 2;
        query.category = juce::isPositiveAndBelow (index, (int) soundCategories().size()) ? juce::String (soundCategories()[(size_t) index].id) : juce::String();
        showingSimilar = false;
        refresh();
    };
    for (const auto& c : tagVocabulary()) category.addItem (c.name, category.getNumItems() + 1);
    category.setSelectedId (1, juce::dontSendNotification);
    category.onChange = [this] { rebuildChips(); resized(); };
    for (auto* c : { &source, &category })
    {
        c->setWantsKeyboardFocus (false);
        addAndMakeVisible (c);
    }
    category.setTooltip ("Tag group. Click a tag: include (+), click again: exclude (-), again: off.");

    favourites.setClickingTogglesState (true);
    favourites.onClick = [this] { query.favouritesOnly = favourites.getToggleState(); showingSimilar = false; refresh(); };
    andOr.setTooltip ("AND: every selected tag must apply. OR: any of them.");
    andOr.onClick = [this] { query.matchAll = ! query.matchAll; andOr.setButtonText (query.matchAll ? "AND" : "OR"); refresh(); };
    clear.onClick = [this] { query.include.clear(); query.exclude.clear(); showingSimilar = false; rebuildChips(); resized(); refresh(); };
    close.onClick = [this] { if (onClose) onClose(); }; // the editor hides the browser and calls closing()
    revert.setTooltip ("Back to the sound you had before opening the browser");
    revert.onClick = [this] { if (beforeOpen.getSize() > 0) proc.setStateInformation (beforeOpen.getData(), (int) beforeOpen.getSize()); refresh(); };
    undo.onClick = [this] { proc.undo(); refresh(); };
    redo.onClick = [this] { proc.redo(); refresh(); };
    similar.setTooltip ("List the sounds whose tag profile is closest to the current sound");
    similar.onClick = [this] {
        if (const auto* c = current())
        {
            rows = sonoveil::presets::similar (allSounds(), *c);
            showingSimilar = true;
            approxNote.setText ("Sounds similar to \"" + c->name + "\" (closest first)", juce::dontSendNotification);
            list.updateContent();
            list.repaint();
        }
    };
    auto stepFamily = [this] (int delta) {
        const auto* c = current();
        if (c == nullptr) return;
        const auto members = familyMembers (allSounds(), c->familyId);
        for (size_t i = 0; i < members.size(); ++i)
            if (members[i]->uuid == c->uuid)
            {
                const auto* target = members[(i + members.size() + (size_t) (delta + (int) members.size())) % members.size()];
                proc.loadPreset (*target, false);
                refresh();
                return;
            }
    };
    familyPrev.onClick = [stepFamily] { stepFamily (-1); };
    familyNext.onClick = [stepFamily] { stepFamily (1); };
    familyPrev.setTooltip ("Previous variant of this Sound Family");
    familyNext.setTooltip ("Next variant of this Sound Family");
    init.onClick = [this] { proc.loadFactoryPreset (0); refresh(); };
    saveAsBtn.onClick = [this] { saveAs(); };
    remove.onClick = [this] {
        const auto* c = current();
        if (c == nullptr || c->isFactory) return;
        const auto name = c->name, uuid = c->uuid, revision = c->revision; // copies: remove() rescans the library and frees *c
        rows.clear();                             // (the rows point into it too; refresh() below rebuilds them)
        list.updateContent();
        const auto error = proc.userLibrary().remove (uuid, &revision); // the version shown here, not one another instance saved since
        if (onStatus) onStatus (error.isEmpty() ? "Deleted \"" + name + "\"." : "Delete failed: " + error, error.isNotEmpty());
        refresh();
    };
    tags.onClick = [this] { editTags(); };
    exportBtn.onClick = [this] { exportSound(); };
    importBtn.onClick = [this] { importSound(); };
    showFolder.onClick = [this] { proc.userLibrary().presetDirectory().createDirectory(); proc.userLibrary().presetDirectory().revealToUser(); };
    rescan.onClick = [this] { proc.userLibrary().rescan(); refresh(); };
    for (auto* b : { &favourites, &andOr, &clear, &close, &revert, &undo, &redo, &similar, &familyPrev, &familyNext, &init, &saveAsBtn, &remove, &tags, &importBtn, &exportBtn, &showFolder, &rescan })
    {
        b->setWantsKeyboardFocus (false);
        addAndMakeVisible (b);
    }
    // Sound Explorer
    exploreBtn.setClickingTogglesState (true);
    exploreBtn.setTooltip ("Sound Explorer: builds new sounds from the tags you include (+), by rules, with Motion, Space and FX that fit. "
                           "Generate makes eight candidates; click one to hear it, Save As to keep it.");
    exploreBtn.onClick = [this] { setExploreMode (exploreBtn.getToggleState()); };
    generateBtn.setTooltip ("Build eight new candidates from the included tags (a new seed each time; the same seed always gives the same eight).");
    generateBtn.onClick = [this] { generate(); };
    practical.setToggleState (true, juce::dontSendNotification);
    practical.setTooltip ("Keep the candidates usable under a song: softer attacks, filters below ~6 kHz, quieter sparkle and air, "
                          "no rhythmic FX unless asked for. Turn off (or include Featured) for brighter, more forward sounds.");
    for (const char* name : { "A", "B", "C", "D", "Motion", "Space", "FX" })
    {
        auto* t = locks.add (new juce::ToggleButton (juce::String ("Lock ") + name));
        t->setTooltip (juce::String ("Keep ") + (juce::String (name).length() == 1 ? juce::String ("layer ") + name : juce::String (name))
                       + " of the current sound in every candidate");
        addChildComponent (t);
    }
    styleLabel (exploreInfo, 12.5f, col::textDim, juce::Justification::topLeft);
    for (auto* c : std::initializer_list<juce::Component*> { &generateBtn, &practical, &exploreInfo }) addChildComponent (c);
    exploreBtn.setWantsKeyboardFocus (false);
    generateBtn.setWantsKeyboardFocus (false);
    addAndMakeVisible (exploreBtn);
    list.setRowHeight (30);
    // the list takes the keys while it has the focus: Up / Down audition, Return keeps the sound and closes (as before; the
    // editor's KeyboardFocusGuard hands every other part's keys to the host)
    kit::allowKeyboardFocus (list);
    list.setColour (juce::ListBox::backgroundColourId, col::bg);
    list.setColour (juce::ListBox::outlineColourId, col::outline);
    list.setOutlineThickness (1);
    rebuildChips();
}

std::vector<const Preset*> PresetBrowser::allSounds() const
{
    std::vector<const Preset*> out;
    for (const auto& p : factory()) out.push_back (&p);
    for (const auto& p : proc.userLibrary().presets()) out.push_back (&p);
    return out;
}

const Preset* PresetBrowser::current() const
{
    const auto& c = proc.getCurrentSound();
    for (const auto* p : allSounds())
        if (p->uuid == c.uuid && c.uuid.isNotEmpty()) return p;
    return nullptr;
}

juce::String PresetBrowser::rowName (int i) const { return juce::isPositiveAndBelow (i, (int) rows.size()) ? rows[(size_t) i].preset->name : juce::String(); }

void PresetBrowser::open()
{
    beforeOpen.reset();
    proc.getStateInformation (beforeOpen);
    proc.userLibrary().rescan();
    showingSimilar = false;
    // Build and lay out the tag chips each time the browser opens. In the Standalone the chips of the
    // first group were sometimes not shown on the first opening until the group was changed (user,
    // 2026-11-29): the layout made at construction did not survive to the first opening.
    rebuildChips();
    resized();
    refresh();
}

void PresetBrowser::rebuildChips()
{
    chips.clear();
    const int cat = juce::jmax (0, category.getSelectedId() - 1);
    for (const char* t : tagVocabulary()[(size_t) cat].tags)
    {
        const juce::String tag (t);
        auto* b = chips.add (new juce::TextButton());
        const bool inc = query.include.contains (tag), exc = query.exclude.contains (tag);
        // state shown by text, not only by colour (UI_GUIDELINES accessibility)
        b->setButtonText ((inc ? "+ " : exc ? "- " : "") + tag);
        b->setToggleState (inc, juce::dontSendNotification);
        b->setColour (juce::TextButton::buttonColourId, exc ? col::bad.withAlpha (0.35f) : col::panelHi);
        b->setWantsKeyboardFocus (false);
        b->onClick = [this, tag] {
            if (query.include.contains (tag)) { query.include.removeString (tag); query.exclude.add (tag); }
            else if (query.exclude.contains (tag)) query.exclude.removeString (tag);
            else query.include.add (tag);
            showingSimilar = false;
            rebuildChips();
            resized();
            refresh();
        };
        addAndMakeVisible (b);
    }
    juce::StringArray sel;
    for (const auto& t : query.include) sel.add ("+" + t);
    for (const auto& t : query.exclude) sel.add ("-" + t);
    selection.setText (sel.isEmpty() ? "No tags selected" : (query.matchAll ? "AND  " : "OR  ") + sel.joinIntoString ("  "), juce::dontSendNotification);
}

std::atomic<int> ExploreWorker::running { 0 };
std::atomic<bool> ExploreWorker::failNextStart { false };
std::function<void (int)> ExploreWorker::beforeCandidate;

bool ExploreWorker::start (sonoveil::presets::ExploreRequest request, sonoveil::presets::Preset currentSound, int ticket)
{
    stop();
    {
        const std::lock_guard lock (slotLock);
        jobRequest = std::move (request);
        jobSound = std::move (currentSound);
        jobTicket = ticket;
    }
    cancelled = false;
    if (failNextStart.exchange (false)) return false;
    return startThread();
}

void ExploreWorker::stop()
{
    cancelled = true;
    stopThread (-1); // the worker never waits for this thread, so this ends as soon as its current render block has
    const std::lock_guard lock (slotLock);
    result.reset();
}

std::optional<ExploreWorker::Result> ExploreWorker::takeResult()
{
    const std::lock_guard lock (slotLock);
    auto out = std::move (result);
    result.reset();
    return out;
}

void ExploreWorker::run()
{
    ++running;
    Result built;
    sonoveil::presets::ExploreRequest request;
    sonoveil::presets::Preset sound;
    {
        const std::lock_guard lock (slotLock);
        request = jobRequest;
        sound = jobSound;
        built.ticket = jobTicket;
    }
    built.seed = request.seed;
    for (int i = 0; i < sonoveil::presets::exploreCount && ! cancelled.load(); ++i)
    {
        if (beforeCandidate) beforeCandidate (i);
        if (cancelled.load()) break;
        built.candidates.push_back (sonoveil::presets::exploreCandidate (request, i, &sound, true, &cancelled));
    }
    if (! cancelled.load())
    {
        const std::lock_guard lock (slotLock);
        result = std::move (built);
    }
    --running;
}

PresetBrowser::~PresetBrowser()
{
    stopTimer();
    worker.stop(); // joined here, before anything of the browser goes
}

void PresetBrowser::setExploreMode (bool on)
{
    if (on != exploreMode && awaitingExplore)
    {
        // leaving (or re-entering) Explore while a Generate runs: that Generate is over
        ++generation;
        worker.stop();
        stopTimer();
        awaitingExplore = false;
        generateBtn.setEnabled (true);
        exploreInfo.setText ("Include tags (+) above, then Generate.", juce::dontSendNotification);
    }
    exploreMode = on;
    exploreBtn.setToggleState (on, juce::dontSendNotification);
    for (auto* c : std::initializer_list<juce::Component*> { &generateBtn, &practical, &exploreInfo }) c->setVisible (on);
    for (auto* t : locks) t->setVisible (on);
    for (auto* c : std::initializer_list<juce::Component*> { &similar, &familyPrev, &familyNext, &familyLabel, &search, &source, &favourites, &andOr })
        c->setVisible (! on);
    showingSimilar = false;
    if (on && explored.empty()) exploreInfo.setText ("Include tags (+) above, then Generate.", juce::dontSendNotification);
    resized();
    refresh();
}

sonoveil::presets::ExploreRequest PresetBrowser::exploreRequest() const
{
    sonoveil::presets::ExploreRequest r;
    r.tags = query.include;
    r.practical = practical.getToggleState();
    for (int i = 0; i < 4; ++i) r.lockLayer[(size_t) i] = locks[i]->getToggleState();
    r.lockMotion = locks[4]->getToggleState();
    r.lockSpace = locks[5]->getToggleState();
    r.lockFx = locks[6]->getToggleState();
    return r;
}

void PresetBrowser::generate()
{
    auto request = exploreRequest();
    request.seed = ++exploreSeed;
    const auto currentSound = proc.captureSound (proc.getCurrentPresetName()); // for the locks
    const int ticket = ++generation;
    if (! worker.start (request, currentSound, ticket)) // (an older job is stopped and joined first)
    {
        awaitingExplore = false;
        stopTimer();
        generateBtn.setEnabled (true);
        exploreInfo.setText ("Generate could not start. Try again.", juce::dontSendNotification);
        return;
    }
    awaitingExplore = true;
    generateBtn.setEnabled (false);
    exploreInfo.setText ("Generating...", juce::dontSendNotification);
    startTimer (40);
}

bool PresetBrowser::pollExplore()
{
    if (! awaitingExplore) { stopTimer(); return true; }
    auto result = worker.takeResult();
    if (! result && worker.busy()) return false; // still building
    if (! result) result = worker.takeResult();  // (it finished between the two looks)
    awaitingExplore = false;
    stopTimer();
    if (result && result->ticket == generation && (int) result->candidates.size() == sonoveil::presets::exploreCount)
        showExplored (std::move (result->candidates), result->seed);
    else
    {
        // the worker ended without a result for this Generate: the button works again
        generateBtn.setEnabled (true);
        exploreInfo.setText ("Generate did not finish. Try again.", juce::dontSendNotification);
    }
    return true;
}

void PresetBrowser::generateNow (std::uint32_t seed)
{
    auto request = exploreRequest();
    request.seed = exploreSeed = seed;
    ++generation;      // a Generate that is still running is older than this one
    worker.stop();
    stopTimer();
    awaitingExplore = false;
    const auto currentSound = proc.captureSound (proc.getCurrentPresetName());
    std::vector<sonoveil::presets::Preset> out;
    for (int i = 0; i < sonoveil::presets::exploreCount; ++i) out.push_back (sonoveil::presets::exploreCandidate (request, i, &currentSound));
    showExplored (std::move (out), seed);
}

void PresetBrowser::showExplored (std::vector<sonoveil::presets::Preset> candidates, std::uint32_t seed)
{
    explored = std::move (candidates);
    shownSeed = seed;
    generateBtn.setEnabled (true);
    exploreInfo.setText ("Seed " + juce::String (seed) + ": eight candidates, level-matched. Click one to hear it; Save As keeps it. "
                         "Candidates are not listened sounds; the tags steer them by rules.", juce::dontSendNotification);
    refresh();
}

void PresetBrowser::closing()
{
    // However the browser is left (Close, the header name, SIMPLE / ADVANCED): keep the auditioned
    // sound; the sound from before opening stays one undo step away.
    if (beforeOpen.getSize() > 0 && proc.getCurrentPresetName().isNotEmpty())
    {
        juce::MemoryBlock now;
        proc.getStateInformation (now);
        if (now != beforeOpen) proc.restoreForUndo (beforeOpen, now);
    }
    beforeOpen.reset();
}

void PresetBrowser::refresh()
{
    auto& lib = proc.userLibrary();
    if (showingSimilar && ! exploreMode)
    {
        // the "similar" rows point into the library; after a rescan (save, delete, import) they may be
        // freed. Compare the pointers only (never dereference) and fall back to the search if any is gone.
        const auto valid = allSounds();
        for (const auto& row : rows)
            if (std::find (valid.begin(), valid.end(), row.preset) == valid.end()) { showingSimilar = false; break; }
    }
    if (exploreMode)
    {
        rows.clear();
        for (const auto& p : explored) rows.push_back ({ &p, 0.0f, false });
        approxNote.setText (query.include.isEmpty() ? "Explore: no tags included, the candidates are general pads." : juce::String(), juce::dontSendNotification);
    }
    else if (! showingSimilar)
    {
        rows = sonoveil::presets::search (allSounds(), query, [&lib] (const Preset& p) { return lib.isFavourite (p.uuid); });
        const bool approx = ! rows.empty() && rows.front().approximate;
        approxNote.setText (approx ? "No sound matches every selected tag. Closest sounds:" : (rows.empty() ? "No sounds match." : juce::String()), juce::dontSendNotification);
    }
    counts.setText (juce::String ((int) factory().size()) + " factory / " + juce::String ((int) lib.presets().size()) + " user", juce::dontSendNotification);
    list.updateContent();
    list.repaint();
    const auto* c = current();
    showDetails (c);
    undo.setEnabled (proc.canUndo());
    redo.setEnabled (proc.canRedo());
    remove.setEnabled (c != nullptr && ! c->isFactory);
    const auto members = c != nullptr ? familyMembers (allSounds(), c->familyId) : std::vector<const Preset*>();
    familyPrev.setEnabled (members.size() > 1);
    familyNext.setEnabled (members.size() > 1);
    familyLabel.setText (members.size() > 1 ? c->familyName + "  (" + c->variantRole + ", " + juce::String ((int) members.size()) + " variants)" : "No Sound Family", juce::dontSendNotification);
    int currentRow = -1;
    for (int i = 0; i < (int) rows.size(); ++i)
        if (c != nullptr && rows[(size_t) i].preset->uuid == c->uuid) currentRow = i;
    const juce::ScopedValueSetter<bool> guard (selecting, true);
    if (currentRow >= 0) list.selectRow (currentRow, false, true);
    else list.deselectAllRows(); // the current sound is not in the list (filtered out, edited): no row is "it"
}

// Up / Down in the list audition like a click
void PresetBrowser::selectedRowsChanged (int lastRowSelected)
{
    if (selecting || ! juce::isPositiveAndBelow (lastRowSelected, (int) rows.size()) || ! list.hasKeyboardFocus (true)) return;
    if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown()) return; // a click is handled by listBoxItemClicked (the star column must not load)
    if (const auto* c = current(); c != nullptr && rows[(size_t) lastRowSelected].preset->uuid == c->uuid) return;
    audition (lastRowSelected);
}

void PresetBrowser::returnKeyPressed (int row)
{
    if (juce::isPositiveAndBelow (row, (int) rows.size())) { audition (row); close.triggerClick(); }
}

void PresetBrowser::showDetails (const Preset* p)
{
    const auto& sound = proc.getCurrentSound();
    detailName.setText (sound.name, juce::dontSendNotification);
    juce::String meta = p == nullptr ? "Edited / restored sound" : (p->isFactory ? "Factory" : "User");
    if (const auto cat = categoryName (sound.category); cat.isNotEmpty()) meta << "   Category: " << cat;
    if (sound.familyName.isNotEmpty()) meta << "   Family: " << sound.familyName << (sound.variantRole.isNotEmpty() ? " (" + sound.variantRole + ")" : "");
    detailMeta.setText (meta, juce::dontSendNotification);
    juce::StringArray t;
    auto sorted = sound.tags;
    std::stable_sort (sorted.begin(), sorted.end(), [] (const auto& a, const auto& b) { return a.second > b.second; });
    for (const auto& x : sorted) t.add (x.first + " " + juce::String (x.second));
    detailTags.setText (t.joinIntoString ("   "), juce::dontSendNotification);
    detailDesc.setText (sound.description, juce::dontSendNotification);
}

void PresetBrowser::paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool selected)
{
    if (! juce::isPositiveAndBelow (row, (int) rows.size())) return;
    const auto& r = rows[(size_t) row];
    const auto& p = *r.preset;
    g.fillAll (selected ? tok.accent.withAlpha (0.22f) : (row % 2 == 0 ? col::bg : col::panel.withAlpha (0.5f)));
    auto area = juce::Rectangle<int> (0, 0, w, h).reduced (10, 0);
    if (exploreMode)
    {
        area.removeFromLeft (8);
        g.setColour (col::text);
        g.setFont (font (15.0f, selected));
        g.drawText (p.name, area.removeFromLeft (w * 22 / 100), juce::Justification::centredLeft, true);
        g.setColour (col::textDim);
        g.setFont (font (13.0f));
        g.drawText (p.description, area, juce::Justification::centredLeft, true);
        return;
    }
    // star (favourite): shape differs between on / off
    const bool fav = proc.userLibrary().isFavourite (p.uuid);
    auto star = area.removeFromLeft (24).toFloat().withSizeKeepingCentre (16.0f, 16.0f);
    juce::Path s;
    s.addStar (star.getCentre(), 5, 3.5f, 8.0f, 0.0f);
    g.setColour (fav ? tok.accent : col::textDim);
    if (fav) g.fillPath (s); else g.strokePath (s, juce::PathStrokeType (1.2f));
    area.removeFromLeft (8);
    g.setColour (col::text);
    g.setFont (font (15.0f, selected));
    g.drawText (p.name, area.removeFromLeft (w * 30 / 100), juce::Justification::centredLeft, true);
    g.setColour (col::textDim);
    g.setFont (font (13.0f));
    const juce::String kindText = p.kind == Kind::soundOnly ? "Sound only" : p.kind == Kind::motion ? "Motion" : p.kind == Kind::space ? "Space" : p.kind == Kind::fx ? "FX" : p.kind == Kind::fxChain ? "FX Chain" : p.kind == Kind::fxSlot ? "FX Slot" : juce::String();
    const auto catText = categoryName (p.category);
    g.drawText (kindText.isNotEmpty() ? kindText : p.familyName.isNotEmpty() ? p.familyName + (p.variantRole.isNotEmpty() ? " / " + p.variantRole : "")
                                                                             : (catText.isNotEmpty() ? catText + (p.isFactory ? "" : "  (User)") : juce::String (p.isFactory ? "Factory" : "User")),
                area.removeFromLeft (w * 20 / 100), juce::Justification::centredLeft, true);
    auto pct = area.removeFromRight (70);
    if (! query.include.isEmpty() || showingSimilar)
    {
        g.setColour (r.approximate ? col::warn : col::textDim);
        g.drawText (juce::String (juce::roundToInt (r.fitness * 100.0f)) + " %" + (r.approximate ? " ~" : ""), pct, juce::Justification::centredRight);
    }
    g.setColour (col::textDim);
    g.drawText (tagSummary (p, 4), area, juce::Justification::centredLeft, true);
}

void PresetBrowser::listBoxItemClicked (int row, const juce::MouseEvent& e)
{
    if (! juce::isPositiveAndBelow (row, (int) rows.size())) return;
    if (e.x < 40 && ! exploreMode) // star column toggles the favourite
    {
        auto& lib = proc.userLibrary();
        const auto& uuid = rows[(size_t) row].preset->uuid;
        if (const auto error = lib.setFavourite (uuid, ! lib.isFavourite (uuid)); error.isNotEmpty() && onStatus)
            onStatus ("Favourite not saved: " + error, true);
        list.repaintRow (row);
        return;
    }
    audition (row);
}

void PresetBrowser::listBoxItemDoubleClicked (int row, const juce::MouseEvent&)
{
    audition (row);
    close.triggerClick();
}

void PresetBrowser::audition (int row)
{
    const auto* p = rows[(size_t) row].preset;
    if (! proc.loadPreset (*p, false) && onStatus) onStatus ("Could not load \"" + p->name + "\".", true);
    const bool similarView = showingSimilar;
    refresh();
    showingSimilar = similarView;
}

void PresetBrowser::saveAs()
{
    auto& w = dialogs.create ("Save Preset", "Saved to your user preset folder. Factory presets are never overwritten.");
    w.addTextEditor ("name", proc.getCurrentPresetName(), "Name");
    w.addComboBox ("kind", { "Full Sound (everything)", "Sound only (layers, no motion)", "Motion (LFO, sequencer, arp / gate, LFO routes)", "Space (Space Designer only)", "FX (slots, sends, FX macro assignments)" }, "Save as");
    w.addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w.addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBrowser> safe (this);
    dialogs.show (w, [safe] (juce::AlertWindow& win, int result) {
        const auto name = win.getTextEditorContents ("name").trim();
        if (safe == nullptr || result != 1 || name.isEmpty()) return;
        const auto kind = (Kind) juce::jlimit (0, 4, win.getComboBoxComponent ("kind")->getSelectedItemIndex());
        safe->rows.clear(); // the rows point into the library, which is read again now
        safe->list.updateContent();
        saveWithOverwriteCheck (safe->dialogs, safe->proc, name, kind,
            [safe, name, kind] (const juce::String* revision) { return safe != nullptr ? safe->proc.saveUserPreset (name, kind, revision) : juce::String(); },
            [safe, name] (const juce::String& error, bool cancelled) {
                if (safe == nullptr) return;
                if (! cancelled && safe->onStatus) safe->onStatus (error.isEmpty() ? "Saved \"" + name + "\"." : "Save failed: " + error, error.isNotEmpty());
                safe->refresh();
            });
        safe->refresh(); // while the question is open the list shows the folder as it is
    });
}

void PresetBrowser::editTags()
{
    auto meta = proc.getCurrentSound();
    juce::StringArray t;
    for (const auto& x : meta.tags) t.add (x.first + "=" + juce::String (x.second));
    auto& w = dialogs.create ("Edit Tags", "Tags are a subjective description of the sound (0-100). Example: Cold=80, Airy=65, Background=70\n"
                                           "Changes apply to the current sound; save it to keep them.");
    w.addTextEditor ("tags", t.joinIntoString (", "), "Tags");
    w.addTextEditor ("family", meta.familyName, "Sound Family (optional)");
    {
        juce::StringArray names { "(none)" };
        int selected = 0;
        for (const auto& c : soundCategories())
        {
            names.add (c.name);
            if (meta.category == c.id) selected = names.size() - 1;
        }
        w.addComboBox ("category", names, "Category");
        w.getComboBoxComponent ("category")->setSelectedItemIndex (selected, juce::dontSendNotification);
    }
    w.addButton ("Apply", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w.addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBrowser> safe (this);
    dialogs.show (w, [safe, meta] (juce::AlertWindow& win, int result) mutable {
        if (safe == nullptr || result != 1) return;
        meta.tags.clear();
        for (const auto& item : juce::StringArray::fromTokens (win.getTextEditorContents ("tags"), ",", ""))
        {
            const auto name = item.upToFirstOccurrenceOf ("=", false, false).trim();
            if (name.isEmpty()) continue;
            const int weight = item.containsChar ('=') ? juce::jlimit (0, 100, item.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue()) : 80;
            meta.tags.push_back ({ name, weight });
        }
        {
            const int ci = win.getComboBoxComponent ("category")->getSelectedItemIndex();
            meta.category = ci > 0 && ci <= (int) soundCategories().size() ? juce::String (soundCategories()[(size_t) ci - 1].id) : juce::String();
        }
        const auto family = win.getTextEditorContents ("family").trim();
        if (family != meta.familyName)
        {
            meta.familyName = family;
            meta.familyId = family.isEmpty() ? juce::String() : juce::Uuid().toDashedString(); // a new user family
            meta.variantRole = family.isEmpty() ? juce::String() : juce::String ("custom");
        }
        safe->proc.setCurrentSoundMetadata (meta);
        safe->refresh();
    });
}

void PresetBrowser::exportSound()
{
    chooser = std::make_unique<juce::FileChooser> ("Export Sound", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (proc.getCurrentPresetName() + ".json"), "*.json");
    juce::Component::SafePointer<PresetBrowser> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [safe] (const juce::FileChooser& fc) {
        if (safe == nullptr || fc.getResult() == juce::File()) return;
        const auto error = writeAtomically (fc.getResult(), toJson (safe->proc.captureSound (safe->proc.getCurrentPresetName())), maxPresetFileBytes);
        if (safe->onStatus) safe->onStatus (error.isEmpty() ? "Exported to " + fc.getResult().getFileName() : "Export failed: " + error, error.isNotEmpty());
    });
}

void PresetBrowser::importSound()
{
    chooser = std::make_unique<juce::FileChooser> ("Import Sound", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.json");
    juce::Component::SafePointer<PresetBrowser> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc) {
        if (safe == nullptr || fc.getResult() == juce::File()) return;
        // always as a new preset: a file never replaces a preset that is here (UserLibrary::importFile)
        Preset p;
        const auto error = safe->proc.userLibrary().importFile (fc.getResult(), &p);
        if (safe->onStatus) safe->onStatus (error.isEmpty() ? "Imported as \"" + p.name + "\"." : "Import failed: " + error, error.isNotEmpty());
        safe->refresh();
    });
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    paintPanel (g, detailArea, tok, "Sound");
}

void PresetBrowser::resized()
{
    auto r = getLocalBounds().reduced (14, 10);
    auto top = r.removeFromTop (36);
    title.setBounds (top.removeFromLeft (120));
    close.setBounds (top.removeFromRight (90).reduced (0, 2));
    top.removeFromRight (8);
    revert.setBounds (top.removeFromRight (80).reduced (0, 2));
    top.removeFromRight (16);
    redo.setBounds (top.removeFromRight (64).reduced (0, 2));
    top.removeFromRight (4);
    undo.setBounds (top.removeFromRight (64).reduced (0, 2));
    counts.setBounds (top);
    r.removeFromTop (8);

    auto right = r.removeFromRight (juce::jmax (280, r.getWidth() * 27 / 100));
    r.removeFromRight (12);
    auto row1 = r.removeFromTop (32);
    exploreBtn.setBounds (row1.removeFromRight (100));
    row1.removeFromRight (6);
    if (exploreMode)
    {
        generateBtn.setBounds (row1.removeFromRight (130));
        row1.removeFromRight (10);
        practical.setBounds (row1.removeFromLeft (260));
    }
    favourites.setBounds (row1.removeFromRight (100));
    row1.removeFromRight (6);
    source.setBounds (row1.removeFromRight (160));
    row1.removeFromRight (6);
    search.setBounds (row1);
    r.removeFromTop (8);
    auto row2 = r.removeFromTop (30);
    category.setBounds (row2.removeFromLeft (160));
    row2.removeFromLeft (8);
    clear.setBounds (row2.removeFromRight (64));
    row2.removeFromRight (4);
    andOr.setBounds (row2.removeFromRight (56));
    row2.removeFromRight (8);
    // chips flow in the remaining width (wrapping to a second row if needed)
    auto chipArea = row2;
    int x = chipArea.getX(), y = chipArea.getY();
    for (auto* c : chips)
    {
        const int w = juce::GlyphArrangement::getStringWidthInt (font (13.0f, true), c->getButtonText()) + 24;
        if (x + w > chipArea.getRight()) { x = chipArea.getX(); y += 34; }
        c->setBounds (x, y, w, 28);
        x += w + 6;
    }
    r.removeFromTop (juce::jmax (0, y - chipArea.getY()) + 4);
    selection.setBounds (r.removeFromTop (20));
    approxNote.setBounds (r.removeFromTop (20));
    list.setBounds (r);

    detailArea = right;
    auto d = panelContent (right, 14, 10);
    detailName.setBounds (d.removeFromTop (24));
    detailMeta.setBounds (d.removeFromTop (40));
    detailTags.setBounds (d.removeFromTop (44));
    auto buttons = d.removeFromBottom (5 * 40);
    if (exploreMode)
    {
        // locks: A B C D / Motion Space FX
        auto lockArea = d.removeFromBottom (64);
        auto l1 = lockArea.removeFromTop (30), l2 = lockArea.removeFromTop (30);
        for (int i = 0; i < 4; ++i) locks[i]->setBounds (l1.removeFromLeft (l1.getWidth() / (4 - i)));
        for (int i = 4; i < 7; ++i) locks[i]->setBounds (l2.removeFromLeft (l2.getWidth() / (7 - i)));
        d.removeFromBottom (6);
        exploreInfo.setBounds (d.removeFromBottom (64));
        d.removeFromBottom (6);
    }
    auto family = d.removeFromBottom (34);
    familyPrev.setBounds (family.removeFromLeft (34));
    familyNext.setBounds (family.removeFromRight (34));
    familyLabel.setBounds (family);
    d.removeFromBottom (6);
    similar.setBounds (d.removeFromBottom (32));
    d.removeFromBottom (6);
    detailDesc.setBounds (d);
    auto line = [&buttons] { return buttons.removeFromTop (40).reduced (0, 4); };
    init.setBounds (line());
    saveAsBtn.setBounds (line());
    auto l3 = line();
    remove.setBounds (l3.removeFromLeft (l3.getWidth() / 2 - 3));
    tags.setBounds (l3.withTrimmedLeft (3));
    auto l4 = line();
    importBtn.setBounds (l4.removeFromLeft (l4.getWidth() / 2 - 3));
    exportBtn.setBounds (l4.withTrimmedLeft (3));
    auto l5 = line();
    showFolder.setBounds (l5.removeFromLeft (l5.getWidth() / 2 - 3));
    rescan.setBounds (l5.withTrimmedLeft (3));
}
} // namespace ui
