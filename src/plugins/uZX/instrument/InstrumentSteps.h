#pragma once

#include <JuceHeader.h>
#include <array>
#include <optional>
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
inline constexpr std::array<StepLane, 9> stepLanes {{
    {PatchTarget::LayerLevel, "level", "Level", 0, Steps::fullLevel},
    {PatchTarget::LayerPitch, "pitch", "Pitch", -48, 48},
    {PatchTarget::ToneOn, "toneOn", "Tone", 0, 1},
    {PatchTarget::NoiseOn, "noiseOn", "Noise", 0, 1},
    {PatchTarget::NoisePitch, "noisePitch", "N Pitch", -60, 60},
    {PatchTarget::EnvelopeOn, "envelopeOn", "Env", 0, 1},
    {PatchTarget::EnvelopePitch, "envelopePitch", "E Pitch", -48, 48},
    {PatchTarget::EnvelopeShape, "envelopeShape", "E Shape", 0, 7},
    {PatchTarget::LayerPan, "pan", "Pan", 0, 3},
}};

/** The steps of one lane. */
struct LaneSteps
{
    std::vector<int> values;
    int loopStart = 0, loopEnd = 0;  ///< the steps that repeat, from one to before the other; none where they are equal
    int framesPerStep = 1;
    bool addUp = false;  ///< each step is added to the sum of those before it

    bool operator==(const LaneSteps&) const = default;

    bool loops() const { return loopEnd > loopStart; }
    /** Whether steps are played once the key is let go: those after a loop. */
    bool hasRelease() const { return loops() && loopEnd < static_cast<int>(values.size()); }
    /** Whether the loop only keeps the step before the release until that comes, and repeats nothing. */
    bool holds() const { return loopEnd - loopStart == 1 && (! addUp || values[static_cast<size_t>(loopStart)] == 0); }
};

//==============================================================================
/** The steps in the tree of a layer (InstrumentLayers), a STEPS child for each lane that has any. */
namespace InstrumentSteps {

inline constexpr int maxSteps = 64, maxFramesPerStep = 16;

/** The lane's steps, held to what they can be. No values where it has none. */
LaneSteps get(const juce::ValueTree& layer, const StepLane&);
/** Writes the steps, held to what they can be, as part of the current undo step. Without values the lane has none. */
void set(juce::ValueTree layer, const StepLane&, LaneSteps, juce::UndoManager*);

/** The step that is played in a frame of a note whose key is let go in the frame `keyUp`, one that repeats too. None
    where the steps have come to an end, and the last one stays. */
std::optional<int> stepAt(const LaneSteps&, int frame, int keyUp);

// Changes to steps, as they are drawn. What is played before the key is let go never moves what is played after it

/** Gives a frame a step to draw in, and returns it: a repeated one is that of its loop. The frames before it sound as
    they did, and `without` is the value of a lane that has no steps yet. A frame from `keyUp` on gets one of the
    release. None where the lane is full. */
std::optional<int> makeStepAt(LaneSteps&, int frame, int keyUp, int without);
/** Makes the steps repeat from one on, up to where they did or else to the last. */
void loopFrom(LaneSteps&, int step);
/** Makes the steps repeat up to one. Those after it are the release, unless there is one: then they go. */
void loopTo(LaneSteps&, int step);
/** Takes the repeats away, and leaves the release. */
void clearLoop(LaneSteps&);
void clearRelease(LaneSteps&);
/** Removes the steps after one, up to the release or, for one of the release, to the end. */
void endAt(LaneSteps&, int step);
void setAddUp(LaneSteps&, bool);

/** Adds the steps of all the lanes to a patch, for its layer of that number. */
void addTo(ChipPatch&, std::uint8_t layerNumber, const juce::ValueTree& layer);

}  // namespace InstrumentSteps

}  // namespace MoTool::uZX
