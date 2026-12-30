#pragma once

#include <JuceHeader.h>

#include <optional>
#include <vector>

#include "../../models/NoteEdits.h"
#include "TrackPitchAxis.h"

namespace MoTool {

//==============================================================================
/**
    The pitch axis of the note editor: a lane for each of MIDI's 128 keys, every lane as tall as the next,
    the highest key on top. A value: where a view of some height stands on the keys, how tall it has their
    lanes, and so where each key is in it.

    A view is placed by the key at its bottom edge, which is the editor's pitch scroll. In keys, so that a
    saved scroll shows the same notes whatever a lane's height comes to be. At the bottom, so that the notes
    stay where they are on screen while the panel grows upwards by its divider. Whatever the scroll, every
    lane starts on a whole pixel, as the lane painters draw it, and so is a whole number of them tall.
*/
class MidiPitchAxis
{
public:
    static constexpr int numKeys = NoteEdits::highestKey - NoteEdits::lowestKey + 1;
    static constexpr int middleC = 60;
    /** The height of a lane, in px: of a view whose keys were never zoomed, and the least and the most. */
    static constexpr int defaultKeyHeight = 12, minKeyHeight = 4, maxKeyHeight = 32;

    /** The axis in a view `viewHeight` px tall whose bottom edge is at `bottomKey`: 60 is the bottom of C4's
        lane, 60.5 the middle of it. The view is kept on the keys: `bottomKey` is taken as no less than 0 and
        no more than puts the top of the highest key at the view's top. A view taller than all the keys
        stands on the lowest, and is empty above the highest. `keyHeight` is taken to the nearest whole
        pixel within the limits, so that small changes to it can be added up outside. */
    MidiPitchAxis(int viewHeight, double bottomKey, double keyHeight = defaultKeyHeight);

    /** The axis in such a view with the lanes from `lowestKey` to `highestKey` in the middle of it, as far
        as the keys go: for the notes of a clip that is opened, or for middleC when it has none. */
    static MidiPitchAxis centredOn(int viewHeight, int lowestKey, int highestKey, double keyHeight = defaultKeyHeight);

    /** The same view moved by `pixels` towards the higher keys, or the lower ones when negative, as far as
        the keys go. Parts of a pixel add up over calls. */
    MidiPitchAxis scrolledBy(float pixels) const;

    /** The same view with lanes of another height, and the pitch at `y` where it is, as far as the keys go. */
    MidiPitchAxis zoomedAround(float y, double keyHeight) const;

    /** The key at the view's bottom edge, the constructor's within its limits: the scroll to save. */
    double getBottomKey() const { return bottomKey_; }
    int getViewHeight() const { return viewHeight_; }
    int getKeyHeight() const { return keyHeight_; }
    /** The keys the view spans, from the one at its bottom edge to the one at its top edge: 60 to 80 is the
        lanes of C4 to G5, whole. */
    juce::Range<double> getKeyRange() const;

    /** A lane for each key, lowest first, the same for every axis: key k's from k to k + 1, so a pitch on
        this axis is in keys, and named as getNoteName() names k. */
    static const std::vector<NoteLane>& getLanes();

    /** How the view places the lanes: for makeLaneView() and the lane painters. */
    NotesLayout makeLayout() const;

    /** The y of the top of a key's lane in the view, a whole pixel; the lane ends getKeyHeight() under it. For
        any key, in the view or not. */
    float yOfKey(int key) const;

    /** The key whose lane holds `y`, its top edge included, in the view or outside it. None above the
        highest key and below the lowest. */
    std::optional<int> keyAtY(float y) const;

    /** The lane that holds `y`, numbered as its key and counted on past the highest key and the lowest: how
        many lanes a pointer is from a key's, wherever it is. No further than two keyboards' length either
        way, which is where a y that is no number is put: below. */
    int laneAtY(float y) const;

private:
    /** laneAtY() before its limits: no number for a y that is none. */
    double getLaneNumber(float y) const;
    /** How far the bottom of the lowest key is under the view's bottom edge, in whole px. */
    int getBottomPx() const;

    int viewHeight_;
    int keyHeight_;
    double bottomKey_;
};

}  // namespace MoTool
