#include "InstrumentSteps.h"

#include <algorithm>

#include "../../../models/Ids.h"

namespace MoTool::uZX::InstrumentSteps {

namespace {

namespace Ids = MoTool::IDs;

juce::ValueTree find(const juce::ValueTree& layer, const StepLane& lane) {
    for (const auto& child : layer)
        if (child.hasType(Ids::STEPS) && child[Ids::lane].toString() == lane.id)
            return child;
    return {};
}

void holdToRange(LaneSteps& steps, const StepLane& lane) {
    if (steps.values.size() > static_cast<size_t>(maxSteps))
        steps.values.resize(static_cast<size_t>(maxSteps));
    for (auto& value : steps.values)
        value = std::clamp(value, lane.min, lane.max);
    const int count = static_cast<int>(steps.values.size());
    steps.loopEnd = std::clamp(steps.loopEnd, 0, count);
    steps.loopStart = std::clamp(steps.loopStart, 0, steps.loopEnd);
    if (steps.loopStart == steps.loopEnd)
        steps.loopStart = steps.loopEnd = 0;
    steps.framesPerStep = std::clamp(steps.framesPerStep, 1, maxFramesPerStep);
}

/** Keeps the last of the first `held` steps until the key is let go. Where steps add up, that takes one that adds
    nothing. */
void hold(LaneSteps& steps, int held) {
    if (steps.addUp || held == 0)
        steps.values.insert(steps.values.begin() + held++, 0);
    steps.loopStart = held - 1;
    steps.loopEnd = held;
}

/** Undoes hold(). Returns how many steps there are before the release. */
int unhold(LaneSteps& steps) {
    int held = steps.loopEnd;
    if (steps.addUp)
        steps.values.erase(steps.values.begin() + --held);
    steps.loopStart = steps.loopEnd = 0;
    return held;
}

}  // namespace

LaneSteps get(const juce::ValueTree& layer, const StepLane& lane) {
    const auto tree = find(layer, lane);
    LaneSteps steps;
    if (! tree.isValid())
        return steps;
    for (const auto& value : juce::StringArray::fromTokens(tree[Ids::values].toString(), false))
        steps.values.push_back(value.getIntValue());
    steps.loopStart = tree[Ids::loopStart];
    steps.loopEnd = tree[Ids::loopEnd];
    steps.framesPerStep = tree.getProperty(Ids::framesPerStep, 1);
    steps.addUp = tree[Ids::addUp];
    holdToRange(steps, lane);
    return steps;
}

void set(juce::ValueTree layer, const StepLane& lane, LaneSteps steps, juce::UndoManager* undo) {
    holdToRange(steps, lane);
    auto tree = find(layer, lane);
    if (steps.values.empty()) {
        layer.removeChild(tree, undo);
        return;
    }
    juce::StringArray values;
    for (int value : steps.values)
        values.add(juce::String(value));
    juce::ValueTree added(Ids::STEPS, {{Ids::lane, lane.id}});
    auto& to = tree.isValid() ? tree : added;
    auto* const toUndo = tree.isValid() ? undo : nullptr;
    to.setProperty(Ids::values, values.joinIntoString(" "), toUndo);
    to.setProperty(Ids::loopStart, steps.loopStart, toUndo);
    to.setProperty(Ids::loopEnd, steps.loopEnd, toUndo);
    to.setProperty(Ids::framesPerStep, steps.framesPerStep, toUndo);
    to.setProperty(Ids::addUp, steps.addUp, toUndo);
    if (! tree.isValid())
        layer.appendChild(added, undo);
}

//==============================================================================
std::optional<int> stepAt(const LaneSteps& steps, int frame, int keyUp) {
    const int count = static_cast<int>(steps.values.size());
    int step = frame / steps.framesPerStep;
    if (steps.hasRelease() && frame >= keyUp)
        step = steps.loopEnd + (frame - keyUp) / steps.framesPerStep;
    else if (steps.loops() && step >= steps.loopEnd)
        step = steps.loopStart + (step - steps.loopStart) % (steps.loopEnd - steps.loopStart);
    return step < count ? std::optional(step) : std::nullopt;
}

std::optional<int> makeStepAt(LaneSteps& steps, int frame, int keyUp, int without) {
    const auto before = steps;
    const auto valueAt = [&](int at) {
        if (const auto step = stepAt(before, at, keyUp))
            return before.values[static_cast<size_t>(*step)];
        return before.values.empty() ? without : before.addUp ? 0 : before.values.back();
    };
    const auto count = [&] { return static_cast<int>(steps.values.size()); };
    int step = 0;
    if (frame >= keyUp) {
        if (! steps.loops()) {
            if (steps.values.empty() && ! steps.addUp)
                steps.values.push_back(without);
            hold(steps, std::min(count(), (keyUp + steps.framesPerStep - 1) / steps.framesPerStep));
        }
        step = steps.loopEnd + (frame - keyUp) / steps.framesPerStep;
        while (count() <= step)
            steps.values.push_back(valueAt(keyUp + (count() - steps.loopEnd) * steps.framesPerStep));
    } else {
        step = frame / steps.framesPerStep;
        if (steps.holds() && step >= steps.loopEnd - (steps.addUp ? 1 : 0)) {
            // More steps before the one that stays
            int held = unhold(steps);
            for (; held <= step; ++held)
                steps.values.insert(steps.values.begin() + held, valueAt(held * steps.framesPerStep));
            hold(steps, held);
        } else if (steps.loops()) {
            return stepAt(steps, frame, keyUp);
        }
        while (count() <= step)
            steps.values.push_back(valueAt(count() * steps.framesPerStep));
    }
    if (count() > maxSteps) {
        steps = before;
        return {};
    }
    return step;
}

void loopFrom(LaneSteps& steps, int step) {
    if (steps.hasRelease() && steps.holds())
        steps.loopEnd = unhold(steps);
    else if (! steps.loops())
        steps.loopEnd = static_cast<int>(steps.values.size());
    steps.loopStart = std::clamp(step, 0, std::max(0, steps.loopEnd - 1));
}

void loopTo(LaneSteps& steps, int step) {
    const bool release = steps.hasRelease(), held = steps.holds();
    const int from = steps.loops() && ! held ? std::min(steps.loopStart, step) : 0;
    if (release) {
        const int before = held ? unhold(steps) : steps.loopEnd;
        step = std::clamp(step, 0, std::max(0, before - 1));
        if (step + 1 < before)
            steps.values.erase(steps.values.begin() + step + 1, steps.values.begin() + before);
    }
    steps.loopStart = from;
    steps.loopEnd = step + 1;
}

void clearLoop(LaneSteps& steps) {
    if (steps.hasRelease() && ! steps.holds())
        hold(steps, steps.loopEnd);
    else if (! steps.hasRelease())
        steps.loopStart = steps.loopEnd = 0;
}

void clearRelease(LaneSteps& steps) {
    if (! steps.hasRelease())
        return;
    steps.values.resize(static_cast<size_t>(steps.loopEnd));
    if (steps.holds())
        unhold(steps);
}

void endAt(LaneSteps& steps, int step) {
    if (step + 1 == steps.loopEnd)
        return;  // the last before the release, or of a loop without one
    const auto after = steps.values.begin() + step + 1;
    if (! steps.hasRelease() || step >= steps.loopEnd) {
        steps.values.erase(after, steps.values.end());
        return;
    }
    const bool held = steps.holds();
    steps.values.erase(after, steps.values.begin() + steps.loopEnd);
    steps.loopEnd = step + 1;
    if (held || steps.loopStart > step)
        hold(steps, steps.loopEnd);
}

void setAddUp(LaneSteps& steps, bool addUp) {
    const bool held = steps.holds();
    const int before = held ? unhold(steps) : 0;
    steps.addUp = addUp;
    if (held)
        hold(steps, before);
}

//==============================================================================
void addTo(ChipPatch& patch, std::uint8_t layerNumber, const juce::ValueTree& layer) {
    for (const auto& lane : stepLanes) {
        auto steps = get(layer, lane);
        if (steps.values.empty())
            continue;
        if (lane.max == 1)
            for (auto& value : steps.values)
                value *= Steps::fullLevel;  // a switch is on from all of a modifier's range
        const auto modifier = patch.addSteps(steps.values, {.loopStart = static_cast<std::uint16_t>(steps.loopStart),
                                                            .loopEnd = static_cast<std::uint16_t>(steps.loopEnd),
                                                            .framesPerStep = static_cast<std::uint8_t>(steps.framesPerStep),
                                                            .addUp = steps.addUp});
        patch.addRoute({.source = modifier, .target = lane.target, .owner = layerNumber});
    }
}

}  // namespace MoTool::uZX::InstrumentSteps
