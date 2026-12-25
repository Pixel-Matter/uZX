#pragma once

#include <JuceHeader.h>

namespace MoTool::Tests {

//==============================================================================
/** Finding the parts of a component, and the mouse events to give them. */

/** The first direct child of `parent` that is a T, or nullptr. A view's own ruler, playhead and scroll bar
    are its direct children; those of a panel in it are not. */
template <typename T>
T* findChild(Component& parent) {
    for (auto* child : parent.getChildren())
        if (auto* c = dynamic_cast<T*>(child))
            return c;
    return nullptr;
}

/** The first T anywhere under `parent`, a child before its own children, or nullptr. */
template <typename T>
T* findDescendant(Component& parent) {
    for (auto* child : parent.getChildren()) {
        if (auto* c = dynamic_cast<T*>(child))
            return c;
        if (auto* c = findDescendant<T>(*child))
            return c;
    }
    return nullptr;
}

/** How many Ts there are anywhere under `parent`. */
template <typename T>
int countDescendants(Component& parent) {
    int count = 0;
    for (auto* child : parent.getChildren())
        count += (dynamic_cast<T*>(child) != nullptr ? 1 : 0) + countDescendants<T>(*child);
    return count;
}

/** The event to call one of `c`'s mouse handlers with: the mouse at `pos` after a press at `downPos`, both in
    c's coordinates, with `mods` held. `clicks` is 2 for the second press of a double-click, and for all that
    follows it up to the release. */
inline MouseEvent mouseEventFor(Component& c, Point<float> pos = {10.0f, 10.0f}, Point<float> downPos = {10.0f, 10.0f},
                                ModifierKeys mods = {}, int clicks = 1) {
    const auto now = Time::getCurrentTime();
    return {Desktop::getInstance().getMainMouseSource(), pos, mods,
            MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation,
            MouseInputSource::defaultRotation, MouseInputSource::defaultTiltX, MouseInputSource::defaultTiltY,
            &c, &c, now, downPos, now, clicks, pos != downPos};
}

inline MouseWheelDetails wheel(float deltaX, float deltaY) {
    MouseWheelDetails w {};
    w.deltaX = deltaX;
    w.deltaY = deltaY;
    return w;
}

/** The mouse at `pos` with `buttons` down, as the system tells the window: where it lands is JUCE's to
    find. `pos` is in `window`, which is on the desktop. */
inline void mouseThroughWindow(Component& window, Point<int> pos, ModifierKeys buttons, int64 timeMs) {
    if (auto* peer = window.getPeer())
        peer->handleMouseEvent(MouseInputSource::InputSourceType::mouse, pos.toFloat(), buttons,
                               MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation, timeMs);
}

/** A left click through the window. A second one at the same place and `timeMs` is a double-click. */
inline void clickThroughWindow(Component& window, Point<int> pos, int64 timeMs) {
    mouseThroughWindow(window, pos, ModifierKeys::leftButtonModifier, timeMs);
    mouseThroughWindow(window, pos, {}, timeMs);
}

}  // namespace MoTool::Tests
