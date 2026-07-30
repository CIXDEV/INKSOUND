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

#include <memory>

#include "sound/sound-settings.h"

class SPDocument;

namespace Inkscape::Sound {

class AudioDevice;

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
    void applySettings(SoundSettings const &s);

    /// Lazily open the audio device (first call) and play a sine test tone.
    void playTestTone(double hz, double seconds, double gain_db);

private:
    SPDocument *_doc = nullptr;
    std::unique_ptr<AudioDevice> _audio;
};

} // namespace Inkscape::Sound

#endif // INKSCAPE_SOUND_SOUND_ENGINE_H
