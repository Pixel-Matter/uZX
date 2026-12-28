#pragma once

#include <JuceHeader.h>

namespace MoTool {

/** The colour of the track at an index of the edit's track list, which the clips made on it get, of
    whatever kind. Hues rotate in OKLCH at one lightness and chroma, so only the hue differs and no track's
    clips look brighter or duller than another's. After 18 tracks they come round. */
juce::Colour getTrackColour(int trackIndex);

}  // namespace MoTool
