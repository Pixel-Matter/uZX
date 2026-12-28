#pragma once

#include <JuceHeader.h>
#include <array>
#include <vector>

#include "../../../chip/ChipPatch.h"

namespace MoTool::uZX {

/** A parameter of a layer that steps can move. */
struct StepLane
{
    PatchTarget target;
    const char* id;    ///< in the project's file
    const char* name;  ///< on screen
    int min, max;      ///< of a step
};

/** The lanes of a layer, in the order they are shown. */
inline constexpr std::array<StepLane, 8> stepLanes {{
    {PatchTarget::LayerLevel, "level", "Level", 0, Steps::fullLevel},
    {PatchTarget::LayerPitch, "pitch", "Pitch", -48, 48},
    {PatchTarget::ToneOn, "toneOn", "Tone", 0, 1},
    {PatchTarget::NoiseOn, "noiseOn", "Noise", 0, 1},
    {PatchTarget::NoisePitch, "noisePitch", "N Pitch", -60, 60},
    {PatchTarget::EnvelopeOn, "envelopeOn", "Env", 0, 1},
    {PatchTarget::EnvelopePitch, "envelopePitch", "E Pitch", -48, 48},
    {PatchTarget::EnvelopeShape, "envelopeShape", "E Shape", 0, 7},
}};

/** The steps of one lane. */
struct LaneSteps
{
    std::vector<int> values;
    int loopStart = 0, loopEnd = 0;  ///< the steps that repeat, from one to before the other; none where they are equal
    int framesPerStep = 1;
    bool addUp = false;  ///< each step is added to the sum of those before it

    bool operator==(const LaneSteps&) const = default;
};

//==============================================================================
/** The steps in the tree of a layer (InstrumentLayers), a STEPS child for each lane that has any. */
namespace InstrumentSteps {

inline constexpr int maxSteps = 64, maxFramesPerStep = 16;

/** The lane's steps, held to what they can be. No values where it has none. */
LaneSteps get(const juce::ValueTree& layer, const StepLane&);
/** Writes the steps, held to what they can be, as part of the current undo step. Without values the lane has none. */
void set(juce::ValueTree layer, const StepLane&, LaneSteps, juce::UndoManager*);

/** Adds the steps of all the lanes to a patch, for its layer of that number. */
void addTo(ChipPatch&, std::uint8_t layerNumber, const juce::ValueTree& layer);

}  // namespace InstrumentSteps

}  // namespace MoTool::uZX
