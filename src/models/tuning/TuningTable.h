#pragma once

#include <JuceHeader.h>

#include "TuningSystemBase.h"


namespace MoTool {


class TuningTable final : public TuningSystem {
public:
    TuningTable(
        double chipClock,
        std::unique_ptr<ReferenceTuningSystem> refTuning,
        const std::map<int, int>& periodTable,
        const String& customName
    );

    // Constructor for ProTracker-style sequential period tables
    TuningTable(
        double chipClock,
        std::unique_ptr<ReferenceTuningSystem> refTuning,
        int startingMidiNote,
        const std::vector<int>& periods,
        const String& customName
    );

    // Constructor with initializer list for convenience
    TuningTable(
        double chipClock,
        std::unique_ptr<ReferenceTuningSystem> refTuning,
        int startingMidiNote,
        std::initializer_list<int> periods,
        const String& customName
    );

    String getDescription() const override;
    TuningType getType() const override;
    int midiNoteToPeriod(double midiNote, PeriodMode mode = PeriodMode::Tone) const override;
    double periodToMidiNote(int period, PeriodMode mode = PeriodMode::Tone) const override;
    bool isDefined(int midiNote) const override;

    // Additional methods specific to TuningTable
    const std::map<int, int>& getPeriodTable() const;
    void updatePeriodTable(const std::map<int, int>& newTable);
    Range<int> getDefinedNoteRange() const;

private:
    std::map<int, int> periodTable_; // MIDI note -> chip period
    String customName_;
    int minDefinedNote_;
    int maxDefinedNote_;

    int getNotePeriod(int note) const;
    int midiNoteToPeriodRaw(double midiNote) const;
    int findClosestNoteByPeriod(int period) const;
};

}