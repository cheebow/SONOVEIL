// Phase 7 UI redesign (docs/UI_REDESIGN.md): every visible dial is at least knobSize::S across, at the
// plug-in's default and minimum sizes and in the Standalone (with the keyboard strip). Pages are added
// here as they are redesigned. This checks the layout only; how the knobs feel is checked by a person.
#include "PluginEditor.h"
#include "PluginProcessor.h"
#include "UI/Pages.h"
#include "UI/FxViz.h"
#include "Core/FxTypes.h"

#include <juce_core/juce_core.h>

namespace
{
bool reallyVisible (const juce::Component& c, const juce::Component& root)
{
    for (auto* p = &c; p != nullptr; p = p->getParentComponent())
    {
        if (p == &root) return true; // the editor itself is not on the desktop in a test
        if (! p->isVisible()) return false;
    }
    return false;
}

// Smallest visible dial below `root` (diameter of the rotary area); `where` names it.
int smallestDial (juce::Component& root, juce::String& where, int& count)
{
    int smallest = 10000;
    count = 0;
    std::function<void (juce::Component&)> walk = [&] (juce::Component& c) {
        if (auto* k = dynamic_cast<ui::Knob*> (&c); k != nullptr && reallyVisible (*k, root) && k->getWidth() > 0)
        {
            const int d = juce::jmin (k->slider.getWidth(), k->slider.getHeight() - k->slider.getTextBoxHeight());
            ++count;
            if (d < smallest) { smallest = d; where = k->caption.getText(); }
        }
        for (auto* child : c.getChildren()) walk (*child);
    };
    walk (root);
    return smallest;
}

void setP (SonoveilAudioProcessor& p, const juce::String& id, float physical)
{
    auto* prm = p.apvts.getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (physical));
}

juce::MouseEvent mouseAt (juce::Component& c, juce::Point<float> pos, juce::Point<float> down)
{
    return { juce::Desktop::getInstance().getMainMouseSource(), pos, {}, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c,
             juce::Time::getCurrentTime(), down, juce::Time::getCurrentTime(), 1, pos != down };
}

void repaintInto (juce::Component& c)
{
    juce::Image img (juce::Image::ARGB, c.getWidth(), c.getHeight(), true);
    juce::Graphics g (img);
    c.paint (g); // rebuilds the draggable dots
}
} // namespace

class UiLayoutTests final : public juce::UnitTest
{
public:
    UiLayoutTests() : juce::UnitTest ("Phase 7 UI: dial sizes", "SONOVEIL") {}

    void checkLayers (SonoveilAudioProcessor& proc, SonoveilAudioProcessorEditor& ed, const juce::String& label)
    {
        ed.showPage (true);
        auto& adv = ed.getAdvancedPage();
        adv.tabs.setCurrentTabIndex (0);
        auto* layers = dynamic_cast<ui::LayersPage*> (adv.tabs.getTabContentComponent (0));
        expect (layers != nullptr);
        if (layers == nullptr) return;
        for (int engine = 0; engine < 5; ++engine)
        {
            setP (proc, "layer.a.engine", (float) engine);
            layers->select (0);
            layers->refresh();
            for (int view = 0; view < 4; ++view)
            {
                layers->showView (view);
                juce::String where;
                int count = 0;
                const int d = smallestDial (ed, where, count);
                expect (count > 0, label + ": no dial found in view " + juce::String (view));
                if (engine == 1 || view == 1) logMessage (label + ", engine " + juce::String (engine) + ", view " + juce::String (view) + ": " + juce::String (count) + " dials, smallest " + juce::String (d) + " px (" + where + ")");
                expect (d >= ui::knobSize::S - 1, label + ", engine " + juce::String (engine) + ", view " + juce::String (view) + ": \"" + where + "\" is "
                                                      + juce::String (d) + " px across");
            }
        }
        setP (proc, "layer.a.engine", 0.0f);
    }

