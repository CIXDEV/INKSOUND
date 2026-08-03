// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * A 1-pixel vertical line drawn on the canvas at a given document x-coordinate.
 *
 * Represents the current audio playhead position. Not pickable; visual only.
 * External code (transport bar) is responsible for calling set_x() as the
 * transport position advances (typically from a 60 Hz Glib timeout).
 */
#ifndef INKSCAPE_SOUND_UI_CANVAS_PLAYHEAD_H
#define INKSCAPE_SOUND_UI_CANVAS_PLAYHEAD_H

#include "display/control/canvas-item.h"

namespace Inkscape {
class CanvasItemGroup;
} // namespace Inkscape

namespace Inkscape::Sound::UI {

class CanvasPlayhead final : public Inkscape::CanvasItem
{
public:
    CanvasPlayhead(Inkscape::CanvasItemGroup *group);

    /// Set the playhead x-position in document (user) units. Triggers redraw.
    void set_x(double doc_x);

protected:
    ~CanvasPlayhead() override = default;

    void _update(bool propagate) override;
    void _render(Inkscape::CanvasItemBuffer &buf) const override;

private:
    double _x_doc = 0.0;
};

} // namespace Inkscape::Sound::UI

#endif // INKSCAPE_SOUND_UI_CANVAS_PLAYHEAD_H
