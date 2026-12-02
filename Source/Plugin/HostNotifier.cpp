#include "Plugin/HostNotifier.h"

namespace
{
// What this thread is collecting right now (enclosing ones, of any processor, are reached through `previous`).
thread_local HostNotifier::Deferral* activeDeferral = nullptr;
} // namespace

void HostNotifier::add (juce::AudioProcessorListener* listener)
{
    const juce::ScopedLock sl (listenerLock);
    listeners.addIfNotAlreadyThere (listener);
}

void HostNotifier::remove (juce::AudioProcessorListener* listener)
{
    const juce::ScopedLock sl (listenerLock);
    listeners.removeFirstMatchingValue (listener);
}

juce::AudioProcessorListener* HostNotifier::listenerAt (int index) const
{
    const juce::ScopedLock sl (listenerLock);
    return listeners[index];
}

int HostNotifier::numListeners() const
{
    const juce::ScopedLock sl (listenerLock);
    return listeners.size();
}

HostNotifier::Deferral* HostNotifier::collecting() const noexcept
{
    for (auto* d = activeDeferral; d != nullptr; d = d->previous)
        if (&d->owner == this) return d;
    return nullptr;
}

// Same order as JUCE (last listener first). One at a time and without the list's lock, so a listener may
// add or remove listeners (itself too) during the call.
void HostNotifier::deliver (const Deferral::Entry& e)
{
    for (int i = numListeners(); --i >= 0;)
        if (auto* l = listenerAt (i))
        {
            if (e.kind == Deferral::Kind::changed) l->audioProcessorParameterChanged (e.processor, e.index, e.value);
            else if (e.kind == Deferral::Kind::gestureBegin) l->audioProcessorParameterChangeGestureBegin (e.processor, e.index);
            else if (e.kind == Deferral::Kind::gestureEnd) l->audioProcessorParameterChangeGestureEnd (e.processor, e.index);
            else l->audioProcessorChanged (e.processor, e.details);
        }
}

void HostNotifier::pass (Deferral::Entry e)
{
    if (auto* d = collecting())
    {
        e.serial = appliedSerial.load(); // collected inside the state lock: the sound that is being applied
        d->pending.push_back (e);
    }
    else
        deliver (e);
}

void HostNotifier::audioProcessorParameterChanged (juce::AudioProcessor* p, int index, float value)
{
    pass ({ p, index, value, Deferral::Kind::changed, {}, 0 });
}

void HostNotifier::audioProcessorParameterChangeGestureBegin (juce::AudioProcessor* p, int index)
{
    pass ({ p, index, 0.0f, Deferral::Kind::gestureBegin, {}, 0 });
}

void HostNotifier::audioProcessorParameterChangeGestureEnd (juce::AudioProcessor* p, int index)
{
    pass ({ p, index, 0.0f, Deferral::Kind::gestureEnd, {}, 0 });
}

void HostNotifier::audioProcessorChanged (juce::AudioProcessor* p, const ChangeDetails& details)
{
    pass ({ p, 0, 0.0f, Deferral::Kind::processorChanged, details, 0 });
}

HostNotifier::Deferral::Deferral (HostNotifier& o) : owner (o)
{
    outer = owner.collecting();
    previous = activeDeferral;
    activeDeferral = this;
}

HostNotifier::Deferral::~Deferral()
{
    // Stop collecting first: whatever is raised from here on (also by the host calling back from one of
    // the calls below) is delivered at once, or collected by an enclosing one.
    activeDeferral = previous;

    if (outer != nullptr)
    {
        // Nested inside another collector of the same processor on this thread (the state lock is
        // recursive and may still be held): hand everything to it. Nothing is delivered here.
        outer->pending.insert (outer->pending.end(), pending.begin(), pending.end());
        return;
    }

    for (auto e : pending)
    {
        // Another sound has been applied since this value was collected: the host is told the value
        // as it is now, never the older one. Gestures and audioProcessorChanged carry no value.
        if (e.kind == Kind::changed && owner.appliedSerial.load() != e.serial)
        {
            const auto& parameters = e.processor->getParameters();
            if (juce::isPositiveAndBelow (e.index, parameters.size())) e.value = parameters[e.index]->getValue();
        }
        owner.deliver (e);
    }
}
