// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Playback transport for the Sound engine.
 *
 * Owns playhead position (seconds), play/stop state, and loop flag. GUI thread only.
 * Position advances via tick(dt) called from a Glib timeout while playing; UI observers
 * connect to signal_state_changed / signal_position_changed for live updates.
 */
#ifndef INKSCAPE_SOUND_SOUND_TRANSPORT_H
#define INKSCAPE_SOUND_SOUND_TRANSPORT_H

#include <atomic>

#include <sigc++/signal.h>

namespace Inkscape::Sound {

class SoundEngine;

class SoundTransport
{
public:
    enum class State { Stopped, Playing };

    explicit SoundTransport(SoundEngine *engine);

    // All three getters are safe to call from any thread — backing fields are
    // std::atomic. The scheduler thread polls state/position at 50 Hz; the GUI
    // is the only writer.
    State  state()      const { return _state.load(std::memory_order_acquire); }
    double position()   const { return _position_sec.load(std::memory_order_acquire); }
    bool   loop()       const { return _loop.load(std::memory_order_acquire); }
    double duration()   const;
    bool   isPlaying()  const { return state() == State::Playing; }

    void play();
    void stop();
    void togglePlay();
    void rewind();
    void setLoop(bool on);
    void toggleLoop();
    void setPosition(double sec);

    /// Read loop_enabled from the document's SoundSettings. Safe to call only after
    /// SPDocument construction is complete (namedview available). No-op if the
    /// engine has no document.
    void reloadFromSettings();

    /// Advance position by @p dt seconds. No-op if stopped. Handles end-of-duration:
    /// wraps to 0 if loop is on, otherwise clamps and stops.
    void tick(double dt);

    sigc::signal<void()> &signal_state_changed()    { return _state_changed; }
    sigc::signal<void()> &signal_position_changed() { return _position_changed; }
    sigc::signal<void()> &signal_loop_changed()     { return _loop_changed; }

private:
    SoundEngine *_engine = nullptr;
    std::atomic<State>  _state        {State::Stopped};
    std::atomic<double> _position_sec {0.0};
    std::atomic<bool>   _loop         {false};

    sigc::signal<void()> _state_changed;
    sigc::signal<void()> _position_changed;
    sigc::signal<void()> _loop_changed;
};

} // namespace Inkscape::Sound

#endif // INKSCAPE_SOUND_SOUND_TRANSPORT_H
