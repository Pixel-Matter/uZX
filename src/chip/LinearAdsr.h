#pragma once

namespace MoTool::uZX {

/** An ADSR's times in seconds and its sustain level, 0..1. */
struct Adsr
{
    float attack = 0.0f;
    float decay = 0.0f;
    float sustain = 1.0f;
    float release = 0.0f;
};

//==============================================================================
/**
    An ADSR with straight segments, advanced once a frame.

    The arithmetic is tracktion::LinEnvelope's, which μZX Instrument used before, so a note sounds as it did:
    the decay and the release fall at the rate that would take a full level to zero in their time, and a note
    that starts while the envelope still has a level attacks from that level.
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
        release
    };

    void setParameters(const Adsr& adsr, double frameRate) noexcept {
        sustain_ = adsr.sustain;
        attackRate_ = rate(adsr.attack, frameRate);
        decayRate_ = rate(adsr.decay, frameRate);
        releaseRate_ = rate(adsr.release, frameRate);
    }

    float value() const noexcept { return value_; }
    State state() const noexcept { return state_; }
    bool isIdle() const noexcept { return state_ == State::idle; }

    void noteOn() noexcept {
        if (attackRate_ > 0.0f) {
            state_ = State::attack;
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
                    state_ = decayRate_ > 0.0f ? State::decay : State::sustain;
                }
                break;
            case State::decay:
                value_ = decayRate_ > 0.0f ? value_ - decayRate_ : sustain_;
                if (value_ <= sustain_) {
                    value_ = sustain_;
                    state_ = State::sustain;
                }
                break;
            case State::sustain:
                value_ = sustain_;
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
};

}  // namespace MoTool::uZX
