#include "Ruler.h"

#include <JuceHeader.h>

#include "../../controllers/PlayWholeEdit.h"
#include "../../models/EditUtilities.h"

namespace MoTool::Tests {

using namespace tracktion::literals;

namespace {

/** An event at (x, y) of a press at (downX, y), with the left button unless `mods` says otherwise. */
MouseEvent mouseAt(Component& c, float x, float y, float downX, int clicks = 1,
                   ModifierKeys mods = ModifierKeys::leftButtonModifier) {
    const auto now = Time::getCurrentTime();
    return {Desktop::getInstance().getMainMouseSource(),
            {x, y},
            mods,
            MouseInputSource::defaultPressure,
            MouseInputSource::defaultOrientation,
            MouseInputSource::defaultRotation,
            MouseInputSource::defaultTiltX,
            MouseInputSource::defaultTiltY,
            &c,
            &c,
            now,
            {downX, y},
            now,
            clicks,
            ! juce::approximatelyEqual(x, downX)};
}

}  // namespace

class RulerLoopDragTests : public juce::UnitTest
{
public:
    RulerLoopDragTests() : UnitTest("RulerLoopDrag", "MoTool") {}

    void runTest() override {
        using Drag = RulerComponent::LoopDrag;
        const te::TimeRange loop{2_tp, 4_tp};
        const auto drag = [&](Drag d, te::TimePosition from, te::TimePosition to) {
            return RulerComponent::draggedLoop(d, loop, from, to);
        };

        beginTest("A drag on an empty part of the strip makes a range either way");
        expect(drag(Drag::create, 5_tp, 7_tp) == te::TimeRange(5_tp, 7_tp));
        expect(drag(Drag::create, 7_tp, 5_tp) == te::TimeRange(5_tp, 7_tp));

        beginTest("An edge moves alone, and crossing the other edge swaps them");
        expect(drag(Drag::start, 2_tp, 1_tp) == te::TimeRange(1_tp, 4_tp));
        expect(drag(Drag::end, 4_tp, 6_tp) == te::TimeRange(2_tp, 6_tp));
        expect(drag(Drag::start, 2_tp, 5_tp) == te::TimeRange(4_tp, 5_tp));

        beginTest("The range moves whole and stops at zero");
        expect(drag(Drag::move, 3_tp, 4_tp) == te::TimeRange(3_tp, 5_tp));
        expect(drag(Drag::move, 3_tp, 0_tp) == te::TimeRange(0_tp, 2_tp));

        // In a strip 800 pixels wide
        const auto at = [](float x, float x1, float x2, bool wholeProject = false) {
            return RulerComponent::loopDragAt(x, x1, x2, 800.0f, wholeProject);
        };

        beginTest("A drag inside a range moves it only while both its ends are in view");
        expect(at(300, 200, 400) == Drag::move);
        expect(at(300, 0, 800) == Drag::move, "a range that just fills the view");
        expect(at(300, -0.3f, 800.3f) == Drag::move, "give or take rounding");
        expect(at(300, -50, 400) == Drag::create, "its start is out of view");
        expect(at(300, 200, 900) == Drag::create, "its end is out of view");
        expect(at(300, -5000, 5000) == Drag::create, "zoomed in on a part of it");
        expect(at(600, 200, 400) == Drag::create, "outside it");

        beginTest("A drag on a range that is the whole project draws a new one");
        expect(at(300, 0, 800, true) == Drag::create, "zoomed to the project");
        expect(at(300, 0, 500, true) == Drag::create, "zoomed out past its end");

        beginTest("An edge is grabbed within a few pixels of it, whatever the range");
        expect(at(203, 200, 400) == Drag::start);
        expect(at(397, -50, 400) == Drag::end);
        expect(at(3, 0, 800, true) == Drag::start);
    }
};

static RulerLoopDragTests rulerLoopDragTests;

//==============================================================================
/** The loop strip under the mouse: a ruler 800 pixels wide over a project that ends off the grid. */
class RulerLoopStripTests : public juce::UnitTest
{
public:
    RulerLoopStripTests() : UnitTest("RulerLoopStrip", "MoTool") {}

