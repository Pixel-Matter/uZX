#pragma once

#include <JuceHeader.h>

#include <optional>
#include <vector>

#include "../../viewmodels/timeline/TrackPitchAxis.h"
#include "TimelineGrid.h"

namespace MoTool {

//==============================================================================
/**
    The pitch axis of a track row as it is drawn: piano-roll lanes under the notes of its clips, and
    beside the row, in a column of their own, the lanes' names or a piano keyboard. The row's
    TrackPitchAxis says which lanes there are and which pitches the row spans; everything here draws them.
*/

/** How much of the lanes a notes view draws at a lane height (one semitone, in px). */
struct LaneDetail
{
    enum Level
    {
        None,
        Tonic,
        All
    };
    Level lines = None;
    Level labels = None;
};

LaneDetail getLaneDetail(float noteHeight);

/** Whether notes views draw note lanes (View > Note Lanes). An app setting rather than
    an edit property: the Player opens every file into a fresh edit, where an edit property
    would reset. The settings file broadcasts a change. */
bool areNoteLanesShown(tracktion::Engine&);
void setNoteLanesShown(tracktion::Engine&, bool shouldShow);

/** Whether the note lanes get a piano keyboard beside them, where their names are otherwise
    (View > Piano Keys). An app setting, like areNoteLanesShown(). */
bool arePianoKeysShown(tracktion::Engine&);
void setPianoKeysShown(tracktion::Engine&, bool shouldShow);

/** The width of what stands beside the lanes: the piano keys, or without them the lanes' names. */
int getNoteKeysWidth(tracktion::Engine&);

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
    bool pianoKeys;  // keys too short to tell apart leave just the names
};

/** The lanes of a row's axis in a notes view `height` tall, the same for the row's clips and its keys.
    None when the lanes are off, the row has none, or they are too short to draw. */
std::optional<LaneView> makeLaneView(tracktion::Engine&, const TrackPitchAxis&, float height);

/** The lanes across the repaint area, on `background`: a line between neighbours, a brighter one under
    each C, and the tonic's lanes filled. Without a key no lane is filled. */
void paintNoteLanes(Graphics&, const LaneView&, const TrackPitchAxis&, Colour background);

/** What stands beside the lanes, from x = 0 to `width`, each beside its lane: the piano keys with the
    key's notes named on them, C major's without a key, or without the keys the lanes' names. */
void paintNoteKeys(Graphics&, const LaneView&, const TrackPitchAxis&, float width);

/** The timeline grid's beat and bar ticks over the lanes, opaque, so where one crosses a lane line the
    brighter of the two shows, not their blend. The finest ticks stay under the lanes, the colour of
    their lines. `clipX` is the clip component's x in the track body, where the ticks are. */
void paintTicksOverLanes(Graphics&, const LaneView&, TimelineGrid&, int clipX, Colour background);

}  // namespace MoTool
