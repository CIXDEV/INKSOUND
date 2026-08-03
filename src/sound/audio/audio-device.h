// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Cross-platform audio playback device (miniaudio backend).
 *
 * From Phase 5c onward this owns a fixed-size voice bank plus a lock-free
 * SPSC command channel. The scheduler thread pushes SetVoiceTarget /
 * ReleaseVoice commands; the audio callback drains them, updates the bank,
 * and mixes persistent sinusoids per voice into the output stream.
 *
 * Thread model:
 *  - Public API is called from the GUI/scheduler thread.
 *  - The miniaudio callback runs on an OS-managed real-time thread. It performs
 *    no allocations, no locks, and no calls into non-audio Inkscape code.
 */
#ifndef INKSCAPE_SOUND_AUDIO_AUDIO_DEVICE_H
#define INKSCAPE_SOUND_AUDIO_AUDIO_DEVICE_H

#include <memory>

namespace Inkscape::Sound {

struct VoiceCommand;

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

    /// Push a voice command onto the audio thread's queue. Returns false if the
    /// queue is full (rare — indicates the audio thread is not draining, or the
    /// scheduler is over-producing). Safe from any one thread at a time; the
    /// scheduler is the only intended producer.
    bool pushVoiceCommand(VoiceCommand const &cmd);

    /// Set master output gain. Safe to call from any thread. dB units.
    void setMasterGainDb(double db);

private:
    struct Impl;
    std::unique_ptr<Impl> _impl;
};

} // namespace Inkscape::Sound

#endif // INKSCAPE_SOUND_AUDIO_AUDIO_DEVICE_H
