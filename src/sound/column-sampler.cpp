// SPDX-License-Identifier: GPL-2.0-or-later
#include "sound/column-sampler.h"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "sound/sound-settings.h"

namespace Inkscape::Sound {

namespace {

/// Map a global scan-grid row (0 = top) to pitch in midics, given the pitch
/// range configured in the document. row=0 → max_midics, row=SCAN_ROWS-1 → min.
double rowToMidics(double row, SoundSettings const &s)
{
    double const t = std::clamp(row / (SCAN_ROWS - 1.0), 0.0, 1.0);
    return s.max_midics + t * (s.min_midics - s.max_midics);
}

/// Convert doc-space thickness threshold (px) to a row count in the scan grid.
int thresholdRows(SoundSettings const &s, double page_h_px)
{
    if (page_h_px <= 0.0) return 0;
    double const rows = s.thickness_threshold_px / page_h_px * SCAN_ROWS;
    return std::max(0, static_cast<int>(std::ceil(rows)));
}

/// Deterministic branch: return the row that best represents this column,
/// weighted by pixel coverage (centre of mass). Falls back to first non-zero
/// row if total is zero (shouldn't happen since caller already checked ink).
int centerOfMassRow(VoiceStrip const &strip, int local_col)
{
    uint64_t weight_sum = 0;
    uint64_t sum        = 0;
    for (int row = 0; row < strip.h; ++row) {
        uint8_t const v = strip.buffer[static_cast<size_t>(row) * strip.w + local_col];
        weight_sum += static_cast<uint64_t>(v) * static_cast<uint64_t>(row);
        sum        += v;
    }
    if (sum == 0) return 0;
    return static_cast<int>(weight_sum / sum);
}

/// CDF branch: pick a row from this column with probability proportional to
/// pixel coverage. Binary search over the running cumulative sum.
int sampleCdfRow(VoiceStrip const &strip, int local_col, std::mt19937 &rng)
{
    // Build cumulative sum on the stack; SCAN_ROWS-bounded so up to 2048 ints.
    // strip.h is <= SCAN_ROWS.
    uint64_t total = 0;
    // We don't allocate — a small VLA is not portable, so use a two-pass sweep.
    for (int row = 0; row < strip.h; ++row) {
        total += strip.buffer[static_cast<size_t>(row) * strip.w + local_col];
    }
    if (total == 0) return 0;

    std::uniform_int_distribution<uint64_t> dist(0, total - 1);
    uint64_t const pick = dist(rng);

    uint64_t running = 0;
    for (int row = 0; row < strip.h; ++row) {
        running += strip.buffer[static_cast<size_t>(row) * strip.w + local_col];
        if (running > pick) return row;
    }
    return strip.h - 1; // shouldn't reach here (pick < total)
}

/// Count non-zero rows in this column — used to gate the sub-threshold branch.
int columnThickness(VoiceStrip const &strip, int local_col)
{
    int count = 0;
    for (int row = 0; row < strip.h; ++row) {
        if (strip.buffer[static_cast<size_t>(row) * strip.w + local_col]) ++count;
    }
    return count;
}

/// Peak coverage in this column — the darkest ink the playhead sees for this
/// voice. Drives per-voice gain: 0 = white/silence, 255 = fully opaque = full
/// scale. Independent of pitch selection, which stays driven by the grey CDF.
uint8_t columnMax(VoiceStrip const &strip, int local_col)
{
    uint8_t peak = 0;
    for (int row = 0; row < strip.h; ++row) {
        uint8_t const v = strip.buffer[static_cast<size_t>(row) * strip.w + local_col];
        if (v > peak) peak = v;
    }
    return peak;
}

} // namespace

std::optional<ColumnDecision> sampleColumn(
    VoiceStrip const &strip,
    int local_col,
    SoundSettings const &settings,
    double page_h_px,
    std::mt19937 &rng)
{
    if (strip.w <= 0 || strip.h <= 0) return std::nullopt;
    if (local_col < 0 || local_col >= strip.w) return std::nullopt;

    // Cheap early-out: skip columns with no ink at all so silence stays silent.
    int const thickness = columnThickness(strip, local_col);
    if (thickness == 0) return std::nullopt;

    int const threshold = thresholdRows(settings, page_h_px);
    bool const use_deterministic = thickness <= threshold;

    int const local_row = use_deterministic
        ? centerOfMassRow(strip, local_col)
        : sampleCdfRow(strip, local_col, rng);
    int const global_row = strip.row_start + local_row;

    ColumnDecision d;
    d.voice_id = strip.id;
    d.hz       = SoundSettings::midicsToHz(rowToMidics(global_row, settings));
    // Gain = darkest ink under the playhead for this shape. Faint tints stay
    // quiet; solid black hits full scale. Master gain and voice-count headroom
    // are applied later, downstream in the audio device.
    d.gain     = columnMax(strip, local_col) / 255.0;
    d.deterministic = use_deterministic;
    return d;
}

} // namespace Inkscape::Sound
