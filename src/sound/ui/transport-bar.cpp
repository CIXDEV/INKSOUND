// SPDX-License-Identifier: GPL-2.0-or-later
#include "sound/ui/transport-bar.h"

#include <cstdio>

#include <glibmm/main.h>
#include <gtkmm/button.h>
#include <gtkmm/image.h>
#include <gtkmm/label.h>
#include <gtkmm/togglebutton.h>

#include "desktop.h"
#include "document.h"
#include "util/units.h"
#include "sound/sound-engine.h"
#include "sound/sound-settings.h"
#include "sound/sound-transport.h"
#include "sound/voice-registry.h"
#include "sound/ui/canvas-playhead.h"

namespace Inkscape::Sound::UI {

namespace {

constexpr unsigned kTickIntervalMs = 16; ///< ~60 Hz

Glib::ustring format_time(double sec)
{
    if (sec < 0.0 || !std::isfinite(sec)) sec = 0.0;
    int minutes  = static_cast<int>(sec) / 60;
    double rem   = sec - minutes * 60;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%02d:%05.2f", minutes, rem);
    return buf;
}

} // namespace

TransportBar::TransportBar()
    : Gtk::Box(Gtk::Orientation::HORIZONTAL, 4)
{
    set_name("SoundTransportBar");
    set_margin_start(6);
    set_margin_end(6);
    set_margin_top(2);
    set_margin_bottom(2);

    _play_btn = Gtk::make_managed<Gtk::Button>();
    _play_btn->set_image_from_icon_name("play");
    _play_btn->set_tooltip_text("Play/Pause (Space)");
    _play_btn->signal_clicked().connect([this]() {
        if (_transport) _transport->togglePlay();
    });

    _stop_btn = Gtk::make_managed<Gtk::Button>("Stop");
    _stop_btn->set_tooltip_text("Stop");
    _stop_btn->signal_clicked().connect([this]() {
        if (_transport) _transport->stop();
    });

    _rewind_btn = Gtk::make_managed<Gtk::Button>("|<");
    _rewind_btn->set_tooltip_text("Rewind (Home)");
    _rewind_btn->signal_clicked().connect([this]() {
        if (_transport) _transport->rewind();
    });

    _loop_btn = Gtk::make_managed<Gtk::ToggleButton>("Loop");
    _loop_btn->set_tooltip_text("Loop playback");
    _loop_btn->signal_toggled().connect([this]() {
        if (_updating_loop || !_transport) return;
        _transport->setLoop(_loop_btn->get_active());
    });

    _time_lbl = Gtk::make_managed<Gtk::Label>("00:00.00 / 00:00.00");
    _time_lbl->set_margin_start(8);

    append(*_play_btn);
    append(*_stop_btn);
    append(*_rewind_btn);
    append(*_loop_btn);
    append(*_time_lbl);
}

TransportBar::~TransportBar()
{
    // Ensure signal connections are cut before member destructors run.
    set_desktop(nullptr);
}

void TransportBar::set_desktop(SPDesktop *desktop)
{
    if (_desktop == desktop) return;

    // Tear down previous binding.
    _state_conn.disconnect();
    _pos_conn.disconnect();
    _loop_conn.disconnect();
    _timer_conn.disconnect();
    _playhead.reset();
    _transport = nullptr;
    _desktop   = nullptr;

    if (!desktop) {
        _refresh_state();
        _refresh_position();
        _refresh_loop();
        return;
    }

    _desktop = desktop;
    SPDocument *doc = desktop->getDocument();
    if (!doc) return;

    _transport = &doc->getSoundEngine().transport();
    _transport->reloadFromSettings();
    doc->getSoundEngine().voices().reload();
    doc->getSoundEngine().refreshCache();

    _state_conn = _transport->signal_state_changed().connect(
        sigc::mem_fun(*this, &TransportBar::_refresh_state));
    _pos_conn = _transport->signal_position_changed().connect(
        sigc::mem_fun(*this, &TransportBar::_refresh_position));
    _loop_conn = _transport->signal_loop_changed().connect(
        sigc::mem_fun(*this, &TransportBar::_refresh_loop));

    // Playhead overlay lives in the temp group so it renders on top of drawing.
    if (auto *group = desktop->getCanvasTemp()) {
        _playhead = make_canvasitem<CanvasPlayhead>(group);
    }

    _last_tick_us = 0;
    _timer_conn = Glib::signal_timeout().connect(
        sigc::mem_fun(*this, &TransportBar::_on_tick), kTickIntervalMs);

    _refresh_state();
    _refresh_position();
    _refresh_loop();
}

void TransportBar::_refresh_state()
{
    bool const playing = _transport && _transport->isPlaying();
    if (_play_btn) {
        _play_btn->set_tooltip_text(playing ? "Pause (Space)" : "Play (Space)");
    }
}

void TransportBar::_refresh_position()
{
    if (!_time_lbl) return;
    double const pos = _transport ? _transport->position() : 0.0;
    double const dur = _transport ? _transport->duration() : 0.0;
    _time_lbl->set_text(format_time(pos) + " / " + format_time(dur));

    if (_playhead && _transport && _desktop) {
        SPDocument *doc = _desktop->getDocument();
        double const page_w_doc = doc ? doc->getWidth().value("px") : 0.0;
        double const x = (dur > 0.0) ? (pos / dur) * page_w_doc : 0.0;
        _playhead->set_x(x);
    }
}

void TransportBar::_refresh_loop()
{
    if (!_loop_btn) return;
    _updating_loop = true;
    _loop_btn->set_active(_transport && _transport->loop());
    _updating_loop = false;
}

bool TransportBar::_on_tick()
{
    // Only accumulate dt while playing. When stopped (including any period
    // during which the menu popover starves this timeout — potentially hundreds
    // of ms), keep _last_tick_us at 0 so the first tick after entering Playing
    // just establishes the baseline and returns without advancing.
    if (!_transport || !_transport->isPlaying()) {
        _last_tick_us = 0;
        return true;
    }
    gint64 const now = g_get_monotonic_time();
    if (_last_tick_us == 0) {
        _last_tick_us = now;
        return true;
    }
    double const dt = (now - _last_tick_us) * 1e-6;
    _last_tick_us = now;
    _transport->tick(dt);
    return true;
}

} // namespace Inkscape::Sound::UI
