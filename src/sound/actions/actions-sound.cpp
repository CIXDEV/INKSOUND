// SPDX-License-Identifier: GPL-2.0-or-later
#include "sound/actions/actions-sound.h"

#include <giomm.h>
#include <glibmm/i18n.h>

#include "actions/actions-extra-data.h"
#include "document.h"
#include "inkscape-application.h"
#include "sound/sound-engine.h"

namespace Inkscape::Sound {

namespace {

constexpr double kTestToneHz      = 440.0;
constexpr double kTestToneSeconds = 1.0;
constexpr double kTestToneGainDb  = -12.0;

void play_test_tone(InkscapeApplication *app)
{
    if (!app) return;
    SPDocument *doc = app->get_active_document();
    if (!doc) return;
    doc->getSoundEngine().playTestTone(kTestToneHz, kTestToneSeconds, kTestToneGainDb);
}

Glib::ustring const SECTION = NC_("Action Section", "Sound");

std::vector<std::vector<Glib::ustring>> const raw_data_sound = {
    // clang-format off
    { "app.sound-play-test-tone", N_("Play Sound Test Tone"), SECTION, N_("Play a 440 Hz sine for 1 second through the audio device") },
    // clang-format on
};

} // namespace

void add_actions_sound(InkscapeApplication *app)
{
    auto *gapp = app->gio_app();
    gapp->add_action("sound-play-test-tone",
                     sigc::bind(sigc::ptr_fun(&play_test_tone), app));
    app->get_action_extra_data().add_data(raw_data_sound);
}

} // namespace Inkscape::Sound
