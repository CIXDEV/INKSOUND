// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Fixed-capacity single-producer / single-consumer lock-free ring buffer.
 *
 * Exactly one thread pushes, exactly one different thread pops. Any other
 * concurrent access is UB. Push returns false on overflow (queue full) rather
 * than blocking — the audio callback must never wait.
 *
 * Capacity must be a power of two so we can mask instead of modulo.
 */
#ifndef INKSCAPE_SOUND_SPSC_QUEUE_H
#define INKSCAPE_SOUND_SPSC_QUEUE_H

#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>

namespace Inkscape::Sound {

template <typename T, size_t Capacity>
class SpscQueue
{
    static_assert((Capacity & (Capacity - 1)) == 0, "Capacity must be a power of two");
    static_assert(std::is_trivially_copyable_v<T>, "T must be trivially copyable");

public:
    /// Push a value. Returns false if the queue is full — the caller drops.
    bool push(T const &v)
    {
        size_t const head = _head.load(std::memory_order_relaxed);
        size_t const next = (head + 1) & kMask;
        if (next == _tail.load(std::memory_order_acquire)) {
            return false; // full
        }
        _buf[head] = v;
        _head.store(next, std::memory_order_release);
        return true;
    }

    /// Pop into @p out. Returns false if the queue is empty.
    bool pop(T &out)
    {
        size_t const tail = _tail.load(std::memory_order_relaxed);
        if (tail == _head.load(std::memory_order_acquire)) {
            return false; // empty
        }
        out = _buf[tail];
        _tail.store((tail + 1) & kMask, std::memory_order_release);
        return true;
    }

private:
    static constexpr size_t kMask = Capacity - 1;

    // Head is written by producer, read by consumer (as ack).
    // Tail is written by consumer, read by producer (as ack).
    // Separate cache lines would be nice but not necessary at this scale.
    std::atomic<size_t> _head{0};
    std::atomic<size_t> _tail{0};
    std::array<T, Capacity> _buf{};
};

} // namespace Inkscape::Sound

#endif // INKSCAPE_SOUND_SPSC_QUEUE_H
