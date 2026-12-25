#include <JuceHeader.h>

#include "ComponentTestHelpers.h"
#include "DragGesture.h"

#include <memory>
#include <utility>
#include <vector>

namespace MoTool::Tests {

//==============================================================================
/** A press that may become a drag, by the mouse events and key presses of a component: when it is a drag,
    how far the pointer is, and that it ends once, as a click, a commit or a cancel. */
class DragGestureTests : public juce::UnitTest
{
public:
    DragGestureTests() : UnitTest("DragGesture", "MoTool") {}

    using End = DragGesture::End;
    using Ends = std::vector<End>;

    void runTest() override {
        Component component;
        const Point<float> press {100.0f, 50.0f};
        const ModifierKeys left {ModifierKeys::leftButtonModifier};
        const auto at = [&](Point<float> pointer, ModifierKeys mods) {
            return mouseEventFor(component, pointer, press, mods);
        };
        const KeyPress esc {KeyPress::escapeKey};

        std::vector<End> ends;
        DragGesture gesture;
        gesture.onEnd = [&](End how) {
            expect(! gesture.isPressed() && ! gesture.isDragging(), "the press is over when its end is told");
            ends.push_back(how);
        };
        const auto ended = [&] {
            const auto told = ends;
            ends.clear();
            return told;
        };

        beginTest("A press let go where it went down is a click");
        {
            expect(! gesture.isPressed() && ! gesture.isDragging());
            gesture.mouseDown(at(press, left));
            expect(gesture.isPressed() && ! gesture.isDragging());
            expect(gesture.getPressPosition() == press && gesture.getPosition() == press);
            expect(gesture.getOffset() == Point<float>());
            expect(ended().empty(), "nothing has ended yet");
            gesture.mouseUp(at(press, {}));
            expect(ended() == Ends {End::click});
            expect(! gesture.isPressed());
        }

        beginTest("A press becomes a drag when the pointer is first dragDistance from it, and stays one");
        {
            expectEquals(DragGesture::dragDistance, 4.0f);
            gesture.mouseDown(at(press, left));
            expect(! gesture.mouseDrag(at(press + Point<float>(3.5f, 0.0f), left)), "a tremble is no drag");
            expect(! gesture.mouseDrag(at(press + Point<float>(-2.0f, 3.0f), left)), "nor is one in two directions");
            expect(gesture.isPressed() && ! gesture.isDragging());
            expect(gesture.getOffset() == Point<float>(-2.0f, 3.0f), "the offset follows the pointer all the same");
            gesture.mouseUp(at(press + Point<float>(1.0f, 1.0f), {}));
            expect(ended() == Ends {End::click}, "let go, it was a click");

            gesture.mouseDown(at(press, left));
            expect(gesture.mouseDrag(at(press + Point<float>(4.0f, 0.0f), left)), "at the distance it is a drag");
            expect(gesture.isDragging() && gesture.isPressed());
            expect(gesture.mouseDrag(at(press + Point<float>(1.0f, 0.0f), left)), "and stays one near the press again");
            expect(gesture.getOffset() == Point<float>(1.0f, 0.0f));
            expect(gesture.mouseDrag(at(press, left)), "and on it");
            expect(gesture.mouseDrag(at({60.0f, 95.0f}, left)));
            expect(gesture.getPressPosition() == press && gesture.getPosition() == Point<float>(60.0f, 95.0f));
            expect(gesture.getOffset() == Point<float>(-40.0f, 45.0f), "from the press to the pointer");
            expect(ended().empty());
            gesture.mouseUp(at({58.0f, 96.0f}, {}));
            expect(ended() == Ends {End::commit}, "let go, a drag is committed");
            expect(gesture.getPosition() == Point<float>(58.0f, 96.0f) && gesture.getPressPosition() == press,
                   "where it was let go, for whoever hears of the end");
            expect(! gesture.isPressed() && ! gesture.isDragging());

            // The distance is the straight one: three across and three down is more than four
            gesture.mouseDown(at(press, left));
            expect(gesture.mouseDrag(at(press + Point<float>(3.0f, 3.0f), left)));
            gesture.mouseUp(at(press + Point<float>(3.0f, 3.0f), {}));
            expect(ended() == Ends {End::commit});
        }

        beginTest("Esc gives up the press that is down, a drag or not, and what follows does nothing");
        {
            expect(! gesture.keyPressed(esc), "with no press down, Esc is for somebody else");
            expect(ended().empty());

            gesture.mouseDown(at(press, left));
            expect(! gesture.keyPressed(KeyPress(KeyPress::spaceKey)) && ! gesture.keyPressed(KeyPress(KeyPress::deleteKey)),
                   "other keys are not taken");
            expect(gesture.isPressed());
            expect(gesture.mouseDrag(at({140.0f, 50.0f}, left)));
            expect(gesture.keyPressed(esc), "the key is taken");
            expect(ended() == Ends {End::cancel});
            expect(! gesture.isPressed() && ! gesture.isDragging());
            expect(! gesture.mouseDrag(at({160.0f, 50.0f}, left)), "the moves that follow are no drag");
            expect(gesture.getPosition() == Point<float>(140.0f, 50.0f), "and move nothing");
            gesture.mouseUp(at({160.0f, 50.0f}, {}));
            expect(ended().empty(), "nor does the release end anything again");
            expect(! gesture.keyPressed(esc), "a second Esc is not taken");

            gesture.mouseDown(at(press, left));
            expect(gesture.keyPressed(esc), "a press that is no drag yet is given up too");
            expect(ended() == Ends {End::cancel});
            gesture.mouseUp(at(press, {}));
            expect(ended().empty(), "and its release is no click");

            gesture.mouseDown(at(press, left));
            expect(gesture.keyPressed(KeyPress(KeyPress::escapeKey, ModifierKeys::shiftModifier, 0)),
                   "Esc with Shift held, as while a drag adds to a selection");
            expect(ended() == Ends {End::cancel});
        }

        beginTest("A press that was lost ends as a cancel: by the next press, or when its owner says so");
        {
            gesture.mouseDown(at(press, left));
            expect(gesture.mouseDrag(at({140.0f, 50.0f}, left)));
            // No release came
            const Point<float> next {20.0f, 20.0f};
            gesture.mouseDown(mouseEventFor(component, next, next, left));
            expect(ended() == Ends {End::cancel}, "the press before is given up");
            expect(gesture.isPressed() && ! gesture.isDragging(), "and a new one is down, no drag yet");
            expect(gesture.getPressPosition() == next && gesture.getOffset() == Point<float>());
            gesture.mouseUp(mouseEventFor(component, next, next, {}));
            expect(ended() == Ends {End::click});

            gesture.cancel();
            expect(ended().empty(), "with no press down there is nothing to give up");
            gesture.mouseDown(at(press, left));
            gesture.cancel();
            expect(ended() == Ends {End::cancel});
            expect(! gesture.isPressed());
            gesture.cancel();
            gesture.mouseUp(at(press, {}));
            expect(ended().empty(), "once");
        }

        beginTest("A gesture that goes while a button is down ends its press as a cancel");
        {
            std::vector<End> told;
            auto leaving = std::make_unique<DragGesture>();
            leaving->onEnd = [&](End how) { told.push_back(how); };
            leaving->mouseDown(at(press, left));
            leaving->mouseDrag(at({140.0f, 50.0f}, left));
            leaving.reset();
            expect(told == Ends {End::cancel});

            told.clear();
            leaving = std::make_unique<DragGesture>();
            leaving->onEnd = [&](End how) { told.push_back(how); };
            leaving->mouseDown(at(press, left));
            leaving->mouseUp(at(press, {}));
            leaving.reset();
            expect(told == Ends {End::click}, "one with no button down has nothing to end");
        }

        beginTest("An end is told once, whatever its owner does when it hears of it");
        {
            std::vector<End> told;
            DragGesture reentered;
            reentered.onEnd = [&](End how) {
                told.push_back(how);
                reentered.cancel();
                reentered.mouseUp(at(press, {}));
            };
            reentered.mouseDown(at(press, left));
            reentered.mouseUp(at(press, {}));
            expect(told == Ends {End::click});

            // A press begun from the end of the one before is a press of its own
            told.clear();
            bool again = true;
            reentered.onEnd = [&](End how) {
                told.push_back(how);
                if (std::exchange(again, false))
                    reentered.mouseDown(at(press, left));
            };
            reentered.mouseDown(at(press, left));
            reentered.keyPressed(esc);
            expect(told == Ends {End::cancel} && reentered.isPressed());
            reentered.mouseUp(at(press, {}));
            expect(told == Ends {End::cancel, End::click});
        }

        beginTest("Without a listener, and without a press, the events do nothing");
        {
            DragGesture quiet;
            expect(! quiet.mouseDrag(at({140.0f, 50.0f}, left)));
            quiet.mouseUp(at({140.0f, 50.0f}, {}));
            expect(! quiet.isPressed() && quiet.getOffset() == Point<float>());
            quiet.mouseDown(at(press, left));
            expect(quiet.mouseDrag(at({140.0f, 50.0f}, left)));
            quiet.mouseUp(at({140.0f, 50.0f}, {}));
            expect(! quiet.isPressed() && quiet.getOffset() == Point<float>(40.0f, 0.0f));
        }
    }
};

static DragGestureTests dragGestureTests;

}  // namespace MoTool::Tests
