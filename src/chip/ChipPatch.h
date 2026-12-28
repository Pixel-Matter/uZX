#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <variant>

#include "EnvelopeShape.h"
#include "LinearAdsr.h"
#include "NoteFrame.h"

namespace MoTool::uZX {

//==============================================================================
/** The key an oscillator that follows the keys in part, or not at all, counts them from: C4. */
inline constexpr double keyFollowCentre = 60.0;

/** The square wave of a layer. */
struct ToneOscillator
{
    bool on = true;
    float pitch = 0.0f;      ///< semitones, added to what it follows of the key
    float keyFollow = 1.0f;  ///< 0..1: how much of the played pitch's way from keyFollowCentre it goes; 0 is a fixed pitch
};

/** The noise of a layer. */
struct NoiseOscillator
{
    bool on = false;
    float pitch = NoteTimbre{}.noisePitch;  ///< semitones above the lowest noise, at keyFollowCentre
    int period = 0;          ///< steps of the chip's period, added to its pitch's
    float keyFollow = 0.0f;  ///< 0..1, of the pitch as it sounds, vibrato and pitch envelope included
};

/** The chip's envelope as an oscillator: it shapes the layer's level, at a pitch of its own. */
struct EnvelopeOscillator
{
    bool on = false;
    float pitch = 0.0f;  ///< semitones, as a tone's
    float keyFollow = 1.0f;
    EnvelopeShapeEnum::Enum shape{};
    bool restart = true;  ///< a note restarts it, or lets it run on
};

/** Oscillators that share a chip channel, each on or off, and the level they share. */
struct ChipLayer
{
    ToneOscillator tone{};
    NoiseOscillator noise{};
    EnvelopeOscillator envelope{};
    float level = 1.0f;  ///< 0..1, scales what is played
};

//==============================================================================
/** An LFO: a sine that starts at zero once the note is `delay` old. */
struct Lfo
{
    float rate = 0.0f;   ///< Hz
    float delay = 0.0f;  ///< seconds
};

/** Values one after another, whole numbers of the patch's `stepValues` in the unit of what they move. The last one
    stays, unless some of them repeat. Steps after those that repeat are for a key that was let go: the note goes
    to them then. */
struct Steps
{
    static constexpr int fullLevel = 15;  ///< a step that leaves all of a level: the chip's volumes

    std::uint16_t first = 0;  ///< in `stepValues`
    std::uint16_t count = 0;
    std::uint16_t loopStart = 0, loopEnd = 0;  ///< the steps that repeat, from one to before the other; none if equal
    std::uint8_t framesPerStep = 1;
    bool addUp = false;  ///< each step is added to the sum of those before it

    bool loops() const noexcept { return loopEnd > loopStart; }
};

/** What gives a value in every frame of a note, for the routes to take to their targets. */
using PatchModifier = std::variant<Adsr, Lfo, Steps>;

/** A parameter a route drives, named by what has it. Each has its unit and its rule for combining routes. */
enum class PatchTarget
{
    InstrumentPitch,  ///< semitones, added to the pitch of every layer's tone and envelope
    LayerPitch,       ///< the same for one layer
    LayerLevel,       ///< each route leaves a share of the level: all of it at the modifier's top, `1 - amount` at its bottom
    ToneOn,           ///< switches of a layer's oscillators, on above 0. The last route sets one
    NoiseOn,
    EnvelopeOn,
    NoisePitch,       ///< semitones, added to the pitch of a layer's noise
    EnvelopePitch,    ///< the same for its envelope, on top of the layer's pitch
    EnvelopeShape,    ///< the number of an EnvelopeShapeEnum. The last route sets it
};

/** Takes a modifier's value, times an amount, to one target. */
struct PatchRoute
{
    std::uint8_t source = 0;  ///< which of the patch's modifiers
    PatchTarget target = PatchTarget::InstrumentPitch;
    float amount = 1.0f;  ///< in the target's unit: semitones for a pitch, the share a route can take for a level
    std::uint8_t owner = 0;  ///< which layer has the target; none for one of the instrument
};

//==============================================================================
/**
    What an instrument or a chip effect does to a voice, as layers, modifiers and the routes from those: plain
    data of a fixed size, copied to swap it. Each layer sounds as a voice of its own. PatchPlayer plays it.
    See docs/design/chip-patch.md.
*/
struct ChipPatch
{
    static constexpr std::size_t maxLayers = 4;
    // Of each layer the ADSRs of its level and its pitch and eight lanes of 64 steps, and two LFOs for all of them
    static constexpr std::size_t maxModifiers = maxLayers * 10 + 2;
    static constexpr std::size_t maxRoutes = maxLayers * 11 + 1;
    static constexpr std::size_t maxStepValues = maxLayers * 8 * 64;

    /** Returns the layer's number, for its routes. A full patch drops the layer, and then its routes. */
    std::uint8_t addLayer(const ChipLayer& layer) noexcept {
        if (numLayers == maxLayers)
            return maxLayers;
        layers[numLayers] = layer;
        return static_cast<std::uint8_t>(numLayers++);
    }

    /** Returns the modifier's number, for its routes. A full patch drops the modifier, and then its routes. */
    std::uint8_t addModifier(const PatchModifier& modifier) noexcept {
        if (numModifiers == maxModifiers)
            return maxModifiers;
        modifiers[numModifiers] = modifier;
        return static_cast<std::uint8_t>(numModifiers++);
    }

    /** Adds steps with these values. Returns the modifier's number; a patch without room for them drops them, and
        then their routes. */
    std::uint8_t addSteps(std::span<const int> values, Steps steps) noexcept {
        if (values.size() > maxStepValues - numStepValues || numModifiers == maxModifiers)
            return maxModifiers;
        steps.first = static_cast<std::uint16_t>(numStepValues);
        steps.count = static_cast<std::uint16_t>(values.size());
        for (const int value : values)
            stepValues[numStepValues++] = static_cast<std::int8_t>(value);
        return addModifier(steps);
    }

    /** A full patch drops the route, as does one without its modifier or its layer. */
    void addRoute(const PatchRoute& route) noexcept {
        if (numRoutes < maxRoutes && route.source < numModifiers && route.owner < numLayers)
            routes[numRoutes++] = route;
    }

    std::array<ChipLayer, maxLayers> layers{};
    std::size_t numLayers = 0;
    std::array<PatchModifier, maxModifiers> modifiers{};
    std::size_t numModifiers = 0;
    std::array<std::int8_t, maxStepValues> stepValues{};
    std::size_t numStepValues = 0;
    std::array<PatchRoute, maxRoutes> routes{};
    std::size_t numRoutes = 0;
};

}  // namespace MoTool::uZX
