#pragma once

#include <JuceHeader.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace MoTool {

//==============================================================================
/**
    The notes of one track, for the note editor: the track's MIDI clips, their notes in the project's time, and
    which of them are selected. A PSG clip is not one of them.

    A note is named by its state tree, as NoteEdits names it. No tracktion::MidiNote* leaves this class.

    The selection is one tracktion::SelectedMidiEvents over the track's MIDI clips, which only this class
    touches. The engine keeps raw pointers in one, to its clips and to its notes, so these rules hold here:

    - Every clip the selection knows is held here by a MidiClip::Ptr, and the selection goes before a clip
      does. It is made anew when the track's MIDI clips change, with no note selected.
    - Notes are selected through the SelectionManager alone. The engine takes a deleted note out of a
      selection that is in a manager, and out of no other; a selection that leaves its manager empties itself.
    - A clip that loses its sequence frees its notes without a word to the selection, as when the making of a
      clip is undone. The selection goes at once then, before Delete can read it, and when a MIDI clip joins
      or leaves the track, and when the track leaves the project.
    - The selection's own pointers are compared here with the clips' notes, and never read.

    Lives on the message thread, no longer than the edit and the SelectionManager.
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
        tracktion::TimeRange time;   // in the project's time: the part of the note inside its clip
        bool selected = false;
    };

    /** The track's MIDI clips, in the track's order. None while the track is out of the project. */
    std::vector<tracktion::MidiClip::Ptr> getClips();

    /** The notes of every clip, clip by clip in getClips()'s order and by start in a clip: the order to draw
        them in. A note wholly outside its clip is not one. Of a looped clip, the notes of its first pass. */
    std::vector<Note> getNotes();

    /** The note on `key` that sounds at a time, the last of getNotes() when several do: the one drawn on top. */
    std::optional<Note> noteAt(tracktion::TimePosition, int key);

    //==============================================================================
    /** Selects one note, and nothing else in the SelectionManager. Nothing happens for a tree that is no note
        of the track's clips. */
    void selectOnly(const juce::ValueTree& note);

    /** Adds a note to the selected ones, or takes it out when it is one. */
    void toggle(const juce::ValueTree& note);

    /** Selects the notes of getNotes() that sound in a range of time on the keys from `lowestKey` to
        `highestKey`: those alone, or with `addToSelection` those too. */
    void selectInRect(tracktion::TimeRange, int lowestKey, int highestKey, bool addToSelection = false);

    /** Selects no note. Whatever else the SelectionManager holds stays. */
    void deselectAll();

    /** The selected notes of every clip, in getNotes()'s order and with those outside their clips: what a
        NoteEdits call takes, clip after clip of getClips(). */
    std::vector<juce::ValueTree> getSelectedNotes();

    /** Called on the message thread, some time after the clips, a note or the selection changed. */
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
    std::vector<tracktion::MidiClip::Ptr> findClips() const;
    void update();
    std::vector<const tracktion::MidiNote*> getSelectedPointers() const;
    void select(const juce::Array<tracktion::MidiNote*>&);

    template <typename Visit>
    void forEachNote(Visit&&) const;

    tracktion::AudioTrack::Ptr track_;
    juce::ValueTree trackState_;
    tracktion::SelectionManager& selectionManager_;
    std::vector<tracktion::MidiClip::Ptr> clips_;
    std::unique_ptr<tracktion::SelectedMidiEvents> selection_;  // declared after the clips: it goes first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackNotes)
};

}  // namespace MoTool