    void runTest() override {
        auto& engine = *te::Engine::getEngines()[0];
        auto edit = te::Edit::createSingleTrackEdit(engine);
        edit->tempoSequence.getTempo(0)->setBpm(120.0);
        Helpers::setProjectFps(*edit, 50.0);
        const auto projectEnd = te::TimePosition::fromSeconds(7.913);
        te::getAudioTracks(*edit)[0]->insertMIDIClip({0_tp, projectEnd}, nullptr);

        te::SelectionManager selection(engine);
        EditViewState view(*edit, selection);
        view.zoom.setViewWidthPx(800);
        TimelineGrid grid(view);
        RulerComponent ruler(*edit, view, grid);
        ruler.setBounds(0, 0, 800, 24);

        auto& transport = edit->getTransport();
        const auto setUp = [&](te::TimeRange loop, te::TimeRange inView) {
            transport.setLoopRange(loop);
            transport.looping = false;
            view.zoom.setRange(inView);
        };
        const auto loopIs = [&](double start, double end) {
            const auto loop = transport.getLoopRange();
            return std::abs(loop.getStart().inSeconds() - start) < 1.0e-6
                   && std::abs(loop.getEnd().inSeconds() - end) < 1.0e-6;
        };
        const float strip = 18.0f, upperHalf = 6.0f;
        const te::TimeRange wholeProject{0_tp, projectEnd};

        beginTest("A double-click on the strip loops what is in view, between grid lines");
        setUp(wholeProject, {2_tp, 4_tp});
        ruler.mouseDoubleClick(mouseAt(ruler, 400, strip, 400, 2));
        expect(loopIs(2.0, 4.0), "grid lines on the view's borders are in view");
        expect(transport.looping);

        setUp(wholeProject, {te::TimePosition::fromSeconds(2.013), te::TimePosition::fromSeconds(3.987)});
        ruler.mouseDoubleClick(mouseAt(ruler, 400, strip, 400, 2));
        {
            const auto loop = transport.getLoopRange(), inView = view.zoom.getRange();
            expect(loop.getStart() >= inView.getStart() && loop.getEnd() <= inView.getEnd() && !loop.isEmpty());
            expect(grid.snapTimeToVisibleGrid(loop.getStart()) == loop.getStart());
            expect(grid.snapTimeToVisibleGrid(loop.getEnd()) == loop.getEnd());
        }

        beginTest("With the project's end in view the loop runs to it, though it is off the grid");
        setUp({2_tp, 4_tp}, wholeProject);
        ruler.mouseDoubleClick(mouseAt(ruler, 700, strip, 700, 2));  // beside the range
        expect(PlayWholeEdit::isWholeEdit(transport.getLoopRange(), projectEnd), "zoomed to the project: all of it");
        expect(transport.looping);

        setUp({2_tp, 4_tp}, {5_tp, 9_tp});
        ruler.mouseDoubleClick(mouseAt(ruler, 400, strip, 400, 2));
        expect(loopIs(5.0, 7.913));

        setUp({2_tp, 4_tp}, {8_tp, 9_tp});
        ruler.mouseDoubleClick(mouseAt(ruler, 400, strip, 400, 2));
        expect(loopIs(2.0, 4.0) && !transport.looping, "nothing of the project is in view");

        beginTest("A double-click on a range that could be moved, on an edge or in the upper half changes nothing");
        setUp({2_tp, 4_tp}, {0_tp, 8_tp});  // 100 pixels a second: the range spans 200 to 400
        ruler.mouseDoubleClick(mouseAt(ruler, 300, strip, 300, 2));
        ruler.mouseDoubleClick(mouseAt(ruler, 200, strip, 200, 2));
        ruler.mouseDoubleClick(mouseAt(ruler, 600, upperHalf, 600, 2));
        expect(loopIs(2.0, 4.0) && !transport.looping);

        beginTest("Drawing a range turns looping on; moving one doesn't");
        const auto drag = [&](float from, float to) {
            ruler.mouseDown(mouseAt(ruler, from, strip, from));
            ruler.mouseDrag(mouseAt(ruler, to, strip, from));
            ruler.mouseUp(mouseAt(ruler, to, strip, from));
        };
        drag(300, 350);
        expect(loopIs(2.5, 4.5) && !transport.looping);
        drag(500, 600);
        expect(loopIs(5.0, 6.0) && transport.looping);

        beginTest("Clear Loop in the menu puts the range back over the whole project and turns looping off");
        const auto clearLoop = [&] {
            const auto menu = ruler.createMenu();
            for (PopupMenu::MenuItemIterator items(menu); items.next();)
                if (items.getItem().text == "Clear Loop")
                    return items.getItem();
            return PopupMenu::Item();
        };
        expect(clearLoop().isEnabled, "a range is set and looped");
        clearLoop().action();
        expect(PlayWholeEdit::isWholeEdit(transport.getLoopRange(), projectEnd) && !transport.looping);
        expect(!clearLoop().isEnabled, "nothing left to clear");
        transport.looping = true;
        expect(clearLoop().isEnabled, "the whole project, looped");
    }
};

static RulerLoopStripTests rulerLoopStripTests;

//==============================================================================
/** The ruler of a second time view of the edit, as the clip editor's: on the grid of a zoom of its own, 800
    pixels over the four seconds from 2 s, while the arrangement shows the ten seconds from 10 s. */
class RulerSecondViewTests : public juce::UnitTest
{
public:
    RulerSecondViewTests() : UnitTest("RulerSecondView", "MoTool") {}

