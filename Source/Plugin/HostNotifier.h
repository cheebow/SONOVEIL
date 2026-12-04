// Relay for what the plug-in tells the host (the plug-in wrapper's AudioProcessorListener).
//
// Calling the host synchronously while the state lock (the processor's applyLock) is held can
// deadlock: inside a "parameter changed" or "latency changed" call a host may wait for another of its
// threads that is saving or restoring the plug-in's state, or preparing it to play, and that thread
// waits for the lock (docs/PRE_RELEASE_HOST_NOTIFICATION_REVIEW.md; the same structure as POLYBRISK's
// R-1 and FMLUME's HostNotifier). So:
//   1. Whoever applies a sound settles everything inside the lock: the parameter values (APVTS and the
//      plug-in's own parameter listeners included), the structures. (SONOVEIL has no latency and never
//      calls setLatencySamples since D-076; the relay still passes on any audioProcessorChanged.)
//   2. What JUCE would tell the host meanwhile - parameter changed, gesture begin / end, and
//      audioProcessorChanged - is only collected here, per thread and per processor.
//   3. When that thread has released its outermost hold of the lock, the collected calls are made, on
//      the same thread, in the same order.
// Nothing is left out. A value is passed as it was collected, with one exception: when another whole
// sound has been applied since (by another thread, or by the host calling back from one of these
// calls), an older value must not reach the host after the newer sound, so the parameter's value as it
// is now is passed instead. (Dropping the call would lose it for good: a sound that is applied
// announces only the parameters it changed, and a part of a sound only its own.) audioProcessorChanged
// carries no value (the wrapper reads what it needs when it is told), so that call is always made.
//
// The processor forwards addListener / removeListener to this object and registers only the relay with
// JUCE (both functions are virtual in JUCE 9.0.6). Calls from threads that are not collecting (a knob,
// automation, a gesture) pass straight through, as before.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

#include <atomic>
#include <cstdint>
#include <vector>

class HostNotifier final : public juce::AudioProcessorListener
{
public:
    HostNotifier() = default;

    void add (juce::AudioProcessorListener* listener);
    void remove (juce::AudioProcessorListener* listener);

    // While one of these is alive, what this processor would tell the host from this thread is
    // collected; it is delivered when the outermost one of this owner on this thread goes away. Create
    // it BEFORE taking the state lock (in an enclosing scope, or as an earlier member), so that the
    // delivery happens after the lock is released.
    class Deferral final
    {
    public:
        explicit Deferral (HostNotifier& owner);
        ~Deferral();

    private:
        friend class HostNotifier;
        enum class Kind : std::uint8_t { gestureBegin, changed, gestureEnd, processorChanged };
        struct Entry
        {
            juce::AudioProcessor* processor;
            int index;
            float value;
            Kind kind;
            ChangeDetails details;
            std::uint64_t serial; // the sound that was current when the call was collected
        };

        HostNotifier& owner;
        Deferral* previous = nullptr; // the enclosing one on this thread (any owner)
        Deferral* outer = nullptr;    // the enclosing one of the same owner: it delivers
        std::vector<Entry> pending;

        JUCE_DECLARE_NON_COPYABLE (Deferral)
    };

    // Inside the state lock, when a whole sound (or a part of one) starts to be applied: `serial` is the
    // processor's applySerial. Values collected for an older serial are not passed on as they were.
    void soundApplied (std::uint64_t serial) noexcept { appliedSerial.store (serial); }

    void audioProcessorParameterChanged (juce::AudioProcessor*, int parameterIndex, float newValue) override;
    void audioProcessorChanged (juce::AudioProcessor*, const ChangeDetails&) override;
    void audioProcessorParameterChangeGestureBegin (juce::AudioProcessor*, int parameterIndex) override;
    void audioProcessorParameterChangeGestureEnd (juce::AudioProcessor*, int parameterIndex) override;

private:
    juce::AudioProcessorListener* listenerAt (int index) const;
    int numListeners() const;
    Deferral* collecting() const noexcept;
    void pass (Deferral::Entry);
    void deliver (const Deferral::Entry&);

    mutable juce::CriticalSection listenerLock; // only while the list is touched, never during a call
    juce::Array<juce::AudioProcessorListener*> listeners;
    std::atomic<std::uint64_t> appliedSerial { 0 };

    JUCE_DECLARE_NON_COPYABLE (HostNotifier)
};
