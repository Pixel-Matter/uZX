#pragma once

#include <JuceHeader.h>

#include "TimelineGrid.h"
#include "../../controllers/EditState.h"
#include "../../viewmodels/timeline/TrackNotes.h"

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
    clip that is not the open one are dim. Nothing is drawn left of the time axis: a note that begins before
    the view has no bar.

    It takes the presses on it and does nothing with them: they are not for what lies under it. A wheel and
    a pinch it leaves to its parent, as a Component does: the panel has its ruler scroll and zoom time. */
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

    void paint(Graphics& g) override;

    /** The lane's height, which its owner gives it. */
    static constexpr int height = 56;
    /** A bar's head, and the stem under it, in pixels. The stem is wider than a line of the grid. */
    static constexpr int headWidth = 5, headHeight = 3, stemWidth = 2;
    /** What is over the head of velocity 127: the line that parts the lane from the notes, and free pixels. */
    static constexpr int topMargin = 5;
    /** How many pixels the 127 units of velocity are tall: how far the head of velocity 127 is above that of
        velocity 0. A pixel is 127 / valueHeight units, about 2.6. */
    static constexpr int valueHeight = height - topMargin - headHeight;

private:
    void viewRangeChanged() override { repaint(); }
    void gridChanged() override { repaint(); }

    void paintBar(Graphics& g, const TrackNotes::Note& note) const;

    EditViewState& editViewState;
    TimelineGrid& grid;
    ZoomViewState& zoom;  // the grid's: the time axis
    WeakReference<TrackNotes> notes;  // the note editor's
    tracktion::SafeSelectable<tracktion::MidiClip> openClip;
    int labelWidth = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VelocityLaneComponent)
};

}  // namespace MoTool
