// Minimal reproduction, JUCE only (no SONOVEIL code): juce::AudioProcessor::latencySamples is a plain int;
// setLatencySamples() on one thread and getLatencySamples() on another are a data race.
// See docs/JUCE_LATENCY_THREAD_SAFETY.md. Build with -fsanitize=thread (CMakeLists.txt next to this file).
//
// The writer stands for a plug-in that changes its latency when its state is restored or when it is
// prepared (hosts call both from threads of their own); the reader stands for the host asking for the
// latency (IAudioProcessor::getLatencySamples, kAudioUnitProperty_Latency) or for the plug-in wrapper
// reading it in audioProcessorChanged on another thread.
#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <cstdio>
#include <thread>

struct Plain final : juce::AudioProcessor
{
    const juce::String getName() const override { return "latency race"; }
    void prepareToPlay (double, int) override {}
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}
    double getTailLengthSeconds() const override { return 0.0; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override {}
    void setStateInformation (const void*, int) override {}
};

int main()
{
    juce::ScopedJuceInitialiser_GUI initialiser;
    Plain processor;
    std::atomic<bool> stop { false };
    std::atomic<long> sum { 0 };
    std::thread reader ([&] { while (! stop.load()) sum += processor.getLatencySamples(); });
    std::thread writer ([&] { for (int i = 0; i < 100000; ++i) processor.setLatencySamples (i % 2 == 0 ? 2048 : 0); });
    writer.join();
    stop = true;
    reader.join();
    std::printf ("done (%ld)\n", sum.load());
    return 0;
}
