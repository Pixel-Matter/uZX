#include <JuceHeader.h>

#include "PlayheadComponent.h"
#include "ComponentTestHelpers.h"
#include "TimelineGrid.h"
#include "../common/LookAndFeel.h"
#include "../../models/EditUtilities.h"

namespace MoTool::Tests {

using namespace tracktion::literals;

//==============================================================================
/** The playhead line of a second time view of the edit, as the clip editor's: on the grid of a zoom of its
    own, 800 pixels over the four seconds from 2 s, while the arrangement shows twenty seconds from 0. */
class PlayheadComponentTests : public juce::UnitTest
{
public:
    PlayheadComponentTests() : UnitTest("PlayheadComponent", "MoTool") {}

    void runTest() override {
        auto& engine = *te::Engine::getEngines()[0];
        auto edit = te::Edit::createSingleTrackEdit(engine);
        Helpers::setProjectFps(*edit, 50.0);
        te::getAudioTracks(*edit)[0]->insertMIDIClip({0_tp, 30_tp}, nullptr);

        te::SelectionManager selection(engine);
        EditViewState view(*edit, selection);
        view.setSnapPlayheadToGrid(false);  // a drag puts the playhead on the frame under the pointer
        view.zoom.setViewWidthPx(1000);
        view.zoom.setRange({0_tp, 20_tp});
        ZoomViewState second {*edit, ValueTree(IDs::ZOOMVIEWSTATE)};
        second.setViewWidthPx(800);
        second.setRange({2_tp, 6_tp});  // 5 ms a pixel
        TimelineGrid grid(view, second);
        PlayheadComponent playhead(*edit, view, grid);
        playhead.setBounds(0, 0, 800, 100);

        auto& transport = edit->getTransport();
        const ModifierKeys left {ModifierKeys::leftButtonModifier};
        // The line is grabbed within 3 pixels of where it stands
        const auto lineIsAt = [&](int x) {
            return playhead.hitTest(x, 50) && ! playhead.hitTest(x - 4, 50) && ! playhead.hitTest(x + 4, 50);
        };

        beginTest("The line stands where its own zoom puts the transport's position");
        transport.setPosition(3_tp);
        expect(lineIsAt(200), "3 s is 200 pixels into the second view");
        expect(! playhead.hitTest(150, 50), "and 150 into the arrangement's");
        {
            const auto image = playhead.createComponentSnapshot(playhead.getLocalBounds(), false, 1.0f);
            expect(image.getPixelAt(200, 50) == Colors::Theme::success, "drawn there");
            expect(image.getPixelAt(150, 50).isTransparent());
        }
        second.setStart(te::TimePosition::fromSeconds(2.5));
        expect(lineIsAt(100), "it moves as its view scrolls");
        view.zoom.setStart(1_tp);
        expect(lineIsAt(100), "and stays as the arrangement does");

        beginTest("Dragged, it moves the playhead to the time its own zoom has under the pointer");
        playhead.mouseDown(mouseEventFor(playhead, {100.0f, 50.0f}, {100.0f, 50.0f}, left));
        playhead.mouseDrag(mouseEventFor(playhead, {300.0f, 50.0f}, {100.0f, 50.0f}, left));
        expectWithinAbsoluteError(transport.getPosition().inSeconds(), 4.0, 1.0e-9);
        expect(lineIsAt(300));

        beginTest("Dragged past an edge, it scrolls its own view, and leaves the arrangement's");
        playhead.mouseDrag(mouseEventFor(playhead, {850.0f, 50.0f}, {100.0f, 50.0f}, left));
        expectWithinAbsoluteError(second.getStart().inSeconds(), 2.5 + 51 * 0.005, 1.0e-9, "by the 51 pixels past the last one");
        expect(view.zoom.getStart() == 1_tp);
        expectWithinAbsoluteError(transport.getPosition().inSeconds(), second.xToTime(799).inSeconds(), 0.011,
                                  "the playhead is on the frame at the edge");
        playhead.mouseDrag(mouseEventFor(playhead, {400.0f, 50.0f}, {100.0f, 50.0f}, left));  // back inside: no more scrolling
        playhead.mouseUp(mouseEventFor(playhead, {400.0f, 50.0f}, {100.0f, 50.0f}, {}));
        expect(! transport.isUserDragging());

        beginTest("A press on the line holds its own view: while stopped only the other view jumps to a playhead moved away");
        view.zoom.setRange({0_tp, 20_tp});
        second.setRange({2_tp, 6_tp});
        transport.setPosition(3_tp);
        // The second press of a double-click that is for what lies under the line: it holds the view, and
        // does not scrub, which would hold every view
        playhead.onDoubleClick = [](const MouseEvent&) {};
        playhead.mouseDown(mouseEventFor(playhead, {200.0f, 50.0f}, {200.0f, 50.0f}, left, 2));
        expect(! transport.isUserDragging());
        transport.setPosition(25_tp);
        expect(second.getStart() == 2_tp, "the view of the pressed line stays");
        expect(view.zoom.getRange().contains(25_tp), "the arrangement goes to the playhead");
        playhead.mouseUp(mouseEventFor(playhead, {200.0f, 50.0f}, {200.0f, 50.0f}, {}, 2));
        transport.setPosition(26_tp);
        expect(second.getRange().contains(26_tp), "released, it follows a stopped playhead again");

        beginTest("A line taken away while it is pressed ends its scrub and lets its view go");
        {
            // As the clip editor's line when the open clip is deleted under it: no release comes
            auto held = std::make_unique<PlayheadComponent>(*edit, view, grid);
            held->setBounds(0, 0, 800, 100);
            second.setRange({2_tp, 6_tp});
            transport.setPosition(3_tp);
            transport.play(false);
            held->mouseDown(mouseEventFor(*held, {200.0f, 50.0f}, {200.0f, 50.0f}, left));
            expect(! transport.isPlaying() && transport.isUserDragging(), "pressed, it scrubs");
            held.reset();
            expect(! transport.isUserDragging(), "the transport is not left dragged");
            transport.setPosition(27_tp);
            expect(second.getRange().contains(27_tp), "nor its view held");
        }

        beginTest("The line leaves a press to what its owner says lies under it, and is grabbed beside that");
        {
            second.setRange({2_tp, 6_tp});
            transport.setPosition(3_tp);
            expect(lineIsAt(200));
            // Something across the view from y 40 to 60, as a note under the clip editor's line
            const Rectangle<int> under {0, 40, 800, 20};
            int asked = 0;
            playhead.givesWayAt = [&](Point<int> position) {
                ++asked;
                return under.contains(position);
            };
            expect(! playhead.hitTest(200, 50) && ! playhead.hitTest(197, 40) && ! playhead.hitTest(203, 59),
                   "not grabbed there, as far to its sides as it is grabbed");
            expect(playhead.hitTest(200, 39) && playhead.hitTest(197, 60) && playhead.hitTest(203, 90),
                   "grabbed above it and below");
            expectEquals(asked, 6);
            expect(! playhead.hitTest(204, 50) && ! playhead.hitTest(100, 50));
            expectEquals(asked, 6, "away from the line nothing is asked");
            playhead.noGrabArea = {0, 0, 800, 20};
            expect(! playhead.hitTest(200, 10) && playhead.hitTest(200, 30), "the area it is never grabbed in stays");
            playhead.noGrabArea = {};
            playhead.givesWayAt = nullptr;
            expect(playhead.hitTest(200, 50), "with nothing said, it is grabbed all the way down");
        }
    }
};

static PlayheadComponentTests playheadComponentTests;

}  // namespace MoTool::Tests
