#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <variant>

#include "EnvelopeShape.h"
#include "Lfo.h"
#include "LinearAdsr.h"
#include "NoteFrame.h"

namespace MoTool::uZX {

//==============================================================================
/** The key PlayedValue::Key counts octaves from: C4. */
inline constexpr double keyCentre = 60.0;

/** The square wave of a layer. */
struct ToneOscillator
{
    bool on = true;
    float pitch = 0.0f;  ///< semitones, added to the played pitch
};

/** The noise of a layer. */
struct NoiseOscillator
{
    bool on = false;
    float pitch = NoteTimbre{}.noisePitch;  ///< semitones above the lowest noise, whatever is played
    int period = 0;  ///< steps of the chip's period, added to its pitch's
};

/** The chip's envelope as an oscillator: it shapes the layer's level, at a pitch of its own. */
struct EnvelopeOscillator
{
    bool on = false;
    float pitch = 0.0f;  ///< semitones, as a tone's
    EnvelopeShapeEnum::Enum shape{};
    bool restart = true;  ///< a note restarts it, or lets it run on
};

/** Which of the chip's channels a layer asks for, by where the chip's layout has it. */
struct LayerPanEnum
{
    enum Enum : std::uint8_t
    {
        Any,  ///< any that is free
        Left,
        Centre,
        Right
    };

    static inline constexpr std::string_view labels[]{"–", "L", "C", "R"};
    static inline constexpr std::string_view longLabels[]{"Any free channel", "Left channel", "Centre channel", "Right channel"};
};

/** Oscillators that share a chip channel, each on or off, the level they share and the channel they ask for. */
struct ChipLayer
{
    ToneOscillator tone{};
    NoiseOscillator noise{};
    EnvelopeOscillator envelope{};
    float level = 1.0f;  ///< 0..1, scales what is played
    LayerPanEnum::Enum pan{};
};

//==============================================================================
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

/** Something of how the note is played, as it is in each frame. */
enum class PlayedValue
{
    Velocity,
    Key,       ///< octaves from keyCentre
    Pressure,
    Timbre,    ///< controller 74, -1..1 from its middle
    ModWheel,  ///< controller 1
};

/** What gives a value in every frame of a note, for the routes to take to their targets. */
using PatchModifier = std::variant<Adsr, Lfo, Steps, PlayedValue>;

/** A parameter a route drives, named by what has it. Each has its unit and its rule for combining routes: a route
    adds to it, unless it says otherwise. */
enum class PatchTarget
{
    // Of the instrument
    InstrumentPitch,  ///< semitones, for every layer's tone and envelope
    InstrumentLevel,  ///< as a layer's, for all of them

    // Of a layer
    LayerPitch,  ///< semitones, for its tone and envelope
    LayerLevel,  ///< each route leaves a share of the level: all of it at the modifier's top, `1 - amount` at its
                 ///< bottom. An amount below 0 is the other way round
    LayerPan,    ///< steps set it, to the number of a LayerPanEnum. Others move it from there by places, one from the
                 ///< left to the centre, and from the centre where it is any
    ToneOn,      ///< the last route sets a switch: on where the modifier has the amount's share of its range, or, with an
                 ///< amount below 0, less than that
    TonePitch,
    NoiseOn,
    NoisePitch,
    NoisePeriod,
    EnvelopeOn,
    EnvelopePitch,
    EnvelopeShape,  ///< the number of an EnvelopeShapeEnum. The last route sets it

    // Of a modifier
    AdsrAttack,  ///< seconds
    AdsrHold,
    AdsrDecay,
    AdsrSustain,
    AdsrRelease,
    LfoRate,   ///< Hz
    LfoDelay,  ///< seconds

    // Of a route
    RouteAmount,
};

/** What a target is a parameter of. */
enum class PatchOwner
{
    Instrument,
    Layer,
    Modifier,
    Route
};

constexpr PatchOwner ownerOf(PatchTarget target) noexcept {
    return target < PatchTarget::LayerPitch    ? PatchOwner::Instrument
           : target < PatchTarget::AdsrAttack  ? PatchOwner::Layer
           : target < PatchTarget::RouteAmount ? PatchOwner::Modifier
                                               : PatchOwner::Route;
}

/** Takes a modifier's value, times an amount, to one target. */
struct PatchRoute
{
    static constexpr std::uint8_t noScale = 0xff;

    std::uint8_t source = 0;  ///< which of the patch's modifiers
    PatchTarget target = PatchTarget::InstrumentPitch;
    float amount = 1.0f;  ///< in the target's unit: semitones for a pitch, the share a route can take for a level
    std::uint8_t owner = 0;  ///< which layer, modifier or route has the target; none for one of the instrument
    std::uint8_t scale = noScale;  ///< a modifier whose share of its range the route is scaled by
};

/** What a new note does to those of its instrument that sound. */
struct VoiceModeEnum
{
    enum Enum : std::uint8_t
    {
        Poly,   ///< it sounds beside them
        Mono,   ///< it ends the one before it
        Legato  ///< while another key is held, that one's sound goes on at the new note's pitch. Else as Mono
    };

    static inline constexpr std::string_view labels[]{"Poly", "Mono", "Legato"};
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
    // Of each layer the ADSRs of its level and its pitch and nine lanes of 64 steps, a route each. And those that
    // are added to the instrument, with eight routes each
    static constexpr std::size_t maxAddedModifiers = 8, maxAddedRoutes = 8;
    static constexpr std::size_t maxModifiers = maxLayers * 11 + maxAddedModifiers;
    static constexpr std::size_t maxRoutes = maxLayers * 11 + maxAddedModifiers * maxAddedRoutes;
    static constexpr std::size_t maxStepValues = maxLayers * 9 * 64;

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

    /** A full patch drops the route, as does one without a modifier it names or the target's owner. */
    void addRoute(const PatchRoute& route) noexcept {
        const auto owners = std::array{std::size_t{1}, numLayers, numModifiers, numRoutes};  // by PatchOwner
        if (numRoutes < maxRoutes && route.source < numModifiers
            && (route.scale == PatchRoute::noScale || route.scale < numModifiers)
            && route.owner < owners[static_cast<std::size_t>(ownerOf(route.target))])
            routes[numRoutes++] = route;
    }

    // For whoever deals notes to voices: a player has one note
    VoiceModeEnum::Enum voiceMode{};
    float glide = 0.0f;  ///< seconds from the pitch of the note before, where the mode has one note at a time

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
