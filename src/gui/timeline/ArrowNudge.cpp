#include "ArrowNudge.h"

namespace MoTool {

namespace {

// Up or Down with Shift: an octave of keys
constexpr int rowsWithShift = 12;

}  // namespace

std::optional<ArrowNudge> getArrowNudge(const KeyPress& key, const TimelineGrid& grid, tracktion::TimePosition start) {
    const auto mods = key.getModifiers();
    if (mods.withoutFlags(ModifierKeys::shiftModifier).isAnyModifierKeyDown())
        return std::nullopt;

    const bool withShift = mods.isShiftDown();
    const int code = key.getKeyCode();
    if (code == KeyPress::leftKey || code == KeyPress::rightKey) {
        const bool later = code == KeyPress::rightKey;
        return ArrowNudge {withShift ? grid.getBarFrom(start, later) : grid.getGridStepFrom(start, later), 0};
    }
    if (code == KeyPress::upKey || code == KeyPress::downKey) {
        const int rows = withShift ? rowsWithShift : 1;
        return ArrowNudge {{}, code == KeyPress::upKey ? rows : -rows};
    }
    return std::nullopt;
}

}  // namespace MoTool
