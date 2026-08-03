// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Pitch decision for a single VoiceStrip at one scan column.
 *
 * Two branches:
 *  - Sub-threshold (thin line) → deterministic pitch from the column's ink
 *    center-of-mass row. Predictable, no randomness — useful for playing
 *    single-note lines.
 *  - Above threshold → CDF sample: pick a row weighted by that column's
 *    per-pixel coverage. Thick shapes produce a noise-band whose spectral
 *    density mirrors the shape's local vertical fill.
 *
 * The sampler is stateless besides the RNG the caller passes in — safe to
 * call from any thread (typically the scheduler thread).
 */
#ifndef INKSCAPE_SOUND_COLUMN_SAMPLER_H
#define INKSCAPE_SOUND_COLUMN_SAMPLER_H

#include <optional>
#include <random>

#include "sound/sound-scan.h"

namespace Inkscape::Sound {

struct SoundSettings;

struct ColumnDecision {
    void const *voice_id = nullptr; ///< opaque handle (SPItem*) — never dereferenced
    double hz   = 0.0;
    double gain = 0.0;   ///< linear, 0..1
    bool   deterministic = false; ///< true if sub-threshold branch was taken
};

/// Sample the column at `local_col` of `strip`. Returns nullopt if the column
/// has no ink at all (nothing to sound).
///
/// `page_h_px` is the document page height in pixels; used to convert the
/// px-denominated `thickness_threshold_px` setting into a row count.
std::optional<ColumnDecision> sampleColumn(
    VoiceStrip const &strip,
    int local_col,
    SoundSettings const &settings,
    double page_h_px,
    std::mt19937 &rng);

} // namespace Inkscape::Sound

#endif // INKSCAPE_SOUND_COLUMN_SAMPLER_H
