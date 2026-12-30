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

/** Makes `clip` the view's open clip, if the editor canEdit() it, and leaves the selection as it is: for a
    clip the editor shows already among its track's, whose turn it is to be the open one. The one place that
    says which clip is open: the view's owner hears of the id and builds the editor's panel, or gives the
    panel it has the clip. False, and nothing changes, for a clip that can't be edited. */
bool show(EditViewState& view, tracktion::Clip& clip);

/** show(), and selects the clip, as a click on its header does, so Track Devices show its track: how a
    clip is opened from outside the editor. False, and nothing changes, for a clip that can't be edited. */
bool open(EditViewState& view, tracktion::Clip& clip);

/** open(), and asks for all of the clip to be in the editor's view (EditViewState::clipEditorFitRequested):
    how a clip is opened from the tracks, and one that was just made. The view's owner hears of the id
    again, also when the clip is the open one already, and fits the editor at that update. */
bool openFitted(EditViewState& view, tracktion::Clip& clip);

/** Add > MIDI Clip: Helpers::addMidiClip() for the view's edit and selection, and the new clip opened with
    all of it in the editor's view, where it is to get its notes. Null where no clip is added. */
tracktion::MidiClip::Ptr addMidiClip(EditViewState& view);

/** How much of its colour the editor leaves to what is a clip's that is not the open one: its notes, its
    parameter's line, the edges of its extent. */
constexpr float dimAlpha = 0.4f;

/** Marks the extent of every clip of `track` on the time axis of `zoom`, which starts at the left edge of
    `area`: a band and its two edges in the clip's colour, lit for `openClip` and dim for the others, or the
    edges alone where not `filled`. A clip that `isDrawn` says the caller draws nothing in is named there.

    The clip editor's contents draw this under what they show of the track, so a clip they cannot show is
    still there, at its time. */
void paintTrackClipFrames(Graphics& g, Rectangle<int> area, const ZoomViewState& zoom,
                          const tracktion::ClipTrack& track, const tracktion::Clip* openClip,
                          const std::function<bool(const tracktion::Clip&)>& isDrawn, bool filled = true);

}  // namespace ClipEditor

}  // namespace MoTool
