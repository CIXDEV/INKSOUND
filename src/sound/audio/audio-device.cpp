// SPDX-License-Identifier: GPL-2.0-or-later
#include "sound/audio/audio-device.h"

#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>

// Trim miniaudio to just what we need for playback.
#define MA_NO_DECODING
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_IMPLEMENTATION
#include "sound/3rd/miniaudio.h"

#include "sound/spsc-queue.h"
#include "sound/voice-command.h"

namespace Inkscape::Sound {

namespace {

constexpr double    kPi           = 3.14159265358979323846;
constexpr ma_uint32 kSampleRate   = 48000;
constexpr ma_uint32 kChannels     = 2;
constexpr size_t    kMaxVoices    = 128;  ///< upper bound on simultaneous sounding shapes
constexpr size_t    kQueueSize    = 512;  ///< power of two; each tick pushes O(N_voices)

/// Per-sample smoothing coefficient for hz + gain ramps. Chosen so that a
/// step change decays to ~1% of its magnitude in about 5 ms at 48 kHz.
constexpr float kSmoothCoeff = 0.008f;

float dbToLinear(double db)
{
    return static_cast<float>(std::pow(10.0, db / 20.0));
}

/// One resident oscillator slot in the audio-thread voice bank. Owned by the
/// audio callback: no locks needed on any field, all mutation happens inside
/// the callback in response to drained commands.
struct BankVoice {
    void const *id       = nullptr; ///< matches VoiceCommand::voice_id; null = free slot
    double      phase    = 0.0;     ///< radians
    float       cur_hz   = 0.f;
    float       cur_gain = 0.f;
    float       tgt_hz   = 0.f;
    float       tgt_gain = 0.f;
};

} // namespace

struct AudioDevice::Impl
{
    ma_device device{};
    bool device_open  = false;
    bool device_ready = false;

    // --- test-tone path (Phase 2, kept intact) ---------------------------------
    std::atomic<int64_t> tone_samples_remaining{0};
    std::atomic<float>   tone_phase_inc{0.f};
    std::atomic<float>   tone_gain{0.f};
    double tone_phase = 0.0;

    // --- voice bank path (Phase 5c) --------------------------------------------
    SpscQueue<VoiceCommand, kQueueSize> queue;
    std::array<BankVoice, kMaxVoices>    bank{};
    std::atomic<float>                   master_gain{1.f};

    /// Locate an existing slot by id, allocate a free one, or steal the
    /// quietest active slot when the bank is saturated. Never returns null.
    /// Steal caller must swap id + retarget; keeping the existing phase / cur
    /// values lets the smoother glide across the boundary click-free.
    BankVoice *find_or_alloc(void const *id)
    {
        BankVoice *free_slot = nullptr;
        BankVoice *quietest  = nullptr;
        float      min_gain  = std::numeric_limits<float>::infinity();
        for (auto &v : bank) {
            if (v.id == id) return &v;
            if (!free_slot && v.id == nullptr) free_slot = &v;
            if (v.cur_gain < min_gain) {
                min_gain = v.cur_gain;
                quietest = &v;
            }
        }
        return free_slot ? free_slot : quietest;
    }

    void apply_command(VoiceCommand const &c)
    {
        if (c.kind == VoiceCommand::Kind::Release) {
            for (auto &v : bank) {
                if (v.id == c.voice_id) {
                    // Ramp gain to 0 and let the next callback catch the release.
                    v.tgt_gain = 0.f;
                    // Slot is freed only when cur_gain has decayed close to 0;
                    // otherwise we get a click.
                }
            }
            return;
        }
        // Set: allocate slot if needed, update targets.
        BankVoice *v = find_or_alloc(c.voice_id);
        if (v->id == nullptr) {
            v->id       = c.voice_id;
            v->phase    = 0.0;
            v->cur_hz   = c.hz;   // no ramp on first note-on — attack from silence
            v->cur_gain = 0.f;
        } else if (v->id != c.voice_id) {
            // Stolen slot. Preserve phase / cur_hz / cur_gain so the smoother
            // glides into the new note instead of jumping — steal-clicks would
            // otherwise be audible for slots with non-trivial cur_gain.
            v->id = c.voice_id;
        }
        v->tgt_hz   = c.hz;
        v->tgt_gain = c.gain;
    }

