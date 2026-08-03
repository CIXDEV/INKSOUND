// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Phase 0 skeleton — see sound-engine.h.
 */
#include "sound/sound-engine.h"

#include "document.h"
#include "sound/audio/audio-device.h"
#include "sound/sound-scheduler.h"
#include "sound/sound-transport.h"
#include "sound/voice-registry.h"
#include "util/units.h"

namespace Inkscape::Sound {

SoundEngine::SoundEngine(SPDocument *doc)
    : _doc(doc)
    , _transport(std::make_unique<SoundTransport>(this))
    , _voices(std::make_unique<VoiceRegistry>(doc))
    , _scheduler(std::make_unique<SoundScheduler>(this))
{
    // Bring the audio device up on transport play, not eagerly on ctor: opening
    // it triggers a macOS microphone/audio permission prompt on first use, and
    // we don't want that just for loading a doc with a Sound tab present.
    _state_conn = _transport->signal_state_changed().connect([this] {
        if (_transport->isPlaying()) ensureAudioRunning();
    });
}

SoundEngine::~SoundEngine()
{
    _state_conn.disconnect();
}

SoundSettings SoundEngine::currentSettings() const
{
    return SoundSettings::loadFrom(_doc);
}

void SoundEngine::applySettings(SoundSettings const &s)
{
    s.saveTo(_doc);
    refreshCache();
}

void SoundEngine::refreshCache()
{
    // GUI thread only. Publish a fresh snapshot for the scheduler thread.
    SoundSettings s = SoundSettings::loadFrom(_doc);
    double w = 0.0, h = 0.0;
    if (_doc) {
        w = _doc->getWidth().value("px");
        h = _doc->getHeight().value("px");
    }
    {
        std::lock_guard lk(_settings_mu);
        _cached_settings = s;
    }
    _page_w_px.store(w, std::memory_order_release);
    _page_h_px.store(h, std::memory_order_release);
}

SoundSettings SoundEngine::cachedSettings() const
{
    std::lock_guard lk(_settings_mu);
    return _cached_settings;
}

void SoundEngine::playTestTone(double hz, double seconds, double gain_db)
{
    if (!ensureAudioRunning()) return;
    _audio->requestTestTone(hz, seconds, gain_db);
}

bool SoundEngine::ensureAudioRunning()
{
    if (!_audio) _audio = std::make_unique<AudioDevice>();
    if (!_audio->isRunning() && !_audio->start()) return false;
    _audio->setMasterGainDb(cachedSettings().master_gain_db);
    return true;
}

} // namespace Inkscape::Sound
