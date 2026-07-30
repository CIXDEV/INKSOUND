// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Phase 0 skeleton — see sound-engine.h.
 */
#include "sound/sound-engine.h"

#include "sound/audio/audio-device.h"

namespace Inkscape::Sound {

SoundEngine::SoundEngine(SPDocument *doc)
    : _doc(doc)
{}

SoundEngine::~SoundEngine() = default;

SoundSettings SoundEngine::currentSettings() const
{
    return SoundSettings::loadFrom(_doc);
}

void SoundEngine::applySettings(SoundSettings const &s)
{
    s.saveTo(_doc);
}

void SoundEngine::playTestTone(double hz, double seconds, double gain_db)
{
    if (!_audio) {
        _audio = std::make_unique<AudioDevice>();
    }
    if (!_audio->isRunning() && !_audio->start()) {
        return;
    }
    _audio->requestTestTone(hz, seconds, gain_db);
}

} // namespace Inkscape::Sound