    static void data_callback(ma_device *dev, void *out, void const * /*in*/, ma_uint32 frame_count)
    {
        auto *self = static_cast<Impl *>(dev->pUserData);
        auto *dst  = static_cast<float *>(out);

        // 1. Drain the SPSC queue — bounded per callback to keep latency
        //    predictable. Typical: 0-N commands per callback where N = number
        //    of currently sounding voices (small).
        VoiceCommand cmd;
        int drained = 0;
        while (drained < 256 && self->queue.pop(cmd)) {
            self->apply_command(cmd);
            ++drained;
        }

        float const master = self->master_gain.load(std::memory_order_relaxed);
        double const inv_sr = 1.0 / static_cast<double>(kSampleRate);

        // 2. Test-tone path (mixed in alongside voice bank).
        int64_t tone_remain = self->tone_samples_remaining.load(std::memory_order_acquire);
        float const tone_inc = self->tone_phase_inc.load(std::memory_order_relaxed);
        float const tone_g   = self->tone_gain.load(std::memory_order_relaxed);

        for (ma_uint32 i = 0; i < frame_count; ++i) {
            float sample = 0.f;

            // Voice bank mix.
            for (auto &v : self->bank) {
                if (v.id == nullptr) continue;
                // Exponential smoothing towards targets.
                v.cur_hz   += (v.tgt_hz   - v.cur_hz)   * kSmoothCoeff;
                v.cur_gain += (v.tgt_gain - v.cur_gain) * kSmoothCoeff;

                // Advance phase and accumulate.
                double const inc = 2.0 * kPi * static_cast<double>(v.cur_hz) * inv_sr;
                sample += static_cast<float>(std::sin(v.phase)) * v.cur_gain;
                v.phase += inc;
                if (v.phase >= 2.0 * kPi) v.phase -= 2.0 * kPi;

                // Free slot if released and fully decayed.
                if (v.tgt_gain == 0.f && v.cur_gain < 1e-4f) {
                    v.id       = nullptr;
                    v.cur_gain = 0.f;
                    v.tgt_hz   = 0.f;
                }
            }

            // Test tone.
            if (tone_remain > 0) {
                sample += std::sin(static_cast<float>(self->tone_phase)) * tone_g;
                self->tone_phase += tone_inc;
                if (self->tone_phase >= 2.0 * kPi) self->tone_phase -= 2.0 * kPi;
                --tone_remain;
            }

            // Master gain then tanh soft-clip on the summed mix. Applied once
            // per output sample (not per voice), so cost is O(sample_rate) —
            // negligible vs. per-voice sin() work.
            sample = std::tanh(sample * master);
            dst[i * kChannels + 0] = sample;
            dst[i * kChannels + 1] = sample;
        }

        self->tone_samples_remaining.store(tone_remain, std::memory_order_relaxed);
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
    _impl->tone_samples_remaining.store(0, std::memory_order_relaxed);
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
    _impl->tone_phase_inc.store(inc, std::memory_order_release);
    _impl->tone_gain.store(dbToLinear(gain_db), std::memory_order_release);

    int64_t samples = static_cast<int64_t>(seconds * kSampleRate);
    _impl->tone_samples_remaining.store(samples, std::memory_order_release);
}

bool AudioDevice::pushVoiceCommand(VoiceCommand const &cmd)
{
    return _impl->queue.push(cmd);
}

void AudioDevice::setMasterGainDb(double db)
{
    _impl->master_gain.store(dbToLinear(db), std::memory_order_relaxed);
}

} // namespace Inkscape::Sound
