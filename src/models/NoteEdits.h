#pragma once

#include <JuceHeader.h>

#include <vector>

namespace MoTool::NoteEdits {

//==============================================================================
/**
    The edits of a MIDI clip's notes, and the rules they keep. Each call is for the notes of one clip.

    Beats. A start and a length are in the clip's own beats: a note's start counts from where the clip's
    content starts, which is the clip's start less its offset. tracktion::Clip::getContentBeatAtTime() gives
    that beat for a project time. A difference between two such beats is the same in the project's beats, so
    a delta is one number for every clip and for a clip with any offset. A MIDI clip has no speed.

    Notes. A note is named by its state tree, tracktion::MidiNote::state: the tree stays the same through an
    edit, an undo and a redo, where a MidiNote* does not. A tree that is no note of the clip is left out of a
    call, without an assertion: another clip's note, or one deleted since. So is a note's second mention.
    What is left is the call's group. The notes of two clips take two calls.

    Groups. A group moves or stretches by one delta, so a chord keeps its shape. limitMove() and
    limitResize() cut the delta to what every note of the group can take; no note is limited alone. A delta
    that is no number is none.

    The clip's ends. A note belongs inside its clip: past the clip's end it would not play, and in the
    editor it would lie under the next clip. So no note is added, moved or stretched to before the clip's
    start or past its end. A note that is outside already, as in a clip that was trimmed, stays where it is,
    can move back in and can shrink, and goes no further out.

    Undo. Every write goes to the given UndoManager and none begins a transaction: the caller begins and
    names it, and one undo() takes back all that a call wrote. A call that changes nothing writes nothing.

    Expression. The bend, pressure and timbre of a note in an MPE clip are children of its tree, at beats
    counted from the note's start, so they move with the note. A note made shorter keeps the points past its
    end: they are not played, and are there again when it grows.

    Not handled:
    - A looped clip, which μZX never makes. Its notes stand in the loop's beats, so none is added to one,
      moved or resized in one: canPlaceNotes() is false. Its notes can be deleted.
    - A clip's quantisation, which μZX never sets: the edits read and write the stored beats.
*/

/** The engine's shortest note, a tick: none is added or left shorter. */
inline constexpr auto shortestNote = tracktion::BeatDuration::fromBeats(1.0 / tracktion::Edit::ticksPerQuarterNote);

/** Whether notes can be added to the clip, moved and resized in it: not in a looped clip. */
bool canPlaceNotes(const tracktion::MidiClip&);

/** Adds a note, from `start` for `length` in the clip's beats, and returns its tree. The part of it inside
    the clip is what is added. The key is taken into 0 to 127 and the velocity into 1 to 127. The tree is
    invalid, and nothing was added, when less than shortestNote of the note is inside the clip, when its
    start or length is no number, and for a clip that canPlaceNotes() refuses. */
juce::ValueTree addNote(tracktion::MidiClip&, int key, tracktion::BeatPosition start,
                        tracktion::BeatDuration length, int velocity, juce::UndoManager&);

/** How far a group of notes moves: later by `beats`, higher by `keys`. */
struct NoteMove
{
    tracktion::BeatDuration beats;
    int keys = 0;
};

/** The part of `wanted` that the clip's notes among `notes` can make together: the lowest key stops at 0
    and the highest at 127, the earliest start at the clip's start and the latest end at the clip's end.
    `wanted` itself when none of `notes` is the clip's, so that the result for one clip, given as `wanted`
    for the next, ends as the move a group in several clips can make. No move when the clip has notes of the
    group and canPlaceNotes() refuses it. */
NoteMove limitMove(const tracktion::MidiClip&, const std::vector<juce::ValueTree>& notes, NoteMove wanted);

/** Moves the clip's notes among `notes` by limitMove() of `wanted`, and returns that. */
NoteMove moveNotes(tracktion::MidiClip&, const std::vector<juce::ValueTree>& notes, NoteMove wanted,
                   juce::UndoManager&);

/** The part of `wanted`, a change of length, that the clip's notes among `notes` can make together: the
    shortest of them stays `shortest` long, as the editor's grid step, and at least shortestNote; the one that
    ends last stops at the clip's end. A note shorter than `shortest` already is not made shorter. Chained
    over clips as limitMove() is, and no change where limitMove() gives no move. */
tracktion::BeatDuration limitResize(const tracktion::MidiClip&, const std::vector<juce::ValueTree>& notes,
                                    tracktion::BeatDuration wanted, tracktion::BeatDuration shortest);

/** Makes the clip's notes among `notes` longer by limitResize() of `wanted`, or shorter when it is negative,
    their starts kept, and returns that. */
tracktion::BeatDuration resizeNotes(tracktion::MidiClip&, const std::vector<juce::ValueTree>& notes,
                                    tracktion::BeatDuration wanted, tracktion::BeatDuration shortest,
                                    juce::UndoManager&);

/** Removes the clip's notes among `notes`, in a looped clip too, and returns how many they were. */
int deleteNotes(tracktion::MidiClip&, const std::vector<juce::ValueTree>& notes, juce::UndoManager&);

}  // namespace MoTool::NoteEdits
