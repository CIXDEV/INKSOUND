// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Top-level facade for the pitch-over-time sound engine attached to an SPDocument.
 *
 * Phase 0: skeleton only. Owns nothing yet, does nothing yet.
 * Later phases will add settings, voice registry, transport, scheduler and audio device.
 */
#ifndef INKSCAPE_SOUND_SOUND_ENGINE_H
#define INKSCAPE_SOUND_SOUND_ENGINE_H

#include <atomic>
#include <memory>
#include <mutex>

#include <sigc++/connection.h>

#include "sound/sound-settings.h"

class SPDocument;

namespace Inkscape::Sound {

class AudioDevice;
class SoundScheduler;
class SoundTransport;
class VoiceRegistry;

class SoundEngine
{
public:
    explicit SoundEngine(SPDocument *doc);
    ~SoundEngine();

    SoundEngine(SoundEngine const &) = delete;
    SoundEngine &operator=(SoundEngine const &) = delete;

    SPDocument *document() const { return _doc; }

    /// Read the settings currently stored on the document's namedview.
    SoundSettings currentSettings() const;

    /// Persist a new snapshot. Caller must invoke DocumentUndo::done afterward.
    /// Also refreshes the thread-safe caches below.
    void applySettings(SoundSettings const &s);

    /// Re-read settings + document dimensions and publish them for the scheduler
    /// thread. Call after doc-load (so XML is populated) and any time the doc's
    /// page size or namedview sound settings change.
    void refreshCache();

    /// Thread-safe copy of the last cached settings. Never touches XML.
    SoundSettings cachedSettings() const;

    /// Cached page dimensions (px). Thread-safe. Returns 0 before refreshCache.
    double pageWidthPx()  const { return _page_w_px.load(std::memory_order_acquire); }
    double pageHeightPx() const { return _page_h_px.load(std::memory_order_acquire); }

    /// Lazily open the audio device (first call) and play a sine test tone.
    void playTestTone(double hz, double seconds, double gain_db);

    /// Ensure the audio device is open and running. Idempotent. GUI thread.
    /// Also republishes master gain from the current cached settings.
    bool ensureAudioRunning();

    /// The audio device (may be null before ensureAudioRunning). Used by the
    /// scheduler thread to push voice commands.
    AudioDevice *audio() { return _audio.get(); }

    SoundTransport       &transport()       { return *_transport; }
    SoundTransport const &transport() const { return *_transport; }

    VoiceRegistry       &voices()       { return *_voices; }
    VoiceRegistry const &voices() const { return *_voices; }

private:
    SPDocument *_doc = nullptr;
    std::unique_ptr<AudioDevice>    _audio;
    std::unique_ptr<SoundTransport> _transport;
    std::unique_ptr<VoiceRegistry>  _voices;

    // Thread-safe cache read by SoundScheduler. Written from the GUI thread only.
    mutable std::mutex   _settings_mu;
    SoundSettings        _cached_settings; ///< guarded by _settings_mu
    std::atomic<double>  _page_w_px{0.0};
    std::atomic<double>  _page_h_px{0.0};

    sigc::connection _state_conn;

    // Declared last so that on SoundEngine destruction the scheduler's jthread
    // is joined *before* _transport and _voices go away — the scan loop reads
    // them every tick and would UB if they died mid-iteration.
    std::unique_ptr<SoundScheduler> _scheduler;
};

} // namespace Inkscape::Sound

#endif // INKSCAPE_SOUND_SOUND_ENGINE_H
