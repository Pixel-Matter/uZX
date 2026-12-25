#pragma once

#include <JuceHeader.h>

#include <memory>
#include <optional>
#include <vector>

#include "DragGesture.h"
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

    The left button in the notes' area, but for the menu's click, selects notes and seeks. A press is one
    DragGesture, and what it does is decided where the button goes down:

    - On a note: the note is selected alone. With Cmd it is added to the selected notes or taken out of
      them, and with Shift added and never taken out. A note that was selected already keeps the others
      selected with it through the press, and is selected alone when the press ends as a click. Its clip
      becomes the open one (ClipEditor::show), which leaves the notes selected.
    - On an empty lane, let go as a click: the playhead moves there, as by a click on the tracks
      (TimelineGrid::playheadTimeAtX), and no note is selected any more. At the release and not at the press,
      so a press that becomes a drag in playback does not jump the tune. With Shift or Cmd the selected
      notes stay.
    - On an empty lane, dragged: a rectangle from the press to the pointer (getSelectionRectangle). While it
      is dragged the notes it would select are drawn selected, and nothing is selected. Let go, the notes
      that sound in its time on the keys of its lanes are the selected ones (TrackNotes::selectInRect): alone,
      or with Shift or Cmd besides those selected before. Given up, by Esc or as DragGesture says, it
      leaves the selection as it was.

    Shift and Cmd are read where the button goes down. From the press to its end the view is held: playback
    does not scroll the time axis under the pointer (ZoomViewState::beginDrag).

    A double-click on a note deletes it, as Delete deletes it once it is selected alone. Delete itself is the
    app's command, which finds the selected notes in the SelectionManager. The editor takes the keyboard
    focus when it is pressed and uses one key, Esc while a button is down: every other key goes on to the
    app's commands. */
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
    /** Whether a point of the editor is on a note: a press there is the note's, also under the playhead's
        line, which lies over the notes and leaves it to them. */
    bool hasNoteAt(Point<float> position) const { return noteAt(position).has_value(); }

    void paint(Graphics& g) override;
    void resized() override;
    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override;
    void mouseDown(const MouseEvent& e) override;
    void mouseDrag(const MouseEvent& e) override;
    void mouseUp(const MouseEvent& e) override;
    void mouseDoubleClick(const MouseEvent& e) override;
    bool keyPressed(const KeyPress& key) override;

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
    /** The part of the notes' area that has lanes: all of it, but in a view taller than all the keys, which
        is empty above the highest. */
    Rectangle<int> getLanesArea() const;
    /** Gives the edit a pitch scroll while it has none: the open clip's notes in the middle of the keys
        shown. Once there is a clip and a height to centre them in. */
    void centreUnscrolledPitch();
    /** The notes as they are drawn: as they are, or while a press is dragged as its release would leave
        them. */
    std::vector<TrackNotes::Note> getShownNotes() const;
    void paintNote(Graphics& g, const TrackNotes::Note& note, bool isInOpenClip) const;

    /** The note at a point of the editor, the one drawn on top where several are. */
    std::optional<TrackNotes::Note> noteAt(Point<float> position) const;
    /** What the press that is down is on, and so what its end does. */
    enum class PressedOn
    {
        nothing,
        lane,
        note
    };
    bool isDraggingRectangle() const { return pressedOn == PressedOn::lane && press.isDragging(); }
    /** The rectangle of the press on a lane, from where it went down to the pointer. */
    Rectangle<float> getDraggedRectangle() const;
    /** What a rectangle of the notes' area holds, as TrackNotes takes it: the time it spans on the zoom, and
        the keys of the lanes it touches. */
    struct NoteRange
    {
        tracktion::TimeRange time;
        int lowestKey = 0, highestKey = 0;
    };
    NoteRange getNoteRange(Rectangle<float> rectangle) const;
    void pressEnded(DragGesture::End how);

    EditViewState& editViewState;
    TimelineGrid& grid;
    ZoomViewState& zoom;  // the grid's: the time axis, and where the pitch scroll is kept
    tracktion::SafeSelectable<tracktion::MidiClip> openClip;
    tracktion::AudioTrack::Ptr track;  // the open clip's
    ValueTree trackState;
    std::unique_ptr<TrackNotes> notes;  // of `track`
    int keysWidth = 0;

    // The press that is down: from mouseDown to its end, which pressEnded() hears of
    DragGesture press;
    PressedOn pressedOn = PressedOn::nothing;
    ModifierKeys pressMods;  // as the button went down
    /** The note the press took hold of: one pressed without Shift or Cmd. It is selected, with whatever was
        selected with it, and a click selects it alone. */
    ValueTree grabbedNote;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NoteEditorComponent)
};

}  // namespace MoTool
