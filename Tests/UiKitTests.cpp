// Stage 6E-1 (docs/DECISIONS.md D-079): the editor on the CheebowAudioKit UI keeps SONOVEIL's behaviour.
// What the screenshots cannot show is checked here:
//   - the series palette (col::) is the Kit theme's; the SONOVEIL tokens
//   - header: SIMPLE / ADVANCED (widths, rounded corners, pressing the shown view closes the browser), the logo only below
//     1100 px, OUT (text, 0 dB on double-click as one gesture, centre fill)
//   - status line: a message 5 s in the text colour, an error 30 s in red with "! ", then the idle text
//   - a modulation source dropped on a knob: the route, the ring, the status line; an unknown source: an error
//   - keys belong to the host: every part but text fields and the preset list (Up / Down audition) hands the focus to the
//     editor (the Kit's KeyboardFocusGuard)
//   - dialogs (Save, Browser Save As / Edit Tags, Replace Preset): in the editor's theme; closing the editor closes them
//     unanswered (nothing is saved, no callback reaches the gone editor)
//   - two editors: pages, browser, status line and LookAndFeel are each editor's own
//   - a disabled value control (an FM operator the algorithm leaves out, a VA pulse width): double-click, Option-click and
//     right-click change nothing, open nothing and tell the host nothing (Kit SDK 0.7.0; Kit stage 6F-5)
// Typed values (and text that is no value) are checked by ValueTextTests; the dial sizes by UiTests; the pictures by the
// snapshots (Tests/TestMain.cpp --snapshot).
#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <cheebow/audio/ui/Focus.h>
#include <cheebow/audio/ui/Theme.h>
#include <cheebow/audio/ui/Widgets.h>

#include <CoreFoundation/CoreFoundation.h>
#include <cstdio>
#include <map>
#include <typeinfo>
#include <juce_core/juce_core.h>

namespace
{
namespace kit = cheebow::audio::ui;

void pump (double seconds = 0.05) { CFRunLoopRunInMode (kCFRunLoopDefaultMode, seconds, false); }

template <typename T>
void collect (juce::Component& c, std::vector<T*>& out)
{
    if (auto* t = dynamic_cast<T*> (&c)) out.push_back (t);
    for (auto* child : c.getChildren()) collect (*child, out);
}

juce::TextButton* buttonWithText (juce::Component& root, const juce::String& text)
{
    std::vector<juce::TextButton*> all;
    collect (root, all);
    for (auto* b : all)
        if (b->getButtonText() == text) return b;
    return nullptr;
}

struct GestureCount final : juce::AudioProcessorParameter::Listener
{
    explicit GestureCount (juce::AudioProcessorParameter& p) : param (p) { param.addListener (this); }
    ~GestureCount() override { param.removeListener (this); }
    void parameterValueChanged (int, float) override { ++changes; }
    void parameterGestureChanged (int, bool starting) override { ++(starting ? begins : ends); }
    juce::AudioProcessorParameter& param;
    int changes = 0, begins = 0, ends = 0;
};

// a user folder of its own, so the dialogs' saves never touch the real one
struct TempUserFolder
{
    TempUserFolder()
    {
        before = SonoveilAudioProcessor::userLibraryRootOverride;
        root = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sonoveil-uikit-" + juce::Uuid().toDashedString());
        root.createDirectory();
        SonoveilAudioProcessor::userLibraryRootOverride = root;
    }
    ~TempUserFolder()
    {
        SonoveilAudioProcessor::userLibraryRootOverride = before;
        root.deleteRecursively();
    }
    int presetFiles() const { return root.findChildFiles (juce::File::findFiles, true, "*").size(); }
    juce::StringPairArray contents() const // every file of the folder and its content
    {
        juce::StringPairArray all;
        for (const auto& f : root.findChildFiles (juce::File::findFiles, true, "*")) all.set (f.getRelativePathFrom (root), f.loadFileAsString());
        return all;
    }
    juce::File root, before;
};

int openModals() { return juce::ModalComponentManager::getInstance()->getNumModalComponents(); }
} // namespace

class UiKitTests final : public juce::UnitTest
{
public:
    UiKitTests() : juce::UnitTest ("UI on the CheebowAudioKit (6E-1)", "uikit") {}

