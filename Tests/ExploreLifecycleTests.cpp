// The Sound Explorer's worker (docs/PRE_RELEASE_QUALITY_FIX_REPORT.md R-07): it belongs to the browser,
// it is stopped and joined when the browser goes, and only the newest Generate ever reaches the list.
// The tests run on the message thread without a message loop, so the browser's timer does not fire:
// pollExplore() is what the timer would call.
#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <juce_core/juce_core.h>

#include <thread>

namespace
{
using ui::ExploreWorker;

struct HookReset
{
    ~HookReset()
    {
        ExploreWorker::beforeCandidate = nullptr;
        ExploreWorker::failNextStart = false;
    }
};

// The worker stops before candidate `index` until release() - or, when nobody releases, for `limitMs`.
struct Gate
{
    explicit Gate (int index, int limitMs = 20000)
    {
        ExploreWorker::beforeCandidate = [this, index, limitMs] (int i) {
            if (i != index || passed.exchange (true)) return;
            reached = true;
            for (int waited = 0; waited < limitMs && ! open.load(); ++waited) juce::Thread::sleep (1);
        };
    }
    bool waitUntilReached() const
    {
        for (int i = 0; i < 20000 && ! reached.load(); ++i) juce::Thread::sleep (1);
        return reached.load();
    }
    void release() { open = true; }
    std::atomic<bool> reached { false }, open { false }, passed { false };
};

bool pollUntilDone (ui::PresetBrowser& browser, int limitMs = 120000)
{
    for (int waited = 0; waited < limitMs; waited += 5)
    {
        if (browser.pollExplore()) return true;
        juce::Thread::sleep (5);
    }
    return false;
}

void prepareBrowser (ui::PresetBrowser& browser)
{
    sonoveil::presets::Query q;
    q.include.add ("Warm");
    browser.setQuery (q);
    browser.setExploreMode (true);
}

class ExploreLifecycleTests final : public juce::UnitTest
{
public:
    ExploreLifecycleTests() : juce::UnitTest ("Explore lifecycle", "explore") {}

