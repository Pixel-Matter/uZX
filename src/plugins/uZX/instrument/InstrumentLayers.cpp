#include "InstrumentLayers.h"

#include "InstrumentModifiers.h"
#include "InstrumentSteps.h"
#include "../../../models/Ids.h"

namespace MoTool::uZX::InstrumentLayers {

namespace {

/** Reads a copy: values it lacks are written into a tree as they are read (ParameterValue::referTo). */
template <typename Params>
void read(Params& params, const juce::ValueTree& tree) {
    auto values = tree.createCopy();
    params.referTo(values, nullptr);
}

}  // namespace

bool isPart(const juce::ValueTree& tree) {
    return tree.hasType(MoTool::IDs::LAYER) || tree.hasType(MoTool::IDs::STEPS) || tree.hasType(MoTool::IDs::MODIFIER)
        || tree.hasType(MoTool::IDs::ROUTE);
}

void copyParts(const juce::ValueTree& from, juce::ValueTree& to, juce::UndoManager* undo) {
    for (int i = to.getNumChildren(); --i >= 0;)
        if (isPart(to.getChild(i)))
            to.removeChild(i, undo);
    for (const auto& child : from)
        if (isPart(child))
            to.appendChild(child.createCopy(), undo);
}

juce::ValueTree getInstrument(juce::ValueTree part) {
    while (isPart(part))
        part = part.getParent();
    return part;
}

std::vector<juce::ValueTree> getAdded(const juce::ValueTree& instrument) {
    std::vector<juce::ValueTree> layers;
    for (const auto& child : instrument)
        if (child.hasType(MoTool::IDs::LAYER) && layers.size() + 1 < ChipPatch::maxLayers)
            layers.push_back(child);
    return layers;
}

bool canAdd(const juce::ValueTree& instrument) {
    return getAdded(instrument).size() + 1 < ChipPatch::maxLayers;
}

juce::ValueTree getLayer(const juce::ValueTree& instrument, size_t number) {
    if (number == 0)
        return instrument;
    const auto added = getAdded(instrument);
    return number <= added.size() ? added[number - 1] : juce::ValueTree();
}

void add(juce::ValueTree instrument, size_t copied, juce::UndoManager& undo) {
    const auto original = getLayer(instrument, copied);
    if (! canAdd(instrument) || ! original.isValid())
        return;
    juce::ValueTree layer(MoTool::IDs::LAYER);
    ChipInstrumentFx::LayerParameters values;
    read(values, original);
    values.copyTo(layer);
    for (const auto& child : original)
        if (child.hasType(MoTool::IDs::STEPS) || InstrumentModifiers::isOfLayer(child))
            layer.appendChild(child.createCopy(), nullptr);
    undo.beginNewTransaction("Add Layer");
    instrument.appendChild(layer, &undo);
}

void remove(const juce::ValueTree& layer, juce::UndoManager& undo) {
    undo.beginNewTransaction("Remove Layer");
    layer.getParent().removeChild(layer, &undo);
}

ChipPatch compile(const juce::ValueTree& instrument) {
    auto layers = getAdded(instrument);
    layers.insert(layers.begin(), instrument);
    ChipPatch patch;
    std::vector<InstrumentModifiers::LayerParts> parts;
    for (const auto& layer : layers) {
        ChipInstrumentFx::LayerParameters params;
        read(params, layer);
        parts.push_back(params.addTo(patch));
        InstrumentSteps::addTo(patch, parts.back().layer, layer);
    }
    InstrumentModifiers::addTo(patch, instrument, parts);
    return patch;
}

ChipPatch compilePatch(const juce::ValueTree& instrument) {
    ChipInstrumentFx::OscParameters params;
    read(params, instrument);
    return params.patch(compile(instrument));
}

}  // namespace MoTool::uZX::InstrumentLayers
