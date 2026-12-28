#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <string_view>

namespace MoTool::uZX {

/** The waves of an LFO, as they go in one cycle. */
struct LfoShapeEnum
{
    enum Enum : std::uint8_t
    {
        Sine,
        Triangle,
        RampUp,
        RampDown,
        ExpUp,    ///< fast at first, then slower
        ExpDown,  ///< as an echo dies away
        Square,   ///< the top first
        Random    ///< a new value for each cycle
    };

    static inline constexpr std::string_view
        labels[]{"Sine", "Triangle", "Ramp Up", "Ramp Down", "Exp Up", "Exp Down", "Square", "Random"};
};

/** Where in its wave an LFO is when a note starts, and how long it goes on. */
struct LfoTriggerEnum
{
    enum Enum : std::uint8_t
    {
        Note,  ///< each note starts it anew
        Free,  ///< it runs on from note to note, the same for all that sound
        Once,  ///< one cycle with the note, then nothing
        Hold   ///< one cycle with the note, then where that ended
    };
};

/** An LFO's settings. Its wave starts once the note is `delay` old. */
struct Lfo
{
    float rate = 0.0f;   ///< Hz
    float delay = 0.0f;  ///< seconds
    LfoShapeEnum::Enum shape{};
    LfoTriggerEnum::Enum trigger{};
    bool bipolar = true;  ///< -1..1, or 0..1. A sine and a triangle start at 0 in both, on their way up
};

//==============================================================================
/** Plays the LFO of one note, advanced once a frame. Its settings may be others in every frame: a rate that changes
    goes on from where the wave is. */
class LfoPlayer
{
public:
    /** A note starts in the frame of this number, counted from the start of time. What is random is told apart by
        `seed`, and among the notes of an LFO that is not free by their time and their key. So it is the same each
        time a song is played. */
    void noteOn(const Lfo& lfo, double frameRate, std::int64_t frame, int key, std::uint32_t seed) noexcept {
        *this = {};
        seed_ = seed;
        if (lfo.trigger == LfoTriggerEnum::Free)
            phase_ = static_cast<double>(frame) * lfo.rate / frameRate;
        else
            seed_ = mix(mix(seed_ + static_cast<std::uint64_t>(frame)) + static_cast<std::uint64_t>(key));
    }

    /** Moves a frame on and returns the new value: 0 before the wave starts, and after one that has gone Once. The
        delay is in whole frames. */
    float advance(const Lfo& lfo, double frameRate) noexcept {
        const double step = lfo.rate / frameRate;
        const bool waits = age_++ < std::lround(lfo.delay * frameRate);
        if (waits && lfo.trigger != LfoTriggerEnum::Free)
            return 0.0f;

        // A cycle of whole frames is as long each time, whatever its steps sum up to
        const double slack = 0.01 * step;
        double turn = std::floor(phase_ + slack), in = std::max(0.0, phase_ - turn);
        phase_ += step;
        if (turn >= 1.0 && lfo.trigger == LfoTriggerEnum::Once)
            return 0.0f;
        if (turn >= 1.0 && lfo.trigger == LfoTriggerEnum::Hold)
            turn = 0.0, in = 1.0;
        if (waits)
            return 0.0f;
        const double value = wave(lfo, turn, in, slack);
        return static_cast<float>(lfo.bipolar ? 2.0 * value - 1.0 : value);
    }

private:
    /** The wave, 0..1, at a place in its cycle. */
    double wave(const Lfo& lfo, double turn, double in, double slack) const noexcept {
        // Around zero a sine and a triangle start in the middle of their way up, else at its bottom
        const double risen = lfo.bipolar ? in + 0.25 : in;
        switch (lfo.shape) {
            case LfoShapeEnum::Sine:
                return 0.5 - 0.5 * std::cos(2.0 * std::numbers::pi * risen);
            case LfoShapeEnum::Triangle:
                return 1.0 - std::abs(2.0 * (risen - std::floor(risen)) - 1.0);
            case LfoShapeEnum::RampUp:
                return in;
            case LfoShapeEnum::RampDown:
                return 1.0 - in;
            case LfoShapeEnum::ExpUp:
                return 1.0 - std::exp(-5.0 * in);
            case LfoShapeEnum::ExpDown:
                return std::exp(-5.0 * in);
            case LfoShapeEnum::Square:
                return in + slack < 0.5 ? 1.0 : 0.0;
            case LfoShapeEnum::Random:
                return static_cast<double>(mix(seed_ + static_cast<std::uint64_t>(static_cast<std::int64_t>(turn)))
                                           >> 11)
                       * 0x1.0p-53;
        }
        return 0.0;
    }

    /** Scatters a number over 64 bits: the step of splitmix64. */
    static std::uint64_t mix(std::uint64_t x) noexcept {
        x += 0x9e3779b97f4a7c15u;
        x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9u;
        x = (x ^ (x >> 27)) * 0x94d049bb133111ebu;
        return x ^ (x >> 31);
    }

    std::int64_t age_ = 0;  // frames since the note started
    double phase_ = 0.0;    // in cycles
    std::uint64_t seed_ = 0;
};

}  // namespace MoTool::uZX
