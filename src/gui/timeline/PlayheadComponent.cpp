#include <JuceHeader.h>

#include "PlayheadComponent.h"
#include "TimelineGrid.h"

#include "../common/LookAndFeel.h"

namespace MoTool {


//==============================================================================
PlayheadComponent::PlayheadComponent(te::Edit& e, EditViewState& evs, TimelineGrid& g)
    : edit (e)
    , editViewState (evs)
    , grid (g)
    , zoom (g.getZoom())
{
    // edit.getTransport().state.addListener(this);
    zoom.addListener(this);
}

PlayheadComponent::~PlayheadComponent() {
    // Taken away with the button down, as the clip editor's line is when its clip is deleted: no release
    // comes, and the transport would stay dragged and the view held
    if (isPressed)
        endPress();
    // edit.getTransport().state.removeListener(this);
    zoom.removeListener(this);
}

void PlayheadComponent::paint(Graphics& g) {
    if (getCoveredAreas)
        for (auto area : getCoveredAreas())
            g.excludeClipRegion(area);
    g.setColour(Colors::Theme::success);
    const int width = getLineWidth();
    g.fillRect(xPosition - (width - 2) / 2, 0, width, getHeight());
}

int PlayheadComponent::getLineWidth() const {
    return 2 * editViewState.getLineWidth();
}

bool PlayheadComponent::hitTest(int x, int y) {
    return std::abs(x - xPosition) <= 3 && ! noGrabArea.contains(x, y) && ! (givesWayAt && givesWayAt({x, y}));
}

void PlayheadComponent::mouseEnter(const MouseEvent&) {
    // TODO On Linux, don't set the mouse cursor until after the Component has appeared
    setMouseCursor(MouseCursor::LeftRightResizeCursor);
}

void PlayheadComponent::mouseDown(const MouseEvent& e) {
    isPressed = true;
    zoom.beginDrag();  // the view does not follow the playhead being dragged
    // The second press of a double-click that is for what lies under the line does not grab the line: the
    // first click put the line here, and the tune plays on
    pressedToOpen = onDoubleClick && e.getNumberOfClicks() > 1;
    if (! pressedToOpen)
        beginScrub();
}

// Scrubbing: play stops, and while the button is down the engine plays the clips up to the playhead once
// for each move. The plugins hold what that leaves them, a chip its frame's registers, until the release
void PlayheadComponent::beginScrub() {
    edit.getTransport().stop(false, false);
    edit.getTransport().setUserDragging(true);
}

void PlayheadComponent::mouseUp(const MouseEvent&) {
    endPress();
}

void PlayheadComponent::endPress() {
    isPressed = pressedToOpen = false;
    edit.getTransport().setUserDragging(false);
    zoom.endDrag();
}

void PlayheadComponent::mouseDoubleClick(const MouseEvent& e) {
    if (onDoubleClick)
        onDoubleClick(e);
}

// The playhead line sits on top of the timeline: pass wheel and pinch on to what is under it, past anything
// that lets the mouse through itself, such as the loop lines
Component* PlayheadComponent::getSiblingUnder(const MouseEvent& e) const {
    if (auto* parent = getParentComponent()) {
        auto posInParent = e.getEventRelativeTo(parent).getPosition();
        for (int i = parent->getNumChildComponents() - 1; i >= 0; --i) {
            auto* child = parent->getChildComponent(i);
            bool takesMouse = false, childrenTakeMouse = false;
            child->getInterceptsMouseClicks(takesMouse, childrenTakeMouse);
            if (child != this && (takesMouse || childrenTakeMouse) && child->getBounds().contains(posInParent))
                return child;
        }
    }
    return nullptr;
}

void PlayheadComponent::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    if (auto* sibling = getSiblingUnder(e))
        sibling->mouseWheelMove(e.getEventRelativeTo(sibling), wheel);
}

void PlayheadComponent::mouseMagnify(const MouseEvent& e, float scale) {
    if (auto* sibling = getSiblingUnder(e))
        sibling->mouseMagnify(e.getEventRelativeTo(sibling), scale);
}

void PlayheadComponent::mouseDrag(const MouseEvent& e) {
    if (pressedToOpen) {
        // The hand's tremble in a double-click moves nothing. A drag is for the line after all, and grabs it
        if (! e.mouseWasDraggedSinceMouseDown())
            return;
        pressedToOpen = false;
        beginScrub();
    }
    // Past either edge, scroll by the overshoot, again and again while the mouse is held there
    auto r = getLocalBounds();
    auto x = jlimit(r.getX(), r.getRight() - 1, e.x);
    beginDragAutoRepeat(x != e.x ? 40 : 0);
    if (x != e.x)
        zoom.scrollBy(e.x - x);
    edit.getTransport().setPosition(grid.playheadTimeAtX(x, e.mods));
    // DBG("PlayheadComponent::mouseDrag, transportPos after setPosition: " << edit.getTransport().getPosition().inSeconds());
    // fix for Playhead painting while dragging
    checkRepaint();
}

void PlayheadComponent::playheadMoved() {
    checkRepaint();
}

void PlayheadComponent::viewRangeChanged() {
    // needed to redraw playhead position if zooming out/in
    checkRepaint();
}

void PlayheadComponent::checkRepaint() {
    int newX = roundToInt(zoom.timeToX(zoom.getPlayheadPosition()));
    // DBG("PlayheadComponent::checkRepaint, pos: " << edit.getTransport().getPosition().inSeconds()
        // << " newX: " << newX << " oldX: " << xPosition);
    if (newX == xPosition)
        return;

    // The peer flushes deferred repaints at vblank; a mouse event landing between the
    // flush and paint() moves xPosition past the dirty region, so pad the rect by twice
    // the current step to keep the line inside the next frame's clip.
    const int step = std::abs(newX - xPosition);
    const int pad = 2 * step + 8 + getLineWidth();
    const int left = jmin(newX, xPosition) - pad;
    const int right = jmax(newX, xPosition) + 2 + pad;
    repaint(left, 0, right - left, getHeight());
    xPosition = newX;
}

}  // namespace MoTool
