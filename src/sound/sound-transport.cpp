// SPDX-License-Identifier: GPL-2.0-or-later
#include "sound/sound-transport.h"

#include <algorithm>
#include <cmath>

#include "sound/sound-engine.h"
#include "sound/sound-settings.h"

namespace Inkscape::Sound {

SoundTransport::SoundTransport(SoundEngine *engine)
    : _engine(engine)
{
    // Intentionally do NOT touch document XML here. This constructor runs from
    // inside SPDocument's constructor, before the namedview repr exists —
    // calling getNamedView() at this point trips an assertion. Loop state is
    // pulled from settings later via reloadFromSettings().
}

void SoundTransport::reloadFromSettings()
{
    if (!_engine) return;
    bool const on = _engine->currentSettings().loop_enabled;
    if (_loop.load(std::memory_order_relaxed) == on) return;
    _loop.store(on, std::memory_order_release);
    _loop_changed.emit();
}

double SoundTransport::duration() const
{
    if (!_engine) return 0.0;
    double d = _engine->currentSettings().duration_sec;
    return (d > 0.0) ? d : 0.0;
}

void SoundTransport::play()
{
    if (_state.load(std::memory_order_relaxed) == State::Playing) return;
    _state.store(State::Playing, std::memory_order_release);
    _state_changed.emit();
}

void SoundTransport::stop()
{
    if (_state.load(std::memory_order_relaxed) == State::Stopped) return;
    _state.store(State::Stopped, std::memory_order_release);
    _state_changed.emit();
}

void SoundTransport::togglePlay()
{
    if (isPlaying()) stop();
    else             play();
}

void SoundTransport::rewind()
{
    if (_position_sec.load(std::memory_order_relaxed) == 0.0) return;
    _position_sec.store(0.0, std::memory_order_release);
    _position_changed.emit();
}

void SoundTransport::setLoop(bool on)
{
    if (_loop.load(std::memory_order_relaxed) == on) return;
    _loop.store(on, std::memory_order_release);
    if (_engine) {
        auto s = _engine->currentSettings();
        s.loop_enabled = on;
        _engine->applySettings(s);
    }
    _loop_changed.emit();
}

void SoundTransport::toggleLoop() { setLoop(!loop()); }

void SoundTransport::setPosition(double sec)
{
    double const d = duration();
    double clamped = std::max(0.0, sec);
    if (d > 0.0) clamped = std::min(clamped, d);
    if (clamped == _position_sec.load(std::memory_order_relaxed)) return;
    _position_sec.store(clamped, std::memory_order_release);
    _position_changed.emit();
}

void SoundTransport::tick(double dt)
{
    if (!isPlaying() || dt <= 0.0) return;
    double const d = duration();
    double const cur = _position_sec.load(std::memory_order_relaxed);
    double next = cur + dt;
    if (d > 0.0 && next >= d) {
        if (loop()) {
            double const wrapped = std::fmod(next, d);
            _position_sec.store(wrapped, std::memory_order_release);
        } else {
            _position_sec.store(d, std::memory_order_release);
            _position_changed.emit();
            stop();
            return;
        }
    } else {
        _position_sec.store(next, std::memory_order_release);
    }
    _position_changed.emit();
}

} // namespace Inkscape::Sound
