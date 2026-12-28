#pragma once

#include <JuceHeader.h>
#include <vector>

#include "ChipInstrument.h"

namespace MoTool::uZX::InstrumentLayers {

//==============================================================================
/**
    The layers of an instrument, the plugin's own in its state or one of the project's palette. The values of the
    first are on the instrument's tree itself, where the plugin's own are automated; each other has a LAYER
    child with the same values (ChipInstrumentFx::LayerValues). See docs/design/instruments.md.
*/

/** The layers after the first. */
std::vector<juce::ValueTree> getAdded(const juce::ValueTree& instrument);
bool canAdd(const juce::ValueTree& instrument);
/** Adds a layer with the values of another, after the last. One undo step. */
void add(juce::ValueTree instrument, ChipInstrumentFx::LayerValues& copied, juce::UndoManager&);
/** Removes one of getAdded(). One undo step. */
void remove(const juce::ValueTree& layer, juce::UndoManager&);

/** The layers with their envelopes, for OscParameters::patch(). */
ChipPatch compile(const juce::ValueTree& instrument);
/** What a note plays of an instrument with the values its tree has. */
ChipPatch compilePatch(const juce::ValueTree& instrument);

}  // namespace MoTool::uZX::InstrumentLayers
