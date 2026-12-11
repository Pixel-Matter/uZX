#pragma once

#include <JuceHeader.h>

#include "../../models/TimerSpans.h"
#include "../../models/tuning/TuningDetector.h"
#include "../../models/tuning/TuningRegistry.h"
#include "../../plugins/uZX/aychip/aychip.h"
#include "../psg/PsgData.h"

#include <optional>
#include <vector>

namespace MoTool::uZX {

//==============================================================================
/** A ZX Spectrum tracker module (PT3, PT2, STC, ASC, SQT, Vortex Tracker text, a Turbo Sound
    pair, ...) as zxtune's players play it, up to its loop.
*/
struct TrackerModule {
    /** A chip's timers: timed register writes between its frames, which a TAYM has. */
    struct Timers {
        juce::MemoryBlock bank;          // the lanes and actions the commands index, as ClipTimers keeps them
        int chipIndex = 0;               // the chip in that bank
        std::vector<TimerEvent> events;  // the commands in frame order; empty for a chip without timers
        bool unplayable = false;         // true if some of the chip's timers cannot be played here
    };

    /** One chip of the tune: its frames, and what the tune says of the chip itself. */
    struct Chip {
        PsgData psg;                    // the AY registers of every frame, at the module's frame rate
        std::optional<double> clock;    // Hz, when the tune stores it (Vortex Tracker's text modules and TAYMs do)
        std::optional<ChipType> type;   // AY or YM, when the tune says which (a TAYM does)
        bool mono = false;              // the tune says the chip is heard in mono (a TAYM may)
        Timers timers;
    };

    /** One per chip, two or three for Turbo Sound: all the same length, but for an MTC's, each as long as its
        track, as the files of a Turbo Sound set are. */
    std::vector<Chip> chips;
    /** What the tune says of itself, keyed as a project's metadata (ProjectMetadata); only what it states. */
    juce::StringPairArray metadata;
    /** The tracker's note table, when it is one of uZX's presets; else left to detection. */
    std::optional<BuiltinTuningType> table;
    /** The tracker's computed tuning, when it states one instead of a table (Bitphase's custom 12TET). */
    std::optional<TuningFit> fit;
    std::vector<size_t> rowStarts;  // the frame each pattern row starts at, in play order
    /** The frame each position of the order list starts at, in play order: every one is a row start,
        and a bar line as the tracker shows the tune. Empty for a tune that states no patterns (a TAYM). */
    std::vector<size_t> patternStarts;
    /** The frame the tune loops back to, 0 for its start; none when it doesn't loop (a PSG, a TAYM without a loop).
        A tracker module always loops. */
    std::optional<size_t> loopFrame;
};

/** Adds to `tune` what `more` says of it and `tune` leaves out, as the files of one tune do, where the first to
    state a fact states it for all: its metadata (see ProjectMetadata::fillEmpty), note table or fit, rows with
    their patterns, and loop. Not its chips. */
void addFacts(TrackerModule& tune, const TrackerModule& more);

/** Empty when the bytes are not a module of a supported format. */
std::optional<TrackerModule> readTrackerModule(const juce::MemoryBlock& bytes);

/** The file extensions of the formats readTrackerModule reads, lower case, without the dot. */
const juce::StringArray& getTrackerModuleExtensions();

}  // namespace MoTool::uZX