    void runTest() override {
        auto& engine = *te::Engine::getEngines()[0];
        auto edit = te::Edit::createSingleTrackEdit(engine);
        edit->tempoSequence.getTempo(0)->setBpm(120.0);  // a beat each half second, 100 pixels
        Helpers::setProjectFps(*edit, 50.0);
        te::getAudioTracks(*edit)[0]->insertMIDIClip({0_tp, 30_tp}, nullptr);

        te::SelectionManager selection(engine);
        EditViewState view(*edit, selection);
        view.zoom.setViewWidthPx(1000);
        ZoomViewState second {*edit, ValueTree(IDs::ZOOMVIEWSTATE)};
        second.setViewWidthPx(800);
        TimelineGrid grid(view, second);
        RulerComponent ruler(*edit, view, grid);
        ruler.setBounds(0, 0, 800, 24);

        auto& transport = edit->getTransport();
        const auto setUp = [&] {
            view.zoom.setRange({10_tp, 20_tp});
            second.setRange({2_tp, 6_tp});
        };
        setUp();
        const auto arrangementStart = view.zoom.getStart();
        const auto arrangementScale = view.zoom.getTimePerPixel();
        const auto arrangementStays = [&] {
            return view.zoom.getStart() == arrangementStart && view.zoom.getTimePerPixel() == arrangementScale;
        };
        const auto loopIs = [&](double start, double end) {
            const auto loop = transport.getLoopRange();
            return std::abs(loop.getStart().inSeconds() - start) < 1.0e-6
                   && std::abs(loop.getEnd().inSeconds() - end) < 1.0e-6;
        };
        const auto wheel = [](float deltaY) {
            MouseWheelDetails w {};
            w.deltaY = deltaY;
            return w;
        };
        const float strip = 18.0f, upperHalf = 6.0f;
        const ModifierKeys none, cmd {ModifierKeys::commandModifier}, right {ModifierKeys::rightButtonModifier};

        beginTest("Wheel, pinch and a drag over it scroll and zoom its own view, and leave the arrangement's");
        ruler.mouseWheelMove(mouseAt(ruler, 400, upperHalf, 400, 1, none), wheel(-0.5f));
        expectGreaterThan(second.getStart().inSeconds(), 2.0, "the wheel scrolls");
        expect(arrangementStays());

        setUp();
        ruler.mouseWheelMove(mouseAt(ruler, 400, upperHalf, 400, 1, cmd), wheel(0.1f));
        expectLessThan(second.getTimePerPixel().inSeconds(), 0.005, "with Cmd it zooms in");
        expectWithinAbsoluteError(second.xToTime(400).inSeconds(), 4.0, 1.0e-6, "around the pointer");
        expect(arrangementStays());

        setUp();
        ruler.mouseMagnify(mouseAt(ruler, 400, upperHalf, 400, 1, none), 2.0f);
        expectWithinAbsoluteError(second.getTimePerPixel().inSeconds(), 0.0025, 1.0e-9, "a pinch zooms");
        expectWithinAbsoluteError(second.xToTime(400).inSeconds(), 4.0, 1.0e-6, "around the pointer");
        expect(arrangementStays());

        setUp();
        ruler.mouseDown(mouseAt(ruler, 400, upperHalf, 400));
        ruler.mouseDrag(mouseAt(ruler, 300, upperHalf, 400));
        ruler.mouseUp(mouseAt(ruler, 300, upperHalf, 400));
        expectWithinAbsoluteError(second.getStart().inSeconds(), 2.5, 1.0e-6, "a drag left by 100 pixels scrolls half a second on");
        expect(arrangementStays());

        beginTest("Its loop strip shows and takes the loop range where its own zoom has it");
        setUp();
        transport.setLoopRange({3_tp, 4_tp});  // pixels 200 to 400 here; out of the arrangement's view
        transport.looping = false;
        {
            // Three pixels after a beat's tick, so on no tick, and clear of the triangles at the range's ends
            const auto image = ruler.createComponentSnapshot(ruler.getLocalBounds(), false, 1.0f);
            expect(image.getPixelAt(303, (int) strip) == Colors::Timeline::loopOff, "the range, between 200 and 400");
            expect(image.getPixelAt(103, (int) strip) == Colors::Theme::background, "nothing before it");
            expect(image.getPixelAt(603, (int) strip) == Colors::Theme::background, "nothing after it");
        }
        ruler.mouseDown(mouseAt(ruler, 300, strip, 300));
        ruler.mouseDrag(mouseAt(ruler, 400, strip, 300));
        ruler.mouseUp(mouseAt(ruler, 400, strip, 300));
        expect(loopIs(3.5, 4.5) && !transport.looping, "a drag inside the range moves it, by the beat the pointer went");

        ruler.mouseDoubleClick(mouseAt(ruler, 700, strip, 700, 2));  // beside the range
        expect(loopIs(2.0, 6.0) && transport.looping, "a double-click loops what this view shows");
        expect(arrangementStays());

        beginTest("It is drawn again when its own view moves");
        {
            // In a parent, and buffered: what it painted last is shown until it asks to be repainted
            Component parent;
            parent.setBounds(ruler.getBounds());
            parent.addAndMakeVisible(ruler);
            ruler.setBufferedToImage(true);
            transport.looping = false;
            transport.setLoopRange({3_tp, 4_tp});
            const auto pixelInStrip = [&] {
                return parent.createComponentSnapshot(parent.getLocalBounds(), false, 1.0f).getPixelAt(303, (int) strip);
            };
            expect(pixelInStrip() == Colors::Timeline::loopOff, "the range, between 200 and 400");
            second.setStart(5_tp);
            expect(pixelInStrip() == Colors::Theme::background, "scrolled away, the range is still drawn there");
            second.setStart(2_tp);
            expect(pixelInStrip() == Colors::Timeline::loopOff);
            ruler.setBufferedToImage(false);
            parent.removeChildComponent(&ruler);
        }

        beginTest("A click on it moves the one playhead, to the time its own zoom has there");
        view.setSnapPlayheadToGrid(false);
        ruler.mouseDown(mouseAt(ruler, 200, upperHalf, 200));
        ruler.mouseUp(mouseAt(ruler, 200, upperHalf, 200));
        expectWithinAbsoluteError(transport.getPosition().inSeconds(), 3.0, 1.0e-9);
        expect(second.getStart() == 2_tp, "the view clicked in stays");

        beginTest("With its menu off it builds none, and a right-click shows nothing");
        expect(ruler.isMenuEnabled(), "a ruler has its menu unless told otherwise");
        expectGreaterThan(ruler.createMenu().getNumItems(), 0);
        ruler.setMenuEnabled(false);
        expect(!ruler.isMenuEnabled());
        expectEquals(ruler.createMenu().getNumItems(), 0);
        ruler.mouseDown(mouseAt(ruler, 500, upperHalf, 500, 1, right));
        expect(!PopupMenu::dismissAllActiveMenus(), "no menu came up");
        ruler.mouseUp(mouseAt(ruler, 500, upperHalf, 500, 1, right));
        expectWithinAbsoluteError(transport.getPosition().inSeconds(), 3.0, 1.0e-9, "and a right-click doesn't seek");
        ruler.setMenuEnabled(true);
        expectGreaterThan(ruler.createMenu().getNumItems(), 0);
    }
};

static RulerSecondViewTests rulerSecondViewTests;

}  // namespace MoTool::Tests
