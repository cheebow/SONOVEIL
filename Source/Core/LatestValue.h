// SONOVEIL — hands the latest value of a plain structure from the non-realtime threads (message thread,
// a host's state thread) to the audio thread (SPEC §2: no locks, no allocation and no waiting on the
// audio thread).
//
// Ownership, not shared memory: every value lives in its own heap object, and an object is only ever
// reachable by one thread at a time. The threads pass the pointer through one atomic slot, so no byte
// of a value is read while another thread may write it. (The sequence lock this replaces copied a
// plain struct that the writer could be changing at that moment: a data race, whatever the sequence
// number said afterwards.)
//
// The slot holds a pointer and one tag bit:
//   fresh  a value published and not yet fetched
//   stale  the object the reader fetched last time, handed back for deletion
//
//   publish (non-realtime, any number of threads): allocates a copy, swaps it in as fresh, and deletes
//       whatever was in the slot (an unfetched older value, or the reader's stale object).
//   take (ONE reader, never two calls at the same time - `kept` is not protected): looks at the slot;
//       if it is fresh, swaps in the object it has been keeping since the last take (as stale), copies
//       the fetched value into the caller's storage and keeps the fetched object until the next take.
//       It never allocates or frees. Between the look and the swap only publishers can change the
//       slot, and they only store fresh values, so what the swap returns is always a fresh value.
//       The reader here is the processor's processBlock; a host that moves the audio callback to
//       another thread synchronises the end of one call with the start of the next.
//
// What "latest" means: the publish whose exchange is the last one in the slot's modification order
// before the take's exchange. That is the order of the exchanges, not the order in which the publish
// calls began or returned, and it knows nothing of what the values mean: writers that must agree on
// an order (a state restore against a preset load) serialise their publishes themselves (the
// processor's applyLock). Several LatestValue objects are independent: nothing makes a reader see
// the values of two of them from the same moment.
//
// Delivery: a take that sees no fresh value fetches nothing, so a publish that overlaps a take may
// miss that block. A value that is still the latest is fetched by the first take whose load comes
// after the publish's exchange in the slot's order; there is no promise in wall-clock time.
//
// The reader does a fixed amount of work: one load, one exchange, one copy of T. Objects alive inside
// one LatestValue: at most one in the slot, one kept by the reader, and one per publish call in
// progress (a publisher frees what it took out after its exchange, while another may already be
// building) - W + 2 with W publishing threads, 3 with one.
//
// T: a value that owns nothing. Copy-assignment and destruction must be trivial (the audio thread's
// copy is then a memcpy: no allocation, no user code) and T must not hold pointers or references to
// mutable state outside itself (the copy would share it between threads).
//
// Destruction: after every publish and take has returned. Not a general-purpose library class.
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <type_traits>

namespace sonoveil
{
template <typename T>
class LatestValue
{
    static_assert (std::is_trivially_copyable_v<T> && std::is_trivially_copy_assignable_v<T> && std::is_trivially_destructible_v<T>,
                   "the reader's copy must be a plain memory copy");
    static_assert (alignof (T) >= 2, "the low pointer bit carries the fresh tag");
    static_assert (std::atomic<std::uintptr_t>::is_always_lock_free, "the audio thread must not meet a lock inside the atomic");
    static_assert (sizeof (std::uintptr_t) == sizeof (T*), "a pointer must fit the slot");

public:
    LatestValue() = default;
    ~LatestValue()
    {
        delete pointerOf (slot.load (std::memory_order_acquire));
        delete kept;
    }
    LatestValue (const LatestValue&) = delete;
    LatestValue& operator= (const LatestValue&) = delete;

    // Non-realtime threads. The publish that exchanges last wins; an older value the reader has not fetched is dropped.
    void publish (const T& value)
    {
        auto fresh = std::make_unique<T> (value);
        const auto previous = slot.exchange (reinterpret_cast<std::uintptr_t> (fresh.release()) | freshBit, std::memory_order_acq_rel);
        delete pointerOf (previous);
    }

    // The one reader (never concurrently with itself). Copies into `out` and returns true when a new value has arrived.
    bool take (T& out) noexcept
    {
        if ((slot.load (std::memory_order_acquire) & freshBit) == 0) return false;
        T* const fetched = pointerOf (slot.exchange (reinterpret_cast<std::uintptr_t> (kept), std::memory_order_acq_rel));
        out = static_cast<const T&> (*fetched);
        kept = fetched;
        return true;
    }

private:
    static constexpr std::uintptr_t freshBit = 1;
    static T* pointerOf (std::uintptr_t v) noexcept { return reinterpret_cast<T*> (v & ~freshBit); }

    std::atomic<std::uintptr_t> slot { 0 };
    T* kept = nullptr; // reader only: the object fetched last, handed back at the next take
};
} // namespace sonoveil
