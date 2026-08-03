// SPDX-License-Identifier: GPL-2.0-or-later
#include "sound/voice-registry.h"

#include <cstdio>
#include <cstdlib>

#include "display/drawing.h"
#include "display/drawing-item.h"
#include "document.h"
#include "object/sp-item.h"
#include "object/sp-item-group.h"
#include "object/sp-root.h"
#include "sound/shape-voice.h"
#include "style.h"

namespace {
bool sound_debug()
{
    static bool const on = [] {
        char const *e = std::getenv("INKSOUND_DEBUG");
        return e && e[0] != '\0' && e[0] != '0';
    }();
    return on;
}

/// True iff @p item and every ancestor has a display style other than "none".
/// Walks the SPObject parent chain rather than calling SPItem::isHidden(key)
/// so we don't depend on the drawing arena's setVisible bookkeeping being
/// current at snapshot-rebuild time.
bool item_effectively_visible(SPItem const *item)
{
    for (SPObject const *o = item; o; o = o->parent) {
        if (o->style && o->style->display.computed == SP_CSS_DISPLAY_NONE) {
            return false;
        }
    }
    return true;
}

/// Product of every ancestor's opacity style. The item itself is skipped:
/// its own opacity is composited into the leaf raster by Cairo, whereas
/// ancestor group opacities are only applied during the group-render pass
/// (which we bypass by rendering leaves in isolation).
float item_ancestor_opacity(SPItem const *item)
{
    float mul = 1.0f;
    if (!item) return mul;
    for (SPObject const *o = item->parent; o; o = o->parent) {
        if (o->style) {
            mul *= static_cast<float>(o->style->opacity.as_double());
        }
    }
    return mul;
}
} // namespace

