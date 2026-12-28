#pragma once

#include <cmath>

namespace MoTool::uZX {

/** An ADSR's times in seconds and its sustain level, 0..1. */
struct Adsr
{
    float attack = 0.0f;
    float decay = 0.0f;
    float sustain = 1.0f;
    float release = 0.0f;
    float hold = 0.0f;     ///< at the full level, between the attack and the decay
    bool oneShot = false;  ///< goes from the decay to the release, however long the key is held
};

//==============================================================================
/**
    An ADSR with straight segments, advanced once a frame.

    The arithmetic is tracktion::LinEnvelope's, which μZX Instrument used before, so a note sounds as it did:
    the decay and the release fall at the rate that would take a full level to zero in their time, and a note
    that starts while the envelope still has a level attacks from that level. The hold and the one-shot are ours.
*/
class LinearAdsr
{
public:
    enum class State
    {
        idle,
        attack,
        decay,
        sustain,
        release,
        hold  // last, as LinEnvelope has none
    };

    void setParameters(const Adsr& adsr, double frameRate) noexcept {
        sustain_ = adsr.sustain;
        oneShot_ = adsr.oneShot;
        holdFrames_ = static_cast<int>(std::lround(adsr.hold * frameRate));
        attackRate_ = rate(adsr.attack, frameRate);
        decayRate_ = rate(adsr.decay, frameRate);
        releaseRate_ = rate(adsr.release, frameRate);
    }

    float value() const noexcept { return value_; }
    State state() const noexcept { return state_; }
    bool isIdle() const noexcept { return state_ == State::idle; }

    void noteOn() noexcept {
        held_ = 0;
        if (attackRate_ > 0.0f) {
            state_ = State::attack;
        } else if (holdFrames_ > 0) {
            state_ = State::hold;
        } else if (decayRate_ > 0.0f) {
            state_ = State::decay;
            value_ = 1.0f;
        } else if (sustain_ > 0.0f) {
            state_ = State::sustain;
            value_ = sustain_;
        } else if (releaseRate_ > 0.0f) {
            state_ = State::release;
        } else {
            reset();
        }
    }

    void noteOff() noexcept {
        if (oneShot_)
            return;
        if (releaseRate_ > 0.0f)
            state_ = State::release;
        else
            reset();
    }

    void reset() noexcept {
        state_ = State::idle;
        value_ = 0.0f;
    }

    /** Moves a frame on and returns the new value. */
    float advance() noexcept {
        switch (state_) {
            case State::idle:
                break;
            case State::attack:
                value_ = attackRate_ > 0.0f ? value_ + attackRate_ : 1.0f;
                if (value_ >= 1.0f) {
                    value_ = 1.0f;
                    state_ = holdFrames_ > 0 ? State::hold : decayRate_ > 0.0f ? State::decay : State::sustain;
                }
                break;
            case State::hold:
                value_ = 1.0f;
                if (++held_ >= holdFrames_)
                    state_ = decayRate_ > 0.0f ? State::decay : State::sustain;
                break;
            case State::decay:
                value_ = decayRate_ > 0.0f ? value_ - decayRate_ : sustain_;
                if (value_ <= sustain_)
                    sustain();
                break;
            case State::sustain:
                sustain();
                break;
            case State::release:
                value_ = releaseRate_ > 0.0f ? value_ - releaseRate_ : 0.0f;
                if (value_ <= 0.0f)
                    reset();
                break;
        }
        return value_;
    }

private:
    void sustain() noexcept {
        value_ = sustain_;
        state_ = oneShot_ ? State::release : State::sustain;
        if (oneShot_ && value_ <= 0.0f)
            reset();
    }

    /** The step a frame, for a segment that crosses a full level in `seconds`; 0 for no segment. */
    static float rate(float seconds, double frameRate) noexcept {
        return seconds > 0.0f ? static_cast<float>(1.0f / (seconds * frameRate)) : 0.0f;
    }

    State state_ = State::idle;
    float value_ = 0.0f;
    float sustain_ = 1.0f;
    float attackRate_ = 0.0f;
    float decayRate_ = 0.0f;
    float releaseRate_ = 0.0f;
    int holdFrames_ = 0, held_ = 0;
    bool oneShot_ = false;
};

}  // namespace MoTool::uZX
