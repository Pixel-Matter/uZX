#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <variant>

#include "ChipPatch.h"
#include "NoteFrame.h"

namespace MoTool::uZX {

//==============================================================================
/**
    Plays a patch for one note, a frame at a time: each modifier gives a value, and each route takes its
    modifier's, times its amount, to its target. Each of the patch's layers is played on a voice.

    The order of the modifiers does not matter: one that moves another's settings gives its value first. Where they
    move each other in a circle, one of them has the other's value of the frame before.

    It knows no MIDI: the voice it is given comes with the pitch and level that were played, and a frame with the
    note's other values.
    See docs/design/chip-patch.md.
*/
class PatchPlayer
{
public:
    /** What is played, for the modifiers that read it: a key struck in full and nothing else, unless told. */
    struct Played
    {
        double key = keyCentre;
        float velocity = 1.0f;  // 0..1, as the others
        float pressure = 0.0f;
        float timbre = 0.5f;
        float modWheel = 0.0f;
        std::int64_t frame = 0;  // its number, counted from the start of time: where a free LFO is
    };

    /** A note starts, with the patch as it is now. An ADSR that still has a level attacks from that level. */
    void noteOn(const ChipPatch& patch, double frameRate) noexcept {
        patch_ = patch;
        frameRate_ = frameRate;
        gate_ = starts_ = true;
        for (std::size_t i = 0; i < ChipPatch::maxModifiers; ++i)
            if (adsrOf(i) == nullptr)
                adsrs_[i].reset();
        values_ = {};
        steps_ = {};
        envelopes_ = {};
        putInOrder();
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
        const auto& [tone, noise, envelope, level, pan] = patch_.layers[layer];
        return {.tone = tone.on,
                .noise = noise.on,
                .envelope = envelope.on,
                .drivesEnvelope = envelope.on,
                .envelopeShape = envelope.shape,
                .noisePitch = noise.pitch};
    }

    /** Steps the modifiers to the next frame, which render() then plays, layer by layer. */
    void nextFrame() noexcept { nextFrame({}); }
    void nextFrame(const Played& played) noexcept {
        for (std::size_t i = 0; i < patch_.numModifiers; ++i)
            values_[order_[i]] = nextValue(order_[i], played);
        for (std::size_t i = 0; i < patch_.numRoutes; ++i)
            amounts_[i] = patch_.routes[i].amount;
        for (std::size_t i = 0; i < patch_.numRoutes; ++i)
            if (const auto& route = patch_.routes[i]; route.target == PatchTarget::RouteAmount)
                amounts_[route.owner] += static_cast<float>(addedBy(route, route.amount));
        starts_ = false;

        for (std::size_t layer = 0; layer < patch_.numLayers; ++layer) {
            bool on = patch_.layers[layer].envelope.on;
            for (std::size_t i = 0; i < patch_.numRoutes; ++i)
                if (patch_.routes[i].target == PatchTarget::EnvelopeOn && patch_.routes[i].owner == layer)
                    on = isOn(i);
            envelopes_[layer] = {.on = on, .starts = on && !envelopes_[layer].on};
        }
    }

