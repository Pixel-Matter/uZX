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
    A pitch axis as it is drawn: piano-roll lanes under the notes, and beside them, in a column of their
    own, a key for each lane. The axis says which lanes there are and which pitches the view spans, as a
    track row's TrackPitchAxis does; everything here draws them.
*/

/** How much of the lanes a notes view draws at a lane height (one semitone, in px), one ladder for the
    clips and the keys beside them: a row for every lane, and the keys; the octaves alone, a line under
    each C, and in the clips the key's root; or none. */
enum class LaneDetail
{
    none,
    octaves,
    rows
};

LaneDetail getLaneDetail(float noteHeight);

/** How a view `height` tall places the notes of a row that spans `pitchRange`. */
NotesLayout makeNotesLayout(Range<float> pitchRange, float height);

/** The note lanes as a notes view draws them now. */
struct LaneView
{
    NotesLayout layout;
    LaneDetail detail;
    int lineWidth = 1;  // of the lines between lanes and keys, and the grid over them; see EditViewState::lineScale
};

/** How a notes view with this layout draws `lanes`, the same for the notes and the keys beside them. None
    when there are no lanes, or they are too short to draw. */
std::optional<LaneView> makeLaneView(const std::vector<NoteLane>& lanes, const NotesLayout&, int lineWidth = 1);

/** The lanes of a row's axis in a notes view `height` tall, the same for the row's clips and its keys.
    None when the row has none, or they are too short to draw. */
std::optional<LaneView> makeLaneView(const TrackPitchAxis&, float height, int lineWidth = 1);

/** How a lane's row is shaded under a clip's notes: darker, as the clip, or lighter, the key's root. */
enum class LaneRow
{
    dark,
    light,
    root
};

/** The row of `note`'s lane under a clip in `key`: the root for the key's tonic, whatever the lanes; else
    dark for a black key in the piano pattern, or for a pitch out of the key's scale (the natural minor for
    a minor key) in the scale's; else light. By pitch class, so for any note, below 0 too. */
LaneRow getLaneRow(int note, NoteLanes, const DetectedKey& key);

/** `lanes`, lowest first, across the repaint area, on `background`, for a clip in `key`. Rows tall enough
    are shaded by getLaneRow(), with a line where two rows alike meet, as the key blocks have between B and C
    and between E and F; shorter rows are not. Grid lanes shade no row: that line goes under every lane.
    Either way a brighter line goes under each C. */
void paintNoteLanes(Graphics&, const LaneView&, const std::vector<NoteLane>& lanes, NoteLanes,
                    const DetectedKey& key, Colour background);

/** What stands beside `lanes`, from x = 0 to `width`, a key beside each lane: as a piano's, or as blocks,
    each as wide as the column and as tall as its lane. Blocks beside Scale lanes are black and white by
    `key`, the one key of everything the lanes are under (a row's is TrackPitchAxis::getKey()), when there is
    one. The white keys are named on their keys, each C the boldest, or the key's root for blocks by a
    scale. Keys too short to tell apart leave, on `background`, the lanes' octave lines as paintNoteLanes()
    draws them (none when the lanes are hidden), each C named where its line is. The key of `pressedNote` is lit. */
void paintNoteKeys(Graphics&, const LaneView&, const std::vector<NoteLane>& lanes,
                   const std::optional<DetectedKey>& key, NoteKeys, NoteLanes, float width, Colour background,
                   std::optional<int> pressedNote = {});

/** The note whose key paintNoteKeys() has at a point of the column, or level with one beside it. Right of a piano's
    black key that is one of the white keys that meet there. None above and below the lanes. */
std::optional<int> getNoteKeyAt(const LaneView&, const std::vector<NoteLane>& lanes, NoteKeys, Point<float>);

/** The keys' modes, the current one ticked: View > Keys. */
PopupMenu buildNoteKeysMenu(tracktion::Engine&);

/** The lanes' modes, the current one ticked: View > Note Lanes. */
PopupMenu buildNoteLanesMenu(tracktion::Engine&);

/** The menu of the keys' column: the keys' modes, then the lanes'. */
PopupMenu buildKeysColumnMenu(tracktion::Engine&);

/** The timeline grid's beat and bar ticks over the lanes, opaque, so where one crosses a lane line the
    brighter of the two shows, not their blend. The finest ticks stay under the lanes, showing through
    their rows, the colour of their lines. `clipX` is the clip component's x in the track body, where the
    ticks are. */
void paintTicksOverLanes(Graphics&, const LaneView&, TimelineGrid&, int clipX, Colour background);

}  // namespace MoTool
