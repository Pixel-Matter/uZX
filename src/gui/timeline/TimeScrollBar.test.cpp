#include <JuceHeader.h>

#include "TimeScrollBar.h"
#include "Ruler.h"
#include "TimelineGrid.h"
#include "../../util/TestHelpers.h"

namespace MoTool::Tests {

using namespace tracktion::literals;

//==============================================================================
/** The scroll bar of a second time view of the edit, as the clip editor's: on a zoom of its own, 800 pixels
    over the two seconds from 4 s, under that view's ruler, while the arrangement shows five seconds from 1 s.
    The bar of the arrangement itself is in the EditComponent tests. */
class TimeScrollBarTests : public juce::UnitTest
{
public:
    TimeScrollBarTests() : UnitTest("TimeScrollBar", "MoTool") {}

    void runTest() override {
        auto& engine = *te::Engine::getEngines()[0];
        auto edit = te::Edit::createSingleTrackEdit(engine);
        auto* track = te::getAudioTracks(*edit)[0];
        track->insertMIDIClip({0_tp, 10_tp}, nullptr);
        auto& transport = edit->getTransport();
        transport.setPosition(5_tp);  // in both views

        te::SelectionManager selection(engine);
        EditViewState view(*edit, selection);
        view.zoom.setViewWidthPx(1000);
        view.zoom.setRange({1_tp, 6_tp});
        ZoomViewState second {*edit, ValueTree(IDs::ZOOMVIEWSTATE)};
        second.setViewWidthPx(800);
        second.setRange({4_tp, 6_tp});
        TimelineGrid grid(view, second);
        RulerComponent ruler(*edit, view, grid);
        ruler.setBounds(0, 0, 800, 24);
        TimeScrollBar bar(*edit, second, ruler);
        bar.setBounds(0, 24, 800, 12);

        beginTest("It shows where its view is in the project from the start, and stays when all of it is in view");
        expectEquals(bar.getMaximumRangeLimit(), 10.0);
        expectWithinAbsoluteError(bar.getCurrentRangeStart(), 4.0, 1e-9);
        expectWithinAbsoluteError(bar.getCurrentRangeSize(), 2.0, 1e-9);
        bar.setVisible(true);
        second.setRange({0_tp, 10_tp});
        expect(bar.isVisible(), "a bar that hid would give its height to what is above it");
        second.setRange({4_tp, 6_tp});

        beginTest("Moved, it scrolls its own view, and leaves the arrangement's");
        bar.setCurrentRangeStart(3.0, sendNotificationSync);
        expectWithinAbsoluteError(second.getStart().inSeconds(), 3.0, 1e-9);
        expectWithinAbsoluteError(second.getViewSpan().inSeconds(), 2.0, 1e-9);
        expect(view.zoom.getStart() == 1_tp);

        beginTest("It follows its own view, and not the arrangement's");
        second.setStart(5_tp);
        expectWithinAbsoluteError(bar.getCurrentRangeStart(), 5.0, 1e-9);
        view.zoom.setStart(2_tp);
        expectWithinAbsoluteError(bar.getCurrentRangeStart(), 5.0, 1e-9);
        second.setStart(9_tp);
        expectWithinAbsoluteError(bar.getMaximumRangeLimit(), 11.0, 1e-9, "a view past the project's end is all on the bar");
        second.setStart(4_tp);
        expectEquals(bar.getMaximumRangeLimit(), 10.0);

        beginTest("It spans the project as clips come, stretch and go");
        auto late = track->insertMIDIClip({20_tp, 30_tp}, nullptr);
        TestHelpers::flushMessageQueue();
        expectEquals(bar.getMaximumRangeLimit(), 30.0);
        late->setLength(15_td, true);
        TestHelpers::flushMessageQueue();
        expectEquals(bar.getMaximumRangeLimit(), 35.0);
        late->removeFromParent();
        TestHelpers::flushMessageQueue();
        expectEquals(bar.getMaximumRangeLimit(), 10.0);

        beginTest("Wheel and pinch over it act as on its view's ruler");
        const auto arrangementScale = view.zoom.getTimePerPixel();
        bar.mouseWheelMove(mouseAt(bar, {400.0f, 6.0f}, {}), wheel(-0.5f));
        expectGreaterThan(second.getStart().inSeconds(), 4.0, "the wheel scrolls the view");
        expectGreaterThan(bar.getCurrentRangeStart(), 4.0, "and the bar with it");
        second.setRange({4_tp, 6_tp});
        bar.mouseMagnify(mouseAt(bar, {400.0f, 6.0f}, {}), 2.0f);
        expectWithinAbsoluteError(second.getViewSpan().inSeconds(), 1.0, 1e-9, "a pinch zooms the view");
        expectWithinAbsoluteError(second.xToTime(400).inSeconds(), 5.0, 1e-6, "around the pointer, which is at the ruler's x");
        expect(view.zoom.getStart() == 2_tp && view.zoom.getTimePerPixel() == arrangementScale, "the arrangement stays");

        beginTest("A press on it holds its view: while stopped the view stays when the playhead is moved out of it");
        second.setRange({4_tp, 6_tp});  // the thumb is over pixels 320 to 480
        const ModifierKeys left {ModifierKeys::leftButtonModifier};
        bar.mouseDown(mouseAt(bar, {400.0f, 6.0f}, left));
        transport.setPosition(9_tp);
        expect(second.getStart() == 4_tp, "held");
        bar.mouseUp(mouseAt(bar, {400.0f, 6.0f}, {}));
        transport.setPosition(8_tp);
        expect(second.getRange().contains(8_tp), "released, it goes to a stopped playhead again");
    }

private:
    /** An event at `pos` of a press at the same place. */
    static MouseEvent mouseAt(Component& c, Point<float> pos, ModifierKeys mods) {
        const auto now = Time::getCurrentTime();
        return {Desktop::getInstance().getMainMouseSource(), pos, mods,
                MouseInputSource::defaultPressure, MouseInputSource::defaultOrientation,
                MouseInputSource::defaultRotation, MouseInputSource::defaultTiltX, MouseInputSource::defaultTiltY,
                &c, &c, now, pos, now, 1, false};
    }

    static MouseWheelDetails wheel(float deltaY) {
        MouseWheelDetails w {};
        w.deltaY = deltaY;
        return w;
    }
};

static TimeScrollBarTests timeScrollBarTests;

}  // namespace MoTool::Tests
