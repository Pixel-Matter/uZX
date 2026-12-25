#include "GroupLimit.h"

#include <algorithm>
#include <cmath>

namespace MoTool {

double limitGroupDelta(const std::vector<GroupMember>& members, double wanted, double smallestChange) {
    if (members.empty() || ! std::isfinite(wanted))
        return 0.0;

    double delta = wanted;
    for (const auto& member : members) {
        // Zero is always in reach, so each member can only cut what the ones before it left. A member that is
        // outside its bounds already has no room on that side, and not less than none
        const double back = std::min(0.0, member.bounds.getStart() - member.extent.getStart());
        const double forward = std::max(0.0, member.bounds.getEnd() - member.extent.getEnd());
        delta = std::clamp(delta, back, forward);
    }
    return std::abs(delta) < smallestChange ? 0.0 : delta;
}

}  // namespace MoTool
