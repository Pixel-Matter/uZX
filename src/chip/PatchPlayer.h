#pragma once

#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <variant>

#include "ChipPatch.h"
#include "NoteFrame.h"

namespace MoTool::uZX {

//==============================================================================
/**
    Plays a patch on one voice, a frame at a time: each line's modifier gives a value from the note's age,
    and that value, times the line's amount, goes to the line's target. A line reads only its own modifier,
    never another line's result, so the order of lines does not matter.

    It knows no MIDI: the voice it is given comes with the pitch and level that were played.
    See docs/design/chip-patch.md.
*/
class PatchPlayer
{
public:
    /** A note starts, with the patch as it is now. An ADSR that still has a level attacks from that level. */
    void noteOn(const ChipPatch& patch, double frameRate) noexcept {
        patch_ = patch;
        frameRate_ = frameRate;
        age_ = 0;
        gate_ = true;
        for (std::size_t i = 0; i < ChipPatch::maxLines; ++i) {
            if (const auto* adsr = adsrOf(i)) {
                adsrs_[i].setParameters(*adsr, frameRate);
                adsrs_[i].noteOn();
            } else {
                adsrs_[i].reset();
            }
        }
    }

    /** The gate closes: the ADSRs go to their release. */
    void noteOff() noexcept {
        gate_ = false;
        for (std::size_t i = 0; i < patch_.numLines; ++i)
            if (adsrOf(i) != nullptr)
                adsrs_[i].noteOff();
    }

    /** Ends the note now, without a release. */
    void reset() noexcept {
        gate_ = false;
        for (auto& adsr : adsrs_)
            adsr.reset();
    }

    /** Plays the next frame on a voice that comes with its played pitch and level. */
    void render(NoteVoice& voice) noexcept {
        for (std::size_t i = 0; i < patch_.numLines; ++i) {
            const auto& line = patch_.lines[i];

            // The modifier's value, and what it is for a level, 0..1
            float value = 0.0f;
            float share = 0.0f;
            if (const auto* lfo = std::get_if<Lfo>(&line.modifier)) {
                value = lfoValue(*lfo);
                share = 0.5f * (value + 1.0f);
            } else {
                value = share = adsrs_[i].advance();
            }

            switch (line.target) {
                case PatchTarget::Pitch:
                    voice.pitch += static_cast<double>(line.amount) * value;
                    break;
                case PatchTarget::Level:
                    voice.level *= line.amount * share + (1.0f - line.amount);
                    break;
            }
        }
        ++age_;
    }

    /** True when the note is over: every ADSR on Level has ended or, in a patch without one, the gate has closed. */
    bool isFinished() const noexcept {
        bool hasLevelAdsr = false;
        for (std::size_t i = 0; i < patch_.numLines; ++i) {
            if (patch_.lines[i].target != PatchTarget::Level || adsrOf(i) == nullptr)
                continue;
            if (!adsrs_[i].isIdle())
                return false;
            hasLevelAdsr = true;
        }
        return hasLevelAdsr || !gate_;
    }

private:
    const Adsr* adsrOf(std::size_t line) const noexcept {
        return line < patch_.numLines ? std::get_if<Adsr>(&patch_.lines[line].modifier) : nullptr;
    }

    /** The sine at this frame. Its delay is in whole frames, so it starts at zero in the frame the delay ends. */
    float lfoValue(const Lfo& lfo) const noexcept {
        const auto running = age_ - static_cast<int>(std::lround(lfo.delay * frameRate_));
        if (running < 0)
            return 0.0f;
        return static_cast<float>(std::sin(2.0 * std::numbers::pi * lfo.rate * (running / frameRate_)));
    }

    ChipPatch patch_{};
    std::array<LinearAdsr, ChipPatch::maxLines> adsrs_{};  // of the lines that are ADSRs, by line
    double frameRate_ = 50.0;
    int age_ = 0;  // frames since the note started
    bool gate_ = false;
};

}  // namespace MoTool::uZX