    /** Plays a layer's frame on a voice that comes with its played pitch and level, and its timbre. A pan it comes
        with is for one voice: the first layer without its own has it. */
    void render(std::size_t layer, NoteVoice& voice) const noexcept {
        const auto& [tone, noise, envelope, level, pan] = patch_.layers[layer];
        double pitch = 0.0, tonePitch = tone.pitch, noisePitch = 0.0, envelopePitch = envelope.pitch;
        double period = noise.period;
        voice.level *= level;
        voice.pan = panOf(layer, voice.pan);

        for (std::size_t i = 0; i < patch_.numRoutes; ++i) {
            const auto& route = patch_.routes[i];
            const auto owner = ownerOf(route.target);
            if (owner != PatchOwner::Instrument && (owner != PatchOwner::Layer || route.owner != layer))
                continue;
            const double added = addedBy(route, amounts_[i]);
            switch (route.target) {
                case PatchTarget::InstrumentPitch:
                case PatchTarget::LayerPitch:
                    pitch += added;
                    break;
                case PatchTarget::InstrumentLevel:
                case PatchTarget::LayerLevel: {
                    const auto amount = amounts_[i] * scaleOf(route), share = values_[route.source].share;
                    voice.level *= std::max(0.0f, amount < 0.0f ? 1.0f + amount * share : amount * share + (1.0f - amount));
                    break;
                }
                case PatchTarget::ToneOn:
                    voice.timbre.tone = isOn(i);
                    break;
                case PatchTarget::TonePitch:
                    tonePitch += added;
                    break;
                case PatchTarget::NoiseOn:
                    voice.timbre.noise = isOn(i);
                    break;
                case PatchTarget::NoisePitch:
                    noisePitch += added;
                    break;
                case PatchTarget::NoisePeriod:
                    period += added;
                    break;
                case PatchTarget::EnvelopeOn:
                    voice.timbre.envelope = voice.timbre.drivesEnvelope = isOn(i);
                    break;
                case PatchTarget::EnvelopePitch:
                    envelopePitch += added;
                    break;
                case PatchTarget::EnvelopeShape:
                    voice.timbre.envelopeShape =
                        static_cast<EnvelopeShapeEnum::Enum>(std::clamp(std::lround(added), 0L, 7L));
                    break;
                case PatchTarget::LayerPan:
                    break;  // had above
                case PatchTarget::AdsrAttack:
                case PatchTarget::AdsrHold:
                case PatchTarget::AdsrDecay:
                case PatchTarget::AdsrSustain:
                case PatchTarget::AdsrRelease:
                case PatchTarget::LfoRate:
                case PatchTarget::LfoDelay:
                case PatchTarget::RouteAmount:
                    break;  // no layer's
            }
        }

        voice.pitch += tonePitch + pitch;
        if (voice.timbre.drivesEnvelope)
            voice.envelopeOffset += envelopePitch - tonePitch;
        // With the note, and each time a route turns the envelope on
        voice.restartEnvelope = voice.restartEnvelope || (envelopes_[layer].starts && envelope.restart);
        voice.timbre.noisePitch += static_cast<float>(noisePitch);
        if (const auto moved = static_cast<int>(std::lround(period)); moved != 0)
            voice.timbre.noisePitch = noisePitchOf(std::clamp(noisePeriodAt(voice.timbre.noisePitch) + moved, 1, 31));
    }

    /** True when the note is over: each of its layers is. */
    bool isFinished() const noexcept {
        for (std::size_t layer = 0; layer < patch_.numLayers; ++layer)
            if (!isFinished(layer))
                return false;
        return true;
    }

    /** True when a layer is over: an ADSR that is its level's whole envelope has ended or, without one, the gate has
        closed. Also when steps on its level have come to an end at 0, whatever the gate. */
    bool isFinished(std::size_t layer) const noexcept {
        if (starts_)
            return false;
        bool hasEnvelope = false;
        for (std::size_t i = 0; i < patch_.numRoutes; ++i) {
            const auto& route = patch_.routes[i];
            const bool isOnLevel = route.target == PatchTarget::InstrumentLevel
                                || (route.target == PatchTarget::LayerLevel && route.owner == layer);
            if (!isOnLevel || route.amount < 1.0f || route.scale != PatchRoute::noScale)
                continue;
            if (const auto* steps = std::get_if<Steps>(&patch_.modifiers[route.source]);
                steps != nullptr && steps_[route.source].next == steps->count && steps_[route.source].sum <= 0)
                return true;
            if (adsrOf(route.source) != nullptr) {
                if (adsrs_[route.source].isIdle())
                    return true;
                hasEnvelope = true;
            }
        }
        return !hasEnvelope && !gate_;
    }

private:
    /** A modifier's value in a frame. */
    struct Value
    {
        float raw = 0.0f;    // 0..1 from an ADSR, -1..1 or 0..1 from an LFO, the value of a step
        float share = 0.0f;  // where that is in the modifier's range, 0..1, for a level, a switch and a scale
    };

