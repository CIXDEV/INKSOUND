// SPDX-License-Identifier: GPL-2.0-or-later
#include "sound/shape-voice.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <glibmm/main.h>

#include <cairo.h>
#include <2geom/affine.h>
#include <2geom/int-rect.h>
#include <2geom/transforms.h>

#include "display/drawing.h"
#include "display/drawing-context.h"
#include "display/drawing-item.h"
#include "document.h"
#include "object/sp-item.h"
#include "util/units.h"

namespace {
bool sound_debug()
{
    static bool const on = [] {
        char const *e = std::getenv("INKSOUND_DEBUG");
        return e && e[0] != '\0' && e[0] != '0';
    }();
    return on;
}

/// Sub-rect of the SCAN_COLS × SCAN_ROWS grid occupied by a shape's document
/// bbox. Returned by value; caller uses (0,0,0,0) as "not renderable".
struct GridBox { int col_start = 0, row_start = 0, w = 0, h = 0; };

GridBox compute_grid_box(SPItem *item, SPDocument *doc)
{
    using namespace Inkscape::Sound;
    if (!item || !doc) return {};
    auto bbox = item->documentVisualBounds();
    if (!bbox) return {};
    double const page_w = doc->getWidth().value("px");
    double const page_h = doc->getHeight().value("px");
    if (page_w <= 0.0 || page_h <= 0.0) return {};

    double const x_frac = bbox->left()   / page_w;
    double const y_frac = bbox->top()    / page_h;
    double const w_frac = bbox->width()  / page_w;
    double const h_frac = bbox->height() / page_h;

    GridBox g;
    g.col_start = std::clamp(static_cast<int>(std::floor(x_frac * SCAN_COLS)), 0, SCAN_COLS);
    g.row_start = std::clamp(static_cast<int>(std::floor(y_frac * SCAN_ROWS)), 0, SCAN_ROWS);
    int const col_end = std::clamp(static_cast<int>(std::ceil((x_frac + w_frac) * SCAN_COLS)), 0, SCAN_COLS);
    int const row_end = std::clamp(static_cast<int>(std::ceil((y_frac + h_frac) * SCAN_ROWS)), 0, SCAN_ROWS);
    g.w = std::max(0, col_end - g.col_start);
    g.h = std::max(0, row_end - g.row_start);
    return g;
}
} // namespace

namespace Inkscape::Sound {

ShapeVoice::ShapeVoice(SPItem *item, SPDocument *doc, Inkscape::Drawing *drawing, unsigned dkey)
    : _item(item)
    , _doc(doc)
    , _drawing(drawing)
    , _dkey(dkey)
{}

ShapeVoice::~ShapeVoice()
{
    _timer_conn.disconnect();
}

VoiceStripPtr ShapeVoice::strip() const
{
    std::lock_guard lk(_strip_mu);
    return _strip;
}

void ShapeVoice::markDirty()
{
    _dirty = true;
    if (_timer_pending) return;
    _timer_pending = true;
    _timer_conn = Glib::signal_timeout().connect(
        sigc::mem_fun(*this, &ShapeVoice::_throttled_rebuild),
        kRebuildIntervalMs);
}

void ShapeVoice::rebuildNow()
{
    auto strip = _rasterize();
    {
        std::lock_guard lk(_strip_mu);
        _strip = std::move(strip);
    }
    _dirty = false;
    _strip_updated.emit();
}

bool ShapeVoice::_throttled_rebuild()
{
    _timer_pending = false;
    if (_dirty) rebuildNow();
    return false; // one-shot
}

VoiceStripPtr ShapeVoice::_rasterize()
{
    auto const t0 = std::chrono::steady_clock::now();
    GridBox const g = compute_grid_box(_item, _doc);
    auto strip = std::make_shared<VoiceStrip>();
    strip->id        = _item;
    strip->col_start = g.col_start;
    strip->row_start = g.row_start;
    strip->w         = g.w;
    strip->h         = g.h;
    strip->buffer.assign(static_cast<size_t>(g.w) * g.h, 0);

    if (!_item || !_doc || g.w == 0 || g.h == 0) {
        if (sound_debug()) {
            std::fprintf(stderr, "[inksound] voice %p rasterize skipped (w=%d h=%d)\n",
                         (void *)_item, g.w, g.h);
        }
        return strip;
    }

    double const page_w = _doc->getWidth().value("px");
    double const page_h = _doc->getHeight().value("px");
    if (page_w <= 0.0 || page_h <= 0.0) return strip;

    // The item's DrawingItem geometry is lazily rebuilt; ensure the doc's
    // pending update pass has run before we read from its arena items.
    _doc->ensureUpToDate();

    if (!_drawing) return strip;
    Inkscape::DrawingItem *di = _item->get_arenaitem(_dkey);
    if (!di) return strip;

    // Set the shared drawing's root transform to a scale-only doc→grid mapping.
    // The translation to (col_start, row_start) is baked into the DrawingContext
    // origin below (mirrors what src/util/preview.cpp does — cleaner than
    // baking translation into the affine and lets the same shared drawing
    // service every voice one-at-a-time).
    double const sx = SCAN_COLS / page_w;
    double const sy = SCAN_ROWS / page_h;
    _drawing->root()->setTransform(Geom::Scale(sx, sy));
    Geom::IntRect const ua = Geom::IntRect::from_xywh(g.col_start, g.row_start, g.w, g.h);
    _drawing->update(ua);

    int const stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, g.w);
    std::vector<uint8_t> px(static_cast<size_t>(g.h) * stride, 0);
    cairo_surface_t *surf = cairo_image_surface_create_for_data(
        px.data(), CAIRO_FORMAT_ARGB32, g.w, g.h, stride);
    {
        // Origin = ua.min() so that world-coord ua.min() maps to buffer (0,0).
        Inkscape::DrawingContext dc(surf, ua.min());
        di->render(dc, ua);
    }
    cairo_surface_flush(surf);

    // Pack alpha into greyscale buffer. Cairo ARGB32 is native-endian, which is
    // little-endian on every platform Inkscape ships to (macOS, Linux, Windows on
    // x86_64 and arm64), so the alpha byte lands at offset 3 in each 4-byte
    // pixel. If you ever port to a big-endian target this needs to become 0.
    for (int row = 0; row < g.h; ++row) {
        uint8_t const *src = px.data() + row * stride;
        uint8_t *dst = strip->buffer.data() + static_cast<size_t>(row) * g.w;
        for (int col = 0; col < g.w; ++col) {
            dst[col] = src[col * 4 + 3];
        }
    }

    cairo_surface_destroy(surf);

    if (sound_debug()) {
        size_t nonzero = 0;
        for (auto v : strip->buffer) if (v) ++nonzero;
        auto const ms = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - t0).count();
        std::fprintf(stderr,
            "[inksound] voice %p rasterized %dx%d @ col=%d row=%d, %.1f%% covered, %.2f ms\n",
            (void *)_item, g.w, g.h, g.col_start, g.row_start,
            100.0 * nonzero / (static_cast<double>(g.w) * g.h), ms);
    }
    return strip;
}

} // namespace Inkscape::Sound
