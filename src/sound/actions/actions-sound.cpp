// SPDX-License-Identifier: GPL-2.0-or-later
#include "sound/actions/actions-sound.h"

#include <giomm.h>
#include <glibmm/i18n.h>

#include "actions/actions-extra-data.h"
#include "document.h"
#include "inkscape-application.h"
#include "sound/sound-engine.h"
#include "sound/sound-transport.h"

namespace Inkscape::Sound {

namespace {

constexpr double kTestToneHz      = 440.0;
constexpr double kTestToneSeconds = 1.0;
constexpr double kTestToneGainDb  = -12.0;

SoundTransport *active_transport(InkscapeApplication *app)
{
    if (!app) return nullptr;
    SPDocument *doc = app->get_active_document();
    if (!doc) return nullptr;
    return &doc->getSoundEngine().transport();
}

void play_test_tone(InkscapeApplication *app)
{
    if (!app) return;
    SPDocument *doc = app->get_active_document();
    if (!doc) return;
    doc->getSoundEngine().playTestTone(kTestToneHz, kTestToneSeconds, kTestToneGainDb);
}

void sound_play(InkscapeApplication *app)         { if (auto *t = active_transport(app)) t->play(); }
void sound_stop(InkscapeApplication *app)         { if (auto *t = active_transport(app)) t->stop(); }
void sound_toggle_play(InkscapeApplication *app)  { if (auto *t = active_transport(app)) t->togglePlay(); }
void sound_rewind(InkscapeApplication *app)       { if (auto *t = active_transport(app)) t->rewind(); }
void sound_toggle_loop(InkscapeApplication *app)  { if (auto *t = active_transport(app)) t->toggleLoop(); }

Glib::ustring const SECTION = NC_("Action Section", "Sound");

std::vector<std::vector<Glib::ustring>> const raw_data_sound = {
    // clang-format off
    { "app.sound-play-test-tone", N_("Play Sound Test Tone"), SECTION, N_("Play a 440 Hz sine for 1 second through the audio device") },
    { "app.sound-play",           N_("Play"),                 SECTION, N_("Start sound playback from the current playhead position") },
    { "app.sound-stop",           N_("Stop"),                 SECTION, N_("Stop sound playback (keeps playhead position)") },
    { "app.sound-toggle-play",    N_("Play/Pause"),           SECTION, N_("Toggle sound playback") },
    { "app.sound-rewind",         N_("Rewind"),               SECTION, N_("Move the playhead back to the start") },
    { "app.sound-toggle-loop",    N_("Toggle Loop"),          SECTION, N_("Wrap playback back to the start when reaching the end") },
    // clang-format on
};

} // namespace

void add_actions_sound(InkscapeApplication *app)
{
    auto *gapp = app->gio_app();
    gapp->add_action("sound-play-test-tone", sigc::bind(sigc::ptr_fun(&play_test_tone),    app));
    gapp->add_action("sound-play",           sigc::bind(sigc::ptr_fun(&sound_play),        app));
    gapp->add_action("sound-stop",           sigc::bind(sigc::ptr_fun(&sound_stop),        app));
    gapp->add_action("sound-toggle-play",    sigc::bind(sigc::ptr_fun(&sound_toggle_play), app));
    gapp->add_action("sound-rewind",         sigc::bind(sigc::ptr_fun(&sound_rewind),      app));
    gapp->add_action("sound-toggle-loop",    sigc::bind(sigc::ptr_fun(&sound_toggle_loop), app));
    app->get_action_extra_data().add_data(raw_data_sound);
}

} // namespace Inkscape::Sound
