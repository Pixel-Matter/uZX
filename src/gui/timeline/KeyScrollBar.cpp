#include "KeyScrollBar.h"

#include "NoteEditorComponent.h"

namespace MoTool {

KeyScrollBar::KeyScrollBar(NoteEditorComponent& e) : ScrollBar(true), editor(e) {
    setAutoHide(false);
    setRangeLimits(0.0, MidiPitchAxis::numKeys, dontSendNotification);
    addListener(this);
    editor.onShownKeysChange = [this] { updateRange(); };
    updateRange();
}

KeyScrollBar::~KeyScrollBar() {
    editor.onShownKeysChange = nullptr;
    removeListener(this);
}

void KeyScrollBar::updateRange() {
    // The bar counts keys from the top one down, and the axis from the lowest up
    const auto shown = editor.getPitchAxis().getKeyRange();
    setCurrentRange(MidiPitchAxis::numKeys - shown.getEnd(), shown.getLength(), dontSendNotification);
}

void KeyScrollBar::scrollBarMoved(ScrollBar*, double newRangeStart) {
    editor.scrollKeysTo(MidiPitchAxis::numKeys - newRangeStart - getCurrentRangeSize());
}

void KeyScrollBar::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    editor.mouseWheelMove(e.getEventRelativeTo(&editor), wheel);
}

}  // namespace MoTool
