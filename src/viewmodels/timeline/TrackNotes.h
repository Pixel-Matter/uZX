#pragma once

#include <JuceHeader.h>

#include "../../models/NoteEdits.h"

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace MoTool {

//==============================================================================
/**
    The notes of one track, for the note editor: the track's MIDI clips, their notes in the project's beats and
    time, which of them are selected, and the edits of them. A PSG clip is not one of them.

    A note is named by its state tree, as NoteEdits names it. No tracktion::MidiNote* leaves this class.

    The selection is one tracktion::SelectedMidiEvents over the track's MIDI clips, which only this class
    changes. The engine keeps raw pointers in one, to its clips and to its notes, so these rules hold here:

    - Every clip the selection knows is held here by a MidiClip::Ptr, and the selection goes before a clip
      does. It is made anew when the track's MIDI clips change, with no note selected.
    - Notes are selected through the SelectionManager alone. The engine takes a deleted note out of a
      selection that is in a manager, and out of no other; a selection that leaves its manager empties itself.
    - A clip that leaves the track frees its notes without a word to the selection: when the making of a clip
      is undone, the clip goes first and its sequence after it, unheard. So the selection goes at once when a
      MIDI clip joins or leaves the track, before Delete can read it, and when the track leaves the project.
      It goes too when a clip on the track loses its sequence, which nothing in μZX does.
    - The selection's own pointers are never read: NoteEdits::SelectedNotes looks the clips' notes up in it,
      here and for Delete (src/models/Selectable.cpp).

    A clip's quantisation, which μZX never sets, is not applied: a row is the stored note, as NoteEdits edits it.

    Lives on the message thread, no longer than the edit and the SelectionManager. One owner makes it and
    lets it go; what draws the same notes beside the owner holds it by a juce::WeakReference, which is empty
    from then on.
*/
class TrackNotes : private juce::ValueTree::Listener, private juce::ChangeListener, private juce::AsyncUpdater
{
public:
    TrackNotes(tracktion::AudioTrack&, tracktion::SelectionManager&);
    ~TrackNotes() override;

    /** A note as the editor draws it and takes a click on it. */
    struct Note
    {
        tracktion::MidiClip::Ptr clip;
        juce::ValueTree state;       // names the note to NoteEdits and to the selection here
        int key = 0;
        int velocity = 0;
        int instrument = 0;          // the slot of the project's palette that it plays, its own or its clip's
        tracktion::BeatRange beats;  // the whole note in the project's beats, also what of it is outside its clip
        tracktion::TimeRange time;   // the part of it inside its clip, in the project's time: what is drawn
        bool selected = false;
    };

    /** The track's MIDI clips, in the track's order: the clips of a NoteEdits call. None while the track is out
        of the project. */
    NoteEdits::Clips getClips();

    /** The clip a new note at `time` goes to: the last of getClips() that is there, whose notes are drawn over
        those of the clips before it. Null where the track has no MIDI clip. */
    tracktion::MidiClip::Ptr getClipAt(tracktion::TimePosition time);

    /** The notes of every clip, clip by clip in getClips()'s order and by start in a clip: the order to draw
        them in. A note wholly outside its clip is not one. Of a looped clip, the notes of its first pass.

        A note that its clip cuts has a longer `beats` than `time`: its hidden end is where its length is
        changed from. A gesture takes its delta from `beats`, in the project's beats, which is NoteEdits' own. */
    std::vector<Note> getNotes();

    /** getNotes() as NoteEdits::moveNotes() of the selected notes by `wanted` would leave it, in the order of
        now: what a drag shows until it is let go. Nothing is written. */
    std::vector<Note> getNotesMovedBy(NoteEdits::NoteMove wanted);

    /** The same for copySelectedNotesBy(): the notes as they are, none of them selected, and after them the
        copies, selected. A copy's row has its note's tree, as it has none of its own yet. */
    std::vector<Note> getNotesCopiedBy(NoteEdits::NoteMove wanted);

    /** The same for NoteEdits::resizeNotes() of the selected notes. */
    std::vector<Note> getNotesResizedBy(tracktion::BeatDuration wanted, tracktion::BeatDuration shortest,
                                        NoteEdits::NoteEdge edge = NoteEdits::NoteEdge::end);

    /** The same for NoteEdits::changeVelocities() of the selected notes by `change` units: each has
        NoteEdits::changedVelocity() of its own. */
    std::vector<Note> getNotesWithVelocityChangedBy(int change);

    //==============================================================================
    /** Selects one note, and nothing else in the SelectionManager. Nothing happens for a tree that is no note
        of the track's clips. */
    void selectOnly(const juce::ValueTree& note);

    /** Adds a note to the selected ones, or takes it out when it is one. */
    void toggle(const juce::ValueTree& note);

    /** Selects the notes of getNotes() that sound in a range of time on the keys from `lowestKey` to
        `highestKey`: those and no others, or with `addToSelected` those and the notes selected already. */
    void selectInRect(tracktion::TimeRange, int lowestKey, int highestKey, bool addToSelected = false);

    /** getNotes() as that selectInRect() would leave it selected, in the order of now: what a rectangle
        shows until it is let go. Nothing is selected. */
    std::vector<Note> getNotesSelectedInRect(tracktion::TimeRange, int lowestKey, int highestKey, bool addToSelected);

    /** Selects no note. Whatever else the SelectionManager holds stays. */
    void deselectAll();

    /** The selected notes of every clip, in getNotes()'s order and with those outside their clips: the notes
        of a NoteEdits call, with getClips(). */
    std::vector<juce::ValueTree> getSelectedNotes();

    //==============================================================================
    /** Adds a note to one of the track's clips as NoteEdits::addNote() does, to play an instrument, as the undo
        step "Add Note", and selects it alone. No tree, and no step, where NoteEdits::canAddNote() is false. */
    juce::ValueTree addNote(tracktion::MidiClip&, int key, tracktion::BeatPosition start, tracktion::BeatDuration length,
                            int velocity, int instrument = 0);

    /** Moves the selected notes as NoteEdits::moveNotes() moves them by `wanted`: written once, as the undo
        step "Move Notes". What the group can't make, and a move of nothing, writes nothing and is no step. */
    void moveSelectedNotes(NoteEdits::NoteMove wanted);

    /** Adds copies of the selected notes where moveSelectedNotes() by `wanted` would take them, as the step "Copy
        Notes", and selects the copies. None where those would move by nothing. */
    void copySelectedNotesBy(NoteEdits::NoteMove wanted);

    /** Adds copies of the selected notes, later by `later`, as the step "Duplicate Notes", and selects the
        copies: as many of them as have a place in their clips, as NoteEdits::copyNotes() says. */
    void duplicateSelectedNotes(tracktion::BeatDuration later);

    /** The selected notes to the engine's clipboard, with the instruments they play, and from it: into one of the
        track's clips, the first of them at `start` in the clip's beats, as the step "Paste Notes", which selects
        them. NoteEdits::pasteNotes() says as much of them as have a place in the clip. Cut also deletes them, as
        the step "Cut Notes". With no note selected the clipboard keeps what it has. */
    void copySelectedNotes();
    void cutSelectedNotes();
    bool canPasteNotes(const tracktion::MidiClip&, tracktion::BeatPosition start) const;
    void pasteNotes(tracktion::MidiClip&, tracktion::BeatPosition start);

    /** The same for NoteEdits::resizeNotes() of the selected notes, as the step "Resize Notes". */
    void resizeSelectedNotes(tracktion::BeatDuration wanted, tracktion::BeatDuration shortest,
                             NoteEdits::NoteEdge edge = NoteEdits::NoteEdge::end);

    /** The same for NoteEdits::changeVelocities() of the selected notes by `change` units, as the step
        "Change Velocity": no step where no note gets another velocity, as when each is at its limit. */
    void changeSelectedVelocities(int change);

    /** Has the selected notes play an instrument, as the step "Set Instrument": none where each does already. */
    void setSelectedInstruments(int slot);

    /** Called on the message thread, some time after the clips, a note or the selection changed, and after a
        change of the project's tempos, which moves the rows in time: the engine tells each MIDI clip's tree
        of one (MidiClip::pitchTempoTrackChanged). So it follows whatever changes what getNotes() gives. */
    std::function<void()> onChange;

private:
    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child) override;
    void valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int) override;
    void valueTreeChildOrderChanged(juce::ValueTree& parent, int, int newIndex) override;
    void valueTreeParentChanged(juce::ValueTree&) override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override;
    void handleAsyncUpdate() override;

    bool isInMidiClip(juce::ValueTree) const;
    void childrenChanged(const juce::ValueTree& parent, const juce::ValueTree& child);
    NoteEdits::Clips findClips() const;
    void update();
    NoteEdits::SelectedNotes getSelected() const;
    void select(const juce::Array<tracktion::MidiNote*>&);
    void selectOnlyThese(const std::vector<juce::ValueTree>& notes);
    void addCopies(const juce::String& stepName, NoteEdits::NoteMove by);

    template <typename Visit>
    void forEachNote(Visit&&) const;
    template <typename Change>
    std::vector<Note> makeNotes(Change&& changeSelected);

    tracktion::AudioTrack::Ptr track_;
    juce::ValueTree trackState_;
    tracktion::SelectionManager& selectionManager_;
    NoteEdits::Clips clips_;
    std::unique_ptr<tracktion::SelectedMidiEvents> selection_;  // declared after the clips: it goes first

    JUCE_DECLARE_WEAK_REFERENCEABLE(TrackNotes)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackNotes)
};

}  // namespace MoTool
