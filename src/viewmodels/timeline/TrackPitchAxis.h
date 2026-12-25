#pragma once

#include <JuceHeader.h>

#include <functional>
#include <optional>
#include <utility>
#include <vector>

#include "../../models/tuning/TuningDetector.h"

namespace MoTool {

/** One piano-roll lane: a note's band on its axis. On a track row's axis, in normalized pitch, bounded by the
    midpoints to its neighbours; on the note editor's (MidiPitchAxis), in keys. */
struct NoteLane
{
    float lo, hi;
    int note;
    String label;
};

/** Vertical mapping of a notes view: the pitch range it spans over its height, and the height of one
    semitone. An axis makes one for a view; the lane painters place the lanes by it. */
struct NotesLayout
{
    Range<float> pitchRange;  // in the unit of the lanes' lo and hi
    float noteHeight;
    float height;

    float normToY(float norm) const { return (pitchRange.getEnd() - norm) / pitchRange.getLength() * height; }
};

/** A note's name with its octave, 60 as C4: a lane's label. Notes past MIDI's 127 are named too, as the
    lanes above B8 are. */
String getNoteName(int note);

/** Lanes for every note of a grid, lowest first, continued by octaves past the grid's
    ends to the limits of the tone range. */
std::vector<NoteLane> makeNoteLanes(const PeriodGrid& grid);

/** The grid's note nearest a tone period and the cents the period sounds above it (below, if negative).
    The grid is continued by octaves past the table's ends, as the note lanes are. An empty name if the
    grid has no notes. */
std::pair<String, int> getNearestNote(const PeriodGrid& grid, double tonePeriod);

/** The clock of the AY chip on the track, if the track has one. */
std::optional<double> getTrackChipClock(tracktion::Track&);

//==============================================================================
/**
    The pitch axis of a track row: which pitches its PSG clips' notes span, and the lanes they are read
    against. One axis for the row, since the keys column beside it, in either mode, can show only one:
    every clip on the row and the column draw from it, so notes, lanes and keys line up. Each clip shades
    these lanes for its own key; the row has a key only while they all share one.

    It follows the edit: what it gives is worked out again, when next asked for, after the clips, their
    data or tuning, the project's tuning or the chip's clock have changed.
*/
class TrackPitchAxis : private juce::ValueTree::Listener,
                       private juce::AsyncUpdater {
public:
    explicit TrackPitchAxis(tracktion::Track&);
    ~TrackPitchAxis() override;

    /** The normalized pitch the row spans: the union of the ranges of its PSG clips that draw a note,
        or the whole axis when none does. */
    Range<float> getPitchRange() const;

    /** The lanes, lowest first: of the clips' own tuning when the clips that have one all have the same
        grid, else of the project's tuning at the clock of the track's chip. None for a track without PSG
        clips. */
    const std::vector<NoteLane>& getLanes() const;

    /** The key every PSG clip on the row shades its lanes for, its own or the project's, when they all
        have the same tonic and mode; none when they differ, or for a track without PSG clips. */
    std::optional<DetectedKey> getKey() const;

    /** Advances when the range, the lanes or the key have changed. */
    int getRevision() const;

    /** Called on the message thread once the revision has advanced, once for any number of changes. */
    std::function<void()> onChange;

private:
    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree&) override { invalidate(); }
    void valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree&, int) override { invalidate(); }
    void handleAsyncUpdate() override;

    /** What the axis is read from may have changed: it is worked out again when next asked for. */
    void invalidate();
    void update() const;

    const tracktion::Track::Ptr track_;  // kept alive: a row can outlive its track's place in the edit
    juce::ValueTree editState_;
    mutable bool stale_ = true;
    mutable Range<float> pitchRange_ {0.0f, 1.0f};
    mutable PeriodGrid grid_;  // what the lanes were made of
    mutable std::vector<NoteLane> lanes_;
    mutable std::optional<DetectedKey> key_;
    mutable int revision_ = 0;
    int notifiedRevision_ = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrackPitchAxis)
};

}  // namespace MoTool
