#include "Icons.h"

#include <JuceHeader.h>

#include "EnvelopeShapes.h"

namespace MoTool {

class IconsTests : public UnitTest
{
public:
    IconsTests() : UnitTest("Icons", "MoTool") {}

    void runTest() override {
        beginTest("Every icon parses to a shape inside its 24-unit grid");
        {
            const Path* icons[] = {&Icons::play(),
                                   &Icons::pause(),
                                   &Icons::stop(),
                                   &Icons::record(),
                                   &Icons::toStart(),
                                   &Icons::loop(),
                                   &Icons::followScroll(),
                                   &Icons::followPage(),
                                   &Icons::automationRead(),
                                   &Icons::automationWrite(),
                                   &Icons::power(),
                                   &Icons::menu(),
                                   &Icons::add(),
                                   &Icons::close(),
                                   &Icons::bin(),
                                   &Icons::stopwatch()};
            for (auto* icon : icons) {
                expect(!icon->isEmpty());
                // A typo in the path data still parses, into a shape that strays off the grid
                expect(Rectangle<float>(0.0f, 0.0f, 24.0f, 24.0f).contains(icon->getBounds()),
                       icon->getBounds().toString());
            }
        }

        beginTest("Each envelope shape is drawn in its area as its register plays it");
        {
            // The heights the line goes through, 1 at the top, in two cycles or in a ramp and what it stays at
            const auto heightsOf = [](uZX::EnvelopeShapeEnum::Enum shape) {
                const Rectangle<float> area(4.0f, 6.0f, 16.0f, 8.0f);
                const auto path = getEnvelopeShapePath(shape, area);
                String heights;
                for (Path::Iterator at(path); at.next();)
                    heights << roundToInt((area.getBottom() - at.y1) / area.getHeight());
                return area.contains(path.getBounds()) ? heights : "outside";
            };
            const char* const expected[] = {"01010", "10101", "01010", "10101", "011", "100", "0100", "1011"};
            for (int shape = 0; shape < 8; ++shape)
                expectEquals(heightsOf((uZX::EnvelopeShapeEnum::Enum) shape), String(expected[shape]), String(shape));
            using Shape = uZX::EnvelopeShapeEnum;
            expect(getEnvelopeShapePath(Shape::Saw, {16.0f, 8.0f}) != getEnvelopeShapePath(Shape::Triangle, {16.0f, 8.0f}),
                   "a sawtooth falls at once");
        }
    }
};

static IconsTests iconsTests;

}  // namespace MoTool
