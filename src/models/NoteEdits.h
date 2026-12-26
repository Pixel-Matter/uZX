#pragma once

#include <JuceHeader.h>

#include <vector>

namespace MoTool::NoteEdits {

//==============================================================================
/**
    The edits of the notes in a track's MIDI clips, and the rules they keep. A call takes the clips and the
    notes: all of a track's clips and all the selected notes, in one call.

    Beats. A start and a length are in the clip's own beats: a note's start counts from where the clip's
    content starts, which is the clip's start less its offset. tracktion::Clip::getContentBeatAtTime() gives
    that beat for a project time. A difference between two such beats is the same in the project's beats, so
    a delta is one number for every clip and for a clip with any offset. A MIDI clip has no speed.

    Notes. A note is named by its state tree, tracktion::MidiNote::state: the tree stays the same through an
    edit, an undo and a redo, where a MidiNote* does not. A tree that is no note of the given clips is left
    out of a call, without an assertion: a note of another clip, or one deleted since. So is a note's second
    mention, and a clip's. What is left is the call's group, in one clip or in several.

    Groups. A group moves or stretches by one delta, so a chord keeps its shape, over the clips too.
    limitMove() and limitResize() cut the delta to what every note of the group can take in its own clip; no
    note is limited alone, and no clip. A delta that is no number is none, and so is one below
    smallestChange. A call whose group is empty changes nothing and gives no delta. They give the numbers of
    their notes and clips to limitGroupDelta() (GroupLimit.h), which has the arithmetic and knows no note.

    The clip's ends. A note belongs inside its clip: past the clip's end it would not play, and in the
    editor it would lie under the next clip. So no note is added, moved or stretched to before the clip's
    start or past its end. A note that is outside already, as in a clip that was trimmed, stays where it is,
    can move back in and can shrink, and goes no further out.

    Velocities. A change of velocity is a whole number of units for the group, and each note takes of it what
    it can alone: changedVelocity(). The group is not stopped as one here. In time and in keys the distances
    between the notes are the music, a rhythm and a chord, and a note that went on alone would spoil them.
    Velocities have no such shape: stopped as one, a group with a note at highestVelocity could not be made
    louder at all.

    Undo. Every write goes to the given UndoManager and none begins a transaction: the caller begins and
    names it, and one undo() takes back all that a call wrote. A call that changes nothing writes nothing.

    Expression. The bend, pressure and timbre of a note in an MPE clip are children of its tree, at beats
    counted from the note's start, so they move with the note. A note made shorter keeps the points past its
    end: they are not played, and are there again when it grows.

    Not handled:
    - A looped clip, which μZX never makes. Its notes stand in the loop's beats, so none is added to one, and
      a group with a note in one is not moved or resized: canPlaceNotes() is false. Its notes can be deleted,
      and their velocities changed, which places nothing.
    - A clip's quantisation, which μZX never sets: the edits read and write the stored beats.
*/

/** The clips of a call: a track's MIDI clips, as TrackNotes::getClips() gives them, or `{clip}` for one. */
using Clips = std::vector<tracktion::MidiClip::Ptr>;

/** The keys a note can be on and the velocities it can have, as MIDI has them. */
inline constexpr int lowestKey = 0, highestKey = 127;
inline constexpr int lowestVelocity = 1, highestVelocity = 127;

/** The velocity of a note that nothing gives one: what a note is added with where none was chosen. */
inline constexpr int defaultVelocity = 100;

/** The engine's shortest note, a tick: none is added or left shorter. */
inline constexpr auto shortestNote = tracktion::BeatDuration::fromBeats(1.0 / tracktion::Edit::ticksPerQuarterNote);

/** A move or a change of length below this is none, a millionth of a tick: what the sums leave of a group's
    room when it stands at its clip's end. */
inline constexpr auto smallestChange = tracktion::BeatDuration::fromBeats(1.0e-9);

/** Whether notes can be added to the clip, moved and resized in it: not in a looped clip. */
bool canPlaceNotes(const tracktion::MidiClip&);

/** Adds a note, from `start` for `length` in the clip's beats, and returns its tree. The part of it inside
    the clip is what is added. The key is taken into lowestKey to highestKey and the velocity into
    lowestVelocity to highestVelocity. The tree is invalid, and nothing was added, when less than
    shortestNote of the note is inside the clip, when its start or length is no number, and for a clip that
    canPlaceNotes() refuses. */
juce::ValueTree addNote(tracktion::MidiClip&, int key, tracktion::BeatPosition start,
                        tracktion::BeatDuration length, int velocity, juce::UndoManager&);

/** Whether addNote() adds a note from `start` for `length` to the clip, on any key: for a caller to ask
    before it begins the undo step of one. */
bool canAddNote(const tracktion::MidiClip&, tracktion::BeatPosition start, tracktion::BeatDuration length);

/** How far a group of notes moves: later by `beats`, higher by `keys`. */
struct NoteMove
{
    tracktion::BeatDuration beats;
    int keys = 0;
};

/** The part of `wanted` that the group can make: its lowest key stops at lowestKey and its highest at
    highestKey, and in each clip the earliest start stops at the clip's start and the latest end at its end.
    No move for an empty group, and none when a clip with a note of the group is one that canPlaceNotes()
    refuses. */
NoteMove limitMove(const Clips&, const std::vector<juce::ValueTree>& notes, NoteMove wanted);

/** Moves the group by limitMove() of `wanted`, and returns that. */
NoteMove moveNotes(const Clips&, const std::vector<juce::ValueTree>& notes, NoteMove wanted, juce::UndoManager&);

/** The part of `wanted`, a change of length, that the group can make: its shortest note stays `shortest`
    long, as the editor's grid step, and at least shortestNote; in each clip the note that ends last stops at
    the clip's end. A group with a note shorter than `shortest` already is not made shorter. No change where
    limitMove() gives no move. */
tracktion::BeatDuration limitResize(const Clips&, const std::vector<juce::ValueTree>& notes,
                                    tracktion::BeatDuration wanted, tracktion::BeatDuration shortest);

/** Makes the group's notes longer by limitResize() of `wanted`, or shorter when it is negative, their starts
    kept, and returns that. */
tracktion::BeatDuration resizeNotes(const Clips&, const std::vector<juce::ValueTree>& notes,
                                    tracktion::BeatDuration wanted, tracktion::BeatDuration shortest,
                                    juce::UndoManager&);

/** A velocity after a change of `change` units, louder or with a negative one quieter: as far as
    lowestVelocity or highestVelocity and no further. The one rule of a change of velocity, for the notes
    as a drag shows them and for the write.

    It is a note's own limit, and not limitGroupDelta() over the group: a group that stopped as one could
    not be made louder at all with one note at highestVelocity (see Velocities above). What a limit took of
    a change is not lost while nothing is written: a drag takes each change from the velocities of before
    it, so a group that it pressed against a limit has its differences again when it turns round.

    A velocity outside the limits, as the 0 a file may hold, comes in by a change towards them and goes no
    further out. No change, which is 0, leaves any velocity as it is. */
int changedVelocity(int velocity, int change);

/** Whether changeVelocities() by `change` gives a note of the group another velocity: for a caller to ask
    before it begins the undo step of one. */
bool canChangeVelocities(const Clips&, const std::vector<juce::ValueTree>& notes, int change);

/** Gives each of the group's notes changedVelocity() of its own by `change`, in a looped clip too. Returns
    how many notes it wrote: those whose velocity changed. */
int changeVelocities(const Clips&, const std::vector<juce::ValueTree>& notes, int change, juce::UndoManager&);

/** Removes the group's notes, in a looped clip too, and returns how many they were. */
int deleteNotes(const Clips&, const std::vector<juce::ValueTree>& notes, juce::UndoManager&);

}  // namespace MoTool::NoteEdits
