// SPDX-License-Identifier: GPL-2.0-or-later
#include "sound/ui/canvas-playhead.h"

#include <2geom/point.h>
#include <2geom/rect.h>

#include "colors/utils.h"
#include "display/control/canvas-item-buffer.h"
#include "display/control/canvas-item-group.h"

namespace Inkscape::Sound::UI {

namespace {
constexpr uint32_t kPlayheadRgba = 0xff2020ff; ///< opaque red
constexpr int      kLineWidth    = 1;
} // namespace

CanvasPlayhead::CanvasPlayhead(Inkscape::CanvasItemGroup *group)
    : Inkscape::CanvasItem(group)
{
    _name    = "CanvasPlayhead";
    _pickable = false;
    _stroke  = kPlayheadRgba;
}

void CanvasPlayhead::set_x(double doc_x)
{
    if (_x_doc == doc_x) return;
    // Invalidate the old strip before moving, so the previous line gets erased.
    // Otherwise only the new strip is redrawn and the old one lingers as a smear.
    request_redraw();
    _x_doc = doc_x;
    request_update();
}

void CanvasPlayhead::_update(bool)
{
    // A thin vertical strip in canvas space around the line, not the whole
    // canvas. Full-canvas invalidation at 60 Hz forces the entire page to
    // re-raster every frame and produces visible jerk even on trivial art.
    // Y is left infinite because it's clipped to the visible region anyway,
    // and the invalidated area is width * screen_height (still cheap).
    double const x_canvas = (Geom::Point(_x_doc, 0.0) * affine()).x();
    constexpr double kHalfWidth = 3.0; // canvas units — room for AA + line width
    _bounds = Geom::Rect(x_canvas - kHalfWidth, -Geom::infinity(),
                         x_canvas + kHalfWidth,  Geom::infinity());
    request_redraw();
}

void CanvasPlayhead::_render(Inkscape::CanvasItemBuffer &buf) const
{
    // Transform document x to canvas x via the current view affine.
    Geom::Point const p_canvas = Geom::Point(_x_doc, 0.0) * affine();
    Geom::Point const aligned  = align_to_pixels05(p_canvas, kLineWidth * buf.device_scale, buf.device_scale);
    double const x = aligned.x() - buf.rect.left();

    auto ctx = buf.cr;
    ctx->save();
    ctx->set_source_rgba(SP_RGBA32_R_F(_stroke), SP_RGBA32_G_F(_stroke),
                         SP_RGBA32_B_F(_stroke), SP_RGBA32_A_F(_stroke));
    ctx->set_line_width(kLineWidth);
    double const y_top    = 0.0;
    double const y_bottom = static_cast<double>(buf.rect.height());
    ctx->move_to(x, y_top);
    ctx->line_to(x, y_bottom);
    ctx->stroke();
    ctx->restore();
}

} // namespace Inkscape::Sound::UI
