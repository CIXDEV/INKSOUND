// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Grid resolution for the pitch-over-time scanner shared by voice rasterization
 * (Phase 4) and the scan tick (Phase 5). The page's coordinate space is mapped
 * to a SCAN_COLS × SCAN_ROWS greyscale grid: columns advance with the playhead,
 * rows carry pitch. Per-item voice buffers occupy a sub-rectangle of this grid.
 */
#ifndef INKSCAPE_SOUND_SOUND_SCAN_H
#define INKSCAPE_SOUND_SOUND_SCAN_H

#include <cstdint>
#include <memory>
#include <vector>

namespace Inkscape::Sound {

/// Horizontal (time) resolution of the page-wide scan grid.
constexpr int SCAN_COLS = 2048;

/// Vertical (pitch) resolution. High for microtonal precision.
constexpr int SCAN_ROWS = 2048;

/// Immutable per-voice rasterization result. Shared between GUI (writer) and
/// scheduler thread (reader) via std::shared_ptr — reader keeps the pointer
/// alive across ticks so pixels stay valid even if the writer publishes a
/// newer strip mid-tick. The `id` is an opaque pointer (usually the source
/// SPItem*), used only for command-queue routing and log lines; never
/// dereferenced off the GUI thread.
struct VoiceStrip {
    void const *id = nullptr;
    int col_start  = 0;
    int row_start  = 0;
    int w          = 0;
    int h          = 0;
    std::vector<uint8_t> buffer; ///< row-major, W*H bytes, 0 = empty, 255 = full coverage
};

using VoiceStripPtr = std::shared_ptr<VoiceStrip const>;

/// One entry per voice in the frozen snapshot. Bundles the raster (immutable,
/// large — shared by pointer) with cheap per-tick render state (visibility,
/// later opacity/gain multiplier). Rebuilding the outer vector on a
/// visibility change costs nothing extra because we reuse the same strip
/// pointers; only when the raster itself changes does ShapeVoice republish
/// a new VoiceStrip.
struct SnapshotEntry {
    VoiceStripPtr strip;
    bool          visible  = true;
    /// Cumulative ancestor opacity (product of every ancestor's `opacity`
    /// style). Leaf's own opacity is excluded — Cairo already applies it when
    /// rendering the single-item raster, so pixel weights are pre-attenuated.
    /// Ancestor opacities are not, because we bypass group compositing.
    float         gain_mul = 1.0f;
};

/// Frozen list of all currently-live voice entries. Reader (scheduler) copies
/// the shared_ptr once per tick and iterates without further locking.
using VoiceSnapshot    = std::vector<SnapshotEntry>;
using VoiceSnapshotPtr = std::shared_ptr<VoiceSnapshot const>;

} // namespace Inkscape::Sound

#endif // INKSCAPE_SOUND_SOUND_SCAN_H
