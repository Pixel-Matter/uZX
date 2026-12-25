#include <JuceHeader.h>

#include "ArrowNudge.h"
#include "../../models/EditUtilities.h"

namespace MoTool::Tests {

//==============================================================================
/** The steps of the arrow keys: which key goes which way, and how far, on a grid whose steps differ in
    length. */
class ArrowNudgeTests : public juce::UnitTest
{
public:
    ArrowNudgeTests() : UnitTest("ArrowNudge", "MoTool") {}

    void runTest() override {
        // 120 beats a minute at 50 frames a second, a beat's rows of 6, 6, 6 and 7 frames: the grid's lines
        // are at 0.12, 0.24, 0.36 and 0.5 s of each beat, and a bar is two seconds
        auto& engine = *tracktion::Engine::getEngines()[0];
        auto edit = tracktion::Edit::createSingleTrackEdit(engine);
        edit->tempoSequence.getTempo(0)->setBpm(120.0);
        Helpers::setProjectFps(*edit, 50.0);
        Helpers::setGridSubdivisionPattern(*edit, {6, 6, 6, 7});
        tracktion::SelectionManager selection(engine);
        EditViewState view(*edit, selection);
        view.zoom.setViewWidthPx(1000);
        view.zoom.zoomToLevel(ZoomViewState::ZoomLevel::rows);
        TimelineGrid grid(view);

        const auto start = tracktion::TimePosition::fromSeconds(0.36);  // on the line before the long row
        const auto nudgeOf = [&](int keyCode, int mods = 0) {
            return getArrowNudge(KeyPress(keyCode, ModifierKeys(mods), 0), grid, start);
        };
        const int shift = ModifierKeys::shiftModifier;

        beginTest("Left and Right go a step of the grid along the time axis, and no row");
        {
            const auto right = nudgeOf(KeyPress::rightKey), left = nudgeOf(KeyPress::leftKey);
            expect(right.has_value() && left.has_value());
            if (right && left) {
                expectWithinAbsoluteError(right->time.inSeconds(), 0.14, 1e-9, "on by the row that starts there");
                expectWithinAbsoluteError(left->time.inSeconds(), -0.12, 1e-9, "back by the row before it");
                expectEquals(right->rowsUp, 0);
                expectEquals(left->rowsUp, 0);
            }
        }

        beginTest("With Shift they go a bar");
        {
            const auto right = nudgeOf(KeyPress::rightKey, shift), left = nudgeOf(KeyPress::leftKey, shift);
            expect(right.has_value() && left.has_value());
            if (right && left) {
                expectWithinAbsoluteError(right->time.inSeconds(), 2.0, 1e-9);
                expectWithinAbsoluteError(left->time.inSeconds(), -2.0, 1e-9);
                expectEquals(right->rowsUp, 0);
                expectEquals(left->rowsUp, 0);
            }
        }

        beginTest("Up and Down go a row, with Shift twelve, and nowhere in time");
        {
            const auto up = nudgeOf(KeyPress::upKey), down = nudgeOf(KeyPress::downKey);
            const auto octaveUp = nudgeOf(KeyPress::upKey, shift), octaveDown = nudgeOf(KeyPress::downKey, shift);
            expect(up && down && octaveUp && octaveDown);
            if (up && down && octaveUp && octaveDown) {
                expectEquals(up->rowsUp, 1);
                expectEquals(down->rowsUp, -1);
                expectEquals(octaveUp->rowsUp, 12);
                expectEquals(octaveDown->rowsUp, -12);
                for (const auto& nudge : {*up, *down, *octaveUp, *octaveDown})
                    expectEquals(nudge.time.inSeconds(), 0.0);
            }
        }

        beginTest("Any other key is no nudge, nor is an arrow with Cmd, Ctrl or Alt");
        {
            expect(! nudgeOf(KeyPress::returnKey) && ! nudgeOf('a') && ! nudgeOf(KeyPress::escapeKey));
            expect(! nudgeOf(KeyPress::homeKey) && ! nudgeOf(KeyPress::pageUpKey, shift));
            for (const int mods : {ModifierKeys::commandModifier, ModifierKeys::ctrlModifier, ModifierKeys::altModifier})
                for (const int code : {KeyPress::leftKey, KeyPress::rightKey, KeyPress::upKey, KeyPress::downKey}) {
                    expect(! nudgeOf(code, mods), "with another modifier");
                    expect(! nudgeOf(code, mods | shift), "and with Shift besides");
                }
        }
    }
};

static ArrowNudgeTests arrowNudgeTests;

}  // namespace MoTool::Tests
