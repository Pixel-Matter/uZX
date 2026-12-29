#pragma once

#include <JuceHeader.h>

#include <memory>

#include "TuningDetector.h"

namespace MoTool {

/** The project's tuning and key: what the notes of the project mean wherever nothing closer says. A PSG
    clip has its own, detected from its data (PsgClip::getTuning). The project's has no chip clock:
    tracks can run chips at different clocks, so periods are worked out at the clock of the chip they
    play on.

    It lives on the edit's root as IDs::projectTuningTable, projectTuningA4, projectKeyTonic and
    projectKeyScale; see Helpers::getProjectTuning. */
struct ProjectTuning
{
    BuiltinTuningType table = BuiltinTuningType::EqualTemperament;
    double a4Frequency = 440.0;            // of a computed tuning; a tracker table has its own periods
    Scale::Tonic tonic = Scale::Tonic::C;  // the key's, and a just intonation's
    Scale::ScaleType scale = Scale::ScaleType::IonianOrMajor;  // the key's

    /** Goes over to a table and the A4 it is made for. A just intonation's is not 440 Hz but 433: at the ZX Spectrum's
        clock its periods are then whole multiples of 16 in many keys, so that an envelope is in tune with its tone. */
    void pickTable(BuiltinTuningType newTable);

    /** False for a tracker table, which the A4 does not change. */
    bool usesA4() const { return ! isTrackerTable(table); }
    /** The key in the shape a PSG clip's has. */
    DetectedKey getKey() const { return {tonic, scale, 1.0f}; }

    String getLabel() const { return String(table.getShortLabel().data()); }  // "12TET", "PT #2"
    String getKeyName() const { return getKey().getName(); }                  // "E minor", "D Dorian"

    /** The tuning on a chip at this clock. A computed tuning is worked out for the clock, at the A4 and,
        for a just intonation, on the key's tonic; a tracker table is its own periods at any clock. */
    std::unique_ptr<TuningSystem> makeTuningSystem(double chipClock) const;
    /** The periods of that tuning's notes. */
    PeriodGrid makePeriodGrid(double chipClock) const;
};

namespace Helpers {

/** The edit's tuning and key: equal temperament at 440 Hz in C major where nothing is stored. A stored
    value this build cannot read (an unknown table, an A4 or a tonic out of range) is ignored. */
ProjectTuning getProjectTuning(tracktion::Edit& edit);

/** Undoable: this changes how the project sounds. */
void setProjectTuning(tracktion::Edit& edit, const ProjectTuning& tuning);

/** True for a property of the edit's root that the project tuning is read from: what a listener to
    the edit's state checks to follow it, undo and redo included. */
bool isProjectTuningProperty(const juce::Identifier& property);

}  // namespace Helpers

}  // namespace MoTool
