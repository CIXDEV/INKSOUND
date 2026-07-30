// SPDX-License-Identifier: GPL-2.0-or-later
#include "sound/audio/audio-device.h"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>

// Trim miniaudio to just what we need for playback.
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_IMPLEMENTATION
#include "sound/3rd/miniaudio.h"

namespace Inkscape::Sound {

namespace {

constexpr double  kPi          = 3.14159265358979323846;
constexpr ma_uint32 kSampleRate = 48000;
constexpr ma_uint32 kChannels   = 2;

float dbToLinear(double db)
{
    return static_cast<float>(std::pow(10.0, db / 20.0));
}

} // namespace

struct AudioDevice::Impl
{
    ma_device device{};
    bool device_open  = false;
    bool device_ready = false;

    // Publisher: GUI thread. Reader: audio callback.
    // Order: writer stores phase_inc + gain (release) then countdown (release, publishes).
    // Callback loads countdown (acquire), then sees inc/gain safely.
    std::atomic<int64_t> samples_remaining{0};
    std::atomic<float>   phase_inc{0.f};
    std::atomic<float>   gain{0.f};

    // Owned by audio thread only.
    double phase = 0.0;

    static void data_callback(ma_device *dev, void *out, void const * /*in*/, ma_uint32 frame_count)
    {
        auto *self = static_cast<Impl *>(dev->pUserData);
        auto *dst  = static_cast<float *>(out);

        int64_t remain = self->samples_remaining.load(std::memory_order_acquire);
        if (remain <= 0) {
            std::memset(dst, 0, sizeof(float) * frame_count * kChannels);
            return;
        }

        float inc = self->phase_inc.load(std::memory_order_relaxed);
        float g   = self->gain.load(std::memory_order_relaxed);

        for (ma_uint32 i = 0; i < frame_count; ++i) {
            float s = 0.f;
            if (remain > 0) {
                s = std::sin(static_cast<float>(self->phase)) * g;
                self->phase += inc;
                if (self->phase >= 2.0 * kPi) self->phase -= 2.0 * kPi;
                --remain;
            }
            dst[i * kChannels + 0] = s;
            dst[i * kChannels + 1] = s;
        }

        // Single-writer while playing, so a relaxed store is fine here.
        self->samples_remaining.store(remain, std::memory_order_relaxed);
    }
};

AudioDevice::AudioDevice() : _impl(std::make_unique<Impl>()) {}

AudioDevice::~AudioDevice()
{
    stop();
}

bool AudioDevice::start()
{
    if (_impl->device_ready) return true;

    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format   = ma_format_f32;
    cfg.playback.channels = kChannels;
    cfg.sampleRate        = kSampleRate;
    cfg.dataCallback      = &Impl::data_callback;
    cfg.pUserData         = _impl.get();

    if (ma_device_init(nullptr, &cfg, &_impl->device) != MA_SUCCESS) {
        return false;
    }
    _impl->device_open = true;

    if (ma_device_start(&_impl->device) != MA_SUCCESS) {
        ma_device_uninit(&_impl->device);
        _impl->device_open = false;
        return false;
    }
    _impl->device_ready = true;
    return true;
}

void AudioDevice::stop()
{
    if (_impl->device_ready) {
        ma_device_stop(&_impl->device);
        _impl->device_ready = false;
    }
    if (_impl->device_open) {
        ma_device_uninit(&_impl->device);
        _impl->device_open = false;
    }
    _impl->samples_remaining.store(0, std::memory_order_relaxed);
}

bool AudioDevice::isRunning() const
{
    return _impl->device_ready;
}

void AudioDevice::requestTestTone(double hz, double seconds, double gain_db)
{
    if (!_impl->device_ready) return;
    if (hz <= 0.0 || seconds <= 0.0) return;

    float inc = static_cast<float>(2.0 * kPi * hz / static_cast<double>(kSampleRate));
    _impl->phase_inc.store(inc, std::memory_order_release);
    _impl->gain.store(dbToLinear(gain_db), std::memory_order_release);

    int64_t samples = static_cast<int64_t>(seconds * kSampleRate);
    _impl->samples_remaining.store(samples, std::memory_order_release);
}

} // namespace Inkscape::Sound
