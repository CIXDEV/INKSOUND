// SPDX-License-Identifier: GPL-2.0-or-later
/**
 * @file
 * One rasterized SVG item, published as an immutable VoiceStrip snapshot.
 *
 * Owned by VoiceRegistry (one per SPItem). Each rasterization allocates a fresh
 * VoiceStrip and publishes it atomically (mutex-guarded shared_ptr swap), so the
 * scheduler thread can pick up updated pixels without locking or copying.
 * Rebuilds are throttled to keep live editing responsive.
 */
#ifndef INKSCAPE_SOUND_SHAPE_VOICE_H
#define INKSCAPE_SOUND_SHAPE_VOICE_H

#include <mutex>

#include <sigc++/connection.h>
#include <sigc++/signal.h>

#include "sound/sound-scan.h"

namespace Inkscape {
class Drawing;
} // namespace Inkscape

class SPDocument;
class SPItem;
class SPObject;

namespace Inkscape::Sound {

class ShapeVoice
{
public:
    /// @param drawing Shared render arena from VoiceRegistry (may be null pre-reload).
    /// @param dkey    Display key used with SPItem::get_arenaitem() to fetch this
    ///                item's DrawingItem within @p drawing.
    ShapeVoice(SPItem *item, SPDocument *doc, Inkscape::Drawing *drawing, unsigned dkey);
    ~ShapeVoice();

    ShapeVoice(ShapeVoice const &) = delete;
    ShapeVoice &operator=(ShapeVoice const &) = delete;

    SPItem *item() const { return _item; }

    /// Latest published raster. Thread-safe. Returns nullptr before the first
    /// successful rebuild.
    VoiceStripPtr strip() const;

    /// Mark the raster as stale. Actual rebuild is throttled to ≤ 20 Hz per voice.
    void markDirty();

    /// Force a rebuild now (bypasses throttling). Main thread only.
    void rebuildNow();

    /// Fires on the main thread after a new strip has been published.
    sigc::signal<void()> &signal_strip_updated() { return _strip_updated; }

private:
    bool _throttled_rebuild();
    VoiceStripPtr _rasterize();

    SPItem     *_item = nullptr;
    SPDocument *_doc  = nullptr;

    // Shared render arena owned by VoiceRegistry. This voice's DrawingItem is
    // fetched via _item->get_arenaitem(_dkey) at each render — that pointer is
    // only valid while the registry keeps the drawing alive, which is the whole
    // point of the ordering in VoiceRegistry's destructor.
    Inkscape::Drawing *_drawing = nullptr; ///< non-owning
    unsigned _dkey = 0;

    mutable std::mutex _strip_mu;
    VoiceStripPtr      _strip; ///< guarded by _strip_mu

    sigc::signal<void()> _strip_updated;

    // Throttling: at most one rebuild every kRebuildIntervalMs.
    bool _dirty         = false;
    bool _timer_pending = false;
    sigc::connection _timer_conn;

    static constexpr unsigned kRebuildIntervalMs = 50; ///< ≤ 20 Hz per voice
};

} // namespace Inkscape::Sound

#endif // INKSCAPE_SOUND_SHAPE_VOICE_H
