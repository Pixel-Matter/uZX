#pragma once

#include <JuceHeader.h>

#include <memory>

#include "TimelineGrid.h"
#include "../../controllers/EditState.h"
#include "../../viewmodels/timeline/MidiPitchAxis.h"
#include "../../viewmodels/timeline/TrackNotes.h"

namespace MoTool {

//==============================================================================
/** The clip editor's content for a MIDI clip: the notes of every MIDI clip on the open clip's track
    (TrackNotes), each at its time in the project on the time axis of the grid it is given
    (TimelineGrid::getZoom), and at its key on a pitch axis of its own (MidiPitchAxis). A column of piano
    keys stands at its left and the notes have the rest, on the keys' lanes and the grid's lines. The open
    clip's notes are lit and the other clips' dim; a selected note has a colour of its own. Each clip's
    extent is marked under the notes (ClipEditor::paintTrackClipFrames), and a clip that is no MIDI clip is
    named there.

    The pitch scroll is the key at the notes' bottom edge, kept in the zoom's ZoomViewState::getViewY: saved
    with the edit, and no edit to undo. A wheel turned up or down over the keys or the notes scrolls it. An
    edit that has none yet gets one with the open clip's notes in the middle, or middle C when the clip has
    no note. A wheel turned sideways, or with Shift or Cmd, and a pinch are left to the panel, which scrolls
    and zooms time with them.

    Display only so far: no press selects or changes a note. */
class NoteEditorComponent : public Component,
                            private ZoomViewState::Listener,
                            private TimelineGrid::Listener,
                            private ValueTree::Listener  // of the open clip's track, for its clips' extents
{
public:
    NoteEditorComponent(EditViewState& evs, TimelineGrid& g);
    ~NoteEditorComponent() override;

    /** Shows `clip` as the open one, with the notes of the other MIDI clips on its track, until another is
        set; nullptr shows none. */
    void setClip(tracktion::MidiClip* clip);
    /** The width of the keys' column. The notes take the rest, so the owner gives the width that starts
        them at the timeline's left edge (EditViewState::getTimelineLeft). 0 until set. */
    void setKeysWidth(int width);

    /** Where the keys are now: the axis of the notes' area, at the pitch scroll. */
    MidiPitchAxis getPitchAxis() const;
    /** Where a note of getTrackNotes() lies here: from its start to its end in time, in its key's lane. */
    Rectangle<float> getNoteBounds(const TrackNotes::Note& note) const;
    /** The notes of the open clip's track, and which of them are selected: what is drawn here. nullptr
        before a clip is set. */
    TrackNotes* getTrackNotes() const { return notes.get(); }

    void paint(Graphics& g) override;
    void resized() override;
    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override;

    /** How many pixels the keys scroll for a wheel's delta of 1: as far as the time axis does
        (ZoomViewState::scrollByWheel). */
    static constexpr float wheelPixels = 200.0f;

private:
    void viewRangeChanged() override { repaint(); }
    void gridChanged() override { repaint(); }
    // A clip of the track that moved, was renamed or came or went has its extent drawn again
    void valueTreePropertyChanged(ValueTree& tree, const Identifier&) override;
    void valueTreeChildAdded(ValueTree& parent, ValueTree& child) override;
    void valueTreeChildRemoved(ValueTree& parent, ValueTree& child, int) override;

    Rectangle<int> getKeysArea() const { return getLocalBounds().withWidth(jmin(keysWidth, getWidth())); }
    Rectangle<int> getNotesArea() const { return getLocalBounds().withTrimmedLeft(jmin(keysWidth, getWidth())); }
    /** Gives the edit a pitch scroll while it has none: the open clip's notes in the middle of the keys
        shown. Once there is a clip and a height to centre them in. */
    void centreUnscrolledPitch();
    void paintNote(Graphics& g, const TrackNotes::Note& note, bool isInOpenClip) const;

    EditViewState& editViewState;
    TimelineGrid& grid;
    ZoomViewState& zoom;  // the grid's: the time axis, and where the pitch scroll is kept
    tracktion::SafeSelectable<tracktion::MidiClip> openClip;
    tracktion::AudioTrack::Ptr track;  // the open clip's
    ValueTree trackState;
    std::unique_ptr<TrackNotes> notes;  // of `track`
    int keysWidth = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NoteEditorComponent)
};

}  // namespace MoTool
