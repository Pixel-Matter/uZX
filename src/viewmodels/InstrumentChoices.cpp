#include "InstrumentChoices.h"

#include "../models/Ids.h"
#include "../models/InstrumentPalette.h"
#include "../plugins/uZX/instrument/ChipInstrument.h"

namespace MoTool {

InstrumentChoices::InstrumentChoices(tracktion::Edit& edit) : edit_(edit), editState_(edit.state) {
    editState_.addListener(this);
}

InstrumentChoices::~InstrumentChoices() {
    cancelPendingUpdate();
    editState_.removeListener(this);
}

std::vector<InstrumentChoices::Choice> InstrumentChoices::get() const {
    std::vector<Choice> choices {{InstrumentPalette::ownSlot, "Device's Own"}};
    for (const auto& instrument : InstrumentPalette::getInstruments(edit_))
        choices.push_back({InstrumentPalette::getSlot(instrument), InstrumentPalette::getName(instrument)});
    return choices;
}

void InstrumentChoices::valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier& id) {
    const bool isName = id == tracktion::IDs::name && InstrumentPalette::isInstrument(tree);
    if (isName || id == uZX::IDs::shownInstrument || id == IDs::instrument)
        triggerAsyncUpdate();
}

void InstrumentChoices::valueTreeChildAdded(juce::ValueTree& parent, juce::ValueTree& child) {
    // A device too: the track may get its instrument, or lose it
    if (parent.hasType(IDs::PALETTE) || child.hasType(IDs::PALETTE) || child.hasType(IDs::LAYER)
        || child.hasType(IDs::MODIFIER) || child.hasType(tracktion::IDs::PLUGIN))
        triggerAsyncUpdate();
}

void InstrumentChoices::valueTreeChildRemoved(juce::ValueTree& parent, juce::ValueTree& child, int) {
    valueTreeChildAdded(parent, child);
}

void InstrumentChoices::handleAsyncUpdate() {
    if (onChange != nullptr)
        onChange();
}

}  // namespace MoTool
