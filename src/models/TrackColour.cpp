#include "TrackColour.h"

#include <cmath>

#include "../util/Oklch.h"

namespace MoTool {

juce::Colour getTrackColour(int trackIndex) {
    // C 0.12 is the largest chroma sRGB can show at L 0.72 for every hue
    // TODO make clip colors use themed palette
    constexpr int steps = 18;
    const float hue = 140.0f + static_cast<float>(trackIndex % steps) * 360.0f / steps;
    return Oklch::toColour({0.72f, 0.12f, std::fmod(hue, 360.0f)});
}

void applyTrackColour(tracktion::Clip& clip) {
    if (const auto* track = clip.getTrack(); track != nullptr && clip.getColour() == clip.getDefaultColour())
        clip.setColour(getTrackColour(track->getIndexInEditTrackList()));
}

}  // namespace MoTool
