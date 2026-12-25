#pragma once

#include <JuceHeader.h>

#include "../../controllers/EditState.h"

namespace MoTool {

class TimelineGrid;

//==============================================================================
/** The playhead's line over a time view: at the transport's position on the time axis of the view's grid
    (TimelineGrid::getZoom), the arrangement's or another view's. Dragged, it scrubs the tune. */
class PlayheadComponent : public Component,
                          private ZoomViewState::Listener {
public:
    PlayheadComponent(te::Edit&, EditViewState&, TimelineGrid&);
    ~PlayheadComponent() override;

    void paint(Graphics& g) override;
    bool hitTest(int x, int y) override;
    void mouseEnter(const MouseEvent&) override;
    void mouseDrag(const MouseEvent&) override;
    void mouseDown(const MouseEvent&) override;
    void mouseUp(const MouseEvent&) override;
    void mouseDoubleClick(const MouseEvent&) override;
    void mouseWheelMove(const MouseEvent&, const MouseWheelDetails&) override;
    void mouseMagnify(const MouseEvent&, float scale) override;

    /** Where the line is drawn but can't be grabbed, in this component's coordinates: the ruler's loop strip,
        where presses set the loop range, also on a loop edge the line is on. */
    Rectangle<int> noGrabArea;

    /** Whether a press at a point of this component is for what lies under the line, which the line then
        leaves it to: it can't be grabbed there, as in noGrabArea. The clip editor's notes and their lanes are
        pressed under the line as anywhere. */
    std::function<bool(Point<int>)> givesWayAt;

    /** Areas the line stays out of, in this component's coordinates: Viz mode's scopes under the notes. */
    std::function<Array<Rectangle<int>>()> getCoveredAreas;

    /** A double-click on the line, for what is under it: the first click of a double-click on a clip or a
        track moves the line under the pointer, and the line takes the second. While it is set, that second
        press does not stop the tune to scrub it, as every other press on the line does, unless the pointer
        then drags the line away. */
    std::function<void(const MouseEvent&)> onDoubleClick;

private:
    void viewRangeChanged() override;
    void playheadMoved() override;

    void checkRepaint();
    void beginScrub();
    /** What a release does: the scrub ends and the view is let go. */
    void endPress();
    int getLineWidth() const;  // 2 pixels on screen
    Component* getSiblingUnder(const MouseEvent&) const;

    te::Edit& edit;
    EditViewState& editViewState;  // for the line's width
    TimelineGrid& grid;
    ZoomViewState& zoom;  // the grid's

    int xPosition = 0;
    bool isPressed = false;  // the button is down on the line
    /** The button is down from the second press of a double-click, which has not grabbed the line. */
    bool pressedToOpen = false;
    // bool firstTimer = true;
};

}  // namespace MoTool
