#include "InstrumentLayers.h"

#include "../../../models/Ids.h"

namespace MoTool::uZX::InstrumentLayers {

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

void add(juce::ValueTree instrument, ChipInstrumentFx::LayerValues& copied, juce::UndoManager& undo) {
    if (! canAdd(instrument))
        return;
    juce::ValueTree layer(MoTool::IDs::LAYER);
    copied.copyTo(layer);
    undo.beginNewTransaction("Add Layer");
    instrument.appendChild(layer, &undo);
}

void remove(const juce::ValueTree& layer, juce::UndoManager& undo) {
    undo.beginNewTransaction("Remove Layer");
    layer.getParent().removeChild(layer, &undo);
}

namespace {

/** Reads a copy: values it lacks are written into a tree as they are read (ParameterValue::referTo). */
template <typename Params>
void read(Params& params, const juce::ValueTree& tree) {
    auto values = tree.createCopy();
    params.referTo(values, nullptr);
}

}  // namespace

ChipPatch compile(const juce::ValueTree& instrument) {
    auto layers = getAdded(instrument);
    layers.insert(layers.begin(), instrument);
    ChipPatch patch;
    for (const auto& layer : layers) {
        ChipInstrumentFx::LayerParameters params;
        read(params, layer);
        params.addTo(patch);
    }
    return patch;
}

ChipPatch compilePatch(const juce::ValueTree& instrument) {
    ChipInstrumentFx::OscParameters params;
    read(params, instrument);
    return params.patch(compile(instrument));
}

}  // namespace MoTool::uZX::InstrumentLayers
