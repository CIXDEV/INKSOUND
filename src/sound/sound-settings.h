// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Document-global parameters that turn an SVG page into a pitch-over-time score.
 *
 * Stored as raw XML attributes on <sodipodi:namedview> under the already-registered
 * "inkscape:" namespace, prefixed "inkscape:sound-*". Persisted with the document,
 * ignored by non-Inkscape viewers.
 */
#ifndef INKSCAPE_SOUND_SOUND_SETTINGS_H
#define INKSCAPE_SOUND_SOUND_SETTINGS_H

class SPDocument;

namespace Inkscape::Sound {

struct SoundSettings
{
    int    min_midics             = 36000;  ///< pitch at page bottom (C2)
    int    max_midics             = 96000;  ///< pitch at page top    (C7)
    double duration_sec           = 10.0;   ///< page width in seconds
    double thickness_threshold_px = 2.0;    ///< at-or-below → deterministic pitch
    int    update_rate_hz         = 50;     ///< scan tick rate
    double master_gain_db         = -12.0;  ///< headroom for many voices
    bool   loop_enabled           = false;  ///< transport loops back to 0 at duration end

    /// Read attrs from doc's namedview. Missing/invalid attrs → defaults.
    static SoundSettings loadFrom(SPDocument const *doc);

    /// Write to doc's namedview. Caller is responsible for calling DocumentUndo::done
    /// afterward if this is a user-initiated change.
    void saveTo(SPDocument *doc) const;

    /// Convert pitch (midics) to frequency (Hz). 1 midic = 1/1000 semitone.
    static double midicsToHz(double midics);
};

} // namespace Inkscape::Sound

#endif // INKSCAPE_SOUND_SOUND_SETTINGS_H