    float scaleOf(const PatchRoute& route) const noexcept {
        return route.scale == PatchRoute::noScale ? 1.0f : values_[route.scale].share;
    }
    double addedBy(const PatchRoute& route, float amount) const noexcept {
        return static_cast<double>(amount) * values_[route.source].raw * scaleOf(route);
    }
    /** What a route to a switch says. */
    bool isOn(std::size_t route) const noexcept {
        const auto from = amounts_[route], share = values_[patch_.routes[route].source].share * scaleOf(patch_.routes[route]);
        return from < 0.0f ? share < -from : share >= from;
    }

    /** Calls `use` with each route to a layer's pan, and whether it sets it: steps do. */
    template <typename Use>
    void forEachPanRoute(std::size_t layer, Use&& use) const noexcept {
        for (std::size_t i = 0; i < patch_.numRoutes; ++i)
            if (const auto& route = patch_.routes[i]; route.target == PatchTarget::LayerPan && route.owner == layer)
                use(i, std::holds_alternative<Steps>(patch_.modifiers[route.source]));
    }

    /** The pan a layer has of its own, before anything moves it. */
    LayerPanEnum::Enum ownPanOf(std::size_t layer) const noexcept {
        auto pan = patch_.layers[layer].pan;
        forEachPanRoute(layer, [&](std::size_t route, bool sets) {
            if (sets)
                pan = static_cast<LayerPanEnum::Enum>(
                    std::clamp(std::lround(values_[patch_.routes[route].source].raw), 0L, 3L));
        });
        return pan;
    }

    /** Where a layer's voice is to be, 0..1 as NoteVoice has it, for a note played at `played`. */
    std::optional<float> panOf(std::size_t layer, std::optional<float> played) const noexcept {
        const auto own = ownPanOf(layer);
        if (own != LayerPanEnum::Any)
            played = static_cast<float>(own - LayerPanEnum::Left) / 2.0f;
        else
            for (std::size_t before = 0; before < layer; ++before)
                if (ownPanOf(before) == LayerPanEnum::Any)
                    played.reset();

        bool isMoved = false;
        double places = 0.0;
        forEachPanRoute(layer, [&](std::size_t route, bool sets) {
            if (!sets) {
                isMoved = true;
                places += addedBy(patch_.routes[route], amounts_[route]);
            }
        });
        if (!isMoved)
            return played;
        return static_cast<float>(std::lround(std::clamp(2.0 * played.value_or(0.5f) + places, 0.0, 2.0))) / 2.0f;
    }

    /** What the routes add to a modifier's setting. */
    float addedTo(std::size_t modifier, PatchTarget setting) const noexcept {
        double added = 0.0;
        for (std::size_t i = 0; i < patch_.numRoutes; ++i)
            if (const auto& route = patch_.routes[i]; route.target == setting && route.owner == modifier)
                added += addedBy(route, route.amount);
        return static_cast<float>(added);
    }

    /** Puts each modifier after those its settings are moved by. */
    void putInOrder() noexcept {
        std::size_t count = 0;
        moves_ = {};
        std::array<bool, ChipPatch::maxModifiers> seen{};
        const auto put = [&](const auto& self, std::size_t modifier) -> void {
            if (std::exchange(seen[modifier], true))
                return;
            for (std::size_t i = 0; i < patch_.numRoutes; ++i) {
                const auto& route = patch_.routes[i];
                if (ownerOf(route.target) != PatchOwner::Modifier || route.owner != modifier)
                    continue;
                moves_[modifier] = true;
                self(self, route.source);
                if (route.scale != PatchRoute::noScale)
                    self(self, route.scale);
            }
            order_[count++] = static_cast<std::uint8_t>(modifier);
        };
        for (std::size_t i = 0; i < patch_.numModifiers; ++i)
            put(put, i);
    }

