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

/** The mouse on one component, by the calls JUCE makes of its handlers: with the left button unless said. */
struct Mouse
{
    Component& target;

    void press(Point<float> at, ModifierKeys mods = ModifierKeys::leftButtonModifier, int clicks = 1) const {
        target.mouseDown(mouseEventFor(target, at, at, mods, clicks));
    }
    void drag(Point<float> from, Point<float> to, ModifierKeys mods = ModifierKeys::leftButtonModifier) const {
        target.mouseDrag(mouseEventFor(target, to, from, mods));
    }
    void release(Point<float> from, Point<float> to, ModifierKeys mods = ModifierKeys::leftButtonModifier,
                 int clicks = 1) const {
        target.mouseUp(mouseEventFor(target, to, from, mods, clicks));
    }
    void click(Point<float> at, ModifierKeys mods = ModifierKeys::leftButtonModifier) const {
        press(at, mods);
        release(at, at, mods);
    }
    /** A click that JUCE counts as one of a run: made soon after the click before it and within 8 px of it,
        whatever the two are on. JUCE tells of each as of a double-click, and counts to four and no further. */
    void clickAgain(Point<float> at, int clicks, ModifierKeys mods = ModifierKeys::leftButtonModifier) const {
        press(at, mods, clicks);
        release(at, at, mods, clicks);
        target.mouseDoubleClick(mouseEventFor(target, at, at, mods, clicks));
    }
    void doubleClick(Point<float> at, ModifierKeys mods = ModifierKeys::leftButtonModifier) const {
        click(at, mods);
        clickAgain(at, 2, mods);
    }
    /** A whole drag, let go where it ends. */
    void dragTo(Point<float> from, Point<float> to, ModifierKeys mods = ModifierKeys::leftButtonModifier) const {
        press(from, mods);
        drag(from, to, mods);
        release(from, to, mods);
    }
    void dragBy(Point<float> from, Point<float> by, ModifierKeys mods = ModifierKeys::leftButtonModifier) const {
        dragTo(from, from + by, mods);
    }
};

inline Image snapshotOf(Component& c) { return c.createComponentSnapshot(c.getLocalBounds(), true, 1.0f); }

/** Whether two images differ anywhere in `area`. */
inline bool differIn(const Image& a, const Image& b, Rectangle<int> area) {
    for (int y = area.getY(); y < area.getBottom(); ++y)
        for (int x = area.getX(); x < area.getRight(); ++x)
            if (a.getPixelAt(x, y) != b.getPixelAt(x, y))
                return true;
    return false;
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

/** Whether clicks reach a window on the desktop at all, which one behind another may not get. Asked of a
    stand-in laid over the window for one click, so that a click a test is about can fail. */
inline bool windowGetsClicks(Component& window, int64 timeMs) {
    struct StandIn : Component
    {
        void mouseDown(const MouseEvent&) override { ++presses; }
        int presses = 0;
    } standIn;
    standIn.setMouseClickGrabsKeyboardFocus(false);
    window.addAndMakeVisible(standIn);
    standIn.setBounds(window.getLocalBounds());
    clickThroughWindow(window, window.getLocalBounds().getCentre(), timeMs);
    return standIn.presses > 0;
}

}  // namespace MoTool::Tests
