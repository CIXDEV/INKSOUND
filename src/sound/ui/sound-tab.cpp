// SPDX-License-Identifier: GPL-2.0-or-later
#include "sound/ui/sound-tab.h"

#include <glibmm/i18n.h>
#include <gtkmm/adjustment.h>
#include <gtkmm/label.h>

#include "document.h"
#include "document-undo.h"
#include "sound/sound-engine.h"
#include "sound/sound-settings.h"
#include "util-string/context-string.h"

namespace Inkscape::Sound::UI {

namespace {

// (min, max, step, digits) — kept out of the header to keep it dependency-light.
struct SpinSpec { double lo, hi, step; int digits; };

constexpr SpinSpec SPEC_MIDICS      { 0.0,    127000.0, 1000.0, 0 };
constexpr SpinSpec SPEC_DURATION    { 0.05,   3600.0,   0.1,    3 };
constexpr SpinSpec SPEC_THICKNESS   { 0.1,    100.0,    0.1,    2 };
constexpr SpinSpec SPEC_UPDATE_RATE { 1.0,    1000.0,   1.0,    0 };
constexpr SpinSpec SPEC_GAIN_DB     { -60.0,  12.0,     0.5,    1 };

void applySpec(Gtk::SpinButton &sb, SpinSpec const &s)
{
    auto adj = Gtk::Adjustment::create(s.lo, s.lo, s.hi, s.step, s.step * 10.0, 0.0);
    sb.set_adjustment(adj);
    sb.set_digits(s.digits);
    sb.set_hexpand(true);
}

void attachRow(Gtk::Grid &grid, int row, char const *label_txt, Gtk::SpinButton &sb, char const *unit)
{
    auto *label = Gtk::make_managed<Gtk::Label>(label_txt, Gtk::Align::END);
    label->set_hexpand(false);
    grid.attach(*label, 0, row, 1, 1);
    grid.attach(sb,     1, row, 1, 1);
    if (unit && *unit) {
        auto *u = Gtk::make_managed<Gtk::Label>(unit, Gtk::Align::START);
        u->set_hexpand(false);
        grid.attach(*u, 2, row, 1, 1);
    }
}

} // namespace

SoundTab::SoundTab()
{
    set_column_spacing(8);
    set_row_spacing(6);
    set_margin(12);
    buildRows();
}

SoundTab::~SoundTab() = default;

void SoundTab::buildRows()
{
    applySpec(_sb_min_midics,   SPEC_MIDICS);
    applySpec(_sb_max_midics,   SPEC_MIDICS);
    applySpec(_sb_duration,     SPEC_DURATION);
    applySpec(_sb_thickness,    SPEC_THICKNESS);
    applySpec(_sb_update_rate,  SPEC_UPDATE_RATE);
    applySpec(_sb_gain,         SPEC_GAIN_DB);

    int row = 0;
    attachRow(*this, row++, _("Min pitch (bottom):"),         _sb_min_midics,  _("midics"));
    attachRow(*this, row++, _("Max pitch (top):"),            _sb_max_midics,  _("midics"));
    attachRow(*this, row++, _("Duration (page width):"),      _sb_duration,    _("s"));
    attachRow(*this, row++, _("Line-thickness threshold:"),   _sb_thickness,   _("px"));
    attachRow(*this, row++, _("Update rate:"),                _sb_update_rate, _("Hz"));
    attachRow(*this, row++, _("Master gain:"),                _sb_gain,        _("dB"));

    auto handler = [this]() { commitToDocument(); };
    _sb_min_midics .signal_value_changed().connect(handler);
    _sb_max_midics .signal_value_changed().connect(handler);
    _sb_duration   .signal_value_changed().connect(handler);
    _sb_thickness  .signal_value_changed().connect(handler);
    _sb_update_rate.signal_value_changed().connect(handler);
    _sb_gain       .signal_value_changed().connect(handler);
}

void SoundTab::setDocument(SPDocument *doc)
{
    _doc = doc;
    loadFromDocument();
}

void SoundTab::refresh()
{
    loadFromDocument();
}

void SoundTab::loadFromDocument()
{
    _updating = true;
    SoundSettings s = _doc ? SoundSettings::loadFrom(_doc) : SoundSettings{};
    _sb_min_midics .set_value(static_cast<double>(s.min_midics));
    _sb_max_midics .set_value(static_cast<double>(s.max_midics));
    _sb_duration   .set_value(s.duration_sec);
    _sb_thickness  .set_value(s.thickness_threshold_px);
    _sb_update_rate.set_value(static_cast<double>(s.update_rate_hz));
    _sb_gain       .set_value(s.master_gain_db);
    _updating = false;
}

void SoundTab::commitToDocument()
{
    if (_updating || !_doc) return;

    SoundSettings s;
    s.min_midics             = static_cast<int>(_sb_min_midics.get_value());
    s.max_midics             = static_cast<int>(_sb_max_midics.get_value());
    s.duration_sec           = _sb_duration.get_value();
    s.thickness_threshold_px = _sb_thickness.get_value();
    s.update_rate_hz         = static_cast<int>(_sb_update_rate.get_value());
    s.master_gain_db         = _sb_gain.get_value();

    _doc->getSoundEngine().applySettings(s);
    Inkscape::DocumentUndo::done(_doc, RC_("Undo", "Change sound settings"), "");
}

} // namespace Inkscape::Sound::UI
