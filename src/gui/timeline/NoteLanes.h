#pragma once

#include <JuceHeader.h>

#include <optional>
#include <vector>

#include "../../viewmodels/timeline/TrackPitchAxis.h"
#include "../../controllers/EditState.h"
#include "TimelineGrid.h"

namespace MoTool {

//==============================================================================
/**
    The pitch axis of a track row as it is drawn: piano-roll lanes under the notes of its clips, and
    beside the row, in a column of their own, a key for each lane. The row's TrackPitchAxis says which
    lanes there are and which pitches the row spans; everything here draws them.
*/

/** How much of the lanes a notes view draws at a lane height (one semitone, in px), one ladder for the
    clips and the keys beside them: every lane, and the keys; the octaves alone, a line under each C; or
    none. */
enum class LaneDetail
{
    none,
    octaves,
    rows
};

LaneDetail getLaneDetail(float noteHeight);

/** Vertical mapping of a notes view: the row's pitch range over the height of its clips'
    bodies, and the height of one semitone. */
struct NotesLayout
{
    Range<float> pitchRange;  // normalized pitch, as NoteLane's
    float noteHeight;
    float height;

    float normToY(float norm) const { return (pitchRange.getEnd() - norm) / pitchRange.getLength() * height; }
};

/** How a view `height` tall places the notes of a row that spans `pitchRange`. */
NotesLayout makeNotesLayout(Range<float> pitchRange, float height);

/** The note lanes as a notes view draws them now. */
struct LaneView
{
    NotesLayout layout;
    LaneDetail detail;
};

/** The lanes of a row's axis in a notes view `height` tall, the same for the row's clips and its keys.
    None when the row has none, or they are too short to draw. */
std::optional<LaneView> makeLaneView(const TrackPitchAxis&, float height);

/** The lanes across the repaint area, on `background`: a line between neighbours, a brighter one under
    each C, and the lanes of `tonic`, a pitch class (0 = C), filled. Without a tonic no lane is filled. */
void paintNoteLanes(Graphics&, const LaneView&, const TrackPitchAxis&, std::optional<int> tonic, Colour background);

/** What stands beside the lanes, from x = 0 to `width`, a key beside each lane: as a piano's, or as blocks,
    each as wide as the column and as tall as its lane. The white keys are named on their keys, in any
    key. Keys too short to tell apart leave, on `background`, the lanes' octave lines as paintNoteLanes()
    draws them, each C named on its line. */
void paintNoteKeys(Graphics&, const LaneView&, const TrackPitchAxis&, NoteKeys, float width, Colour background);

/** The keys' modes, the current one ticked: View > Keys. */
PopupMenu buildNoteKeysMenu(tracktion::Engine&);

/** The menu of the keys' column: their modes, and Note Lanes. */
PopupMenu buildKeysColumnMenu(tracktion::Engine&);

/** The timeline grid's beat and bar ticks over the lanes, opaque, so where one crosses a lane line the
    brighter of the two shows, not their blend. The finest ticks stay under the lanes, the colour of
    their lines. `clipX` is the clip component's x in the track body, where the ticks are. */
void paintTicksOverLanes(Graphics&, const LaneView&, TimelineGrid&, int clipX, Colour background);

}  // namespace MoTool
