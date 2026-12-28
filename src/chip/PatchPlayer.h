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
    Plays a patch for one note, a frame at a time: each modifier gives a value, and each route takes its
    modifier's, times its amount, to its target. A modifier reads the note's time and gate and no other
    modifier, so the order of neither matters. Each of the patch's layers is played on a voice.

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
        gate_ = starts_ = true;
        for (std::size_t i = 0; i < ChipPatch::maxModifiers; ++i)
            if (adsrOf(i) == nullptr)
                adsrs_[i].reset();
        phases_ = {};
        steps_ = {};
        envelopes_ = {};
    }

    /** The gate closes: the ADSRs go to their release, and the steps to those after their loop. */
    void noteOff() noexcept {
        gate_ = false;
        for (std::size_t i = 0; i < patch_.numModifiers; ++i)
            if (const auto* steps = std::get_if<Steps>(&patch_.modifiers[i]);
                steps != nullptr && steps->loops() && steps->loopEnd < steps->count && steps_[i].next < steps->loopEnd)
                steps_[i] = {.next = steps->loopEnd, .frame = 0, .sum = steps_[i].sum};
        if (!starts_)  // else its first frame lets the ADSRs go
            for (std::size_t i = 0; i < patch_.numModifiers; ++i)
                if (adsrOf(i) != nullptr)
                    adsrs_[i].noteOff();
    }

    /** Ends the note now, without a release. */
    void reset() noexcept {
        gate_ = starts_ = false;
        for (auto& adsr : adsrs_)
            adsr.reset();
    }

    const ChipPatch& patch() const noexcept { return patch_; }

    /** The timbre of a layer's oscillators, for a voice to come to render() with, changed or not. */
    NoteTimbre timbre(std::size_t layer) const noexcept {
        const auto& [tone, noise, envelope, level] = patch_.layers[layer];
        return {.tone = tone.on,
                .noise = noise.on,
                .envelope = envelope.on,
                .drivesEnvelope = envelope.on,
                .envelopeShape = envelope.shape,
                .noisePitch = noise.pitch};
    }

    /** Steps the modifiers to the next frame, which render() then plays, layer by layer. */
    void nextFrame() noexcept {
        for (std::size_t i = 0; i < patch_.numModifiers; ++i)
            values_[i] = nextValue(i);
        ++age_;
        starts_ = false;

        for (std::size_t layer = 0; layer < patch_.numLayers; ++layer) {
            bool on = patch_.layers[layer].envelope.on;
            for (std::size_t i = 0; i < patch_.numRoutes; ++i)
                if (patch_.routes[i].target == PatchTarget::EnvelopeOn && patch_.routes[i].owner == layer)
                    on = values_[patch_.routes[i].source].raw > 0.0f;
            envelopes_[layer] = {.on = on, .starts = on && !envelopes_[layer].on};
        }
    }

    /** Plays a layer's frame on a voice that comes with its played pitch and level, and its timbre. */
    void render(std::size_t layer, NoteVoice& voice) const noexcept {
        const auto& [tone, noise, envelope, level] = patch_.layers[layer];
        const double played = voice.pitch;
        double pitch = 0.0, noisePitch = 0.0, envelopePitch = 0.0;  // what the routes add
        voice.level *= level;

        for (std::size_t i = 0; i < patch_.numRoutes; ++i) {
            const auto& route = patch_.routes[i];
            if (route.target != PatchTarget::InstrumentPitch && route.owner != layer)
                continue;
            const auto& value = values_[route.source];
            const double added = static_cast<double>(route.amount) * value.raw;
            switch (route.target) {
                case PatchTarget::InstrumentPitch:
                case PatchTarget::LayerPitch:
                    pitch += added;
                    break;
                case PatchTarget::LayerLevel:
                    voice.level *= route.amount * value.share + (1.0f - route.amount);
                    break;
                case PatchTarget::ToneOn:
                    voice.timbre.tone = value.raw > 0.0f;
                    break;
                case PatchTarget::NoiseOn:
                    voice.timbre.noise = value.raw > 0.0f;
                    break;
                case PatchTarget::EnvelopeOn:
                    voice.timbre.envelope = voice.timbre.drivesEnvelope = value.raw > 0.0f;
                    break;
                case PatchTarget::NoisePitch:
                    noisePitch += added;
                    break;
                case PatchTarget::EnvelopePitch:
                    envelopePitch += added;
                    break;
                case PatchTarget::EnvelopeShape:
                    voice.timbre.envelopeShape =
                        static_cast<EnvelopeShapeEnum::Enum>(std::clamp(std::lround(value.raw), 0L, 7L));
                    break;
            }
        }

        const double tonePitch = oscillatorPitch(played, tone.pitch, tone.keyFollow);
        voice.pitch = tonePitch + pitch;
        if (voice.timbre.drivesEnvelope)
            voice.envelopeOffset += oscillatorPitch(played, envelope.pitch, envelope.keyFollow) + envelopePitch - tonePitch;
        // With the note, and each time steps turn the envelope on
        voice.restartEnvelope = voice.restartEnvelope || (envelopes_[layer].starts && envelope.restart);
        voice.timbre.noisePitch +=
            static_cast<float>(noisePitch) + noise.keyFollow * static_cast<float>(played + pitch - keyFollowCentre);
        if (noise.period != 0)
            voice.timbre.noisePitch =
                noisePitchOf(std::clamp(noisePeriodAt(voice.timbre.noisePitch) + noise.period, 1, 31));
    }

    /** True when the note is over: each of its layers is. */
    bool isFinished() const noexcept {
        for (std::size_t layer = 0; layer < patch_.numLayers; ++layer)
            if (!isFinished(layer))
                return false;
        return true;
    }

    /** True when a layer is over: every ADSR on its level has ended or, without one, the gate has closed. Also
        when steps on its level have come to an end at 0, whatever the gate. */
    bool isFinished(std::size_t layer) const noexcept {
        if (starts_)
            return false;
        bool hasLevelAdsr = false, adsrsGoOn = false;
        for (std::size_t i = 0; i < patch_.numRoutes; ++i) {
            const auto& route = patch_.routes[i];
            if (route.target != PatchTarget::LayerLevel || route.owner != layer)
                continue;
            if (const auto* steps = std::get_if<Steps>(&patch_.modifiers[route.source]);
                steps != nullptr && steps_[route.source].next == steps->count && steps_[route.source].sum <= 0)
                return true;
            if (adsrOf(route.source) != nullptr) {
                hasLevelAdsr = true;
                adsrsGoOn = adsrsGoOn || !adsrs_[route.source].isIdle();
            }
        }
        return hasLevelAdsr ? !adsrsGoOn : !gate_;
    }