    Value nextValue(std::size_t modifier, const Played& played) noexcept {
        if (const auto* what = std::get_if<PlayedValue>(&patch_.modifiers[modifier])) {
            switch (*what) {
                case PlayedValue::Velocity:
                    return {.raw = played.velocity, .share = played.velocity};
                case PlayedValue::Key:
                    return {.raw = static_cast<float>((played.key - keyCentre) / 12.0),
                            .share = static_cast<float>(played.key / 127.0)};
                case PlayedValue::Pressure:
                    return {.raw = played.pressure, .share = played.pressure};
                case PlayedValue::Timbre:
                    return {.raw = 2.0f * played.timbre - 1.0f, .share = played.timbre};
                case PlayedValue::ModWheel:
                    return {.raw = played.modWheel, .share = played.modWheel};
            }
            return {};
        }
        if (const auto* own = std::get_if<Lfo>(&patch_.modifiers[modifier])) {
            auto lfo = *own;
            if (moves_[modifier]) {
                lfo.rate = std::max(0.0f, lfo.rate + addedTo(modifier, PatchTarget::LfoRate));
                lfo.delay += addedTo(modifier, PatchTarget::LfoDelay);
            }
            if (starts_)
                lfos_[modifier].noteOn(*own, frameRate_, played.frame, static_cast<int>(std::lround(played.key)),
                                       static_cast<std::uint32_t>(modifier));
            const auto value = lfos_[modifier].advance(lfo, frameRate_);
            return {.raw = value, .share = lfo.bipolar ? 0.5f * (value + 1.0f) : value};
        }
        if (const auto* steps = std::get_if<Steps>(&patch_.modifiers[modifier])) {
            const auto value = static_cast<float>(nextStep(*steps, steps_[modifier]));
            return {.raw = value, .share = std::clamp(value / static_cast<float>(Steps::fullLevel), 0.0f, 1.0f)};
        }
        auto& adsr = adsrs_[modifier];
        auto settings = std::get<Adsr>(patch_.modifiers[modifier]);
        if (moves_[modifier]) {
            settings.attack += addedTo(modifier, PatchTarget::AdsrAttack);
            settings.hold += addedTo(modifier, PatchTarget::AdsrHold);
            settings.decay += addedTo(modifier, PatchTarget::AdsrDecay);
            settings.sustain = std::clamp(settings.sustain + addedTo(modifier, PatchTarget::AdsrSustain), 0.0f, 1.0f);
            settings.release += addedTo(modifier, PatchTarget::AdsrRelease);
        }
        adsr.setParameters(settings, frameRate_);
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

    ChipPatch patch_{};
    std::array<std::uint8_t, ChipPatch::maxModifiers> order_{};  // the modifiers, each after those it reads
    std::array<bool, ChipPatch::maxModifiers> moves_{};          // whether a route moves a setting of it
    std::array<Value, ChipPatch::maxModifiers> values_{};  // of this frame: each once, however many routes read it
    std::array<float, ChipPatch::maxRoutes> amounts_{};    // the routes', in this frame
    std::array<LinearAdsr, ChipPatch::maxModifiers> adsrs_{};  // of the modifiers that are ADSRs, by modifier
    std::array<LfoPlayer, ChipPatch::maxModifiers> lfos_{};    // of those that are LFOs
    std::array<StepState, ChipPatch::maxModifiers> steps_{};   // of those that are steps
    struct Envelope
    {
        bool on = false, starts = false;
    };
    std::array<Envelope, ChipPatch::maxLayers> envelopes_{};  // of each layer in this frame
    double frameRate_ = 50.0;
    bool gate_ = false;
    bool starts_ = false;  // until its first frame, which starts the ADSRs
};

}  // namespace MoTool::uZX
