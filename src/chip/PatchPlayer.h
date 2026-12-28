#pragma once

#include <algorithm>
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
    Plays a patch on one voice, a frame at a time: each modifier gives a value, and each route takes its
    modifier's, times its amount, to its target. A modifier reads the note's age and gate and no other
    modifier, so the order of neither matters.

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
        for (std::size_t i = 0; i < ChipPatch::maxModifiers; ++i) {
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
        for (std::size_t i = 0; i < patch_.numModifiers; ++i)
            if (adsrOf(i) != nullptr)
                adsrs_[i].noteOff();
    }

    /** Ends the note now, without a release. */
    void reset() noexcept {
        gate_ = false;
        for (auto& adsr : adsrs_)
            adsr.reset();
    }

    /** The timbre of the patch's oscillators, for a voice to come to render() with, changed or not. */
    NoteTimbre timbre() const noexcept {
        return {.tone = patch_.tone.on,
                .noise = patch_.noise.on,
                .envelope = patch_.envelope.on,
                .drivesEnvelope = patch_.envelope.on,
                .envelopeShape = patch_.envelope.shape,
                .noisePeriod = patch_.noise.period};
    }

    /** Plays the next frame on a voice that comes with its played pitch and level, and its timbre. */
    void render(NoteVoice& voice) noexcept {
        const double played = voice.pitch;
        const double tone = oscillatorPitch(played, patch_.tone);
        voice.pitch = tone;

        // Each modifier once, however many routes read it
        std::array<Value, ChipPatch::maxModifiers> values{};
        for (std::size_t i = 0; i < patch_.numModifiers; ++i)
            values[i] = nextValue(i);

        for (std::size_t i = 0; i < patch_.numRoutes; ++i) {
            const auto& route = patch_.routes[i];
            const auto& value = values[route.source];
            switch (route.target) {
                case PatchTarget::InstrumentPitch:
                    voice.pitch += static_cast<double>(route.amount) * value.raw;
                    break;
                case PatchTarget::LayerLevel:
                    voice.level *= route.amount * value.share + (1.0f - route.amount);
                    break;
            }
        }

        if (voice.timbre.drivesEnvelope)
            voice.envelopeOffset += oscillatorPitch(played, patch_.envelope) - tone;
        voice.restartEnvelope = voice.restartEnvelope || (voice.attack && patch_.envelope.on && patch_.envelope.restart);
        voice.timbre.noisePeriod = noisePeriod(voice.timbre.noisePeriod, played + (voice.pitch - tone));
        ++age_;
    }

    /** True when the note is over: every ADSR on the level has ended or, in a patch without one, the gate has
        closed. */
    bool isFinished() const noexcept {
        bool hasLevelAdsr = false;
        for (std::size_t i = 0; i < patch_.numRoutes; ++i) {
            const auto& route = patch_.routes[i];
            if (route.target != PatchTarget::LayerLevel || adsrOf(route.source) == nullptr)
                continue;
            if (!adsrs_[route.source].isIdle())
                return false;
            hasLevelAdsr = true;
        }
        return hasLevelAdsr || !gate_;
    }

private:
    /** Where a tone or an envelope sounds for a played pitch. At full key follow and no pitch of its own that is
        the played pitch, exactly. */
    static double oscillatorPitch(double played, const auto& oscillator) noexcept {
        return played + (static_cast<double>(oscillator.keyFollow) - 1.0) * (played - keyFollowCentre)
             + static_cast<double>(oscillator.pitch);
    }

    /** A noise period moved as far as the noise follows a pitch. */
    int noisePeriod(int period, double pitch) const noexcept {
        if (!(patch_.noise.keyFollow > 0.0f))
            return period;
        const auto semitones = static_cast<double>(patch_.noise.keyFollow) * (pitch - keyFollowCentre);
        // The chip plays period 0 as 1
        const auto moved = std::max(period, 1) * std::exp2(-semitones / 12.0);
        return static_cast<int>(std::lround(std::clamp(moved, 1.0, 31.0)));
    }

    /** A modifier's value in a frame. */
    struct Value
    {
        float raw = 0.0f;    // 0..1 from an ADSR, -1..1 from an LFO
        float share = 0.0f;  // the same as 0..1, for a level
    };

    Value nextValue(std::size_t modifier) noexcept {
        if (const auto* lfo = std::get_if<Lfo>(&patch_.modifiers[modifier])) {
            const auto value = lfoValue(*lfo);
            return {.raw = value, .share = 0.5f * (value + 1.0f)};
        }
        const auto value = adsrs_[modifier].advance();
        return {.raw = value, .share = value};
    }

    const Adsr* adsrOf(std::size_t modifier) const noexcept {
        return modifier < patch_.numModifiers ? std::get_if<Adsr>(&patch_.modifiers[modifier]) : nullptr;
    }

    /** The sine at this frame. Its delay is in whole frames, so it starts at zero in the frame the delay ends. */
    float lfoValue(const Lfo& lfo) const noexcept {
        const auto running = age_ - static_cast<int>(std::lround(lfo.delay * frameRate_));
        if (running < 0)
            return 0.0f;
        return static_cast<float>(std::sin(2.0 * std::numbers::pi * lfo.rate * (running / frameRate_)));
    }

    ChipPatch patch_{};
    std::array<LinearAdsr, ChipPatch::maxModifiers> adsrs_{};  // of the modifiers that are ADSRs, by modifier
    double frameRate_ = 50.0;
    int age_ = 0;  // frames since the note started
    bool gate_ = false;
};

}  // namespace MoTool::uZX