namespace Inkscape::Sound {

VoiceRegistry::VoiceRegistry(SPDocument *doc)
    : _doc(doc)
{
    // Intentionally do not walk the document here. SoundEngine (and therefore this
    // registry) is constructed from within SPDocument's constructor, before the
    // root and namedview repr are fully populated. Call reload() from a later
    // stage — currently TransportBar::set_desktop, which fires once the desktop
    // + document are ready to observe.
}

VoiceRegistry::~VoiceRegistry()
{
    _root_modified_conn.disconnect();
    for (auto &[item, entry] : _voices) {
        entry.modified_conn.disconnect();
        entry.release_conn.disconnect();
        entry.strip_updated_conn.disconnect();
    }
    // ShapeVoices hold DrawingItems from _drawing via _dkey. They must die
    // BEFORE we tear down the drawing arena so their arena-item pointers are
    // released cleanly. Clear the map explicitly to force that ordering.
    _voices.clear();
    _teardown_drawing();
}

void VoiceRegistry::_teardown_drawing()
{
    if (_drawing && _doc && _doc->getRoot() && _dkey != 0) {
        _doc->getRoot()->invoke_hide(_dkey);
    }
    _drawing.reset();
    _dkey = 0;
}

void VoiceRegistry::reload()
{
    _root_modified_conn.disconnect();
    for (auto &[item, entry] : _voices) {
        entry.modified_conn.disconnect();
        entry.release_conn.disconnect();
        entry.strip_updated_conn.disconnect();
    }
    _voices.clear();
    _teardown_drawing();

    if (!_doc) return;
    SPRoot *root = _doc->getRoot();
    if (!root) return;

    // Shared arena for every voice's rasterizer. invoke_show on the *root*
    // (not on individual items) is the only pattern that produces valid
    // DrawingItems for every item; per-item invoke_show yields DrawingItems
    // whose renders come out empty.
    _drawing = std::make_unique<Inkscape::Drawing>();
    _dkey    = SPItem::display_key_new(1);
    if (auto *root_di = root->invoke_show(*_drawing, _dkey, SP_ITEM_SHOW_DISPLAY)) {
        _drawing->setRoot(root_di);
        _drawing->setExact();
    } else {
        _drawing.reset();
        _dkey = 0;
    }

    _walk(root);

    // Detect items added after load. Removals are already handled per-voice via
    // connectRelease. Root's modified fires for any descendant mutation; we do a
    // shallow diff (add missing items only) — cheap enough since we skip when the
    // voice already exists.
    _root_modified_conn = root->connectModified(
        sigc::mem_fun(*this, &VoiceRegistry::_on_root_modified));

    _rebuild_snapshot();

    if (sound_debug()) {
        std::fprintf(stderr, "[inksound] VoiceRegistry::reload — %zu voices\n", _voices.size());
    }
}

VoiceSnapshotPtr VoiceRegistry::snapshot() const
{
    std::lock_guard lk(_snapshot_mu);
    return _snapshot;
}

void VoiceRegistry::_rebuild_snapshot()
{
    auto snap = std::make_shared<VoiceSnapshot>();
    snap->reserve(_voices.size());
    int hidden_count = 0;
    for (auto const &[item, entry] : _voices) {
        auto s = entry.voice->strip();
        if (!s) continue;
        SnapshotEntry se;
        se.strip    = std::move(s);
        se.visible  = item_effectively_visible(item);
        se.gain_mul = item_ancestor_opacity(item);
        if (!se.visible) ++hidden_count;
        snap->push_back(std::move(se));
    }
    if (sound_debug()) {
        std::fprintf(stderr, "[inksound] snapshot %zu voices (%d hidden)\n",
                     snap->size(), hidden_count);
    }
    std::lock_guard lk(_snapshot_mu);
    _snapshot = std::move(snap);
}

void VoiceRegistry::_walk(SPObject *obj)
{
    if (!obj) return;
    // Skip SPGroup (and thus SPRoot / SPSymbol / SPMarker, which are all groups):
    // registering a group as its own voice would double-count its ink against the
    // per-child voices we descend into. Only drawable leaves become voices.
    if (auto *item = dynamic_cast<SPItem *>(obj)) {
        if (!dynamic_cast<SPGroup *>(item)) {
            _register_item(item);
        }
    }
    for (auto &child : obj->children) {
        _walk(&child);
    }
}

void VoiceRegistry::_register_item(SPItem *item)
{
    if (!item) return;
    if (_voices.count(item)) return;

    Entry entry;
    entry.voice = std::make_unique<ShapeVoice>(item, _doc, _drawing.get(), _dkey);
    entry.voice->rebuildNow();
    entry.modified_conn = item->connectModified(
        sigc::mem_fun(*this, &VoiceRegistry::_on_modified));
    entry.release_conn = item->connectRelease(
        sigc::mem_fun(*this, &VoiceRegistry::_on_released));
    entry.strip_updated_conn = entry.voice->signal_strip_updated().connect(
        sigc::mem_fun(*this, &VoiceRegistry::_rebuild_snapshot));
    _voices.emplace(item, std::move(entry));
    _rebuild_snapshot();
    if (sound_debug()) {
        std::fprintf(stderr, "[inksound] +voice %p (%s), total=%zu\n",
                     (void *)item, item->getId() ? item->getId() : "(no id)", _voices.size());
    }
}

void VoiceRegistry::_unregister_item(SPItem *item)
{
    auto it = _voices.find(item);
    if (it == _voices.end()) return;
    it->second.modified_conn.disconnect();
    it->second.release_conn.disconnect();
    it->second.strip_updated_conn.disconnect();
    _voices.erase(it);
    _rebuild_snapshot();
    if (sound_debug()) {
        std::fprintf(stderr, "[inksound] -voice %p, total=%zu\n", (void *)item, _voices.size());
    }
}

void VoiceRegistry::_on_modified(SPObject *obj, unsigned /*flags*/)
{
    auto *item = dynamic_cast<SPItem *>(obj);
    if (!item) return;
    auto it = _voices.find(item);
    if (it == _voices.end()) return;
    it->second.voice->markDirty();
}

void VoiceRegistry::_on_released(SPObject *obj)
{
    auto *item = dynamic_cast<SPItem *>(obj);
    if (!item) return;
    _unregister_item(item);
}

void VoiceRegistry::_on_root_modified(SPObject *obj, unsigned flags)
{
    if (sound_debug()) {
        std::fprintf(stderr, "[inksound] root_modified flags=0x%x\n", flags);
    }
    // Walk the whole tree and add any items we haven't seen yet. _register_item
    // no-ops on already-known items, so this is idempotent and cheap.
    if (obj) _walk(obj);
    // Layer/group visibility toggles fire modified on the group (which we don't
    // watch individually) and bubble up to root. Rebuild the snapshot so any
    // change in ancestor display state is reflected in per-voice visibility
    // and opacity.
    _rebuild_snapshot();
}

} // namespace Inkscape::Sound
