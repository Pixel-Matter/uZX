#pragma once

#include <JuceHeader.h>

#include <vector>

namespace MoTool {

//==============================================================================
/**
    How far a group goes as one. What is moved or stretched together goes by one delta, so it keeps its shape:
    the delta is cut to what the tightest member can take, and no member is limited alone.

    Numbers along one axis, whatever they count: beats, keys. The caller says what each member spans on the
    axis and what it must stay within. A group that moves along two axes is limited on each.
*/

/** A member of a group, on the axis the group moves along. */
struct GroupMember
{
    juce::Range<double> extent;  // what it spans
    juce::Range<double> bounds;  // what it must stay within: endless at an end that has no limit
};

/** The part of `wanted` that every member can take with both its ends inside its bounds. A member that is
    outside its bounds already can come back in, and goes no further out. No delta, which is 0, for a group
    without members, for a `wanted` that is no number, and where less than `smallestChange` is left of it. */
double limitGroupDelta(const std::vector<GroupMember>& members, double wanted, double smallestChange);

}  // namespace MoTool
