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
