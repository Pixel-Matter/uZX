#pragma once

#include <JuceHeader.h>

#include "DragGesture.h"
#include "NotePress.h"
#include "TimelineGrid.h"
#include "../../controllers/EditState.h"
#include "../../viewmodels/timeline/TrackNotes.h"

#include <functional>
#include <optional>
#include <vector>

namespace MoTool {

//==============================================================================
/** The lane of velocities under the clip editor's notes: a bar for each note the note editor draws, as tall as
    the note's velocity. Its left column, as wide as the editor's keys, names the lane, and the bars have the
    rest: on the time axis of the grid it is given (TimelineGrid::getZoom) and over that grid's lines, as the
    notes are.

    The notes are the note editor's own TrackNotes, which the panel gives it. The lane makes none of its own,
    so the two draw the same rows and one selection. The panel also tells it when they change, as the editor
    hears of it, and which clip is the open one.

    A bar begins on the pixel its note begins on (NoteLook::getStartX), so it stands under the note's left
    edge at every zoom. It stands on the lane's bottom edge and has a head on top, wider than its stem: the
    head of velocity 0 lies on the bottom edge, and every unit lifts it by 1/127 of valueHeight. So the head of
    every note shows, and a note of velocity 127 has free pixels over it. A bar has its note's colour
    (NoteLook::getFill): a selected note's is the accent colour and is drawn over the others, and those of a
    clip that is not the open one are dim. Nothing is drawn left of the time axis: a bar that begins before
    it shows what of its head reaches in, and none of a bar that ends before it.

    The left button on a bar, but for the menu's click, is a press on the bar's note, and selects as a press
    on the note among the notes does (NotePress): the note alone, with Cmd added to the selected notes or
    taken out of them, with Shift added. A note that was selected keeps the others selected through the
    press, and is selected alone when the press ends as a click. Its clip becomes the open one. A press is
    one DragGesture, and takes the bar that barAt() says: a bar is small, so the lane's whole height over it
    and grabReach beside it are its own. Of a chord's bars, which share those, a plain press takes a selected
    note's first, for the drag of the selected notes, and one with Shift or Cmd the one whose head is nearest.
    Where no bar is, a press does nothing: a miss loses no selection.
    Two presses are two presses, however soon the second follows: a double-click is nothing more here.
    Every press is told of (onPress), so that one between two clicks in the note editor parts those two.

    A drag of a bar up or down changes the velocity of every selected note, of which the bar's note is one:
    by getVelocityChange() of the pointer's way from the press, the bars' own scale, so the head of the
    dragged bar goes with the pointer. Each note takes of the change what it can alone, between 1 and 127
    (NoteEdits::changedVelocity), so a drag back gives the notes their differences again. Until the button
    is let go nothing is written: the lane draws the bars as the drag would leave them (getShownNotes). The
    release writes once, as one undo step (TrackNotes::changeSelectedVelocities), and a drag that would
    change no note writes nothing and is no step. With Cmd or Shift a press changed what is selected, and
    its drag changes nothing. Nor does the drag of a bar whose note is gone from under the press.

    While a button is down on a bar the left column reads the velocity of the bar's note, as the lane draws
    it, in place of the lane's name (getLabelText).

    Nothing is heard while a button is down. When a press on a bar ends as a click, or as a drag that is let
    go, the bar's note is heard for a moment as it then is, through soundNote: the lane sounds nothing
    itself. Not a note that the press took out of the selection, and nothing when the press is given up.

    A bar dragged and let go also leaves the velocity its note then has to the notes added next
    (EditViewState::clipEditorNewNoteVelocity), whether or not the drag changed it. A click leaves that as it
    is, and so do a press with Cmd or Shift and a drag given up.

    From the press to its end the view is held, as by a press in the note editor: playback does not scroll
    the bars away under the pointer (ZoomViewState::beginDrag), and after a press in playback the view stays
    where it is (ZoomViewState::suspendFollow). A press that is given up, by Esc or as DragGesture says,
    leaves the selection as the press made it, and the velocities as they were.

    It wants no keyboard focus: the note editor has the keys, also after a press here. Its owner gives it the
    keys that the editor leaves (keyPressed), of which it takes Esc while a button is down. A wheel and a
    pinch it leaves to its parent, as a Component does: the panel has its ruler scroll and zoom time. */
class VelocityLaneComponent : public Component,
                              private ZoomViewState::Listener,
                              private TimelineGrid::Listener
{
public:
    VelocityLaneComponent(EditViewState& evs, TimelineGrid& g);
    ~VelocityLaneComponent() override;

    /** The notes to show the velocities of, and the open clip, whose notes are the lit ones; nullptr shows
        no bar. The notes are another's, the note editor's (NoteEditorComponent::getTrackNotes), and are held
        weakly: once their owner lets them go the lane shows no bar, until it is given others. */
    void setNotes(TrackNotes* notes, tracktion::MidiClip* openClip);
    /** The width of the left column. The bars take the rest, so the owner gives the width of the note
        editor's keys: the lane's time axis then begins where the notes' does. 0 until set. */
    void setLabelWidth(int width);
    /** Lets a key be heard for a moment, at a velocity: what the lane asks when a press on a bar ends, for
        the bar's note. Its owner has the note editor do it (NoteEditorComponent::soundForAMoment), so the
        editor and its lane let one note be heard at a time. */
    std::function<void(int key, int velocity)> soundNote;
    /** Called when a button goes down on the lane, on a bar or not, before the press does anything. Its
        owner tells the note editor, for which a click here is no click of a double-click there. */
    std::function<void()> onPress;

    /** The left column, where the lane is named. */
    Rectangle<int> getLabelArea() const { return getLocalBounds().withWidth(jmin(labelWidth, getWidth())); }
    /** The bars' room: the lane's part of the time axis. */
    Rectangle<int> getBarsArea() const { return getLocalBounds().withTrimmedLeft(jmin(labelWidth, getWidth())); }
    /** The y of the top of a bar of a velocity, on a whole pixel: of the top of its head. */
    float getBarTop(int velocity) const;
    /** The pixels of a note's bar: from the pixel its note begins on, headWidth wide, from getBarTop() of its
        velocity down to the lane's bottom edge. Its head is the top headHeight of that, and its stem the
        first stemWidth of the rest. */
    Rectangle<float> getBarBounds(const TrackNotes::Note& note) const;
    /** The note whose bar a press at a point of the lane takes, or none. A bar is taken at any height of the
        lane, on the pixel columns it is drawn on and grabReach left and right of them: a low bar is as easy
        to take as a tall one. Of several bars there, the one nearest beside the point; of those as near, as
        the notes of a chord are, a selected one before the others if `selectedFirst`, and then the one whose
        head is nearest above or below the point. A press that may drag the selected notes asks for a
        selected one first; one with Shift or Cmd, which only changes what is selected, does not, so that it
        reaches each note of a chord. A bar that does not show, as left of the time axis, is not taken. */
    std::optional<TrackNotes::Note> barAt(Point<float> position, bool selectedFirst = true) const;
    /** How many units of velocity a way up the lane is, in px: by the scale of getBarTop(), 127 units over
        valueHeight, to the nearest unit. A way down is less than none. */
    static int getVelocityChange(float pixelsUp);
    /** The rows the lane draws a bar for: the notes it was given, and while a bar is dragged those with the
        selected notes' velocities as the drag would leave them. */
    std::vector<TrackNotes::Note> getShownNotes() const;
    /** What the left column reads: the lane's name, and while a button is down on a bar the velocity of the
        bar's note among getShownNotes(). */
    String getLabelText() const;
    /** Whether a button is down on a bar, in a press that has not ended: the press has the selected notes
        until then, and its owner keeps the note editor's arrow keys off them. */
    bool isPressed() const noexcept { return press.isPressed(); }

    void paint(Graphics& g) override;
    void mouseDown(const MouseEvent& e) override;
    void mouseDrag(const MouseEvent& e) override;
    void mouseUp(const MouseEvent& e) override;
    /** Esc gives up the press that is down. The lane has no keyboard focus, so its owner calls this with the
        keys that what has it left. True if the key did that. */
    bool keyPressed(const KeyPress& key) override;

    /** The lane's height, which its owner gives it. */
    static constexpr int height = 56;
    /** A bar's head, and the stem under it, in pixels. The stem is wider than a line of the grid. */
    static constexpr int headWidth = 5, headHeight = 3, stemWidth = 2;
    /** What is over the head of velocity 127: the line that parts the lane from the notes, and free pixels. */
    static constexpr int topMargin = 5;
    /** How many pixels the 127 units of velocity are tall: how far the head of velocity 127 is above that of
        velocity 0. A pixel is 127 / valueHeight units, about 2.6. */
    static constexpr int valueHeight = height - topMargin - headHeight;
    /** How far left or right of a bar's pixels a press still takes the bar, in px. */
    static constexpr int grabReach = 3;

private:
    void viewRangeChanged() override { repaint(); }
    void gridChanged() override { repaint(); }

    void paintBar(Graphics& g, const TrackNotes::Note& note) const;
    void pressEnded(DragGesture::End how);
    /** The change of velocity that the pointer's way from the press asks for. None unless the press has hold
        of its note and that note is still among the notes. */
    int getPressedChange() const;

    EditViewState& editViewState;
    TimelineGrid& grid;
    ZoomViewState& zoom;  // the grid's: the time axis
    WeakReference<TrackNotes> notes;  // the note editor's
    tracktion::SafeSelectable<tracktion::MidiClip> openClip;
    int labelWidth = 0;

    // The press that is down on a bar, from mouseDown to its end, which pressEnded() hears of: the bar's
    // note, and what the press came to. The gesture is the last member: its end reads the others
    ValueTree pressedNote;
    NotePress::Outcome pressedAs = NotePress::Outcome::selected;
    DragGesture press;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VelocityLaneComponent)
};

}  // namespace MoTool
