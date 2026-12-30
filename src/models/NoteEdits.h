#pragma once

#include <JuceHeader.h>

#include <vector>

namespace MoTool::NoteEdits {

//==============================================================================
/**
    The edits of the notes in a track's MIDI clips, and the rules they keep. A call takes all of a track's
    clips and all the selected notes.

    - Beats are the clip's own: a note's start counts from where the clip's content starts
      (tracktion::Clip::getContentBeatAtTime). A delta is the same in the project's beats, so one serves
      every clip.
    - A note is named by its state tree, tracktion::MidiNote::state, which stays the same through an edit, an
      undo and a redo, where a MidiNote* does not. A tree that is no note of the given clips is left out, and
      so is a second mention.
    - A group moves or stretches by one delta, cut to what every note of it can take in its own clip, so a
      chord keeps its shape. Velocities are limited note by note: changedVelocity().
    - No note is added, moved or stretched to outside its clip. One that is outside already, as in a clip that
      was trimmed, can come back in, and goes no further out.
    - Every write goes to the given UndoManager, and the caller begins and names the transaction. A call that
      changes nothing writes nothing.
    - A note made shorter keeps the bend, pressure and timbre points past its end, for when it grows again.
    - In a looped clip, which μZX never makes, no note is placed (canPlaceNotes), but it can be deleted and
      its velocity changed. A clip's quantisation, which μZX never sets, is not applied.
*/

/** The clips of a call: a track's MIDI clips, as TrackNotes::getClips() gives them, or `{clip}` for one. */
using Clips = std::vector<tracktion::MidiClip::Ptr>;

/** The notes a selection holds, to look the clips' notes up in. Its pointers are compared and never read: the
    engine can free a note without a word to a selection (see TrackNotes). */
class SelectedNotes
{
public:
    SelectedNotes() = default;  // none
    explicit SelectedNotes(const tracktion::SelectedMidiEvents&);

    bool contains(const tracktion::MidiNote&) const;
    /** Those among the clips' notes, by their trees, clip by clip. */
    std::vector<juce::ValueTree> findIn(const Clips&) const;

private:
    std::vector<const tracktion::MidiNote*> sorted_;
};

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

/** Adds copies of the group's notes to the clips they are in, `by` later and higher, and returns their trees, in
    no order.
    A copy has all that its note has, and of it the part inside the clip is added, as addNote() adds one: what
    has none there is left out. So the copies are not stopped as a group. For a drag, which is, `by` is what
    limitMove() leaves of it. */
std::vector<juce::ValueTree> copyNotes(const Clips&, const std::vector<juce::ValueTree>& notes, NoteMove by,
                                       juce::UndoManager&);

/** Whether copyNotes() adds a note: for a caller to ask before it begins the undo step of one. */
bool canCopyNotes(const Clips&, const std::vector<juce::ValueTree>& notes, NoteMove by);

/** Adds copies of notes that are in no clip to one, and returns their trees: beat 0 of the notes is `start` in
    the clip, and a note's colour is the slot of the project's palette that it plays. As much of them as
    copyNotes() adds. A slot that the clip's project has no instrument in is not kept. */
std::vector<juce::ValueTree> pasteNotes(tracktion::MidiClip&, const std::vector<juce::ValueTree>& notes,
                                        tracktion::BeatPosition start, juce::UndoManager&);

/** Whether pasteNotes() adds a note: for a caller to ask before it begins the undo step of one. */
bool canPasteNotes(const tracktion::MidiClip&, const std::vector<juce::ValueTree>& notes, tracktion::BeatPosition start);

/** The edge of a note that a change of its length moves. The other one stays. */
enum class NoteEdge
{
    start,
    end
};

/** The part of `wanted` that the group's edges can move by, later or with a negative one earlier: its
    shortest note stays `shortest` long, as the editor's grid step, and at least shortestNote; in each clip
    the note that ends last stops at the clip's end, and the one that starts first at its start. A group with
    a note shorter than `shortest` already is not made shorter. No change where limitMove() gives no move. */
tracktion::BeatDuration limitResize(const Clips&, const std::vector<juce::ValueTree>& notes,
                                    tracktion::BeatDuration wanted, tracktion::BeatDuration shortest,
                                    NoteEdge edge = NoteEdge::end);

/** Moves that edge of the group's notes by limitResize() of `wanted`, and returns that. */
tracktion::BeatDuration resizeNotes(const Clips&, const std::vector<juce::ValueTree>& notes,
                                    tracktion::BeatDuration wanted, tracktion::BeatDuration shortest,
                                    juce::UndoManager&, NoteEdge edge = NoteEdge::end);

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

/** Whether setInstruments() has a note of the group play another instrument: for a caller to ask before it
    begins the undo step of one. */
bool canSetInstruments(const Clips&, const std::vector<juce::ValueTree>& notes, int slot);

/** Has the group's notes play an instrument of the project's palette, in a looped clip too
    (InstrumentPalette::setInstrument). */
void setInstruments(const Clips&, const std::vector<juce::ValueTree>& notes, int slot, juce::UndoManager&);

/** Removes the group's notes, in a looped clip too, and returns how many they were. */
int deleteNotes(const Clips&, const std::vector<juce::ValueTree>& notes, juce::UndoManager&);

}  // namespace MoTool::NoteEdits
