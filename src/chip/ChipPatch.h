#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <variant>

#include "LinearAdsr.h"

namespace MoTool::uZX {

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
    TonePitch,   ///< semitones, added to the played pitch
    LayerLevel,  ///< each route leaves a share of the level: all of it at the modifier's top, `1 - amount` at its bottom
};

/** Takes a modifier's value, times an amount, to one target. */
struct PatchRoute
{
    std::uint8_t source = 0;  ///< which of the patch's modifiers
    PatchTarget target = PatchTarget::TonePitch;
    float amount = 1.0f;  ///< in the target's unit: semitones for a pitch, the share a route can take for a level
};

//==============================================================================
/**
    What an instrument or a chip effect does to a voice, as modifiers and the routes from them: plain data of
    a fixed size, copied to swap it. It is one layer with one tone. PatchPlayer plays it.
    See docs/design/chip-patch.md.
*/
struct ChipPatch
{
    static constexpr std::size_t maxModifiers = 8;
    static constexpr std::size_t maxRoutes = 8;

    /** Returns the modifier's number, for its routes. A full patch drops the modifier, and then its routes. */
    std::uint8_t addModifier(const PatchModifier& modifier) noexcept {
        if (numModifiers == maxModifiers)
            return maxModifiers;
        modifiers[numModifiers] = modifier;
        return static_cast<std::uint8_t>(numModifiers++);
    }

    /** A full patch drops the route, as does one without its modifier. */
    void addRoute(const PatchRoute& route) noexcept {
        if (numRoutes < maxRoutes && route.source < numModifiers)
            routes[numRoutes++] = route;
    }

    std::array<PatchModifier, maxModifiers> modifiers{};
    std::size_t numModifiers = 0;
    std::array<PatchRoute, maxRoutes> routes{};
    std::size_t numRoutes = 0;
};

}  // namespace MoTool::uZX
