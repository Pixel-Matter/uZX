#pragma once

#include <JuceHeader.h>

namespace MoTool {

/** The colour of the track at an index of the edit's track list, which the clips made on it get, of
    whatever kind. Hues rotate in OKLCH at one lightness and chroma, so only the hue differs and no track's
    clips look brighter or duller than another's. After 18 tracks they come round. */
juce::Colour getTrackColour(int trackIndex);

/** Gives a clip the colour of the track it is on, while it has the colour that clips of its type start
    with: a colour that was set stays. Undoable, in the step that is open.

    For a clip that is being made or loaded. A clip the engine has inserted has a colour by then, a hue by
    its track's index that the engine gives a clip with the first colour: nothing here tells that from a
    colour somebody chose. */
void applyTrackColour(tracktion::Clip& clip);

}  // namespace MoTool
