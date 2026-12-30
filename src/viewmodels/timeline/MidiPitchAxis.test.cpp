#include <JuceHeader.h>

#include "MidiPitchAxis.h"

#include <limits>

namespace MoTool::Tests {

/** The note editor's pitch axis: a lane a key, and where a view of some height has each. */
class MidiPitchAxisTests : public juce::UnitTest
{
public:
    MidiPitchAxisTests() : juce::UnitTest("MidiPitchAxis", "MoTool") {}

    void runTest() override {
        constexpr int keyHeight = MidiPitchAxis::defaultKeyHeight;
        const auto key = [](std::optional<int> k) { return k.value_or(-1000); };

        beginTest("128 lanes, a key each, lowest first, named with C4 at key 60");
        {
            const auto& lanes = MidiPitchAxis::getLanes();
            expectEquals(static_cast<int>(lanes.size()), 128);
            for (int k = 0; k < static_cast<int>(lanes.size()); ++k) {
                const auto& lane = lanes[static_cast<size_t>(k)];
                expectEquals(lane.note, k);
                expectEquals(lane.lo, static_cast<float>(k));
                expectEquals(lane.hi, static_cast<float>(k + 1));
                expectEquals(lane.label, getNoteName(k));
            }
            expectEquals(lanes[60].label, String("C4"));
            expectEquals(lanes[61].label, String("C#4"));
            expectEquals(lanes[0].label, String("C-1"));
            expectEquals(lanes[127].label, String("G9"));
        }

        beginTest("A view stands on the key at its bottom edge");
        {
            const MidiPitchAxis axis(10 * keyHeight, 60.0);
            expectEquals(axis.getBottomKey(), 60.0);
            expectEquals(axis.getViewHeight(), 10 * keyHeight);
            expectEquals(axis.yOfKey(60), static_cast<float>(9 * keyHeight), "C4 is the lowest lane in view");
            expectEquals(axis.yOfKey(69), 0.0f, "ten lanes fit");
            expectEquals(axis.yOfKey(70), static_cast<float>(-keyHeight), "a key above the view has a y too");

            const MidiPitchAxis half(10 * keyHeight, 60.5);
            expectEquals(half.yOfKey(60), static_cast<float>(9 * keyHeight + keyHeight / 2), "half of C4 is under the view");
        }

        // Heights from none to more than all the keys take, and scrolls on a lane's edge, between two, past both ends
        const int heights[] = {0, 1, 7, 120, 191, 240, 1536, 2000};
        const double scrolls[] = {0.0, 0.4, 59.37, 60.0, 100.0 / 3.0, 127.0, 500.0};
        const int laneHeights[] = {MidiPitchAxis::minKeyHeight, 7, keyHeight, 19, MidiPitchAxis::maxKeyHeight};

        beginTest("keyAtY(yOfKey(k)) is k, in a view and with lanes of any height");
        for (const int height : heights)
            for (const double scroll : scrolls) for (const int laneHeight : laneHeights) {
                const MidiPitchAxis axis(height, scroll, laneHeight);
                expectEquals(axis.getKeyHeight(), laneHeight);
                bool topEdges = true, lastRows = true, below = true, whole = true;
                for (int k = 0; k < MidiPitchAxis::numKeys; ++k) {
                    const float top = axis.yOfKey(k);
                    whole = whole && exactlyEqual(top, std::round(top));
                    topEdges = topEdges && key(axis.keyAtY(top)) == k;
                    lastRows = lastRows && key(axis.keyAtY(top + static_cast<float>(laneHeight) - 0.5f)) == k;
                    // The lane's bottom edge is the top of the next key down, and of none under the lowest
                    below = below && axis.keyAtY(top + static_cast<float>(laneHeight)) == (k > 0 ? std::optional<int>(k - 1) : std::nullopt);
                }
                const auto where = " at height " + String(height) + ", scroll " + String(scroll) + ", lanes of " + String(laneHeight);
                expect(whole, "every lane starts on a whole pixel" + where);
                expect(topEdges, "a lane holds its top edge" + where);
                expect(lastRows, "a lane holds its last row" + where);
                expect(below, "a lane ends where the next begins" + where);
            }

        beginTest("A y outside the view has its key; one off the keys has none");
        {
            const MidiPitchAxis axis(10 * keyHeight, 60.0);
            expectEquals(key(axis.keyAtY(-1.0f)), 70, "above the view");
            expectEquals(key(axis.keyAtY(static_cast<float>(10 * keyHeight))), 59, "under it");
            expectEquals(key(axis.keyAtY(axis.yOfKey(127))), 127);
            expect(! axis.keyAtY(axis.yOfKey(127) - 0.5f).has_value(), "above the highest key");
            expect(! axis.keyAtY(axis.yOfKey(0) + keyHeight).has_value(), "under the lowest key");
            expect(! axis.keyAtY(std::numeric_limits<float>::quiet_NaN()).has_value());
            expect(! axis.keyAtY(std::numeric_limits<float>::infinity()).has_value());
            expect(! axis.keyAtY(-std::numeric_limits<float>::infinity()).has_value());

            // A view taller than all the keys stands on the lowest, and is empty above the highest
            const MidiPitchAxis tall(2000, 50.0);
            expectEquals(tall.getBottomKey(), 0.0);
            expectEquals(tall.yOfKey(0), static_cast<float>(2000 - keyHeight));
            expectEquals(key(tall.keyAtY(1999.0f)), 0);
            expect(! tall.keyAtY(0.0f).has_value(), "nothing at the top of a view taller than the keys");
        }

        beginTest("A lane has its key's number, and the lanes are counted on past the highest key and the lowest");
        {
            const MidiPitchAxis axis(10 * keyHeight, 60.0);
            for (const float y : {-30.0f, -1.0f, 0.0f, 5.5f, 11.0f, 12.0f, 119.0f, 120.0f, 500.0f})
                expectEquals(axis.laneAtY(y), key(axis.keyAtY(y)), "where a key is, its number: y " + String(y));
            expectEquals(axis.laneAtY(axis.yOfKey(64) + 6.0f) - 64, 0, "in a key's own lane: no lane from it");
            expectEquals(axis.laneAtY(axis.yOfKey(64) - 1.0f) - 64, 1, "a pixel above its top edge: one up");
            expectEquals(axis.laneAtY(axis.yOfKey(64) + static_cast<float>(keyHeight)) - 64, -1, "on its bottom edge: one down");
            expectEquals(axis.laneAtY(axis.yOfKey(127) - 0.5f), 128, "above the highest key the count goes on");
            expectEquals(axis.laneAtY(axis.yOfKey(127) - 2.5f * keyHeight), 130);
            expectEquals(axis.laneAtY(axis.yOfKey(0) + static_cast<float>(keyHeight)), -1, "and under the lowest");
            expectEquals(axis.laneAtY(axis.yOfKey(0) + 3.0f * keyHeight), -3);
            expectEquals(axis.laneAtY(-std::numeric_limits<float>::infinity()), 2 * MidiPitchAxis::numKeys, "as far as two keyboards");
            expectEquals(axis.laneAtY(std::numeric_limits<float>::infinity()), -2 * MidiPitchAxis::numKeys);
            expectEquals(axis.laneAtY(std::numeric_limits<float>::quiet_NaN()), -2 * MidiPitchAxis::numKeys, "no number is far below");
        }

        beginTest("The keys a view spans are those from its bottom edge to its top");
        {
            const auto range = [](int height, double bottomKey) { return MidiPitchAxis(height, bottomKey).getKeyRange(); };
            expect(range(10 * keyHeight, 60.0) == Range<double>(60.0, 70.0), "ten lanes from C4");
            expect(range(10 * keyHeight, 60.5) == Range<double>(60.5, 70.5), "from the middle of C4's to the middle of the eleventh");
            expect(range(10 * keyHeight + 6, 60.0) == Range<double>(60.0, 70.5), "a height that is no whole lanes");
            expect(range(10 * keyHeight, 500.0) == Range<double>(118.0, 128.0), "kept on the keys, as the view is");
            expect(range(0, 60.0) == Range<double>(60.0, 60.0), "a view without a height spans none");
            const auto tall = range(2000, 50.0);
            expectEquals(tall.getStart(), 0.0, "a view taller than all the keys stands on the lowest");
            expectWithinAbsoluteError(tall.getEnd(), 2000.0 / keyHeight, 1.0e-9, "and spans past the highest");
        }

        beginTest("The view stays on the keys");
        {
            expectEquals(MidiPitchAxis(120, -5.0).getBottomKey(), 0.0);
            const MidiPitchAxis top(120, 500.0);
            expectEquals(top.getBottomKey(), 118.0, "ten lanes under the top of the highest key");
            expectEquals(top.yOfKey(127), 0.0f);
            // A height that is no whole number of lanes: the top key still ends at the view's top
            expectEquals(MidiPitchAxis(191, 500.0).yOfKey(127), 0.0f);
            expectEquals(MidiPitchAxis(191, 0.0).yOfKey(0), static_cast<float>(191 - keyHeight));
            expectEquals(MidiPitchAxis(120, std::numeric_limits<double>::quiet_NaN()).getBottomKey(), 0.0);
            expectEquals(MidiPitchAxis(120, std::numeric_limits<double>::infinity()).getBottomKey(), 0.0);
            expectEquals(MidiPitchAxis(-30, 60.0).getViewHeight(), 0, "a height below none is none");
        }

        beginTest("The layout the painters get places each lane where yOfKey() does");
        for (const int height : heights)
            for (const double scroll : scrolls) for (const int laneHeight : laneHeights) {
                if (height == 0)
                    continue;  // nothing is drawn in it, and its layout spans a pixel
                const MidiPitchAxis axis(height, scroll, laneHeight);
                const auto layout = axis.makeLayout();
                expectEquals(layout.noteHeight, static_cast<float>(laneHeight));
                expectEquals(layout.height, static_cast<float>(height));
                bool tops = true, bottoms = true;
                for (const auto& lane : MidiPitchAxis::getLanes()) {
                    // As the lane painters round them
                    tops = tops && roundToInt(layout.normToY(lane.hi)) == roundToInt(axis.yOfKey(lane.note));
                    bottoms = bottoms
                              && roundToInt(layout.normToY(lane.lo)) == roundToInt(axis.yOfKey(lane.note)) + laneHeight;
                }
                const auto where = " at height " + String(height) + ", scroll " + String(scroll) + ", lanes of " + String(laneHeight);
                expect(tops, "a lane's top" + where);
                expect(bottoms, "a lane's bottom" + where);
            }
        {
            const auto layout = MidiPitchAxis(0, 60.0).makeLayout();
            expect(std::isfinite(layout.normToY(60.0f)), "a view without a height still places a pitch");
        }

        beginTest("A view centred on keys has the middle of their lanes in its middle");
        {
            const auto c4 = MidiPitchAxis::centredOn(120, MidiPitchAxis::middleC, MidiPitchAxis::middleC);
            expectEquals(c4.yOfKey(60) + keyHeight * 0.5f, 60.0f, "the middle of C4's lane");
            const auto octaves = MidiPitchAxis::centredOn(120, 48, 71);
            expectEquals(octaves.yOfKey(59), 60.0f, "two octaves meet between B3 and C4");
            // More keys than the view shows: as many are cut above as below
            const auto wide = MidiPitchAxis::centredOn(120, 36, 83);
            expectEquals(wide.yOfKey(59), 60.0f);
            expectEquals(MidiPitchAxis::centredOn(120, 120, 127).yOfKey(127), 0.0f, "no further than the highest key");
            expectEquals(MidiPitchAxis::centredOn(120, 0, 3).yOfKey(0), static_cast<float>(120 - keyHeight),
                         "nor than the lowest");
        }

        beginTest("Scrolling moves the view by pixels, towards the higher keys when positive");
        {
            const MidiPitchAxis axis(120, 60.0);
            const auto up = axis.scrolledBy(static_cast<float>(2 * keyHeight));
            expectEquals(up.getBottomKey(), 62.0);
            expectEquals(up.yOfKey(62), axis.yOfKey(60), "D4 is where C4 was");
            expectEquals(up.getViewHeight(), 120);
            expectEquals(axis.scrolledBy(static_cast<float>(-keyHeight)).getBottomKey(), 59.0);

            // Parts of a pixel, as a trackpad sends them, are not lost
            auto slow = axis;
            for (int i = 0; i < 10; ++i)
                slow = slow.scrolledBy(0.3f);
            expectEquals(slow.yOfKey(60), axis.yOfKey(60) + 3.0f);
            expectWithinAbsoluteError(slow.getBottomKey(), 60.25, 1.0e-6);

            expectEquals(axis.scrolledBy(1.0e6f).yOfKey(127), 0.0f, "no further than the highest key");
            expectEquals(axis.scrolledBy(-1.0e6f).getBottomKey(), 0.0, "nor than the lowest");

            const auto tall = MidiPitchAxis(120, 60.0, 24.0).scrolledBy(24.0f);
            expectEquals(tall.getBottomKey(), 61.0, "a taller lane takes more pixels");
            expectEquals(tall.getKeyHeight(), 24);
        }

        beginTest("Zoomed, the lanes get another height within the limits, and the pitch at the pointer stays");
        {
            const MidiPitchAxis axis(240, 52.5);
            const float middleOfE4 = axis.yOfKey(64) + 6.0f;
            for (const int laneHeight : laneHeights) {
                const auto zoomed = axis.zoomedAround(middleOfE4, laneHeight);
                expectEquals(zoomed.getKeyHeight(), laneHeight);
                expectWithinAbsoluteError(zoomed.yOfKey(64) + static_cast<float>(laneHeight) * 0.5f, middleOfE4, 1.0f);
            }
            expectEquals(axis.zoomedAround(0.0f, 1000.0).getKeyHeight(), MidiPitchAxis::maxKeyHeight);
            expectEquals(axis.zoomedAround(0.0f, 0.0).getKeyHeight(), MidiPitchAxis::minKeyHeight);
            expectEquals(axis.zoomedAround(50.0f, 12.4).getBottomKey(), 52.5, "under half a pixel more is the same view");
            expectEquals(MidiPitchAxis(240, 125.0).zoomedAround(0.0f, 4.0).yOfKey(127), 0.0f, "no further than the highest key");
            expectEquals(MidiPitchAxis(240, 0.0).zoomedAround(240.0f, 4.0).getBottomKey(), 0.0);
            expectEquals(MidiPitchAxis(240, 60.0, std::numeric_limits<double>::quiet_NaN()).getKeyHeight(), keyHeight);
        }
    }
};

static MidiPitchAxisTests midiPitchAxisTests;

}  // namespace MoTool::Tests
