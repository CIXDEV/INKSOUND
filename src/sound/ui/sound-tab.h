// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * "Sound" notebook page inside the Document Properties dialog.
 * Edits the 6 pitch-over-time parameters stored on <sodipodi:namedview>.
 */
#ifndef INKSCAPE_SOUND_UI_SOUND_TAB_H
#define INKSCAPE_SOUND_UI_SOUND_TAB_H

#include <gtkmm/grid.h>
#include <gtkmm/spinbutton.h>

class SPDocument;

namespace Inkscape::Sound::UI {

class SoundTab final : public Gtk::Grid
{
public:
    SoundTab();
    ~SoundTab() override;

    /// Rebind to a new document. Safe to call with nullptr.
    void setDocument(SPDocument *doc);

    /// Pull latest values back from the doc (e.g. after external XML edit or undo).
    void refresh();

private:
    void buildRows();
    void loadFromDocument();
    void commitToDocument();

    SPDocument *_doc = nullptr;
    bool _updating = false;

    Gtk::SpinButton _sb_min_midics;
    Gtk::SpinButton _sb_max_midics;
    Gtk::SpinButton _sb_duration;
    Gtk::SpinButton _sb_thickness;
    Gtk::SpinButton _sb_update_rate;
    Gtk::SpinButton _sb_gain;
};

} // namespace Inkscape::Sound::UI

#endif // INKSCAPE_SOUND_UI_SOUND_TAB_H
