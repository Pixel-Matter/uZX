#include "DragGesture.h"

namespace MoTool {

DragGesture::~DragGesture() {
    cancel();
}

void DragGesture::mouseDown(const MouseEvent& e) {
    cancel();  // a press whose release never came
    state = State::pressed;
    pressPosition = position = e.position;
}

bool DragGesture::mouseDrag(const MouseEvent& e) {
    if (! isPressed())
        return false;
    position = e.position;
    if (pressPosition.getDistanceFrom(position) >= dragDistance)
        state = State::dragging;
    return isDragging();
}

void DragGesture::mouseUp(const MouseEvent& e) {
    if (! isPressed())
        return;
    position = e.position;
    end(isDragging() ? End::commit : End::click);
}

bool DragGesture::keyPressed(const KeyPress& key) {
    // With Shift or Cmd held too, as a drag may have them
    if (! isPressed() || ! key.isKeyCode(KeyPress::escapeKey))
        return false;
    cancel();
    return true;
}

void DragGesture::cancel() {
    if (isPressed())
        end(End::cancel);
}

void DragGesture::end(End how) {
    // Over before the owner hears of it: what the owner then does can't end the press again
    state = State::idle;
    if (onEnd != nullptr)
        onEnd(how);
}

}  // namespace MoTool