    void runTest() override
    {
        beginTest ("Generate on the worker gives the same eight candidates as the synchronous path, and the worker is gone afterwards");
        {
            const HookReset reset;
            SonoveilAudioProcessor processor;
            std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
            auto& browser = dynamic_cast<SonoveilAudioProcessorEditor&> (*editor).getBrowser();
            prepareBrowser (browser);
            browser.generateNow (0);     // the next Generate takes seed 1
            browser.generateAsync();
            expect (! browser.generateEnabled());
            expect (pollUntilDone (browser));
            expect (browser.generateEnabled());
            expectEquals (browser.numExplored(), sonoveil::presets::exploreCount);
            expectEquals ((int) browser.exploredSeed(), 1);
            juce::StringArray fromWorker;
            for (int i = 0; i < browser.numRows(); ++i) fromWorker.add (browser.rowName (i));
            browser.generateNow (1);
            juce::StringArray direct;
            for (int i = 0; i < browser.numRows(); ++i) direct.add (browser.rowName (i));
            expect (fromWorker == direct && direct.size() == sonoveil::presets::exploreCount, "the worker's candidates differ from the synchronous ones");
            expectEquals (ExploreWorker::running.load(), 0);
        }

        beginTest ("the editor is destroyed in the middle of a Generate: the worker has ended when the destructor returns, and nothing arrives later");
        {
            const HookReset reset;
            auto processor = std::make_unique<SonoveilAudioProcessor>();
            std::unique_ptr<juce::AudioProcessorEditor> editor (processor->createEditor());
            auto& browser = dynamic_cast<SonoveilAudioProcessorEditor&> (*editor).getBrowser();
            prepareBrowser (browser);
            Gate gate (2);
            browser.generateAsync();
            expect (gate.waitUntilReached(), "the worker is building");
            expectEquals (ExploreWorker::running.load(), 1);
            std::thread releaser ([&] { juce::Thread::sleep (200); gate.release(); }); // the worker goes on while the destructor waits
            const auto start = juce::Time::getMillisecondCounter();
            editor.reset(); // stops and joins the worker: it does not finish the remaining candidates
            const auto took = juce::Time::getMillisecondCounter() - start;
            expectEquals (ExploreWorker::running.load(), 0, "a worker outlived its browser");
            releaser.join();
            expect (took < 5000, "joining the worker took " + juce::String ((int) took) + " ms: it finished its job instead of stopping");
            processor.reset(); // the processor goes after the editor, as in a host: no worker, no queued callback refers to either
            juce::Thread::sleep (50);
            expectEquals (ExploreWorker::running.load(), 0);
        }

        beginTest ("the worker stops inside a candidate (between the render blocks of the level match), not only between candidates");
        {
            const HookReset reset;
            SonoveilAudioProcessor processor;
            std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
            auto& browser = dynamic_cast<SonoveilAudioProcessorEditor&> (*editor).getBrowser();
            prepareBrowser (browser);
            // measured: one whole Generate without interference
            auto start = juce::Time::getMillisecondCounterHiRes();
            browser.generateAsync();
            expect (pollUntilDone (browser));
            const double whole = juce::Time::getMillisecondCounterHiRes() - start;
            // stopped right after it started: far less than one candidate's time
            std::atomic<bool> began { false };
            ExploreWorker::beforeCandidate = [&] (int) { began = true; };
            browser.generateAsync();
            while (! began.load()) juce::Thread::sleep (1);
            start = juce::Time::getMillisecondCounterHiRes();
            browser.setExploreMode (false); // cancels and joins
            const double stop = juce::Time::getMillisecondCounterHiRes() - start;
            expectEquals (ExploreWorker::running.load(), 0);
            expect (stop < juce::jmax (50.0, whole / sonoveil::presets::exploreCount * 0.75),
                    "stopping took " + juce::String (stop, 1) + " ms; a whole Generate takes " + juce::String (whole, 1) + " ms");
            logMessage ("  a Generate takes " + juce::String (whole, 0) + " ms; stopping one took " + juce::String (stop, 1) + " ms");
        }

        beginTest ("leaving Explore during a Generate, generating again, and the synchronous Generate: only the newest result is shown");
        {
            const HookReset reset;
            SonoveilAudioProcessor processor;
            std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
            auto& browser = dynamic_cast<SonoveilAudioProcessorEditor&> (*editor).getBrowser();
            prepareBrowser (browser);
            browser.generateNow (40);
            expectEquals ((int) browser.exploredSeed(), 40);
            {
                // leave Explore while the worker builds seed 41: the list keeps seed 40, the button works again
                Gate gate (1);
                browser.generateAsync();
                expect (gate.waitUntilReached());
                std::thread releaser ([&] { juce::Thread::sleep (50); gate.release(); });
                browser.setExploreMode (false);
                releaser.join();
                expect (browser.pollExplore(), "nothing is pending after leaving Explore");
                expect (browser.generateEnabled());
                expectEquals ((int) browser.exploredSeed(), 40);
                expectEquals (ExploreWorker::running.load(), 0);
                browser.setExploreMode (true);
            }
            {
                // a synchronous Generate while the worker builds: the worker's (older) result never replaces it
                Gate gate (1);
                browser.generateAsync(); // seed 42
                expect (gate.waitUntilReached());
                std::thread releaser ([&] { juce::Thread::sleep (50); gate.release(); });
                browser.generateNow (77);
                releaser.join();
                juce::Thread::sleep (100);
                expect (browser.pollExplore());
                expectEquals ((int) browser.exploredSeed(), 77);
                expect (browser.generateEnabled());
            }
            {
                // Generate again while one is running: the first is stopped, the second is shown
                Gate gate (1);
                browser.generateAsync(); // seed 78, held at the gate
                expect (gate.waitUntilReached());
                std::thread releaser ([&] { juce::Thread::sleep (50); gate.release(); });
                browser.generateAsync(); // seed 79: stops and joins 78 first
                releaser.join();
                expect (pollUntilDone (browser));
                expectEquals ((int) browser.exploredSeed(), 79);
                expectEquals (browser.numExplored(), sonoveil::presets::exploreCount);
            }
        }

        beginTest ("a worker that does not start leaves the button usable, and the next Generate works");
        {
            const HookReset reset;
            SonoveilAudioProcessor processor;
            std::unique_ptr<juce::AudioProcessorEditor> editor (processor.createEditor());
            auto& browser = dynamic_cast<SonoveilAudioProcessorEditor&> (*editor).getBrowser();
            prepareBrowser (browser);
            ExploreWorker::failNextStart = true;
            browser.generateAsync();
            expect (browser.generateEnabled(), "the button stayed disabled after the worker failed to start");
            expect (browser.pollExplore());
            expectEquals (browser.numExplored(), 0);
            browser.generateAsync();
            expect (! browser.generateEnabled());
            expect (pollUntilDone (browser));
            expectEquals (browser.numExplored(), sonoveil::presets::exploreCount);
            expect (browser.generateEnabled());
        }
    }
};

ExploreLifecycleTests exploreLifecycleTests;
} // namespace
