// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Cross-platform audio playback device (miniaudio backend).
 *
 * Phase 2 exposes only a "test tone" API. Phase 3+ will add a voice pool
 * and a lock-free command channel from the 50 Hz scheduler thread.
 *
 * Thread model:
 *  - Public API is called from the GUI/scheduler thread.
 *  - The device runs an internal audio thread owned by miniaudio; the callback
 *    reads a small block of atomics and produces samples. No allocations
 *    or locks in the callback.
 */
#ifndef INKSCAPE_SOUND_AUDIO_AUDIO_DEVICE_H
#define INKSCAPE_SOUND_AUDIO_AUDIO_DEVICE_H

#include <memory>

namespace Inkscape::Sound {

class AudioDevice
{
public:
    AudioDevice();
    ~AudioDevice();

    AudioDevice(AudioDevice const &) = delete;
    AudioDevice &operator=(AudioDevice const &) = delete;

    /// Open and start the device. Idempotent. Returns true on success.
    bool start();

    /// Stop and close the device. Idempotent.
    void stop();

    bool isRunning() const;

    /// Play a sine at @p hz for @p seconds at @p gain_db. Interrupts any tone
    /// already playing. Safe to call from the GUI thread.
    void requestTestTone(double hz, double seconds, double gain_db);

private:
    struct Impl;
    std::unique_ptr<Impl> _impl;
};

} // namespace Inkscape::Sound

#endif // INKSCAPE_SOUND_AUDIO_AUDIO_DEVICE_H
