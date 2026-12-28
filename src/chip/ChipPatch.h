#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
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

/** What gives a value in every frame of a note, for the routes to take to their targets. */
using PatchModifier = std::variant<Adsr, Lfo>;

/** A parameter a route drives, named by what has it. Each has its unit and its rule for combining routes. */
enum class PatchTarget
{
    InstrumentPitch,  ///< semitones, added to the pitch of every layer's tone and envelope
    LayerPitch,       ///< the same for one layer
    LayerLevel,       ///< each route leaves a share of the level: all of it at the modifier's top, `1 - amount` at its bottom
};

/** Takes a modifier's value, times an amount, to one target. */
struct PatchRoute
{
    std::uint8_t source = 0;  ///< which of the patch's modifiers
    PatchTarget target = PatchTarget::InstrumentPitch;
    float amount = 1.0f;  ///< in the target's unit: semitones for a pitch, the share a route can take for a level
    std::uint8_t layer = 0;  ///< which layer's, for a target a layer has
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
    static constexpr std::size_t maxModifiers = 24;
    static constexpr std::size_t maxRoutes = 32;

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

    /** A full patch drops the route, as does one without its modifier or its layer. */
    void addRoute(const PatchRoute& route) noexcept {
        if (numRoutes < maxRoutes && route.source < numModifiers && route.layer < numLayers)
            routes[numRoutes++] = route;
    }

    /** Adds the layers of another patch, with their modifiers and routes. */
    void append(const ChipPatch& other) noexcept {
        const auto firstLayer = numLayers, firstModifier = numModifiers;
        for (std::size_t i = 0; i < other.numLayers; ++i)
            addLayer(other.layers[i]);
        for (std::size_t i = 0; i < other.numModifiers; ++i)
            addModifier(other.modifiers[i]);
        for (std::size_t i = 0; i < other.numRoutes; ++i) {
            auto route = other.routes[i];
            route.source = static_cast<std::uint8_t>(route.source + firstModifier);
            route.layer = static_cast<std::uint8_t>(route.layer + firstLayer);
            addRoute(route);
        }
    }

    std::array<ChipLayer, maxLayers> layers{};
    std::size_t numLayers = 0;
    std::array<PatchModifier, maxModifiers> modifiers{};
    std::size_t numModifiers = 0;
    std::array<PatchRoute, maxRoutes> routes{};
    std::size_t numRoutes = 0;
};

}  // namespace MoTool::uZX
