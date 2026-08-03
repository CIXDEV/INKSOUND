// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Command messages from the scheduler thread to the audio thread.
 *
 * Trivially copyable POD — the SPSC ring copies these by value without any
 * dynamic allocation. `voice_id` is an opaque pointer (usually SPItem*) used
 * only as an identity key inside the audio voice bank; never dereferenced.
 */
#ifndef INKSCAPE_SOUND_VOICE_COMMAND_H
#define INKSCAPE_SOUND_VOICE_COMMAND_H

namespace Inkscape::Sound {

struct VoiceCommand {
    enum class Kind : unsigned char { Set, Release };

    Kind        kind     = Kind::Set;
    void const *voice_id = nullptr;
    float       hz       = 0.f; ///< Set only
    float       gain     = 0.f; ///< Set only, linear 0..1
};

} // namespace Inkscape::Sound

#endif // INKSCAPE_SOUND_VOICE_COMMAND_H
