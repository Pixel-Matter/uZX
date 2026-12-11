#pragma once

#include <JuceHeader.h>

#include <functional>
#include <optional>

#include "../tracker/TrackerModule.h"

namespace MoTool::uZX {

/** Reads one track's data, a tune in its own format; empty when it can't. */
using MtcTrackReader = std::function<std::optional<TrackerModule>(const juce::MemoryBlock&)>;

/** Reads an MTC, zxtune's Multitrack Container: a tune whose chips each have a file of their own, such as the
    two PSGs of a Turbo Sound tune, in one file of IFF-like chunks. Each track's data, the first DATA chunk of
    its TRCK, is read by `readTrack`, and the tune's chips are the tracks' chips in track order, each as long
    as its track. The tune's title, author and annotation (NAME, AUTH, ANNO) come first, then what each track
    says of itself; its note table, rows and loop are those of the first track that has them.

    Empty when the bytes are not a well-formed MTC with a track, or a track can't be read or is another MTC. */
std::optional<TrackerModule> readMtcModule(const juce::MemoryBlock& bytes, const MtcTrackReader& readTrack);

/** True if the bytes begin as an MTC does. */
bool looksLikeMtc(const juce::MemoryBlock& bytes);

/** The file extensions of MTC files, lower case, without the dot. */
const juce::StringArray& getMtcExtensions();

}  // namespace MoTool::uZX
