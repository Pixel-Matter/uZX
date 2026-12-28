#pragma once

#include <JuceHeader.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "DragGesture.h"
#include "TimelineGrid.h"
#include "../../controllers/EditState.h"
#include "../../models/tuning/ProjectTuning.h"
#include "../../viewmodels/timeline/MidiPitchAxis.h"
#include "../../viewmodels/timeline/NoteAudition.h"
#include "../../viewmodels/timeline/TrackNotes.h"

namespace MoTool {

//==============================================================================
/** The clip editor's content for a MIDI clip: the notes of every MIDI clip on the open clip's track
    (TrackNotes), each at its time in the project on the time axis of the grid it is given
    (TimelineGrid::getZoom), and at its key on a pitch axis of its own (MidiPitchAxis). A column
    with the keys stands at its left and the notes have the rest, on the keys' lanes and the grid's lines.
    The keys and the lanes look as View > Keys and View > Note Lanes say, as the timeline's do, in the
    project's key. A press of the menu's button anywhere here has the menu of both. The open
    clip's notes are lit and the other clips' dim; a selected note has a colour of its own. Each clip's
    extent is marked under the notes (ClipEditor::paintTrackClipFrames), and a clip that is no MIDI clip is
    named there.

    The pitch scroll is the key at the notes' bottom edge, kept in the zoom's ZoomViewState::getViewY: saved
    with the edit, and no edit to undo. A wheel turned up or down over the keys or the notes scrolls it. An
    edit that has none yet gets one with the open clip's notes in the middle, or middle C when the clip has
    no note. A wheel turned sideways, or with Shift or Cmd, and a pinch are left to the panel, which scrolls
    and zooms time with them.

    The left button in the notes' area, but for the menu's click, selects notes, moves and resizes them, and
    seeks. A press is one DragGesture, and what it does is decided where the button goes down:

    - On a note: as NotePress has a press on a note, here and wherever a note is shown to press. The note
      is selected alone. With Cmd it is added to the selected notes or taken out of them, and with Shift
      added and never taken out. A note that was selected already keeps the others selected with it through
      the press, and is selected alone when the press ends as a click. Its clip becomes the open one
      (ClipEditor::show), which leaves the notes selected.
    - On a note, dragged, without Shift or Cmd: the selected notes move. In time by what
      TimelineGrid::snapDragged makes of the pressed note's start and the pointer's travel, and in keys by
      the lanes from the pressed note's to the one the pointer is in. While it is dragged the notes are drawn
      where the release would put them (TrackNotes::getNotesMovedBy), all of them no further than the group
      can go, and nothing is written. Let go, they are moved in one undo step, by
      TrackNotes::moveSelectedNotes. A drag the group can't follow writes nothing and is no step.
    - On a note's end, dragged: the selected notes get longer or shorter, by what snapDragged makes of the
      pressed note's own end, also where its clip hides it. None gets shorter than the grid's step where the
      pressed note starts. Drawn and written as a move is, by TrackNotes::getNotesResizedBy and
      resizeSelectedNotes. The end is the last pixels of a note (isOnEndOf), where the cursor is the one for
      resizing.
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
    does not scroll the time axis under the pointer (ZoomViewState::beginDrag). After a press in playback it
    stays where it is, as a view scrolled by hand does (ZoomViewState::suspendFollow), also after the seek of
    a click on a lane: the second click of a double-click finds what the first did. A press that is given up,
    by Esc or as DragGesture says, leaves the notes where they were and the selection as the press made it.

    A double-click is two clicks on one thing: on one note, or both on a lane. A click that follows a
    double-click, or a click on something else, is the first of the next pair. A double-click on a note
    deletes it, as Delete deletes it once it is selected alone. Delete itself is the app's command, which
    finds the selected notes in the SelectionManager. A double-click on an empty lane adds a note to the MIDI
    clip that is there, in one undo step: from the grid's line at or before the pointer, or with Cmd from the
    frame nearest it, the grid's step long, on the lane's key, with the velocity the view keeps for a new
    note (EditViewState::clipEditorNewNoteVelocity). The note is selected alone, and its clip becomes the open
    one. Where no clip takes it (NoteEdits::canAddNote) nothing is written. The first click of the two moved
    the playhead under the pointer: its line leaves every press here to the editor (ClipEditorPanel).

    The editor takes the keyboard focus when it is pressed. Esc while a button is down gives the press up.
    While notes are selected the arrow keys move them, by the steps of getArrowNudge() where the first of them
    starts: Left and Right a step of the grid, with Shift a bar; Up and Down a key, with Shift an octave. Each
    press of a key is one undo step, by TrackNotes::moveSelectedNotes as a drag's, and so is each repeat of a
    key held down. The group goes as far as it can, and a press it can't follow writes nothing. The view then
    scrolls the least that shows the selected notes again, along the axis they went; not where they are more
    than it holds, nor in time while it follows the playhead. With a button down the arrows do nothing: one
    down here, or on one of the notes where they are shown beside the editor (isPressedBeside). Every other
    key goes on to the app's commands, and so do the arrows while no note is selected.

    A note is heard through its track's devices (NoteAudition) while a button is down on it: from the press,
    unless the press took it out of the selection, to the press's end, however it ends. A drag lets the
    grabbed note be heard on the key it has it on. A note that is added, and the first of the selected notes
    when an arrow key took it to another key, are heard for a moment. Nothing is written for it, and playback
    goes on. */
class NoteEditorComponent : public Component,
                            private ZoomViewState::Listener,
                            private TimelineGrid::Listener,
                            private ChangeListener,      // of the app's settings, for the keys and the lanes
                            private ValueTree::Listener  // of the edit: its key, and the track's clips' extents
{
public:
    NoteEditorComponent(EditViewState& evs, TimelineGrid& g);
    ~NoteEditorComponent() override;

    /** Shows `clip` as the open one, with the notes of the other MIDI clips on its track, until another is
        set; nullptr shows none. */
    void setClip(tracktion::MidiClip* clip);
    /** The width of the column left of the notes. The notes take the rest, so the owner gives the width that starts
        them at the timeline's left edge (EditViewState::getTimelineLeft). 0 until set. */
    void setLeftColumnWidth(int width);

    /** Shows the menu of a right click: PopupMenu's own way, unless a test has another. */
    std::function<void(PopupMenu)> showMenu = [](PopupMenu menu) { menu.showMenuAsync({}); };

    /** Where the keys are now: the axis of the notes' area, at the pitch scroll. */
    MidiPitchAxis getPitchAxis() const;
    /** Where a note of getTrackNotes() lies here: from its start to its end in time, in its key's lane. */
    Rectangle<float> getNoteBounds(const TrackNotes::Note& note) const;
    /** The notes of the open clip's track, and which of them are selected: what is drawn here. nullptr
        before a clip is set. */
    TrackNotes* getTrackNotes() const { return notes.get(); }
    /** Whether a point of the editor is on a note: a press there is the note's. */
    bool hasNoteAt(Point<float> position) const { return noteAt(position).has_value(); }
    /** Called when the notes of getTrackNotes() or the selected ones among them changed, as the editor
        hears of it and is drawn again (TrackNotes::onChange, which is the editor's): for what draws the same
        notes beside the editor. */
    std::function<void()> onNotesChange;
    /** Lets a key be heard for a moment through the open clip's track, at a velocity, in place of the note
        that is heard: a note that no button holds, as one just added. The editor's own notes are heard so,
        and what shows the same notes beside the editor asks here: one note is heard at a time. */
    void soundForAMoment(int key, int velocity);
    /** Whether a button is down on one of the editor's notes where they are shown beside it, as on a bar of
        the lane under them. The editor asks for the arrow keys, which move nothing then, as with a button
        down here. Set by what has the two; unset, nothing beside the editor is pressed. */
    std::function<bool()> isPressedBeside;
    /** Ends the pair of clicks that a click here may have begun: the next click here is the first of a
        pair, whatever JUCE counts it as. For a press on what stands beside the editor, as the lane under
        its notes: JUCE counts the presses of a run together, whatever each is on. */
    void endClickPair();

    void paint(Graphics& g) override;
    void resized() override;
    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override;
    void mouseMove(const MouseEvent& e) override;
    void mouseDown(const MouseEvent& e) override;
    void mouseDrag(const MouseEvent& e) override;
    void mouseUp(const MouseEvent& e) override;
    void mouseDoubleClick(const MouseEvent& e) override;
    bool keyPressed(const KeyPress& key) override;

private:
    void viewRangeChanged() override { repaint(); }
    void gridChanged() override { repaint(); }
    void changeListenerCallback(ChangeBroadcaster*) override { repaint(); }
    // A clip of the track that moved, was renamed or came or went has its extent drawn again
    void valueTreePropertyChanged(ValueTree& tree, const Identifier&) override;
    void valueTreeChildAdded(ValueTree& parent, ValueTree& child) override;
    void valueTreeChildRemoved(ValueTree& parent, ValueTree& child, int) override;

    Rectangle<int> getLeftColumn() const { return getLocalBounds().withWidth(jmin(leftColumnWidth, getWidth())); }
    /** The keys: as wide as the timeline's, at the notes' left edge. Empty when they are hidden. */
    Rectangle<int> getKeysArea() const;
    /** The key the lanes are shaded for: the project's, as a MIDI clip has none of its own. */
    DetectedKey getKey() const;
    Rectangle<int> getNotesArea() const { return getLocalBounds().withTrimmedLeft(jmin(leftColumnWidth, getWidth())); }
    /** The part of the notes' area that has lanes: all of it, but in a view taller than all the keys, which
        is empty above the highest. */
    Rectangle<int> getLanesArea() const;
    /** Gives the edit a pitch scroll while it has none: the open clip's notes in the middle of the keys
        shown. Once there is a clip and a height to centre them in. */
    void centreUnscrolledPitch();
    /** The notes as they are drawn: as they are, or while a press is dragged as its release would leave
        them. */
    std::vector<TrackNotes::Note> getShownNotes() const;
    /** The pixels a note is drawn on: getNoteBounds() on whole pixels of the time axis, from the one its
        start is on (NoteLook::getStartX) and at least one wide, under the top row of its lane. */
    Rectangle<float> getDrawnBounds(const TrackNotes::Note& note) const;
    void paintNote(Graphics& g, const TrackNotes::Note& note, bool isInOpenClip) const;
    /** The pixel of the time axis that an x of the editor is in, as the zoom and the grid count them: from
        the notes' left edge. */
    int getAxisX(float x) const;

    /** The note at a point of the editor: the one whose drawn pixels hold it (getDrawnBounds), in the lane of
        its key, and the one drawn on top where several are. */
    std::optional<TrackNotes::Note> noteAt(Point<float> position) const;
    /** What the press that is down is on, and so what its end does. */
    enum class PressedOn
    {
        nothing,
        lane,
        note,
        noteEnd
    };
    bool isDraggingRectangle() const { return pressedOn == PressedOn::lane && press.isDragging(); }
    /** Whether the press took hold of a note and has become a drag: of the selected notes, or of their ends. */
    bool isDraggingNotes() const { return grabbedNote.isValid() && press.isDragging(); }
    /** Whether a point on a note is on its end, where a drag changes its length: the last pixels of the note
        as it is drawn, and no more than its right half. */
    bool isOnEndOf(const TrackNotes::Note& note, Point<float> position) const;
    /** The cursor over a point of the editor: the one for a note's end there, and else the usual one. */
    MouseCursor getCursorAt(Point<float> position, const ModifierKeys& mods) const;
    /** The row of a note of the track, as it is in the edit now: of the note the press took hold of, say.
        None for no note, and for one that has gone. */
    std::optional<TrackNotes::Note> getNote(const ValueTree& state) const;
    /** How far along the time axis the pointer is from where the button went down. */
    tracktion::TimeDuration getDraggedTime() const;
    /** What the press on a note asks the selected notes to move by, with the pointer where it is: the
        `wanted` of NoteEdits::moveNotes(). None when no note was grabbed. */
    NoteEdits::NoteMove getDraggedMove() const;
    /** What the press on a note's end asks of the selected notes' lengths: the `wanted` and the `shortest`
        of NoteEdits::resizeNotes(). */
    struct NoteResize
    {
        tracktion::BeatDuration wanted, shortest;
    };
    NoteResize getDraggedResize() const;
    /** Adds a note where a lane was double-clicked, if a clip is there that takes one. */
    void addNoteAt(Point<float> position, const ModifierKeys& mods);
    /** Lets a key be heard through the track's devices, in place of the one that is heard: until the press
        ends, or until `audition` is told to stop. */
    void sound(int key, int velocity);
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

    /** What the selected notes span, as they are drawn: from the first's start to the last's end in time, and
        their lowest and highest keys. None when no note that shows is selected. */
    std::optional<NoteRange> getSelectedRange() const;
    /** The selected note that starts first, as it is drawn: where the arrow keys take their steps, and the
        note they let be heard. */
    std::optional<TrackNotes::Note> getFirstSelectedNote() const;
    /** Moves the selected notes as an arrow key says (getArrowNudge), in one undo step, and scrolls the view
        after them. False for any other key, and when no note is selected: the key is not the editor's. */
    bool nudgeSelectedNotes(const KeyPress& key);
    /** Scrolls the keys, or the time axis, the least that shows a range of them; not at all when the range
        is more than the view holds. */
    void showKeys(int lowestKey, int highestKey);
    void showTime(tracktion::TimeRange time);

    EditViewState& editViewState;
    TimelineGrid& grid;
    ZoomViewState& zoom;  // the grid's: the time axis, and where the pitch scroll is kept
    tracktion::SafeSelectable<tracktion::MidiClip> openClip;
    tracktion::AudioTrack::Ptr track;  // the open clip's
    ValueTree trackState;
    std::unique_ptr<TrackNotes> notes;  // of `track`
    int leftColumnWidth = 0;

    // The press that is down: from mouseDown to its end, which pressEnded() hears of
    DragGesture press;
    PressedOn pressedOn = PressedOn::nothing;
    ModifierKeys pressMods;  // as the button went down
    /** The note the press took hold of: one pressed without Shift or Cmd (NotePress::Outcome::held). It is
        selected, with whatever was selected with it, and a click selects it alone. */
    ValueTree grabbedNote;
    /** The clicks of a double-click. `pairStart` is what the last click was on, while a click that follows it
        soon and near can make a pair with it: a note's state, or no tree for a lane. `pairMade` is the same
        for the pair that the press that is down completes, until mouseDoubleClick() acts on it. Both are none
        after a pair, a drag, a press that is not the notes' and endClickPair(): the next click starts a pair. */
    std::optional<ValueTree> pairStart, pairMade;
    NoteAudition audition;  // the note that is heard

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(NoteEditorComponent)
};

}  // namespace MoTool
