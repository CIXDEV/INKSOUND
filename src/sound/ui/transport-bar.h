// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Small horizontal bar with Play/Pause, Stop, Rewind, Loop and a time readout.
 *
 * One instance per SPDesktopWidget, docked just above the status bar. The bar
 * observes the SoundTransport of the currently-attached desktop's document and
 * mirrors its state; it also owns the 60 Hz Glib timeout that advances the
 * transport and updates the CanvasPlayhead overlay.
 */
#ifndef INKSCAPE_SOUND_UI_TRANSPORT_BAR_H
#define INKSCAPE_SOUND_UI_TRANSPORT_BAR_H

#include <gtkmm/box.h>
#include <sigc++/connection.h>

#include "display/control/canvas-item-ptr.h"

namespace Gtk {
class Button;
class Label;
class ToggleButton;
} // namespace Gtk

class SPDesktop;

namespace Inkscape::Sound {
class SoundTransport;
} // namespace Inkscape::Sound

namespace Inkscape::Sound::UI {

class CanvasPlayhead;

class TransportBar : public Gtk::Box
{
public:
    TransportBar();
    ~TransportBar() override;

    /// Attach to a desktop (nullptr to detach). Idempotent.
    void set_desktop(SPDesktop *desktop);

private:
    void _refresh_state();
    void _refresh_position();
    void _refresh_loop();
    bool _on_tick();

    Gtk::Button       *_play_btn   = nullptr;
    Gtk::Button       *_stop_btn   = nullptr;
    Gtk::Button       *_rewind_btn = nullptr;
    Gtk::ToggleButton *_loop_btn   = nullptr;
    Gtk::Label        *_time_lbl   = nullptr;

    SPDesktop       *_desktop   = nullptr;
    SoundTransport  *_transport = nullptr;

    CanvasItemPtr<CanvasPlayhead> _playhead;

    sigc::connection _state_conn;
    sigc::connection _pos_conn;
    sigc::connection _loop_conn;
    sigc::connection _timer_conn;

    // For dt computation between ticks.
    gint64 _last_tick_us = 0;
    bool   _updating_loop = false; ///< guard against feedback when reflecting model state onto the toggle
};

} // namespace Inkscape::Sound::UI

#endif // INKSCAPE_SOUND_UI_TRANSPORT_BAR_H
