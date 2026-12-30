#pragma once

#include <JuceHeader.h>

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "DragGesture.h"
#include "NoteLanes.h"
#include "TimelineGrid.h"
#include "../../controllers/EditState.h"
#include "../../models/tuning/ProjectTuning.h"
#include "../../viewmodels/timeline/MidiPitchAxis.h"
#include "../../viewmodels/timeline/NoteAudition.h"
#include "../../viewmodels/timeline/TrackNotes.h"

namespace MoTool {

//==============================================================================
/** The clip editor's content for a MIDI clip: the notes of every MIDI clip on the open clip's track, on the
    time axis of the grid it is given and a pitch axis of its own, with a column for the keys at their left.
    What each gesture and key does is in docs/design/midi-editor.md, "The editor".

    - The pitch scroll and the height of a key are kept in the zoom's ZoomViewState::getViewY and
      getUnitHeight: saved with the edit, and no edit to undo.
    - A press is one DragGesture, and what it does is decided where the button goes down, with the keys held
      then. While it is dragged the notes are drawn where the release would put them, and nothing is written;
      the release writes once, as one undo step of TrackNotes.
    - A press on a key of the column plays it on the track's instrument, as a keyboard does, and a drag goes
      over the keys. It is no press of the notes: it holds no view and changes nothing.
    - From a press on the notes' area to its end the view is held, and after a press in playback it stays
      where it is: the second click of a double-click finds what the first did.
    - It leaves to its owner the wheel and the pinch that are time's, and every key it has no use for. */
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

    /** Where the keys are now: the axis of the notes' area, at the pitch scroll and the height of a key. */
    MidiPitchAxis getPitchAxis() const;
    /** Scrolls the keys so that `bottomKey` is at the bottom edge, as far as the keys go (MidiPitchAxis). */
    void scrollKeysTo(double bottomKey);
    /** Called when other keys are in view, or more or fewer of them: scrolled, or in another height. */
    std::function<void()> onShownKeysChange;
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
    /** Lets a note be heard for a moment through the open clip's track, in place of the note that is heard: one
        that no button holds, as one just added. The track's instrument device shows the note's instrument from then
        on, which it plays. The editor's own notes are heard so,
        and what shows the same notes beside the editor asks here: one note is heard at a time. */
    void soundForAMoment(const TrackNotes::Note& note);
    /** Whether a button is down on one of the editor's notes where they are shown beside it, as on a bar of
        the lane under them. The editor asks for the arrow keys, which move nothing then, as with a button
        down here. Set by what has the two; unset, nothing beside the editor is pressed. */
    std::function<bool()> isPressedBeside;
    /** Ends the pair of clicks that a click here may have begun: the next click here is the first of a
        pair, whatever JUCE counts it as. For a press on what stands beside the editor, as the lane under
        its notes: JUCE counts the presses of a run together, whatever each is on. */
    void endClickPair();

    /** The Edit menu's commands for the selected notes, each one undo step. A button that is down on a note, here
        or beside the editor, has the notes, and then they do nothing.

        Duplicate puts the copies right after the notes, a whole number of the grid's steps later: a pattern that
        ends with a rest shorter than a step keeps its rhythm. Paste puts the first of the clipboard's notes at
        the playhead, or in playback on the grid's line nearest to it: in the open clip, or where that is not
        there in the track's clip that is, which becomes the open one. The copies are selected, and the view goes
        to them by the least that shows them. */
    bool hasSelectedNotes() const;
    void duplicateSelectedNotes();
    void copySelectedNotes();
    void cutSelectedNotes();
    /** Whether the clipboard has notes, and a clip is at the playhead that takes them. */
    bool canPasteNotes() const;
    void pasteNotes();

