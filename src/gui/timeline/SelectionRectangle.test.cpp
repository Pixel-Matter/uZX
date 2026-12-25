#include <JuceHeader.h>

#include "SelectionRectangle.h"

namespace MoTool::Tests {

//==============================================================================
/** The rectangle of a rectangle selection: where it is for a press and a pointer, and what is drawn of it. */
class SelectionRectangleTests : public juce::UnitTest
{
public:
    SelectionRectangleTests() : UnitTest("SelectionRectangle", "MoTool") {}

    void runTest() override {
        const Rectangle<float> area {60.0f, 0.0f, 400.0f, 240.0f};

        beginTest("It lies between the press and the pointer, whichever way the pointer went");
        {
            const Rectangle<float> expected {100.0f, 50.0f, 80.0f, 30.0f};
            expect(getSelectionRectangle({100.0f, 50.0f}, {180.0f, 80.0f}, area) == expected, "right and down");
            expect(getSelectionRectangle({180.0f, 80.0f}, {100.0f, 50.0f}, area) == expected, "left and up");
            expect(getSelectionRectangle({180.0f, 50.0f}, {100.0f, 80.0f}, area) == expected, "left and down");
            expect(getSelectionRectangle({100.0f, 80.0f}, {180.0f, 50.0f}, area) == expected, "right and up");

            const auto line = getSelectionRectangle({100.0f, 50.0f}, {100.0f, 80.0f}, area);
            expect(line == Rectangle<float>(100.0f, 50.0f, 0.0f, 30.0f), "straight down: it has no width");
            const auto point = getSelectionRectangle({100.0f, 50.0f}, {100.0f, 50.0f}, area);
            expect(point == Rectangle<float>(100.0f, 50.0f, 0.0f, 0.0f), "and on the press no size, at the press");
        }

        beginTest("It goes no further than the area things are selected in");
        {
            const Point<float> press {100.0f, 50.0f};
            expect(getSelectionRectangle(press, {20.0f, 80.0f}, area) == Rectangle<float>(60.0f, 50.0f, 40.0f, 30.0f),
                   "a pointer left of the area: to its left edge");
            expect(getSelectionRectangle(press, {180.0f, -40.0f}, area) == Rectangle<float>(100.0f, 0.0f, 80.0f, 50.0f),
                   "above it: to its top");
            expect(getSelectionRectangle(press, {900.0f, 900.0f}, area) == Rectangle<float>(100.0f, 50.0f, 360.0f, 190.0f),
                   "past its far corner: to that corner");
            expect(getSelectionRectangle({20.0f, 300.0f}, {180.0f, 80.0f}, area)
                       == Rectangle<float>(60.0f, 80.0f, 120.0f, 160.0f),
                   "a press outside it starts at its edge too");
            expect(getSelectionRectangle({20.0f, 50.0f}, {40.0f, 80.0f}, area) == Rectangle<float>(60.0f, 50.0f, 0.0f, 30.0f),
                   "both beside it: a line on its edge");
        }

        beginTest("It is drawn as a veil over what it selects, with an outline, and nowhere else");
        {
            const auto background = Colour(0xff203040);
            Image image(Image::RGB, 200, 100, true);
            const Rectangle<int> drawn {40, 20, 100, 50};
            {
                Graphics g(image);
                g.fillAll(background);
                paintSelectionRectangle(g, drawn.toFloat());
            }
            const auto inside = image.getPixelAt(90, 45);
            expect(inside != background, "the veil");
            expect(inside.getBrightness() < 0.5f, "which lets what is under it show: " + inside.toString());
            for (const auto edge : {Point<int>(40, 45), Point<int>(139, 45), Point<int>(90, 20), Point<int>(90, 69)})
                expect(image.getPixelAt(edge.x, edge.y).getBrightness() > inside.getBrightness() + 0.2f,
                       "the outline, on its edge at " + edge.toString());
            expect(image.getPixelAt(42, 45) == inside && image.getPixelAt(90, 22) == inside, "a pixel wide");
            for (const auto outside : {Point<int>(39, 45), Point<int>(140, 45), Point<int>(90, 19), Point<int>(90, 70)})
                expect(image.getPixelAt(outside.x, outside.y) == background, "nothing at " + outside.toString());
        }

        beginTest("One without a width or a height is drawn as a line");
        {
            const auto background = Colour(0xff203040);
            Image image(Image::RGB, 200, 100, true);
            {
                Graphics g(image);
                g.fillAll(background);
                paintSelectionRectangle(g, {40.0f, 20.0f, 0.0f, 50.0f});
                paintSelectionRectangle(g, {100.0f, 80.0f, 60.0f, 0.0f});
            }
            expect(image.getPixelAt(40, 45) != background && image.getPixelAt(41, 45) == background
                       && image.getPixelAt(39, 45) == background,
                   "down: a pixel wide");
            expect(image.getPixelAt(40, 19) == background && image.getPixelAt(40, 70) == background, "as long as it is");
            expect(image.getPixelAt(130, 80) != background && image.getPixelAt(130, 81) == background
                       && image.getPixelAt(130, 79) == background,
                   "across: a pixel tall");
        }
    }
};

static SelectionRectangleTests selectionRectangleTests;

}  // namespace MoTool::Tests
