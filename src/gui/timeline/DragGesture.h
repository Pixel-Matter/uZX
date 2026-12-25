#pragma once

#include <JuceHeader.h>

#include <functional>

namespace MoTool {

//==============================================================================
/**
    One press of a mouse button on a component, from the button going down to the press's end: whether it
    became a drag, how far the pointer is from where the button went down, and how the press ended. The
    mechanics of a gesture, in the component's pixels. What was pressed, and what a drag does to it, is its
    owner's: the owner gives it the component's mouse events and key presses, and hears the end.

    A press becomes a drag when the pointer is first dragDistance from where the button went down, and is one
    from then on, wherever the pointer goes. It ends once, in one of three ways:

    - click: the button was let go, and the press never became a drag.
    - commit: the button was let go after a drag.
    - cancel: the press was given up. By Esc, which keyPressed() takes while a button is down. By a press
      that was lost: its release never came and the next press begins, or its owner says so with cancel().
      And when the gesture goes, as with its component, while a button is down.

    What follows an end that was no release, as the moves and the release after an Esc, is no press's and
    does nothing.
*/
class DragGesture
{
public:
    DragGesture() = default;
    ~DragGesture();

    /** How a press ended. */
    enum class End
    {
        click,
        commit,
        cancel
    };

    /** Called once for each press, when it ends. The press is over by then: isPressed() is false, and the
        positions are those of its end. Also called from the destructor, for a press that was down: the
        owner declares the gesture after what the callback uses, or cancels it before those go. */
    std::function<void(End)> onEnd;

    /** A press begins where the event is. One that is still down was lost, and ends as a cancel first. */
    void mouseDown(const MouseEvent& e);
    /** The pointer moved with the button down. True if the press is a drag, now or since an earlier move. */
    bool mouseDrag(const MouseEvent& e);
    /** The button was let go: the press ends as a click, or as a commit if it was a drag. */
    void mouseUp(const MouseEvent& e);
    /** Esc gives up the press that is down. True if the key did that, and is not for anything else. */
    bool keyPressed(const KeyPress& key);
    /** Gives up the press that is down, if one is: it ends as a cancel. */
    void cancel();

    /** Whether a button is down in a press that has not ended. */
    bool isPressed() const noexcept { return state != State::idle; }
    /** Whether that press has become a drag. */
    bool isDragging() const noexcept { return state == State::dragging; }

    /** Where the button went down, and where the pointer was last, in the component: of the press that is
        down, or of the last one. */
    Point<float> getPressPosition() const noexcept { return pressPosition; }
    Point<float> getPosition() const noexcept { return position; }
    /** How far the pointer is from where the button went down. */
    Point<float> getOffset() const noexcept { return position - pressPosition; }

    /** How far the pointer goes from the press before the press is a drag, in px: a hand's tremble in a
        click is less. */
    static constexpr float dragDistance = 4.0f;

private:
    enum class State
    {
        idle,
        pressed,
        dragging
    };

    void end(End how);

    State state = State::idle;
    Point<float> pressPosition, position;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DragGesture)
};

}  // namespace MoTool