    void paint(Graphics& g) override;
    void resized() override;
    void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override;
    void mouseMove(const MouseEvent& e) override;
    void mouseDown(const MouseEvent& e) override;
    void mouseDrag(const MouseEvent& e) override;
    void mouseUp(const MouseEvent& e) override;
    void mouseDoubleClick(const MouseEvent& e) override;
    bool keyPressed(const KeyPress& key) override;
    void modifierKeysChanged(const ModifierKeys& mods) override;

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
        noteStart,
        noteEnd
    };
    bool isDraggingRectangle() const { return pressedOn == PressedOn::lane && press.isDragging(); }
    /** Whether the press took hold of a note and has become a drag: of the selected notes, or of an edge of them. */
    bool isDraggingNotes() const { return grabbedNote.isValid() && press.isDragging(); }
    /** The part of a note a point on it is on. Its first pixels as it is drawn and its last ones are its
        start and its end, where a drag changes its length, and the rest moves it. A narrow note has its
        right half for its end, and a start only where there is room beside the part that moves it. With Alt,
        which copies, all of a note is there to be dragged. */
    PressedOn getPartAt(const TrackNotes::Note& note, Point<float> position, const ModifierKeys& mods) const;
    /** The cursor over a point of the editor: the one for a note's start or end there, or with Alt for a copy
        of the note, and else the usual one. */
    MouseCursor getCursorAt(Point<float> position, const ModifierKeys& mods) const;
    /** The row of a note of the track, as it is in the edit now: of the note the press took hold of, say.
        None for no note, and for one that has gone. */
    std::optional<TrackNotes::Note> getNote(const ValueTree& state) const;
    /** How far along the time axis the pointer is from where the button went down. */
    tracktion::TimeDuration getDraggedTime() const;
    /** What the press on a note asks the selected notes to move by, with the pointer where it is: the
        `wanted` of NoteEdits::moveNotes(). None when no note was grabbed. */
    NoteEdits::NoteMove getDraggedMove() const;
    /** Whether the drag of a note is of copies, as it is while Alt is held. Heard from each event of the press, and
        between them from the keys. */
    void setCopying(const ModifierKeys& mods);
    /** What the press on a note's start or end asks of the selected notes' lengths: the `wanted`, the
        `shortest` and the `edge` of NoteEdits::resizeNotes(). */
    struct NoteResize
    {
        tracktion::BeatDuration wanted, shortest;
        NoteEdits::NoteEdge edge = NoteEdits::NoteEdge::end;
    };
    bool isPressedOnEdge() const { return pressedOn == PressedOn::noteStart || pressedOn == PressedOn::noteEnd; }
    NoteResize getDraggedResize() const;
    /** Adds a note where a lane was double-clicked, if a clip is there that takes one. */
    void addNoteAt(Point<float> position, const ModifierKeys& mods);
    /** Lets a note be heard on a key through the track's devices, in place of the one that is heard: until the
        press ends, or until `audition` is told to stop. */
    void sound(const TrackNotes::Note& note, int key);
    /** Strikes the key of the column at a point, or level with it, in place of the one that is down: with the
        instrument the device shows, and the velocity of a new note. */
    void strikeKeyAt(Point<float> position);
    /** The lanes as they are drawn, for the notes and the keys beside them. */
    std::optional<LaneView> getLaneView() const;
    /** The height of a key as it was zoomed to, before the axis rounds it. */
    double getKeyHeight() const;
    /** Makes the keys `scale` times as tall, as far as they go, with the pitch at `y` where it is. */
    void zoomKeysAround(float y, double scale);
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
    /** Whether a button that is down has the notes: here, or on one of them beside the editor. */
    bool isPressed() const { return press.isPressed() || (isPressedBeside != nullptr && isPressedBeside()); }
    /** Where the clipboard's notes go: a clip of the track at the playhead, and the beat of it there. */
    struct PastePlace
    {
        tracktion::MidiClip::Ptr clip;
        tracktion::BeatPosition start;
    };
    PastePlace getPastePlace() const;
    void showSelectedNotes();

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
    std::optional<int> pressedKey;  // of the column: the press is on the keys, and not on the notes' area
    bool copying = false;  // a drag of a note leaves copies: see setCopying()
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
