#pragma once

#include <cmath>
#include <numbers>

namespace MoTool::uZX {

/** An LFO: a sine that starts at zero once the note is `delay` old. */
struct Lfo
{
    float rate = 0.0f;   ///< Hz
    float delay = 0.0f;  ///< seconds
};

//==============================================================================
/** Plays the LFO of one note, advanced once a frame. Its settings may be others in every frame: a rate that changes
    goes on from where the wave is. */
class LfoPlayer
{
public:
    /** Moves a frame on and returns the new value, -1..1. A delay is in whole frames, so the wave starts at zero in
        the frame it ends. */
    float advance(const Lfo& lfo, double frameRate) noexcept {
        if (age_++ < std::lround(lfo.delay * frameRate))
            return 0.0f;
        const auto value = static_cast<float>(std::sin(2.0 * std::numbers::pi * phase_));
        phase_ += lfo.rate / frameRate;
        return value;
    }

private:
    int age_ = 0;         // frames since the note started
    double phase_ = 0.0;  // in turns
};

}  // namespace MoTool::uZX
