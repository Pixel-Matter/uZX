#pragma once

#include <JuceHeader.h>

#include "../../controllers/EditState.h"

namespace MoTool {

//==============================================================================
/** What Studio's clip editor, its contents and the tracks above them share: which clips the editor opens,
    how one is opened, and the marks of a track's clips on the editor's time axis. Nothing here knows a
    component of the editor, so a content does not depend on the panel that holds it. */
namespace ClipEditor {

/** Whether the clip editor has a content for the clip: a PSG clip's parameters, or a MIDI clip's notes. A
    clip it can't edit is not opened. */
bool canEdit(const tracktion::Clip&);

/** Whether a click or a double-click with these buttons opens the clip it is on: the left one, unless it
    is the menu's click, which is the right button and, on a Mac, the left one with Ctrl. */
bool opensClip(const ModifierKeys& mods);

/** Makes `clip` the view's open clip, if the editor canEdit() it, and selects it, as a click on its header
    does, so Track Devices show its track. The one place that opens a clip: the view's owner hears of the
    id and builds the editor's panel. False, and nothing changes, for a clip that can't be edited. */
bool open(EditViewState& view, tracktion::Clip& clip);

/** Marks the extent of every clip of `track` on the time axis of `zoom`, which starts at the left edge of
    `area`: a band and its two edges in the clip's colour, lit for `openClip` and dim for the others. A clip
    that `isDrawn` says the caller draws nothing in is named in its band.

    The clip editor's contents draw this under what they show of the track, so a clip they cannot show is
    still there, at its time. */
void paintTrackClipFrames(Graphics& g, Rectangle<int> area, const ZoomViewState& zoom,
                          const tracktion::ClipTrack& track, const tracktion::Clip* openClip,
                          const std::function<bool(const tracktion::Clip&)>& isDrawn);

}  // namespace ClipEditor

}  // namespace MoTool
