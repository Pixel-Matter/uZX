#pragma once

#include <JuceHeader.h>
#include <vector>

#include "ChipInstrument.h"

namespace MoTool::uZX::InstrumentLayers {

//==============================================================================
/**
    The layers of an instrument, the plugin's own in its state or one of the project's palette. The values of the
    first are on the instrument's tree itself, where the plugin's own are automated; each other has a LAYER
    child with the same values (ChipInstrumentFx::LayerValues). A layer's steps are children of the tree that
    has its values (InstrumentSteps). See docs/design/instruments.md.
*/

/** Whether a tree is a part of an instrument with a place in it: a layer after the first, a lane's steps, a modifier
    or a route. */
bool isPart(const juce::ValueTree&);
/** Replaces the parts of an instrument with copies of another's. */
void copyParts(const juce::ValueTree& from, juce::ValueTree& to, juce::UndoManager*);
/** The instrument a part of one belongs to, or the tree itself if it is none. */
juce::ValueTree getInstrument(juce::ValueTree part);

/** The layers after the first. */
std::vector<juce::ValueTree> getAdded(const juce::ValueTree& instrument);
bool canAdd(const juce::ValueTree& instrument);
/** The tree of a layer by number, the first included. */
juce::ValueTree getLayer(const juce::ValueTree& instrument, size_t number);
/** Adds a copy of a layer after the last, moved by the modifiers as that is. One undo step. */
void add(juce::ValueTree instrument, size_t copied, juce::UndoManager&);
/** Removes one of getAdded(). One undo step. */
void remove(const juce::ValueTree& layer, juce::UndoManager&);

/** The layers with their envelopes and their steps, and the modifiers, for OscParameters::patch(). */
ChipPatch compile(const juce::ValueTree& instrument);
/** What a note plays of an instrument with the values its tree has. */
ChipPatch compilePatch(const juce::ValueTree& instrument);

}  // namespace MoTool::uZX::InstrumentLayers
