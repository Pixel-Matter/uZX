#pragma once

#include <JuceHeader.h>
#include "../../controllers/EditState.h"
#include "../../models/SnapLadder.h"
#include "../common/LookAndFeel.h"

namespace MoTool {

//==============================================================================
class TimelineGrid : private ZoomViewState::Listener,
                     private ValueTree::Listener,
                     private te::TempoSequence::Listener {
public:

    class Listener {
    public:
        virtual ~Listener() = default;
        virtual void gridChanged() = 0;
    };

    TimelineGrid(EditViewState& evs);

    ~TimelineGrid() override;

    std::vector<MoLookAndFeel::TimelineGridTick> getTicks();
    te::TimePosition snapTimeToVisibleGrid(te::TimePosition time) const;
    /** The visible grid's line at or after `time`, and the one at or before it. */
    te::TimePosition snapUpToVisibleGrid(te::TimePosition time) const;
    te::TimePosition snapDownToVisibleGrid(te::TimePosition time) const;
    /** The time at timeline x, not before 0: on the visible grid, or on the project's nearest frame. */
    te::TimePosition timeAtX(int x, bool onFrames) const;
    /** Where a click or drag at timeline x puts the playhead: on the visible grid when snapping is on, on the
        nearest frame when it is off or Cmd is held. */
    te::TimePosition playheadTimeAtX(int x, const ModifierKeys& mods) const;
    /** Where an arrow key moves the playhead from `time`: the visible grid's next line, or the project's
        next frame, after it or before it; never before 0. A time on a line or frame steps off it. */
    te::TimePosition stepOnVisibleGrid(te::TimePosition time, bool forward) const;
    te::TimePosition stepByFrame(te::TimePosition time, bool forward) const;

    void addListener(Listener* l);
    void removeListener(Listener* l);

private:
    SnapLadder makeSnapLadder() const;
    int getVisibleSnapLevel(const SnapLadder& ladder) const;
    std::vector<MoLookAndFeel::TimelineGridTick> makeTicks();
    void invalidateAndNotify();

    void viewRangeChanged() override;
    void valueTreePropertyChanged(ValueTree&, const Identifier&) override;
    void selectableObjectChanged(te::Selectable*) override;

    std::atomic<bool> ticksCacheValid { false };
    std::vector<MoLookAndFeel::TimelineGridTick> ticksCache;
    EditViewState& editViewState;
    ListenerList<Listener> listeners;
};

}  // namespace MoTool
