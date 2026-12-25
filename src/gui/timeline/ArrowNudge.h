#pragma once

#include <JuceHeader.h>

#include <optional>

#include "TimelineGrid.h"

namespace MoTool {

//==============================================================================
/** The steps of the arrow keys in a view of time and rows: how far a key takes what is selected there. What is
    selected, and what a step does to it, is its owner's.

    Left and Right go along the time axis by a step of the view's grid, and with Shift by a bar. Up and Down go
    a row, and with Shift twelve: an octave, where the rows are keys. */

/** How far an arrow key takes what is selected. */
struct ArrowNudge
{
    tracktion::TimeDuration time;  // later, or earlier when it is negative
    int rowsUp = 0;                // or down when it is negative
};

/** The nudge of an arrow key, alone or with Shift, for what starts at `start` on the grid's axis: the grid's
    steps and the bars differ in length along it (TimelineGrid::getGridStepFrom, getBarFrom). None for any
    other key, and for an arrow with Cmd, Ctrl or Alt, which are other commands' keys. */
std::optional<ArrowNudge> getArrowNudge(const KeyPress& key, const TimelineGrid& grid, tracktion::TimePosition start);

}  // namespace MoTool
