#include <JuceHeader.h>

#include "GroupLimit.h"

#include <limits>

namespace MoTool::Tests {

/** How far a group goes as one: the delta its tightest member leaves of the wanted one. */
class GroupLimitTests : public juce::UnitTest
{
public:
    GroupLimitTests() : juce::UnitTest("GroupLimit", "MoTool") {}

    using Members = std::vector<GroupMember>;

    void expectDelta(double actual, double expected, const String& what = {}) {
        expectWithinAbsoluteError(actual, expected, 1.0e-12, what);
    }

    /** Exactly none, and not something too small to see. */
    void expectNone(double actual, const String& what = {}) {
        expect(std::abs(actual) <= 0.0, what + ": " + String(actual));
    }

    void runTest() override {
        const double endless = std::numeric_limits<double>::infinity();
        const double nothingTooSmall = 0.0;

        beginTest("A group without members takes no delta");
        {
            expectNone(limitGroupDelta({}, 5.0, nothingTooSmall), "forwards");
            expectNone(limitGroupDelta({}, -5.0, nothingTooSmall), "back");
        }

        beginTest("One member goes as far as its bounds, and all of a delta that keeps it inside them");
        {
            const Members one {{{2.0, 3.0}, {0.0, 10.0}}};
            expectDelta(limitGroupDelta(one, 4.0, nothingTooSmall), 4.0, "inside");
            expectDelta(limitGroupDelta(one, -1.5, nothingTooSmall), -1.5, "inside, back");
            expectDelta(limitGroupDelta(one, 100.0, nothingTooSmall), 7.0, "its end stops at the bounds' end");
            expectDelta(limitGroupDelta(one, -100.0, nothingTooSmall), -2.0, "its start stops at their start");
            expectNone(limitGroupDelta(one, 0.0, nothingTooSmall), "no delta wanted");

            // One that fills its bounds has no room, and one at an end has room on the other side alone
            expectNone(limitGroupDelta({{{0.0, 10.0}, {0.0, 10.0}}}, 3.0, nothingTooSmall));
            expectNone(limitGroupDelta({{{0.0, 10.0}, {0.0, 10.0}}}, -3.0, nothingTooSmall));
            const Members atEnd {{{8.0, 10.0}, {0.0, 10.0}}};
            expectNone(limitGroupDelta(atEnd, 3.0, nothingTooSmall), "at the end, forwards");
            expectDelta(limitGroupDelta(atEnd, -3.0, nothingTooSmall), -3.0, "and back");
        }

        beginTest("The tightest member decides, one in each direction, whatever their order");
        {
            // Room back and forwards: 2 and 7, 1 and 11, 6 and a half
            const GroupMember wide {{2.0, 3.0}, {0.0, 10.0}};
            const GroupMember tightBack {{5.0, 9.0}, {4.0, 20.0}};
            const GroupMember tightForwards {{1.0, 9.5}, {-5.0, 10.0}};
            for (const auto& group : {Members {wide, tightBack, tightForwards}, Members {tightForwards, tightBack, wide},
                                      Members {tightBack, wide, tightForwards}}) {
                expectDelta(limitGroupDelta(group, 100.0, nothingTooSmall), 0.5, "forwards");
                expectDelta(limitGroupDelta(group, -100.0, nothingTooSmall), -1.0, "back");
                expectDelta(limitGroupDelta(group, 0.25, nothingTooSmall), 0.25, "less than any member's room");
                expectDelta(limitGroupDelta(group, -0.75, nothingTooSmall), -0.75);
            }
            expectDelta(limitGroupDelta({wide, tightBack}, 100.0, nothingTooSmall), 7.0, "without the tightest");
            expectDelta(limitGroupDelta({wide, tightForwards}, -100.0, nothingTooSmall), -2.0);
        }

        beginTest("A member outside its bounds already may come back in, and goes no further out");
        {
            const Members past {{{12.0, 13.0}, {0.0, 10.0}}};
            expectNone(limitGroupDelta(past, 1.0, nothingTooSmall), "past the end, further out");
            expectDelta(limitGroupDelta(past, -1.0, nothingTooSmall), -1.0, "past the end, back in");
            expectDelta(limitGroupDelta(past, -100.0, nothingTooSmall), -12.0, "as far as any member goes back");

            const Members before {{{-3.0, -2.0}, {0.0, 10.0}}};
            expectNone(limitGroupDelta(before, -1.0, nothingTooSmall), "before the start, further out");
            expectDelta(limitGroupDelta(before, 1.0, nothingTooSmall), 1.0, "before the start, back in");
            expectDelta(limitGroupDelta(before, 100.0, nothingTooSmall), 12.0);

            const Members over {{{-1.0, 11.0}, {0.0, 10.0}}};
            expectNone(limitGroupDelta(over, 1.0, nothingTooSmall), "out at both ends, it stays");
            expectNone(limitGroupDelta(over, -1.0, nothingTooSmall));

            // It holds the group on its side, and not on the other
            const Members group {{{12.0, 13.0}, {0.0, 10.0}}, {{2.0, 3.0}, {0.0, 10.0}}};
            expectNone(limitGroupDelta(group, 1.0, nothingTooSmall), "the group goes no further out with it");
            expectDelta(limitGroupDelta(group, -100.0, nothingTooSmall), -2.0, "and back as far as the others can");
        }

        beginTest("A delta below the smallest change is none");
        {
            const Members one {{{0.0, 1.0}, {0.0, 10.0}}};
            expectNone(limitGroupDelta(one, 0.4, 0.5), "wanted too small");
            expectNone(limitGroupDelta({{{5.0, 6.0}, {0.0, 10.0}}}, -0.4, 0.5), "back too");
            expectDelta(limitGroupDelta(one, 0.5, 0.5), 0.5, "the smallest change itself counts");
            expectDelta(limitGroupDelta(one, 0.4, nothingTooSmall), 0.4, "and with no smallest change, anything");
            // What the bounds leave of a bigger one
            expectNone(limitGroupDelta({{{0.0, 9.8}, {0.0, 10.0}}}, 5.0, 0.5), "less room than that");
            expectNone(limitGroupDelta({{{0.2, 9.0}, {0.0, 10.0}}}, -5.0, 0.5));
            expectDelta(limitGroupDelta({{{0.0, 9.0}, {0.0, 10.0}}}, 5.0, 0.5), 1.0);
        }

        beginTest("A delta that is no number is none");
        {
            const Members one {{{2.0, 3.0}, {0.0, 10.0}}};
            expectNone(limitGroupDelta(one, std::numeric_limits<double>::quiet_NaN(), nothingTooSmall));
            expectNone(limitGroupDelta(one, endless, nothingTooSmall), "not the bounds' end");
            expectNone(limitGroupDelta(one, -endless, nothingTooSmall));
        }

        beginTest("An end of the bounds that is endless is no limit");
        {
            const Members noEnd {{{2.0, 3.0}, {0.0, endless}}};
            expectDelta(limitGroupDelta(noEnd, 1.0e12, nothingTooSmall), 1.0e12);
            expectDelta(limitGroupDelta(noEnd, -1.0e12, nothingTooSmall), -2.0);
            const Members noStart {{{2.0, 3.0}, {-endless, 10.0}}};
            expectDelta(limitGroupDelta(noStart, -1.0e12, nothingTooSmall), -1.0e12);
            expectDelta(limitGroupDelta(noStart, 1.0e12, nothingTooSmall), 7.0);
            // Two members that each limit one side are one member's bounds
            expectDelta(limitGroupDelta({noEnd.front(), noStart.front()}, 100.0, nothingTooSmall), 7.0);
            expectDelta(limitGroupDelta({noEnd.front(), noStart.front()}, -100.0, nothingTooSmall), -2.0);
        }
    }
};

static GroupLimitTests groupLimitTests;

}  // namespace MoTool::Tests
