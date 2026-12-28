#pragma once

#include <JuceHeader.h>

#include <vector>

namespace MoTool {

//==============================================================================
/**
    In playback, a MIDI clip whose notes are written has what it sounds ended, so that no note hangs.

    The engine builds its playback graph again after every write to a clip, and the clip's new player
    (tracktion::MidiNode) carries on where the old one was: it strikes nothing that should sound now, and
    ends only the notes of the new sequence. A note the old one struck that the write moved, cut short or
    deleted has no end any more. In a clip in MPE mode the same goes for a note the write left alone: the
    notes take their channels in turn, so a note added, moved or deleted before it puts its end on another
    channel.

    So every write to a MIDI clip's notes in playback ends all that the clip sounds. Once the graph is built
    again, the clip's track is sent an all-notes-off on each channel the clip plays on, as the engine sends a
    track that is muted one: channels 2 to 16 for a clip in MPE mode, the clip's own for any other. Channel 1
    stays out of an MPE clip's: a note tried by hand (NoteAudition) and a keyboard play on. A note of the clip
    that should sound on is silent until its next start. That is the price of ending notes here and not in
    the engine, where a new player would end the notes its sequence no longer holds.

    The notes-off are live messages, which the engine gives the time of the start of the audio block they
    come in. A note of the clip that starts later in that block sounds. One that starts on the block's first
    sample is ended with the rest, and sounds for one frame of the instrument only: the engine puts live
    messages behind a clip's of the same time (docs/TODO.md, Tracktion fork).

    The engine builds no graph anew for the instrument of a note or a clip (InstrumentPalette): it takes a note's
    colour for a look alone. So a write of one asks for the graph here, in playback or not.

    A write is whatever changes a MIDI clip's sequence: an edit, its undo and its redo. A MIDI clip that
    leaves its track in playback, deleted or by an undo, has no player any more to end its notes: its track
    is sent the notes-off on every channel, as the clip is no longer there to ask. Rides on the edit's state;
    create one per edit.
*/
class EndEditedNotes : private juce::ValueTree::Listener, private juce::AsyncUpdater
{
public:
    explicit EndEditedNotes(tracktion::Edit&);
    ~EndEditedNotes() override;

private:
    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier&) override;
    void valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree&) override;
    void valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int) override;
    void handleAsyncUpdate() override;

    /** A tree in a MIDI clip's sequence changed: in playback, the clip is one to end the notes of. */
    void sequenceChanged(const juce::ValueTree& changed);

    tracktion::Edit& edit_;
    // What changed in playback, until the notes are ended: the states of the clips that were written, and of
    // the tracks a MIDI clip left
    std::vector<juce::ValueTree> written_, left_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(EndEditedNotes)
};

}  // namespace MoTool
