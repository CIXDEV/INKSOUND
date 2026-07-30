// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Phase 0 skeleton — see sound-engine.h.
 */
#include "sound/sound-engine.h"

namespace Inkscape::Sound {

SoundEngine::SoundEngine(SPDocument *doc)
    : _doc(doc)
{}

SoundEngine::~SoundEngine() = default;

} // namespace Inkscape::Sound
