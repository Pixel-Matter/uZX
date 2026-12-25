#include "TimeScrollBar.h"

#include "Ruler.h"

namespace MoTool {

TimeScrollBar::TimeScrollBar(te::Edit& e, ZoomViewState& z, RulerComponent& r)
    : ScrollBar(false)
    , edit(e)
    , zoom(z)
    , ruler(r)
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
    const auto end = jmax(te::toPosition(edit.getLength()), view.getEnd());
    setRangeLimits(0.0, end.inSeconds(), dontSendNotification);
    setCurrentRange(view.getStart().inSeconds(), view.getLength().inSeconds(), dontSendNotification);
}

void TimeScrollBar::scrollBarMoved(ScrollBar*, double newRangeStart) {
    zoom.setStart(te::TimePosition::fromSeconds(newRangeStart));
}

void TimeScrollBar::viewRangeChanged() {
    updateRange();
}

void TimeScrollBar::valueTreePropertyChanged(ValueTree& v, const Identifier& i) {
    if (te::Clip::isClipState(v) && (i == te::IDs::start || i == te::IDs::length))
        lengthUpdate.triggerAsyncUpdate();
}

void TimeScrollBar::valueTreeChildAdded(ValueTree&, ValueTree& c) {
    if (te::Clip::isClipState(c) || te::TrackList::isTrack(c))
        lengthUpdate.triggerAsyncUpdate();
}

void TimeScrollBar::valueTreeChildRemoved(ValueTree&, ValueTree& c, int) {
    if (te::Clip::isClipState(c) || te::TrackList::isTrack(c))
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