    void runTest() override
    {
        beginTest ("the series palette is the Kit theme's; SONOVEIL's tokens");
        {
            const auto& t = ui::sonoveilTokens();
            expect (t.productName == "SONOVEIL");
            expect (t.accent == juce::Colour (0xffeba2b8) && t.accentPartner == juce::Colour (0xffc9a6e6));
            const kit::Theme kitDefault;
            expect (ui::col::bg == kitDefault.background && ui::col::panel == kitDefault.panel && ui::col::panelHi == kitDefault.panelRaised);
            expect (ui::col::outline == kitDefault.outline && ui::col::text == kitDefault.text && ui::col::textDim == kitDefault.textSecondary);
            expect (ui::col::good == kitDefault.good && ui::col::bad == kitDefault.bad && ui::col::devTag == kitDefault.devTag);
            expect (ui::col::bg == t.background && ui::col::textDim == t.textSecondary);
        }

        SonoveilAudioProcessor p;
        std::unique_ptr<juce::AudioProcessorEditor> owned (p.createEditor());
        auto& ed = dynamic_cast<SonoveilAudioProcessorEditor&> (*owned);

        beginTest ("header: SIMPLE / ADVANCED 90 : 108 (76 : 92 below 1100 px), every corner rounded; the logo only below 1100 px");
        {
            auto& view = ed.getViewSwitch();
            auto& header = ed.getHeader();
            expect (view.getParentComponent() == &header);
            expect (view.size() == 2 && view.button (0).getButtonText() == "SIMPLE" && view.button (1).getButtonText() == "ADVANCED");
            expect (kit::hasRoundedCorners (view.button (0)) && kit::hasRoundedCorners (view.button (1)));
            expect (view.button (0).isConnectedOnRight() && view.button (1).isConnectedOnLeft()); // as before (the text's margins)
            expectEquals (view.button (0).getWidth(), 90);
            expectEquals (view.button (1).getWidth(), 108);
            expect (header.logoBounds().getWidth() > 38, "the wordmark at the default size");
            ed.setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
            expectEquals (view.button (0).getWidth(), 76);
            expectEquals (view.button (1).getWidth(), 92);
            expectEquals (header.logoBounds().getWidth(), 38);
            ed.setSize (SonoveilAudioProcessorEditor::defaultWidth, SonoveilAudioProcessorEditor::defaultHeight);
            expect (header.logoBounds().getWidth() > 38);
        }

        beginTest ("header: the view buttons switch the page; pressing the shown view closes the browser");
        {
            auto& view = ed.getViewSwitch();
            view.button (1).onClick();
            expect (ed.isAdvancedVisible() && view.getSelectedIndex() == 1);
            view.button (0).onClick();
            expect (! ed.isAdvancedVisible() && view.getSelectedIndex() == 0);
            ed.showBrowser (true);
            expect (ed.isBrowserVisible());
            view.button (0).onClick(); // SIMPLE again
            expect (! ed.isBrowserVisible() && ! ed.isAdvancedVisible());
            ed.showPage (true);
            expectEquals (view.getSelectedIndex(), 1, "showPage selects the button");
            ed.showPage (false);
        }

        beginTest ("header: the preset name opens the browser; OUT shows x.x dB, fills from 0 dB, double-click = 0 dB in one gesture");
        {
            auto& header = ed.getHeader();
            header.presetNameButton().onClick();
            expect (ed.isBrowserVisible());
            header.presetNameButton().onClick();
            expect (! ed.isBrowserVisible());

            auto* out = header.outputSlider();
            expect (out != nullptr);
            expect (out->getTextFromValue (-3.0) == "-3.0 dB" && out->getTextFromValue (0.0) == "0.0 dB" && out->getTextFromValue (-0.04) == "0.0 dB");
            expect ((bool) out->getProperties()["bipolar"]);
            auto* gain = p.apvts.getParameter (juce::String (std::string (sonoveil::params::masterOutputGain)));
            gain->setValueNotifyingHost (gain->convertTo0to1 (-12.0f));
            GestureCount w (*gain);
            expect (out->onDoubleClick != nullptr);
            out->onDoubleClick();
            expectWithinAbsoluteError (gain->convertFrom0to1 (gain->getValue()), 0.0f, 0.01f);
            expectEquals (w.begins, 1);
            expectEquals (w.ends, 1);
        }

        beginTest ("status line: a message 5 s, an error 30 s with \"! \", then the idle text");
        {
            auto& status = ed.getStatusLine();
            const auto idle = status.getText();
            expect (idle.startsWith ("Ready."));
            auto& host = static_cast<ui::ModulationHost&> (ed);
            host.assignModulation ("no-such-source", "layer.a.level"); // an error the editor reports
            expect (status.getText().startsWith ("! Not assigned: ") && status.getTone() == kit::StatusLine::Tone::error);
            const auto now = juce::Time::getMillisecondCounter();
            status.expireIfDue (now + 29000);
            expect (status.getText().startsWith ("! "), "an error stays 30 s");
            status.expireIfDue (now + 30500);
            expect (status.getText() == idle && status.getTone() == kit::StatusLine::Tone::normal);
        }

        beginTest ("a modulation source dropped on a knob: a route, the ring and a message; the knob takes the drop");
        {
            ed.showPage (true);
            ed.getAdvancedPage().tabs.setCurrentTabIndex (0);
            if (auto* layers = dynamic_cast<ui::LayersPage*> (ed.getAdvancedPage().tabs.getTabContentComponent (0))) { layers->select (0); layers->showView (1); }
            std::vector<ui::HostKnob*> knobs;
            collect (ed, knobs);
            ui::HostKnob* cutoff = nullptr;
            for (auto* k : knobs)
                if (k->getParameter() != nullptr && k->getParameter()->getParameterID() == "layer.a.filter.cutoff") cutoff = k;
            expect (cutoff != nullptr);
            if (cutoff != nullptr)
            {
                const juce::DragAndDropTarget::SourceDetails drop (juce::String (ui::modSourceDragPrefix) + "lfo1", nullptr, {});
                const juce::DragAndDropTarget::SourceDetails other (juce::String ("preset:x"), nullptr, {});
                expect (cutoff->isInterestedInDragSource (drop) && ! cutoff->isInterestedInDragSource (other));
                const auto routesBefore = p.getModRoutes().size();
                cutoff->itemDropped (drop);
                expectEquals ((int) p.getModRoutes().size(), (int) routesBefore + 1);
                expect (cutoff->slider.getProperties().contains ("modLo"), "the ring shows");
                expect (cutoff->slider.getTooltip().contains ("Modulation (outer ring"));
                // the message names the source and the knob, and says how to change it (D-090)
                expect (ed.getStatusLine().getText().contains ("LFO 1 > ") && ed.getStatusLine().getText().contains ("(25 %)")
                            && ed.getStatusLine().getText().contains ("Right-click the knob")
                        && ed.getStatusLine().getTone() == kit::StatusLine::Tone::info);
                const auto now = juce::Time::getMillisecondCounter();
                ed.getStatusLine().expireIfDue (now + 5500);
                expect (ed.getStatusLine().getText().startsWith ("Ready."), "a message goes after 5 s");
                // the whole knob takes the mouse (drops on the caption, clicks on an unassigned macro)
                bool self = false, children = false;
                cutoff->getInterceptsMouseClicks (self, children);
                expect (self && children);
            }
            ed.showPage (false);
        }

        beginTest ("keys belong to the host: every part but a text field hands the focus to the editor");
        {
            const auto* guard = ed.getFocusGuard();
            expect (guard != nullptr && kit::isFocusSink (ed));
            if (guard != nullptr)
            {
                ed.showPage (true);
                ed.showBrowser (true);
                std::vector<juce::Component*> all;
                collect (ed, all);
                int moved = 0, kept = 0;
                std::map<juce::String, int> focusableBefore; // parts JUCE lets take the focus (by default) that now hand it on
                for (auto* c : all)
                {
                    if (c == &ed) continue;
                    auto* target = guard->targetFor (c);
                    if (dynamic_cast<juce::TextEditor*> (c) != nullptr) { expect (target == nullptr, "a text field keeps the focus"); ++kept; }
                    else if (target != nullptr)
                    {
                        expect (target == &ed);
                        ++moved;
                        if (c->getWantsKeyboardFocus()) ++focusableBefore[typeid (*c).name()];
                    }
                    else expect (kit::mayHoldKeyboardFocus (*c), c->getName() + " would keep the keys");
                }
                expect (moved > 50 && kept > 0);
                juce::String parts;
                for (const auto& [type, n] : focusableBefore) parts << type << " x" << n << "; ";
                logMessage ("parts that took the focus on a click before and now hand the keys to the host: " + (parts.isEmpty() ? juce::String ("none") : parts));
                // the preset list keeps the keys (Up / Down audition, Return closes), as before
                std::vector<juce::ListBox*> lists;
                collect (ed.getBrowser(), lists);
                expect (lists.size() == 1);
                for (auto* l : lists) expect (guard->targetFor (l) == nullptr && l->getWantsKeyboardFocus(), "the preset list keeps the keys");
                ed.showBrowser (false);
                ed.showPage (false);
            }
        }

        beginTest ("a disabled value control (Kit SDK 0.7.0): double-click, Option-click and right-click change nothing, open nothing and tell nobody");
        {
            // disabled knobs: a layer on FM with the algorithm "2>1" (operators 3 and 4 do nothing; a carrier's Index and a
            // modulator's Level are off) and the VA pulse widths (off unless the wave is Pulse)
            auto* engine = p.apvts.getParameter ("layer.a.engine");
            const float engineBefore = engine->getValue();
            engine->setValueNotifyingHost (engine->convertTo0to1 (1.0f));
            ed.showPage (true);
            auto& adv = ed.getAdvancedPage();
            for (int i = 0; i < adv.tabs.getNumTabs(); ++i)
            {
                adv.tabs.setCurrentTabIndex (i);
                pump (0.3);
            }
            adv.tabs.setCurrentTabIndex (0);
            if (auto* layers = dynamic_cast<ui::LayersPage*> (adv.tabs.getTabContentComponent (0))) { layers->select (0); layers->showRhythm (false); }
            pump (0.5);
            std::vector<kit::ValueSlider*> sliders;
            collect (ed, sliders);
            for (int i = 0; i < adv.tabs.getNumTabs(); ++i)
                if (auto* content = adv.tabs.getTabContentComponent (i); content != nullptr && content->getParentComponent() == nullptr) collect (*content, sliders);

            struct HostEvents final : juce::AudioProcessorListener
            {
                int changes = 0, gestures = 0;
                void audioProcessorParameterChanged (juce::AudioProcessor*, int, float) override { ++changes; }
                void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override {}
                void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int) override { ++gestures; }
                void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int) override { ++gestures; }
            } events;
            juce::MemoryBlock stateBefore, stateAfter;
            p.getStateInformation (stateBefore);
            p.addListener (&events);
            const auto event = [] (juce::Slider& s, juce::ModifierKeys mods, int clicks) {
                const auto at = s.getLocalBounds().toFloat().getCentre();
                const auto now = juce::Time::getCurrentTime();
                return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, mods, juce::MouseInputSource::defaultPressure,
                                         juce::MouseInputSource::defaultOrientation, juce::MouseInputSource::defaultRotation,
                                         juce::MouseInputSource::defaultTiltX, juce::MouseInputSource::defaultTiltY, &s, &s, now, at, now, clicks, false);
            };
            const auto editing = [] (juce::Slider& s) {
                for (auto* c : s.getChildren())
                    if (auto* box = dynamic_cast<juce::Label*> (c); box != nullptr && box->getCurrentTextEditor() != nullptr) return true;
                return false;
            };
            using MK = juce::ModifierKeys;
            int disabled = 0, pulseWidth = 0, fm = 0;
            for (auto* s : sliders)
            {
                if (s->isEnabled()) continue;
                ++disabled;
                if (auto* knob = dynamic_cast<ui::HostKnob*> (s->getParentComponent()); knob != nullptr && knob->getParameter() != nullptr)
                {
                    const auto id = knob->getParameter()->getParameterID();
                    if (id.contains (".pw")) ++pulseWidth;
                    if (id.contains (".fm.op")) ++fm;
                }
                const double value = s->getValue();
                s->mouseDown (event (*s, MK (MK::leftButtonModifier | MK::altModifier), 1)); // Option-click: the default value
                s->mouseUp (event (*s, MK (MK::altModifier), 1));
                s->mouseDown (event (*s, MK (MK::leftButtonModifier), 1));                  // double-click: the text box
                s->mouseUp (event (*s, {}, 1));
                s->mouseDown (event (*s, MK (MK::leftButtonModifier), 2));
                s->mouseDoubleClick (event (*s, MK (MK::leftButtonModifier), 2));
                s->mouseUp (event (*s, {}, 2));
                expect (! editing (*s), "no text box");
                s->hideTextBox (true);
                s->mouseDown (event (*s, MK (MK::rightButtonModifier), 1));                  // right-click: the menu
                s->mouseUp (event (*s, {}, 1));
                expect (! juce::PopupMenu::dismissAllActiveMenus(), "no menu");
                expect (juce::exactlyEqual (s->getValue(), value), "the value stays");
            }
            pump (0.3);
            p.removeListener (&events);
            p.getStateInformation (stateAfter);
            logMessage ("disabled value controls: " + juce::String (disabled) + " (VA pulse width " + juce::String (pulseWidth) + ", FM operators " + juce::String (fm) + ")");
            expect (pulseWidth >= 1 && fm >= 1, "both kinds were found");
            expectEquals (events.changes, 0);
            expectEquals (events.gestures, 0);
            expect (stateAfter == stateBefore, "the state is as it was");
            engine->setValueNotifyingHost (engineBefore);
            ed.showPage (false);
            pump (0.1);
        }

        beginTest ("two editors: pages, browser, status line and LookAndFeel are each editor's own");
        {
            SonoveilAudioProcessor p2;
            std::unique_ptr<juce::AudioProcessorEditor> owned2 (p2.createEditor());
            auto& ed2 = dynamic_cast<SonoveilAudioProcessorEditor&> (*owned2);
            expect (&ed.getLookAndFeel() != &ed2.getLookAndFeel());
            ed.showPage (true);
            ed.showBrowser (true);
            expect (! ed2.isAdvancedVisible() && ! ed2.isBrowserVisible() && ed2.getViewSwitch().getSelectedIndex() == 0);
            static_cast<ui::ModulationHost&> (ed).assignModulation ("no-such-source", "layer.a.level");
            expect (ed2.getStatusLine().getText().startsWith ("Ready."));
            ed.getHeader().setPresetName ("One");
            ed2.getHeader().setPresetName ("Two");
            expect (ed.getHeader().presetNameButton().getTitle().contains ("One") && ed2.getHeader().presetNameButton().getTitle().contains ("Two"));
            ed.showBrowser (false);
            ed.showPage (false);
        }
        owned.reset();

        // The dialogs open real windows on the desktop; AppKit then keeps threads of its own running, which the heap watch of
        // RealtimeTests would see. So they run in a child process (sonoveil_tests --uikit-dialogs-child).
        beginTest ("dialogs (in a child process): Save, Replace Preset, Save As, Edit Tags; closing the editor closes them unanswered");
        {
            juce::ChildProcess child;
            const auto exe = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
            expect (child.start (juce::StringArray { exe.getFullPathName(), "--uikit-dialogs-child" }));
            const bool ended = child.waitForProcessToFinish (60000);
            const auto output = child.readAllProcessOutput();
            if (! ended) child.kill();
            logMessage (output.trim());
            expect (ended, "the child did not end");
            expectEquals ((int) child.getExitCode(), 0);
        }
    }
};

