#include "TimeScrollBar.h"

#include "Ruler.h"

namespace MoTool {

TimeScrollBar::TimeScrollBar(tracktion::Edit& e, RulerComponent& r)
    : ScrollBar(false)
    , edit(e)
    , ruler(r)
    , zoom(r.getZoom())
{
    setAutoHide(false);
    addListener(this);
    zoom.addListener(this);
    edit.state.addListener(this);  // clips, for the project's length
    updateRange();
}

TimeScrollBar::~TimeScrollBar() {
    edit.state.removeListener(this);
    zoom.removeListener(this);
    removeListener(this);
}

void TimeScrollBar::updateRange() {
    const auto view = zoom.getRange();
    const auto end = jmax(tracktion::toPosition(edit.getLength()), view.getEnd());
    setRangeLimits(0.0, end.inSeconds(), dontSendNotification);
    setCurrentRange(view.getStart().inSeconds(), view.getLength().inSeconds(), dontSendNotification);
}

void TimeScrollBar::scrollBarMoved(ScrollBar*, double newRangeStart) {
    zoom.setStart(tracktion::TimePosition::fromSeconds(newRangeStart));
}

void TimeScrollBar::viewRangeChanged() {
    updateRange();
}

void TimeScrollBar::valueTreePropertyChanged(ValueTree& v, const Identifier& i) {
    if (tracktion::Clip::isClipState(v) && (i == tracktion::IDs::start || i == tracktion::IDs::length))
        lengthUpdate.triggerAsyncUpdate();
}

void TimeScrollBar::valueTreeChildAdded(ValueTree&, ValueTree& c) {
    if (tracktion::Clip::isClipState(c) || tracktion::TrackList::isTrack(c))
        lengthUpdate.triggerAsyncUpdate();
}

void TimeScrollBar::valueTreeChildRemoved(ValueTree&, ValueTree& c, int) {
    if (tracktion::Clip::isClipState(c) || tracktion::TrackList::isTrack(c))
        lengthUpdate.triggerAsyncUpdate();
}

void TimeScrollBar::mouseDown(const MouseEvent& e) {
    zoom.beginDrag();
    zoom.suspendFollow();  // grabbing the scrollbar takes the view by hand
    ScrollBar::mouseDown(e);
}

void TimeScrollBar::mouseUp(const MouseEvent& e) {
    ScrollBar::mouseUp(e);
    zoom.endDrag();
}

void TimeScrollBar::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    ruler.mouseWheelMove(e.getEventRelativeTo(&ruler), wheel);  // same x as the ruler above
}

void TimeScrollBar::mouseMagnify(const MouseEvent& e, float scale) {
    ruler.mouseMagnify(e.getEventRelativeTo(&ruler), scale);
}

}  // namespace MoTool
