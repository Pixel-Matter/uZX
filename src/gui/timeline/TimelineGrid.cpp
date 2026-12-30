#include "TimelineGrid.h"
#include "../common/LookAndFeel.h"
#include "../../models/EditUtilities.h"
#include "../../models/Ids.h"

using namespace std::literals;
using namespace juce;

namespace MoTool {

//==============================================================================
TimelineGrid::TimelineGrid(EditViewState& evs)
    : TimelineGrid(evs, evs.zoom)
{}

TimelineGrid::TimelineGrid(EditViewState& evs, ZoomViewState& z)
    : te::TempoSequence::Listener {evs.edit.tempoSequence}
    , editViewState(evs)
    , zoom(z)
{
    zoom.addListener(this);
    editViewState.edit.state.addListener(this);
}

TimelineGrid::~TimelineGrid() {
    zoom.removeListener(this);
    editViewState.edit.state.removeListener(this);
}

std::vector<MoLookAndFeel::TimelineGridTick> TimelineGrid::getTicks() {
    if (ticksCacheValid)
        return ticksCache;

    auto newTicks = makeTicks();
    ticksCache.swap(newTicks);
    ticksCacheValid = true;
    return ticksCache;
}

te::TimePosition TimelineGrid::timeAtX(int x, bool onFrames) const {
    const auto time = jmax(te::TimePosition(), zoom.xToTime(x));
    if (!onFrames)
        return snapTimeToVisibleGrid(time);
    const auto fps = Helpers::getProjectFps(editViewState.edit);
    return te::TimePosition::fromSeconds(std::round(time.inSeconds() * fps) / fps);
}

te::TimePosition TimelineGrid::playheadTimeAtX(int x, const ModifierKeys& mods) const {
    return timeAtX(x, mods.isCommandDown() || !editViewState.shouldSnapPlayheadToGrid());
}

// A playhead this close to a line or frame is on it: past float noise, far short of a frame (5 ms at 200 fps)
static constexpr double onStepTolerance = 1.0e-4;

te::TimePosition TimelineGrid::stepOnVisibleGrid(te::TimePosition time, bool forward) const {
    const auto nudge = te::TimeDuration::fromSeconds(onStepTolerance);
    return forward ? snapUpToVisibleGrid(time + nudge) : snapDownToVisibleGrid(jmax(te::TimePosition(), time - nudge));
}

te::TimePosition TimelineGrid::stepByFrame(te::TimePosition time, bool forward) const {
    const auto fps = Helpers::getProjectFps(editViewState.edit);
    const auto frame = forward ? std::floor((time.inSeconds() + onStepTolerance) * fps) + 1.0
                               : std::ceil((time.inSeconds() - onStepTolerance) * fps) - 1.0;
    return te::TimePosition::fromSeconds(jmax(0.0, frame) / fps);
}

te::TimeRange TimelineGrid::getVisibleGridStepAt(te::TimePosition time) const {
    const auto ladder = makeSnapLadder();
    const int level = getVisibleSnapLevel(ladder);
    const auto& tempos = editViewState.edit.tempoSequence;
    const auto onOrAfterLine = jmax(te::TimePosition(), time) + te::TimeDuration::fromSeconds(onStepTolerance);
    const auto start = ladder.roundDown(level, onOrAfterLine, tempos);
    return {start, ladder.getNextTick(level, start, tempos)};
}

te::TimeRange TimelineGrid::getVisibleGridStepsOver(te::TimeRange range) const {
    // A step holds the times before its end: one that ends where the range does is the last
    const auto beforeEnd = range.getEnd() - te::TimeDuration::fromSeconds(2.0 * onStepTolerance);
    return {getVisibleGridStepAt(range.getStart()).getStart(), getVisibleGridStepAt(beforeEnd).getEnd()};
}

te::TimePosition TimelineGrid::snapDragged(te::TimePosition grabbed, te::TimeDuration travel) const {
    const auto taken = grabbed + travel;
    const auto onLine = snapTimeToVisibleGrid(jmax(te::TimePosition(), taken));
    // Its own place is as far from where the pointer takes it as the pointer went
    return std::abs((onLine - taken).inSeconds()) < std::abs(travel.inSeconds()) ? onLine : grabbed;
}

te::TimeDuration TimelineGrid::getGridStepFrom(te::TimePosition time, bool forward) const {
    const auto holding = getVisibleGridStepAt(time);
    if (forward)
        return holding.getLength();
    // The step that ends where this one starts. The first has none before it
    const auto lineBefore = stepOnVisibleGrid(holding.getStart(), false);
    return lineBefore < holding.getStart() ? lineBefore - holding.getStart() : -holding.getLength();
}

te::TimeDuration TimelineGrid::getBarFrom(te::TimePosition time, bool forward) const {
    const auto& tempos = editViewState.edit.tempoSequence;
    const auto startOfBar = [&](int bar) { return tempos.toTime(te::tempo::BarsAndBeats {bar, {}, 0}); };
    // The time of a bar's start may read back as a hair before the bar
    const auto onOrAfterLine = jmax(te::TimePosition(), time) + te::TimeDuration::fromSeconds(onStepTolerance);
    const int holding = tempos.toBarsAndBeats(onOrAfterLine).bars;
    const int from = forward ? holding : jmax(0, holding - 1);
    const auto length = startOfBar(from + 1) - startOfBar(from);
    return forward ? length : -length;
}

void TimelineGrid::addListener(Listener* l) { listeners.add(l); }
void TimelineGrid::removeListener(Listener* l) { listeners.remove(l); }

void TimelineGrid::invalidateAndNotify() {
    ticksCacheValid = false;
    listeners.call(&TimelineGrid::Listener::gridChanged);
}

SnapLadder TimelineGrid::makeSnapLadder() const {
    return Helpers::makeSnapLadder(editViewState.edit, zoom.getRange().getStart());
}

int TimelineGrid::getVisibleSnapLevel(const SnapLadder& ladder) const {
    auto& edit = editViewState.edit;
    const auto& tempo = edit.tempoSequence.getTempoAt(zoom.getRange().getStart());
    const bool triplets = edit.tempoSequence.isTripletsAtTime(zoom.getRange().getStart());

    return ladder.getBestLevel(zoom.getTimePerPixel(), 12.0, tempo, triplets);
}

te::TimePosition TimelineGrid::snapTimeToVisibleGrid(te::TimePosition time) const {
    const auto ladder = makeSnapLadder();
    return ladder.roundNearest(getVisibleSnapLevel(ladder), time, editViewState.edit.tempoSequence);
}

te::TimePosition TimelineGrid::snapUpToVisibleGrid(te::TimePosition time) const {
    const auto ladder = makeSnapLadder();
    return ladder.roundUp(getVisibleSnapLevel(ladder), time, editViewState.edit.tempoSequence);
}

te::TimePosition TimelineGrid::snapDownToVisibleGrid(te::TimePosition time) const {
    const auto ladder = makeSnapLadder();
    return ladder.roundDown(getVisibleSnapLevel(ladder), time, editViewState.edit.tempoSequence);
}

std::vector<MoLookAndFeel::TimelineGridTick> TimelineGrid::makeTicks() {
    std::vector<MoLookAndFeel::TimelineGridTick> ticks;

    auto& edit = editViewState.edit;
    const auto& ts = edit.tempoSequence;
    const auto range = zoom.getRange();
    const auto& tempo = ts.getTempoAt(range.getStart());
    const auto timePerPixel = zoom.getTimePerPixel();
    const bool triplets = ts.isTripletsAtTime(range.getStart());

    const auto ladder = makeSnapLadder();

    // Three display levels, finest first: short unlabeled ticks, labeled medium
    // ticks, and the next structural milestone (beat, bar, bar group, ...).
    const int fine = getVisibleSnapLevel(ladder);
    const int medium = ladder.getBestLevel(timePerPixel, 48.0, tempo, triplets);
    const int coarse = ladder.getMilestoneAfter(medium);

    std::vector<int> displayLevels { fine };
    if (medium != fine)
        displayLevels.push_back(medium);
    if (coarse != displayLevels.back())
        displayLevels.push_back(coarse);
    while (displayLevels.size() < 3) {
        const auto milestone = ladder.getMilestoneAfter(displayLevels.back());
        if (milestone == displayLevels.back())
            break;
        displayLevels.push_back(milestone);
    }

    const auto visualOffset = 3 - displayLevels.size();
    const auto mediumIndex = medium == fine ? (size_t) 0 : (size_t) 1;

    auto time = jmax(te::TimePosition(), ladder.roundUp(fine, range.getStart(), ts));

    while (time < range.getEnd()) {
        // The coarsest display level this tick lies on.
        size_t matched = 0;
        for (size_t i = displayLevels.size(); --i > 0;) {
            if (ladder.isOnGrid(displayLevels[i], time, ts)) {
                matched = i;
                break;
            }
        }

        String label;
        if (matched >= mediumIndex)
            label = ladder.getLabel(displayLevels[matched], time, ts);

        const auto x = roundToInt(zoom.timeToX(time));
        ticks.push_back({ x, visualOffset + matched, label });

        const auto next = ladder.getNextTick(fine, time, ts);
        if (next <= time) {
            jassertfalse;
            break;
        }
        time = next;
    }

    return ticks;
}

void TimelineGrid::viewRangeChanged() {
    ticksCacheValid = false;
}

void TimelineGrid::valueTreePropertyChanged(ValueTree&, const Identifier& property) {
    if (property == IDs::timecodeDisplayMode
        || property == IDs::projectFps
        || property == IDs::gridSubdivision
        || property == te::IDs::timecodeFormat)
        invalidateAndNotify();
}

void TimelineGrid::selectableObjectChanged(te::Selectable*) {
    invalidateAndNotify();
}

}  // namespace MoTool