static UiKitTests uiKitTests;

// Not registered: run only by sonoveilUiKitDialogsChild.
class UiKitDialogTests final : public juce::UnitTest
{
public:
    UiKitDialogTests() : juce::UnitTest ("UI on the CheebowAudioKit (6E-1): dialogs", "uikit-dialogs") {}

    // pumps the message loop until `done` or `seconds` have passed
    template <typename Condition>
    static bool pumpUntil (Condition done, double seconds = 3.0)
    {
        const auto end = juce::Time::getMillisecondCounterHiRes() + seconds * 1000.0;
        while (! done() && juce::Time::getMillisecondCounterHiRes() < end) pump (0.02);
        return done();
    }

    void runTest() override
    {
        beginTest ("closing the editor with the Save dialog open: closed unanswered, nothing saved");
        {
            TempUserFolder folder;
            SonoveilAudioProcessor p3;
            std::unique_ptr<juce::AudioProcessorEditor> e (p3.createEditor());
            auto& ed3 = dynamic_cast<SonoveilAudioProcessorEditor&> (*e);
            const int filesBefore = folder.presetFiles();
            expect (ed3.getHeader().onSave != nullptr);
            ed3.getHeader().onSave();
            expectEquals (ed3.getDialogs().openCount(), 1);
            auto windows = ed3.getDialogs().openWindows();
            expect (windows.size() == 1 && windows.front()->getName() == "Save Preset");
            if (! windows.empty())
                expect (&windows.front()->getLookAndFeel() == &ed3.getLookAndFeel(), "the dialog is drawn in the editor's theme");
            e.reset();
            pumpUntil ([] { return openModals() == 0; });
            expectEquals (openModals(), 0);
            expectEquals (folder.presetFiles(), filesBefore);
        }

        beginTest ("Save, then Replace Preset: the question is in the editor's theme; closing the editor answers nothing");
        {
            TempUserFolder folder;
            SonoveilAudioProcessor p4;
            expect (p4.saveUserPreset ("Taken").isEmpty());
            p4.loadFactoryPreset (1); // another sound: saving it as "Taken" asks first
            std::unique_ptr<juce::AudioProcessorEditor> e (p4.createEditor());
            auto& ed4 = dynamic_cast<SonoveilAudioProcessorEditor&> (*e);
            const auto before = folder.contents();
            ed4.getHeader().onSave();
            auto windows = ed4.getDialogs().openWindows();
            expect (windows.size() == 1);
            if (windows.size() == 1)
            {
                if (auto* field = windows.front()->getTextEditor ("text")) field->setText ("Taken");
                windows.front()->exitModalState (1); // Save
                pumpUntil ([&] { auto open = ed4.getDialogs().openWindows(); return open.size() == 1 && open.front()->getName() == "Replace Preset"; });
                windows = ed4.getDialogs().openWindows();
                expect (windows.size() == 1 && windows.front()->getName() == "Replace Preset");
                if (windows.size() == 1)
                    expect (&windows.front()->getLookAndFeel() == &ed4.getLookAndFeel());
            }
            e.reset();
            pumpUntil ([] { return openModals() == 0; });
            expectEquals (openModals(), 0);
            expect (folder.contents() == before, "the preset was not replaced (the folder is as it was)");
        }

        beginTest ("the browser's Save As and Edit Tags: closing the editor closes them unanswered");
        {
            TempUserFolder folder;
            SonoveilAudioProcessor p5;
            std::unique_ptr<juce::AudioProcessorEditor> e (p5.createEditor());
            auto& ed5 = dynamic_cast<SonoveilAudioProcessorEditor&> (*e);
            ed5.showBrowser (true);
            const auto metaBefore = p5.getCurrentSound().tags.size();
            auto* saveAs = buttonWithText (ed5.getBrowser(), "Save As...");
            auto* tags = buttonWithText (ed5.getBrowser(), "Edit Tags...");
            expect (saveAs != nullptr && tags != nullptr);
            if (saveAs != nullptr && tags != nullptr)
            {
                saveAs->onClick();
                tags->onClick();
                expectEquals (openModals(), 2);
                std::vector<juce::AlertWindow*> open;
                for (int i = 0; i < juce::ModalComponentManager::getInstance()->getNumModalComponents(); ++i)
                    if (auto* w = dynamic_cast<juce::AlertWindow*> (juce::ModalComponentManager::getInstance()->getModalComponent (i))) open.push_back (w);
                expectEquals ((int) open.size(), 2);
                for (auto* w : open) expect (&w->getLookAndFeel() == &ed5.getLookAndFeel(), w->getName() + ": the editor's theme");
            }
            e.reset();
            pumpUntil ([] { return openModals() == 0; });
            expectEquals (openModals(), 0);
            expectEquals (folder.presetFiles(), 0);
            expectEquals ((int) p5.getCurrentSound().tags.size(), (int) metaBefore);
        }
    }
};

int sonoveilUiKitDialogsChild(); // Tests/TestMain.cpp: sonoveil_tests --uikit-dialogs-child
int sonoveilUiKitDialogsChild()
{
    UiKitDialogTests tests;
    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runTests ({ &tests });
    int failures = 0, passes = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        failures += runner.getResult (i)->failures;
        passes += runner.getResult (i)->passes;
    }
    std::printf ("uikit dialogs: %d passed, %d failed\n", passes, failures);
    return failures == 0 && passes > 0 ? 0 : 1;
}
