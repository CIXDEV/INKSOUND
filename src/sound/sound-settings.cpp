// SPDX-License-Identifier: GPL-2.0-or-later
#include "sound/sound-settings.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "document.h"
#include "object/sp-namedview.h"
#include "object/sp-object.h"
#include "xml/node.h"

namespace Inkscape::Sound {

namespace {

constexpr char const *ATTR_MIN_MIDICS  = "inkscape:sound-min-midics";
constexpr char const *ATTR_MAX_MIDICS  = "inkscape:sound-max-midics";
constexpr char const *ATTR_DURATION    = "inkscape:sound-duration-sec";
constexpr char const *ATTR_THICKNESS   = "inkscape:sound-thickness-threshold-px";
constexpr char const *ATTR_UPDATE_RATE = "inkscape:sound-update-rate-hz";
constexpr char const *ATTR_GAIN_DB     = "inkscape:sound-master-gain-db";
constexpr char const *ATTR_LOOP        = "inkscape:sound-loop";

int readInt(Inkscape::XML::Node const *n, char const *key, int fallback)
{
    if (!n) return fallback;
    char const *v = n->attribute(key);
    if (!v || !*v) return fallback;
    char *end = nullptr;
    long parsed = std::strtol(v, &end, 10);
    return (end == v) ? fallback : static_cast<int>(parsed);
}

double readDouble(Inkscape::XML::Node const *n, char const *key, double fallback)
{
    if (!n) return fallback;
    char const *v = n->attribute(key);
    if (!v || !*v) return fallback;
    char *end = nullptr;
    double parsed = std::strtod(v, &end);
    return (end == v || !std::isfinite(parsed)) ? fallback : parsed;
}

void writeInt(Inkscape::XML::Node *n, char const *key, int value)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d", value);
    n->setAttribute(key, buf);
}

void writeDouble(Inkscape::XML::Node *n, char const *key, double value)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.6g", value);
    n->setAttribute(key, buf);
}

bool readBool(Inkscape::XML::Node const *n, char const *key, bool fallback)
{
    if (!n) return fallback;
    char const *v = n->attribute(key);
    if (!v || !*v) return fallback;
    return v[0] == '1' || v[0] == 't' || v[0] == 'T' || v[0] == 'y' || v[0] == 'Y';
}

void writeBool(Inkscape::XML::Node *n, char const *key, bool value)
{
    n->setAttribute(key, value ? "true" : "false");
}

} // namespace

SoundSettings SoundSettings::loadFrom(SPDocument const *doc)
{
    SoundSettings s;
    if (!doc) return s;
    auto nv = const_cast<SPDocument *>(doc)->getNamedView();
    if (!nv) return s;
    Inkscape::XML::Node const *r = nv->getRepr();
    s.min_midics             = readInt(r, ATTR_MIN_MIDICS,  s.min_midics);
    s.max_midics             = readInt(r, ATTR_MAX_MIDICS,  s.max_midics);
    s.duration_sec           = readDouble(r, ATTR_DURATION, s.duration_sec);
    s.thickness_threshold_px = readDouble(r, ATTR_THICKNESS, s.thickness_threshold_px);
    s.update_rate_hz         = readInt(r, ATTR_UPDATE_RATE, s.update_rate_hz);
    s.master_gain_db         = readDouble(r, ATTR_GAIN_DB,  s.master_gain_db);
    s.loop_enabled           = readBool(r, ATTR_LOOP,       s.loop_enabled);
    return s;
}

void SoundSettings::saveTo(SPDocument *doc) const
{
    if (!doc) return;
    auto nv = doc->getNamedView();
    if (!nv) return;
    Inkscape::XML::Node *r = nv->getRepr();
    if (!r) return;

    writeInt(r,    ATTR_MIN_MIDICS,  min_midics);
    writeInt(r,    ATTR_MAX_MIDICS,  max_midics);
    writeDouble(r, ATTR_DURATION,    duration_sec);
    writeDouble(r, ATTR_THICKNESS,   thickness_threshold_px);
    writeInt(r,    ATTR_UPDATE_RATE, update_rate_hz);
    writeDouble(r, ATTR_GAIN_DB,     master_gain_db);
    writeBool(r,   ATTR_LOOP,        loop_enabled);
}

double SoundSettings::midicsToHz(double midics)
{
    return 440.0 * std::pow(2.0, (midics / 1000.0 - 69.0) / 12.0);
}

} // namespace Inkscape::Sound
