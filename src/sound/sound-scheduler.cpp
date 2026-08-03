// SPDX-License-Identifier: GPL-2.0-or-later
#include "sound/sound-scheduler.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <unordered_set>

#include "sound/audio/audio-device.h"
#include "sound/column-sampler.h"
#include "sound/sound-engine.h"
#include "sound/sound-scan.h"
#include "sound/sound-settings.h"
#include "sound/sound-transport.h"
#include "sound/voice-command.h"
#include "sound/voice-registry.h"

namespace {
bool sound_debug()
{
    static bool const on = [] {
        char const *e = std::getenv("INKSOUND_DEBUG");
        return e && e[0] != '\0' && e[0] != '0';
    }();
    return on;
}
} // namespace

namespace Inkscape::Sound {

SoundScheduler::SoundScheduler(SoundEngine *engine)
    : _engine(engine)
    , _thread(std::jthread([this](std::stop_token st) { _thread_main(std::move(st)); }))
{}

SoundScheduler::~SoundScheduler()
{
    // request_stop + join happens automatically in jthread's destructor. The
    // scan loop below polls stop_token every wake so worst-case exit lag is
    // one tick (~20 ms). Nothing in the loop blocks.
}

void SoundScheduler::_thread_main(std::stop_token st)
{
    using clock  = std::chrono::steady_clock;
    auto next    = clock::now();
    auto const tick_dur = std::chrono::nanoseconds(1'000'000'000 / kTickHz);

    // Per-thread RNG; scheduler is single-threaded so no synchronisation needed.
    // steady_clock at construction is fine as a seed — repeatability isn't a
    // goal, we just want independent draws per session.
    std::mt19937 rng(static_cast<uint32_t>(clock::now().time_since_epoch().count()));

    // Tracks which voices were sounding on the previous tick so we can push
    // ReleaseVoice for anything that stopped overlapping. Owned by this thread.
    std::unordered_set<void const *> last_sounding;
    std::unordered_set<void const *> curr_sounding;

    unsigned trace_counter = 0;
    while (!st.stop_requested()) {
        std::this_thread::sleep_until(next);
        next += tick_dur;
        // If we fell behind by more than a full tick (GUI freeze, sleep-wake),
        // resync instead of firing a burst of catch-up ticks.
        auto const now = clock::now();
        if (next < now) next = now + tick_dur;

        if (!_engine) continue;
        auto const &transport = _engine->transport();
        if (!transport.isPlaying()) continue;

        double const pos  = transport.position();
        double const dur  = transport.duration();
        if (dur <= 0.0) continue;

        // Playhead column in the page-wide SCAN_COLS grid.
        int const playhead_col = std::clamp(
            static_cast<int>(pos / dur * SCAN_COLS), 0, SCAN_COLS - 1);

        auto snap = _engine->voices().snapshot();
        if (!snap) continue;

        SoundSettings const settings = _engine->cachedSettings();
        double const page_h_px       = _engine->pageHeightPx();
        AudioDevice *audio           = _engine->audio(); // may be null before first play

        curr_sounding.clear();
        int overlapping   = 0;
        int sounding      = 0;
        int dropped       = 0;
        int skipped_hidden = 0;
        std::string decisions;
        bool const trace_now = sound_debug() && (trace_counter % kTickHz) == 0;
        for (auto const &entry : *snap) {
            auto const &strip = entry.strip;
            if (!strip) continue;
            // Hidden layer / display:none anywhere in the ancestor chain →
            // suppress the voice. Falls through to the last_sounding diff
            // below so any currently-sounding note gets a clean Release.
            if (!entry.visible) { ++skipped_hidden; continue; }
            if (playhead_col <  strip->col_start ||
                playhead_col >= strip->col_start + strip->w) continue;
            ++overlapping;

            int const local_col = playhead_col - strip->col_start;
            auto const d = sampleColumn(*strip, local_col, settings, page_h_px, rng);
            if (!d) continue;
            ++sounding;
            curr_sounding.insert(strip->id);

            if (audio) {
                VoiceCommand cmd;
                cmd.kind     = VoiceCommand::Kind::Set;
                cmd.voice_id = strip->id;
                cmd.hz       = static_cast<float>(d->hz);
                cmd.gain     = static_cast<float>(d->gain) * entry.gain_mul;
                if (!audio->pushVoiceCommand(cmd)) ++dropped;
            }

            if (trace_now && decisions.size() < 512) {
                char buf[96];
                std::snprintf(buf, sizeof(buf), "%s(%.1fHz@%.2f)%s",
                              decisions.empty() ? "" : ",",
                              d->hz, d->gain, d->deterministic ? "!" : "");
                decisions += buf;
            }
        }

        // Anything sounding on the previous tick but not now → send Release.
        if (audio) {
            for (auto id : last_sounding) {
                if (curr_sounding.count(id)) continue;
                VoiceCommand cmd;
                cmd.kind     = VoiceCommand::Kind::Release;
                cmd.voice_id = id;
                if (!audio->pushVoiceCommand(cmd)) ++dropped;
            }
        }
        last_sounding.swap(curr_sounding);

        if (trace_now) {
            std::fprintf(stderr,
                "[inksound] tick t=%.3f col=%d overlap=%d sounding=%d hidden=%d dropped=%d %s\n",
                pos, playhead_col, overlapping, sounding, skipped_hidden, dropped, decisions.c_str());
        }
        ++trace_counter;
    }
}

} // namespace Inkscape::Sound
