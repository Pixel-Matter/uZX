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
    the note's velocity, on the time axis of the grid it is given. What a press and a drag do is in
    docs/design/midi-editor.md, "The editor".

    - The notes are the note editor's own TrackNotes, so the two draw the same rows and one selection. The
      owner gives them, and repaints the lane when they change.
    - A press is one DragGesture on the bar that barAt() says, and is to the notes what a press on the note is
      (NotePress). Nothing is written until a drag is let go, and then once, as one undo step.
    - From a press to its end the view is held, as by a press in the note editor.
    - It wants no keyboard focus and sounds nothing itself: the owner gives it the keys the editor leaves
      (keyPressed) and has the editor sound a note (soundNote). */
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
    String getLabelText() const { return getLabelText(getShownNotes()); }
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
    /** The change of velocity that the pointer's way from the press asks for: none unless the press has hold
        of its note. */
    int getDraggedChange() const;
    /** getLabelText(), of getShownNotes() that are at hand. */
    String getLabelText(const std::vector<TrackNotes::Note>& shownNotes) const;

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
