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
//
// The implementation is CheebowAudioKit's standard relay (cheebow/audio/plugin/HostNotifier.h, target
// CheebowAudioKit::juce_host), which was made from this one: the same collecting per thread and per
// processor, the same hand-over from a nested Deferral to the enclosing one, the same replacement of an
// older value, call for call (docs/DECISIONS.md D-083). What stays SONOVEIL's is how the processor uses
// it: ApplyLock / ApplyScope / ModelChange and applySerial (PluginProcessor.h).
//   HostNotifier::add / remove      the wrapper's listeners
//   HostNotifier::Deferral          while one is alive, what this processor would tell the host from this
//                                   thread is collected; it is delivered when the outermost one of this
//                                   owner on this thread goes away. Create it BEFORE taking the state lock
//                                   (in an enclosing scope, or as an earlier member), so that the delivery
//                                   happens after the lock is released.
//   HostNotifier::soundApplied (s)  inside the state lock, when a whole sound (or a part of one) starts to
//                                   be applied: `s` is the processor's applySerial. Values collected for an
//                                   older serial are not passed on as they were.
#pragma once
#include <cheebow/audio/plugin/HostNotifier.h>

using HostNotifier = cheebow::audio::plugin::HostNotifier;