private:
    /** Where a tone or an envelope sounds for a played pitch. At full key follow and no pitch of its own that is
        the played pitch, exactly. */
    static double oscillatorPitch(double played, double pitch, double keyFollow) noexcept {
        return played + (keyFollow - 1.0) * (played - keyFollowCentre) + pitch;
    }

    /** A modifier's value in a frame. */
    struct Value
    {
        float raw = 0.0f;    // 0..1 from an ADSR, -1..1 from an LFO, the value of a step
        float share = 0.0f;  // the same as 0..1, for a level
    };

    Value nextValue(std::size_t modifier) noexcept {
        if (const auto* lfo = std::get_if<Lfo>(&patch_.modifiers[modifier])) {
            const auto value = lfoValue(*lfo, phases_[modifier]);
            return {.raw = value, .share = 0.5f * (value + 1.0f)};
        }
        if (const auto* steps = std::get_if<Steps>(&patch_.modifiers[modifier])) {
            const auto value = static_cast<float>(nextStep(*steps, steps_[modifier]));
            return {.raw = value, .share = std::clamp(value / static_cast<float>(Steps::fullLevel), 0.0f, 1.0f)};
        }
        auto& adsr = adsrs_[modifier];
        adsr.setParameters(std::get<Adsr>(patch_.modifiers[modifier]), frameRate_);
        if (starts_) {
            adsr.noteOn();
            if (!gate_)
                adsr.noteOff();
        }
        const auto value = adsr.advance();
        return {.raw = value, .share = value};
    }

    /** Where steps are: the one that comes next, or goes on, and the value so far. */
    struct StepState
    {
        std::uint16_t next = 0;
        std::uint8_t frame = 0;  // of that step
        int sum = 0;  // the last step's value, or the sum of them all
    };

    int nextStep(const Steps& steps, StepState& state) const noexcept {
        if (state.next >= steps.count)
            return state.sum;  // the last one stays
        if (state.frame == 0) {
            const int value = patch_.stepValues[steps.first + state.next];
            state.sum = steps.addUp ? std::clamp(state.sum + value, -1000, 1000) : value;
        }
        if (++state.frame >= steps.framesPerStep) {
            state.frame = 0;
            ++state.next;
            // Without steps for a key let go, those that repeat do so to the note's end
            if (steps.loops() && state.next == steps.loopEnd && (gate_ || steps.loopEnd == steps.count))
                state.next = steps.loopStart;
        }
        return state.sum;
    }

    const Adsr* adsrOf(std::size_t modifier) const noexcept {
        return modifier < patch_.numModifiers ? std::get_if<Adsr>(&patch_.modifiers[modifier]) : nullptr;
    }

    /** The sine at this frame, which moves on for the next. Its delay is in whole frames, so it starts at zero in
        the frame the delay ends. */
    float lfoValue(const Lfo& lfo, double& phase) const noexcept {
        if (age_ < static_cast<int>(std::lround(lfo.delay * frameRate_)))
            return 0.0f;
        const auto value = static_cast<float>(std::sin(2.0 * std::numbers::pi * phase));
        phase += lfo.rate / frameRate_;
        return value;
    }

    ChipPatch patch_{};
    std::array<Value, ChipPatch::maxModifiers> values_{};  // of this frame: each once, however many routes read it
    std::array<LinearAdsr, ChipPatch::maxModifiers> adsrs_{};  // of the modifiers that are ADSRs, by modifier
    std::array<double, ChipPatch::maxModifiers> phases_{};     // of those that are LFOs, in turns
    std::array<StepState, ChipPatch::maxModifiers> steps_{};   // of those that are steps
    struct Envelope
    {
        bool on = false, starts = false;
    };
    std::array<Envelope, ChipPatch::maxLayers> envelopes_{};  // of each layer in this frame
    double frameRate_ = 50.0;
    int age_ = 0;  // frames since the note started
    bool gate_ = false;
    bool starts_ = false;  // until its first frame, which starts the ADSRs
};

}  // namespace MoTool::uZX
