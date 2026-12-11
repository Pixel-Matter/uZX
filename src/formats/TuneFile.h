#pragma once

#include <JuceHeader.h>

#include <optional>

#include "tracker/TrackerModule.h"

namespace MoTool::uZX {

/** Reads a PSG as a tune of one chip, without a title, table or rows; empty when the bytes are not a PSG. */
std::optional<TrackerModule> readPsgModule(const juce::MemoryBlock& bytes);

/** Reads a tune from its bytes: a PSG, else a TAYM, else an MTC of tunes read as these are, else a tracker
    module. Empty when the bytes are none of them or hold no music. */
std::optional<TrackerModule> readTune(const juce::MemoryBlock& bytes);

/** The file extensions of the tunes readTune reads, lower case, without the dot: PSG first, then TAYM, MTC and
    the tracker modules. */
const juce::StringArray& getTuneExtensions();

}  // namespace MoTool::uZX
