#include <JuceHeader.h>

#include "EditStackLayout.h"

namespace MoTool::Tests {

/** The heights EditComponent gives its tracks, the clip editor and Track Devices. */
class EditStackLayoutTests : public juce::UnitTest
{
public:
    EditStackLayoutTests() : juce::UnitTest("EditStackLayout", "MoTool") {}

    void runTest() override {
        using Layout = EditStackLayout;
        constexpr int devices = Layout::devicesHeight, divider = Layout::dividerHeight;
        constexpr int minEditor = Layout::minEditorHeight, minTracks = Layout::minTracksHeight;
        // The least height that shows the editor
        constexpr int shortest = devices + minTracks + divider + minEditor;

        beginTest("Without the editing panels the tracks take the whole height");
        for (const bool editorOpen : {false, true})
            expect(computeEditStack(700, false, editorOpen, 240) == Layout {.tracks = 700});

        beginTest("With the editor closed Track Devices take 300 px and the tracks the rest");
        expectEquals(devices, 300);
        expect(computeEditStack(700, true, false, 240) == Layout {.tracks = 400, .devices = 300});

        beginTest("An open editor takes the height it wants, between the tracks and Track Devices");
        expect(computeEditStack(900, true, true, 240)
               == Layout {.tracks = 600 - divider - 240, .divider = divider, .editor = 240, .devices = 300});

        beginTest("The editor is no shorter than its minimum, and leaves the tracks theirs");
        expectEquals(computeEditStack(900, true, true, 10).editor, minEditor);
        expectEquals(computeEditStack(900, true, true, -10).editor, minEditor);
        {
            const auto tall = computeEditStack(900, true, true, 5000);
            expectEquals(tall.tracks, minTracks);
            expectEquals(tall.editor, 600 - divider - minTracks);
        }

        beginTest("A height too short for the editor hides it, and a taller one shows it as tall as wanted again");
        expect(computeEditStack(shortest - 1, true, true, 240)
               == Layout {.tracks = shortest - 1 - devices, .devices = devices},
               "hidden: no divider either, and the tracks take what the devices leave");
        expect(computeEditStack(shortest, true, true, 240)
               == Layout {.tracks = minTracks, .divider = divider, .editor = minEditor, .devices = devices},
               "the least height that shows it");
        expectEquals(computeEditStack(1000, true, true, 240).editor, 240);

        beginTest("The heights add up to the whole and none is negative, at any height");
        for (int height = -10; height <= 1200; height += 7)
            for (const bool panels : {false, true})
                for (const bool editorOpen : {false, true})
                    for (const int wanted : {-50, 0, 100, 240, 600, 5000}) {
                        const auto stack = computeEditStack(height, panels, editorOpen, wanted);
                        const auto where = "height " + String(height) + ", wanted " + String(wanted);
                        expectEquals(stack.tracks + stack.divider + stack.editor + stack.devices, jmax(0, height),
                                     where);
                        expect(stack.tracks >= 0 && stack.divider >= 0 && stack.editor >= 0 && stack.devices >= 0,
                               where);
                        expectEquals(stack.devices, panels ? jmin(devices, jmax(0, height)) : 0, where);
                        if (stack.editor > 0) {
                            expect(panels && editorOpen, where);
                            expect(stack.editor >= minEditor, where);
                            expect(stack.tracks >= minTracks, where);
                            expectEquals(stack.divider, divider, where);
                        } else {
                            expectEquals(stack.divider, 0, where);
                        }
                    }
        expect(computeEditStack(0, true, true, 240) == Layout {});
        expect(computeEditStack(200, true, true, 240) == Layout {.devices = 200},
               "under 300 px Track Devices take it all");
    }
};

static EditStackLayoutTests editStackLayoutTests;

}  // namespace MoTool::Tests
