// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Off-GUI-thread 50 Hz scan scheduler.
 *
 * Owned by SoundEngine. Runs a single std::jthread that wakes on a steady_clock
 * cadence, polls SoundTransport (state/position — all atomic, no locks) and the
 * VoiceRegistry snapshot (mutex-guarded shared_ptr copy — lock only during the
 * copy, iteration is lock-free), then for every voice whose scan-grid strip
 * overlaps the current playhead column, emits a per-voice decision.
 *
 * Phase 5a: decisions are stderr-only. Phase 5b adds column CDF sampling.
 * Phase 5c pushes decisions to an SPSC queue consumed by the audio callback.
 */
#ifndef INKSCAPE_SOUND_SOUND_SCHEDULER_H
#define INKSCAPE_SOUND_SOUND_SCHEDULER_H

#include <thread>

namespace Inkscape::Sound {

class SoundEngine;

class SoundScheduler
{
public:
    explicit SoundScheduler(SoundEngine *engine);
    ~SoundScheduler();

    SoundScheduler(SoundScheduler const &) = delete;
    SoundScheduler &operator=(SoundScheduler const &) = delete;

    /// Nominal scan cadence. 50 Hz matches SoundSettings::update_rate_hz.
    static constexpr int kTickHz = 50;

private:
    void _thread_main(std::stop_token st);

    SoundEngine *_engine = nullptr;
    std::jthread _thread; ///< joined + stop-requested on destruction
};

} // namespace Inkscape::Sound

#endif // INKSCAPE_SOUND_SOUND_SCHEDULER_H
