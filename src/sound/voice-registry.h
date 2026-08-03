// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * Tracks every renderable SVG item in the document as a ShapeVoice. Rebuilds
 * per-voice rasterizations on modification, drops voices on release.
 *
 * Owned by SoundEngine (one per SPDocument). Populated eagerly on construction
 * from the current document root; kept in sync via child-added/child-removed
 * plus each item's modified/release signals.
 */
#ifndef INKSCAPE_SOUND_VOICE_REGISTRY_H
#define INKSCAPE_SOUND_VOICE_REGISTRY_H

#include <memory>
#include <mutex>
#include <unordered_map>

#include <sigc++/connection.h>

#include "sound/sound-scan.h"

class SPDocument;
class SPItem;
class SPObject;

namespace Inkscape {
class Drawing;
} // namespace Inkscape

namespace Inkscape::Sound {

class ShapeVoice;

class VoiceRegistry
{
public:
    explicit VoiceRegistry(SPDocument *doc);
    ~VoiceRegistry();

    VoiceRegistry(VoiceRegistry const &) = delete;
    VoiceRegistry &operator=(VoiceRegistry const &) = delete;

    /// Drop all voices and re-scan the document root. Used on doc-load and settings changes.
    void reload();

    size_t size() const { return _voices.size(); }

    /// Thread-safe snapshot of every currently-published VoiceStrip. Reader
    /// (typically SoundScheduler) copies the returned shared_ptr once per tick
    /// and iterates without locking; strips remain valid until all shared_ptr
    /// references drop.
    VoiceSnapshotPtr snapshot() const;

    /// Shared render context — used by ShapeVoice::_rasterize. GUI thread only.
    Inkscape::Drawing *drawing() { return _drawing.get(); }
    unsigned displayKey() const { return _dkey; }

private:
    void _walk(SPObject *obj);
    void _register_item(SPItem *item);
    void _unregister_item(SPItem *item);
    void _on_modified(SPObject *obj, unsigned flags);
    void _on_released(SPObject *obj);
    void _on_root_modified(SPObject *obj, unsigned flags);
    void _rebuild_snapshot();
    void _teardown_drawing();

    SPDocument *_doc = nullptr;

    // Shared render arena. One invoke_show on the doc root, one display key,
    // one Drawing; individual voices look up their DrawingItem via
    // SPItem::get_arenaitem(_dkey) at render time. This mirrors what the
    // preview/export code does and — unlike per-item invoke_show — actually
    // produces non-zero rasters for arbitrary items.
    std::unique_ptr<Inkscape::Drawing> _drawing;
    unsigned _dkey = 0;

    struct Entry {
        std::unique_ptr<ShapeVoice> voice;
        sigc::connection modified_conn;
        sigc::connection release_conn;
        sigc::connection strip_updated_conn;
    };
    std::unordered_map<SPItem *, Entry> _voices;

    sigc::connection _root_modified_conn;

    mutable std::mutex _snapshot_mu;
    VoiceSnapshotPtr   _snapshot; ///< guarded by _snapshot_mu
};

} // namespace Inkscape::Sound

#endif // INKSCAPE_SOUND_VOICE_REGISTRY_H