    void checkPage (SonoveilAudioProcessorEditor& ed, int tab, const juce::String& label)
    {
        ed.showPage (true);
        auto& adv = ed.getAdvancedPage();
        adv.tabs.setCurrentTabIndex (tab);
        juce::String where;
        int count = 0;
        const int d = smallestDial (ed, where, count);
        expect (count > 0, label + ": no dial found");
        logMessage (label + ": " + juce::String (count) + " dials, smallest " + juce::String (d) + " px (" + where + ")");
        expect (d >= ui::knobSize::S - 1, label + ": \"" + where + "\" is " + juce::String (d) + " px across");
    }

    void runTest() override
    {
        beginTest ("Simple: every visible dial >= 34 px (default, minimum)");
        {
            SonoveilAudioProcessor proc;
            std::unique_ptr<juce::AudioProcessorEditor> e (proc.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            ed.showPage (false);
            for (int size = 0; size < 2; ++size)
            {
                if (size == 1) ed.setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
                juce::String where;
                int count = 0;
                const int d = smallestDial (ed.getSimplePage(), where, count);
                expectEquals (count, 16, "all sixteen macros visible");
                expect (d >= ui::knobSize::S - 1, "Simple: " + where + " is " + juce::String (d) + " px");
            }
        }
        beginTest ("MODULATION / MOTION / MACROS: every visible dial >= 34 px (default, minimum); the LFO picture drags phase and offset");
        {
            SonoveilAudioProcessor proc;
            std::unique_ptr<juce::AudioProcessorEditor> e (proc.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            for (int size = 0; size < 2; ++size)
            {
                if (size == 1) ed.setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
                const juce::String at = size == 0 ? " default" : " minimum";
                ed.showPage (true);
                auto& adv = ed.getAdvancedPage();
                adv.tabs.setCurrentTabIndex (1);
                expect (adv.modulation != nullptr);
                // one modulator of each kind (LFO, MSEG, Random, Step, Follower, Math)
                for (int source : { (int) sonoveil::mod::lfo1, (int) sonoveil::mod::mseg1, (int) sonoveil::mod::random1, (int) sonoveil::mod::seq1,
                                    (int) sonoveil::mod::follower1, (int) sonoveil::mod::math1 })
                {
                    adv.modulation->select (source);
                    expectEquals (adv.modulation->selectedSource(), source);
                    juce::String where;
                    int count = 0;
                    const int d = smallestDial (ed, where, count);
                    expect (count > 0, "MODULATION" + at + ": no dial for source " + juce::String (source));
                    expect (d >= ui::knobSize::S - 1, "MODULATION" + at + ", source " + juce::String (source) + ": \"" + where + "\" is " + juce::String (d) + " px across");
                }
                adv.modulation->select (sonoveil::mod::lfo1);
                checkPage (ed, 2, "MOTION" + at);
                checkPage (ed, 5, "MACROS" + at);
                // MACROS: every source can be selected (rows are rebuilt), also with routes
                if (adv.assign != nullptr)
                {
                    proc.addModRoute ("macro.sound.1", "layer.a.filter.cutoff");
                    proc.addModRoute ("velocity", "layer.a.level");
                    adv.assign->refresh();
                    for (int s = sonoveil::mod::modWheel; s < sonoveil::mod::numSources; ++s) adv.assign->selectSource (s);
                    adv.assign->selectSource (sonoveil::mod::macroSound1);
                    juce::String where;
                    int count = 0;
                    smallestDial (ed, where, count);
                    expectEquals (count, 16, "MACROS" + at + ": the sixteen macro dials");
                }
            }
            // the LFO picture: dragging right / up changes Phase / Offset, in one gesture each
            auto& adv = ed.getAdvancedPage();
            adv.tabs.setCurrentTabIndex (1);
            adv.modulation->select (sonoveil::mod::lfo1);
            juce::Component* picture = nullptr;
            for (auto* child : adv.modulation->getChildren())
                if (auto* tip = dynamic_cast<juce::SettableTooltipClient*> (child); tip != nullptr && tip->getTooltip().startsWith ("One cycle")) picture = child;
            expect (picture != nullptr, "the LFO picture");
            if (picture != nullptr)
            {
                auto* phase = proc.apvts.getParameter ("mod.lfo1.phase");
                auto* offset = proc.apvts.getParameter ("mod.lfo1.offset");
                const float p0 = phase->getValue(), o0 = offset->getValue();
                const juce::Point<float> down (100.0f, 100.0f), to (60.0f, 70.0f);
                picture->mouseDown (mouseAt (*picture, down, down));
                picture->mouseDrag (mouseAt (*picture, to, down));
                picture->mouseUp (mouseAt (*picture, to, down));
                expect (std::abs (phase->getValue() - p0) > 0.01f, "phase follows the sideways drag");
                expect (offset->getValue() > o0 + 0.01f, "offset rises with an upward drag");
            }
        }
        beginTest ("SPACE: every visible dial >= 34 px");
        {
            SonoveilAudioProcessor proc;
            std::unique_ptr<juce::AudioProcessorEditor> e (proc.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            checkPage (ed, 3, "SPACE default");
            ed.setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
            checkPage (ed, 3, "SPACE minimum");
        }
        beginTest ("FX: every visible dial >= 34 px, for every effect type with the most parameters (Master 1)");
        {
            SonoveilAudioProcessor proc;
            std::unique_ptr<juce::AudioProcessorEditor> e (proc.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            ed.showPage (true);
            auto& adv = ed.getAdvancedPage();
            adv.tabs.setCurrentTabIndex (4);
            const int slot = sonoveil::fx::firstSlot[sonoveil::fx::busMaster];
            for (int size = 0; size < 2; ++size)
            {
                if (size == 1) ed.setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
                int worst = 10000;
                juce::String worstWhere;
                for (int t = 1; t < sonoveil::fx::numTypes; ++t)
                {
                    setP (proc, juce::String (sonoveil::fx::slotParamId (slot, "type")), (float) t);
                    adv.fx->selectBus (sonoveil::fx::busMaster);
                    adv.fx->selectSlot (slot);
                    adv.fx->refreshNow();
                    juce::String where;
                    int count = 0;
                    const int d = smallestDial (ed, where, count);
                    if (d < worst) { worst = d; worstWhere = juce::String (std::string (sonoveil::fx::info (t).name)) + " / " + where; }
                }
                logMessage (juce::String (size == 0 ? "default" : "minimum") + ": smallest dial " + juce::String (worst) + " px (" + worstWhere + ")");
                expect (worst >= ui::knobSize::S - 1, "FX " + juce::String (size == 0 ? "default" : "minimum") + ": " + worstWhere + " is " + juce::String (worst) + " px");
            }
        }
        beginTest ("FX pictures: a dragged dot follows the mouse (several moves, repainted between)");
        {
            namespace fxr = sonoveil::fx;
            const int slot = fxr::firstSlot[fxr::busMaster];
            for (auto t : { fxr::Type::parametricEq, fxr::Type::tiltEq, fxr::Type::hall, fxr::Type::compressor, fxr::Type::limiter })
            {
                SonoveilAudioProcessor proc; // fresh: each type starts from its own defaults
                setP (proc, juce::String (fxr::slotParamId (slot, "type")), (float) (int) t);
                ui::FxViz viz (proc.apvts, ui::sonoveilTokens());
                viz.setSize (700, 220);
                viz.setSlot (slot, (int) t);
                repaintInto (viz);
                const auto dots = viz.handlePositions();
                const auto name = juce::String (std::string (fxr::info ((int) t).name));
                expect (! dots.empty(), name + ": no dots");
                for (size_t i = 0; i < dots.size(); ++i)
                {
                    repaintInto (viz);
                    const auto start = viz.handlePositions()[i];
                    const auto grab = start + juce::Point<float> (3.0f, -2.0f); // off the centre
                    viz.mouseDown (mouseAt (viz, grab, grab));
                    juce::Point<float> target = start;
                    for (int step = 1; step <= 6; ++step)
                    {
                        const juce::Point<float> d ((float) step * 3.0f, (float) step * -2.0f);
                        target = start + d;
                        viz.mouseDrag (mouseAt (viz, grab + d, grab));
                        repaintInto (viz);
                    }
                    viz.mouseUp (mouseAt (viz, grab + (target - start), grab));
                    repaintInto (viz);
                    const auto end = viz.handlePositions()[i];
                    // the axis a dot is dragged on: x and y for the EQs, x for reverb / compressor, y for the limiter
                    const bool movesX = std::abs (end.x - start.x) > 0.5f, movesY = std::abs (end.y - start.y) > 0.5f;
                    expect (movesX || movesY, name + " dot " + juce::String ((int) i) + " did not move");
                    const bool relative = t == fxr::Type::hall && i == 0; // pre-delay: a finer, relative drag
                    if (relative) expect (end.x > start.x + 0.5f, "Hall pre-delay did not follow the drag");
                    if (movesX && t != fxr::Type::limiter && ! relative) expectWithinAbsoluteError (end.x, target.x, 2.0f, name + " dot " + juce::String ((int) i) + " x");
                    if (movesY && t != fxr::Type::hall && t != fxr::Type::compressor)
                        expectWithinAbsoluteError (end.y, target.y, 2.0f, name + " dot " + juce::String ((int) i) + " y");
                }
            }
        }
        beginTest ("FX pictures (FxVizMore): every type draws, and each of its dots moves with a drag");
        {
            namespace fxr = sonoveil::fx;
            const int slot = fxr::firstSlot[fxr::busMaster];
            int drawn = 0;
            for (int t = 1; t < fxr::numTypes; ++t)
            {
                if (ui::FxViz::kindOf (t) != ui::FxViz::Kind::special) continue;
                SonoveilAudioProcessor proc;
                setP (proc, juce::String (fxr::slotParamId (slot, "type")), (float) t);
                const auto& ti = fxr::info (t);
                for (int k = 0; k < ti.numParams; ++k) // the type's own defaults (as choosing it in the editor does)
                    proc.apvts.getParameter (juce::String (fxr::slotParamId (slot, "p" + std::to_string (k + 1))))
                        ->setValueNotifyingHost (fxr::normalised ((fxr::Type) t, k, ti.params[(size_t) k].defaultValue));
                ui::FxViz viz (proc.apvts, ui::sonoveilTokens());
                viz.setSize (700, 260);
                viz.setSlot (slot, t);
                repaintInto (viz);
                ++drawn;
                const auto name = juce::String (std::string (fxr::info (t).name));
                const auto dots = viz.handlePositions();
                for (size_t i = 0; i < dots.size(); ++i)
                {
                    repaintInto (viz);
                    const auto start = viz.handlePositions()[i];
                    viz.mouseDown (mouseAt (viz, start, start));
                    for (int step = 1; step <= 4; ++step)
                    {
                        const juce::Point<float> d ((float) step * 5.0f, (float) step * -4.0f);
                        viz.mouseDrag (mouseAt (viz, start + d, start));
                        repaintInto (viz);
                    }
                    viz.mouseUp (mouseAt (viz, start + juce::Point<float> (20.0f, -16.0f), start));
                    repaintInto (viz);
                    const auto end = viz.handlePositions()[i];
                    expect (end.getDistanceFrom (start) > 1.0f, name + " dot " + juce::String ((int) i) + " did not move");
                }
            }
            expect (drawn >= 20, "only " + juce::String (drawn) + " types drawn by FxVizMore");
        }
        beginTest ("LAYERS: every visible dial >= 34 px (default, minimum, Standalone)");
        {
            SonoveilAudioProcessor proc;
            std::unique_ptr<juce::AudioProcessorEditor> e (proc.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            checkLayers (proc, ed, "default 1200 x 800");
            ed.setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight);
            checkLayers (proc, ed, "minimum 1000 x 650");
        }
        {
            juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Standalone);
            SonoveilAudioProcessor proc;
            juce::AudioProcessor::setTypeOfNextNewPlugin (juce::AudioProcessor::wrapperType_Undefined);
            std::unique_ptr<juce::AudioProcessorEditor> e (proc.createEditor());
            auto& ed = *dynamic_cast<SonoveilAudioProcessorEditor*> (e.get());
            checkLayers (proc, ed, "Standalone");
            ed.setSize (SonoveilAudioProcessorEditor::minWidth, SonoveilAudioProcessorEditor::minHeight + 84);
            checkLayers (proc, ed, "Standalone minimum");
        }
    }
};

static UiLayoutTests uiLayoutTests;
