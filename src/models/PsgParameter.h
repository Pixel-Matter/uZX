#pragma once

// #include <JuceHeader.h>

#include "../formats/psg/PsgData.h"
#include "../util/enumchoice.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <initializer_list>

namespace MoTool {

enum class ScaleType : unsigned short {
    Linear = 0,
    Log,
    ReciprocalLog
};

struct ParameterScale {
    int start;
    int end;
    ScaleType type;
    StringArray labels;

    /** Convert raw parameter value to normalized 0-1 range */
    constexpr float valueToNormalized(int value) const noexcept {
        return valueToNormalized(static_cast<float>(value));
    }

    /** Same, for a value between register steps, such as an ideal period. */
    constexpr float valueToNormalized(float value) const noexcept {
        const float range = static_cast<float>(end - start);
        if (range <= 0.0f) return 0.0f;
        const float v = value - static_cast<float>(start);
        switch (type) {
            case ScaleType::Linear:
                return v / range;
            case ScaleType::Log:
                return std::log(v + 1.0f) / std::log(range + 1.0f);
            case ScaleType::ReciprocalLog:
                return 1.0f - std::log(v + 1.0f) / std::log(range + 1.0f);
            default:
                return v / range;
        }
    }

    /** Convert normalized 0-1 value back to raw parameter value */
    constexpr int normalizedToValue(float normalized) const noexcept {
        const float range = static_cast<float>(end - start);
        if (range <= 0.0f) return start;
        const float n = std::clamp(normalized, 0.0f, 1.0f);
        float v;
        switch (type) {
            case ScaleType::Linear:
                v = n * range;
                break;
            case ScaleType::Log:
                v = std::exp(n * std::log(range + 1.0f)) - 1.0f;
                break;
            case ScaleType::ReciprocalLog:
                v = std::exp((1.0f - n) * std::log(range + 1.0f)) - 1.0f;
                break;
            default:
                v = n * range;
                break;
        }
        return start + static_cast<int>(std::round(v));
    }

    /** Number of octaves spanned by the scale range */
    float octaves() const noexcept {
        return std::log2(static_cast<float>(end))
             - std::log2(static_cast<float>(std::max(1, start)));
    }
};

struct PsgParamTypeEnum {
    enum Enum {
        VolumeA = 0,
        VolumeB,
        VolumeC,
        TonePeriodA,
        TonePeriodB,
        TonePeriodC,
        ToneIsOnA,
        ToneIsOnB,
        ToneIsOnC,
        NoiseIsOnA,
        NoiseIsOnB,
        NoiseIsOnC,
        EnvelopeIsOnA,
        EnvelopeIsOnB,
        EnvelopeIsOnC,
        NoisePeriod,
        EnvelopePeriod,
        EnvelopeShape,
        RetriggerToneA,
        RetriggerToneB,
        RetriggerToneC,
        RetriggerEnvelope,
    };

    static inline constexpr std::string_view labels[] {
        "A: Volume",
        "B: Volume",
        "C: Volume",
        "A: Tone Period",
        "B: Tone Period",
        "C: Tone Period",
        "A: Tone Is On",
        "B: Tone Is On",
        "C: Tone Is On",
        "A: Noise Is On",
        "B: Noise Is On",
        "C: Noise Is On",
        "A: Envelope Is On",
        "B: Envelope Is On",
        "C: Envelope Is On",
        "Noise Period",
        "Envelope: Period",
        "Envelope: Shape",
        "A: Retrigger Tone",
        "B: Retrigger Tone",
        "C: Retrigger Tone",
        "Envelope: Retrigger",
    };
};

class PsgParamType : public Util::EnumChoice<PsgParamTypeEnum> {
public:
    using Util::EnumChoice<PsgParamTypeEnum>::EnumChoice;

    inline constexpr ParameterScale getScale() const noexcept {
        switch (asEnum()) {
            case VolumeA:
            case VolumeB:
            case VolumeC:
                return {0, 15, ScaleType::Linear, {}};
            case TonePeriodA:
            case TonePeriodB:
            case TonePeriodC:
                return {0, 4095, ScaleType::ReciprocalLog, {}};
            case ToneIsOnA:
            case ToneIsOnB:
            case ToneIsOnC:
            case NoiseIsOnA:
            case NoiseIsOnB:
            case NoiseIsOnC:
            case EnvelopeIsOnA:
            case EnvelopeIsOnB:
            case EnvelopeIsOnC:
            case RetriggerToneA:
            case RetriggerToneB:
            case RetriggerToneC:
            case RetriggerEnvelope:
                return {0, 1, ScaleType::Linear, {}};
            case NoisePeriod:
                return {0, 31, ScaleType::Linear, {}};
            case EnvelopePeriod:
                return {0, 256, ScaleType::ReciprocalLog, {}};
            case EnvelopeShape:
                return {0, 15, ScaleType::Linear, {}};
            default:
                return {0, 0, ScaleType::Linear, {}};
        }
    }

    constexpr float valueToNormalized(int v) const noexcept {
        return getScale().valueToNormalized(v);
    }

    constexpr int normalizedToValue(float normalized) const noexcept {
        return getScale().normalizedToValue(normalized);
    }
};

class PsgParamFrameData {
public:

    constexpr PsgParamFrameData() noexcept = default;
    constexpr PsgParamFrameData(const PsgParamFrameData&) = default;
    constexpr PsgParamFrameData(PsgParamFrameData&&) = default;
    constexpr PsgParamFrameData& operator=(const PsgParamFrameData&) = default;
    constexpr PsgParamFrameData& operator=(PsgParamFrameData&&) = default;
    constexpr ~PsgParamFrameData() = default;

    constexpr PsgParamFrameData(std::initializer_list<std::pair<PsgParamType, uint16_t>> params) noexcept {
        for (const auto& [type, value] : params) {
            set(type, value);
        }
    }

    constexpr PsgParamFrameData(const std::vector<std::pair<PsgParamType, uint16_t>>& params) noexcept {
        for (const auto& [type, value] : params) {
            set(type, value);
        }
    }

    constexpr PsgParamFrameData(const std::vector<std::tuple<PsgParamType, uint16_t, bool>>& params) noexcept {
        for (const auto& [type, value, isSet] : params) {
            values[static_cast<size_t>(type)] = value;
            masks[static_cast<size_t>(type)] = isSet;
        }
    }

    explicit constexpr PsgParamFrameData(const uZX::PsgRegsFrame& regs) noexcept {
        for (size_t i = 0; i < 3; ++i) {
            if (regs.hasVolumeOrEnvModSet(i)) {
                set(PsgParamType::EnvelopeIsOnA + int(i), regs.getEnvMod(i));
                // NOTE PSG clearing must be a separate process
                // if (!regs.getEnvMod(i)) {
                    // volume set only if envelope is off
                    set(PsgParamType::VolumeA + int(i), regs.getVolume(i));
                // }
            }
            if (regs.hasTonePeriodSet(i)) {
                set(PsgParamType::TonePeriodA + int(i), regs.getTonePeriod(i));
            }
        }
        if (regs.hasMixerSet()) {
            set(PsgParamType::ToneIsOnA,  regs.getToneOn(0));
            set(PsgParamType::ToneIsOnB,  regs.getToneOn(1));
            set(PsgParamType::ToneIsOnC,  regs.getToneOn(2));
            set(PsgParamType::NoiseIsOnA, regs.getNoiseOn(0));
            set(PsgParamType::NoiseIsOnB, regs.getNoiseOn(1));
            set(PsgParamType::NoiseIsOnC, regs.getNoiseOn(2));
            // DBG("Mixer from PsgRegsFrame (" << static_cast<int>(regs.getMixer()) << ") set");
        }
        if (regs.hasNoisePeriodSet()) {
            set(PsgParamType::NoisePeriod, regs.getNoisePeriod());
        }
        if (regs.hasEnvelopePeriodSet()) {
            set(PsgParamType::EnvelopePeriod, regs.getEnvelopePeriod());
        }
        if (regs.hasEnvelopeShapeSet()) {
            set(PsgParamType::EnvelopeShape, regs.getEnvelopeShape());
        }
    }

    inline static constexpr size_t size() noexcept {
        return PsgParamType::size();
    }

    constexpr void updateRegisters(uZX::PsgRegsFrame& regs) const noexcept {
        // per-tone-channel parameters
        for (size_t i = 0; i < 3; ++i) {
            // NOTE PSG clearing must be a separate process
            // if (masks[size_t(PsgParamType::EnvelopeIsOnA) + i] && values[size_t(PsgParamType::EnvelopeIsOnA) + i]) {
            //     // if env is set, volume is 0
            //     regs.setVolumeAndEnvMod(i, 0, values[size_t(PsgParamType::EnvelopeIsOnA) + i]);
            // } else
            if (isSet(PsgParamType::EnvelopeIsOnA + int(i)) || isSet(PsgParamType::VolumeA + int(i))) {
                regs.setVolumeAndEnvMod(size_t(i), uint8(getRaw(PsgParamType::VolumeA + int(i))),
                                                         getRaw(PsgParamType::EnvelopeIsOnA + int(i)));
            }
        }
        for (size_t i = 0; i < 3; ++i) {
            if (isSet(PsgParamType::TonePeriodA + int(i))) {
                regs.setTonePeriod(i, getRaw(PsgParamType::TonePeriodA + int(i)));
            }
        }
        // Set all mixer params regardless of individual mask
        bool mixerSet = false;
        for (size_t i = 0; i < 3; ++i) {
            mixerSet = mixerSet || isSet(PsgParamType::ToneIsOnA + int(i)) || isSet(PsgParamType::NoiseIsOnA + int(i));
        }
        if (mixerSet) {
            for (size_t i = 0; i < 3; ++i) {
                regs.setToneOn (i, getRaw(PsgParamType::ToneIsOnA + int(i)));
                regs.setNoiseOn(i, getRaw(PsgParamType::NoiseIsOnA + int(i)));
            }
        }
        // Noise and env para
        if (isSet(PsgParamType::NoisePeriod)) {
            regs.setNoisePeriod(static_cast<uint8>(getRaw(PsgParamType::NoisePeriod)));
        }
        if (isSet(PsgParamType::EnvelopePeriod)) {
            regs.setEnvelopePeriod(getRaw(PsgParamType::EnvelopePeriod));
        }
        // The shape is a value to hold; the retrigger is the write of the register, which restarts the envelope
        if (isSet(PsgParamType::RetriggerEnvelope) && getRaw(PsgParamType::RetriggerEnvelope) != 0) {
            regs.setEnvelopeShape(static_cast<uint8>(getRaw(PsgParamType::EnvelopeShape)));
        }
        // TODO retrigger tone
        // if (masks[size_t(PsgParamType::RetriggerToneA)]) {
        //     DBG("Setting retrigger tone A: " << values[size_t(PsgParamType::RetriggerToneA)]);
        //     regs.setRetriggerTone(0, values[size_t(PsgParamType::RetriggerToneA)]);
        // }
    }

    constexpr uZX::PsgRegsFrame toRegisters() const noexcept {
        uZX::PsgRegsFrame regs;
        updateRegisters(regs);
        return regs;
    }

    constexpr void update(const uZX::PsgRegsFrame& regs) noexcept {
        update(PsgParamFrameData {regs});
    }

    constexpr void update(const PsgParamFrameData& data) noexcept {
        // track what params was changed actually, compare with current values
        // values = data.values;
        for (size_t i = 0; i < PsgParamType::size(); ++i) {
            masks[i] = data.masks[i] && data.values[i] != values[i];
            if (masks[i]) {
                values[i] = data.values[i];
            }
        }
    }

    void debugPrint() const noexcept {
        PsgParamType::forEach([this](auto enumValue) {
            auto type = PsgParamType(enumValue);
            juce::ignoreUnused(type, this);
            DBG(std::string(type.getLabel()) << ": " << values[static_cast<size_t>(type)]);
        });
    }

    void debugPrintSet() const noexcept {
        PsgParamType::forEach([this](auto enumValue) {
            auto type = PsgParamType(enumValue);
            juce::ignoreUnused(this);
            if (isSet(type)) {
                DBG(std::string(type.getLabel()) << ": " << values[static_cast<size_t>(type)]);
            }
        });
    }

    constexpr bool isEmpty() const noexcept {
        return !std::any_of(masks.begin(), masks.end() , [](bool mask) { return mask; });
    }

    inline constexpr std::optional<uint16_t> operator [](PsgParamType type) const noexcept {
        return masks[type] ? std::optional<uint16_t> {values[type]} : std::nullopt;
    }

    inline constexpr bool isSet(PsgParamType type) const noexcept {
        return masks[static_cast<size_t>(type)];
    }

    inline constexpr uint16_t& set(PsgParamType type, uint16_t value) noexcept {
        masks[static_cast<size_t>(type)] = true;
        values[static_cast<size_t>(type)] = value;
        return values[static_cast<size_t>(type)];
    }

    inline constexpr uint16_t getRaw(PsgParamType type) const noexcept {
        return values[static_cast<size_t>(type)];
    }

    inline constexpr void unSet(PsgParamType type) noexcept {
        masks[static_cast<size_t>(type)] = false;
    }

    inline constexpr void clear() noexcept {
        std::fill(masks.begin(), masks.end(), false);
    }

    inline constexpr void reset() noexcept {
        std::fill(masks.begin(), masks.end(), false);
        std::fill(values.begin(), values.end(), 0);
    }

    inline constexpr void resetMixer() noexcept {
        values[static_cast<size_t>(PsgParamType::ToneIsOnA)] = 1;
        values[static_cast<size_t>(PsgParamType::ToneIsOnB)] = 1;
        values[static_cast<size_t>(PsgParamType::ToneIsOnC)] = 1;
        values[static_cast<size_t>(PsgParamType::NoiseIsOnA)] = 1;
        values[static_cast<size_t>(PsgParamType::NoiseIsOnB)] = 1;
        values[static_cast<size_t>(PsgParamType::NoiseIsOnC)] = 1;
        unSet(PsgParamType::ToneIsOnA);
        unSet(PsgParamType::ToneIsOnB);
        unSet(PsgParamType::ToneIsOnC);
        unSet(PsgParamType::NoiseIsOnA);
        unSet(PsgParamType::NoiseIsOnB);
        unSet(PsgParamType::NoiseIsOnC);
    }

    constexpr std::vector<std::pair<PsgParamType, uint16_t>> getParams() const {
        std::vector<std::pair<PsgParamType, uint16_t>> result;
        result.reserve(std::size(values));
        for (size_t i = 0; i < std::size(values); ++i) {
            if (masks[i]) {
                result.emplace_back(static_cast<PsgParamType>(static_cast<int>(i)), values[i]);
            }
        }
        result.shrink_to_fit();
        return result;
    }

    friend class PsgParamFrame;
    friend class PsgParamsChangeTracker;
    friend class PsgList;

private:
    // not map or vector to avoid dynamic allocations
    std::array<uint16_t, static_cast<size_t>(PsgParamType::size())> values {};
    std::array<bool,     static_cast<size_t>(PsgParamType::size())> masks {};
};

//==============================================================================
/** A drawable pitch event within one PSG frame, produced by visitFrameNotes().
    All pitches are normalized to the tone-period scale so tone and envelope
    notes share one vertical axis. */
struct PsgFrameNote {
    float    pitch;         // normalized to the TonePeriod scale
    uint16_t volume;        // raw 0..15 (meaningless when hasEnvMod is true)
    uint8_t  channelMask;   // bit 0=A, bit 1=B, bit 2=C
    bool     isEnvelopePitch;
    bool     hasEnvMod;
    bool     hasNoiseMod;
    int      period;        // of the tone, or of a tone at an envelope's pitch: envelopePeriodToTonePeriod
};

/** True for the values of the shape register that go up and down, \/\/ and /\/\. */
inline constexpr bool isTriangleEnvelope(int shape) noexcept {
    return shape == 0xA || shape == 0xE;
}

/** The tone period at the pitch of an envelope of this period and shape. A sawtooth of period P sounds as tone
    period 16*P: the AY divides its clock by 256 for the envelope but by 16 for tone. A triangle takes two of its
    periods to repeat, so it sounds as 32*P, an octave lower. Mapping through the tone scale keeps every pitch in
    one normalized space. The chip plays period 0 as period 1. */
inline constexpr int envelopePeriodToTonePeriod(int envPeriod, int shape) noexcept {
    return (isTriangleEnvelope(shape) ? 32 : 16) * std::max(1, envPeriod);
}

inline float envelopePeriodToTonePitch(int envPeriod, int shape) noexcept {
    return PsgParamType{PsgParamType::TonePeriodA}.getScale().valueToNormalized(envelopePeriodToTonePeriod(envPeriod, shape));
}

/** The smallest tone period drawn as a note: smaller ones, above about 14 kHz on a 1.77 MHz chip, are unlikely
    to be intentional notes, such as a carrier under the envelope. */
inline constexpr int hearableMinTonePeriod = 8;

/** Calls fn(PsgFrameNote) for every audible note in the frame: up to one tone
    note per channel, plus one shared envelope-pitch note for every channel that
    uses envelope volume. Pitches outside the hearable window of the tone scale
    are skipped: very small tone periods are unlikely to be intentional notes,
    and envelope periods above the scale are slow non-pitched sweeps.
    PsgClip::getPitchRange() and the clip painter both use this, so the
    computed range and the painted notes always agree. */
template <typename Fn>
inline void visitFrameNotes(const PsgParamFrameData& data, Fn&& fn) {
    const int hearableMax = PsgParamType{PsgParamType::TonePeriodA}.getScale().end;

    const int envTonePeriod = envelopePeriodToTonePeriod(data.getRaw(PsgParamType::EnvelopePeriod),
                                                         data.getRaw(PsgParamType::EnvelopeShape));
    const bool envHearable = envTonePeriod >= hearableMinTonePeriod && envTonePeriod <= hearableMax;
    const float envPitch = envHearable
        ? PsgParamType{PsgParamType::TonePeriodA}.valueToNormalized(envTonePeriod) : 0.0f;

    uint8_t envChannelMask = 0;
    for (int ch = 0; ch < 3; ++ch) {
        const auto rawVolume   = data.getRaw(PsgParamType(PsgParamType::VolumeA + ch));
        const bool toneIsOn    = data.getRaw(PsgParamType(PsgParamType::ToneIsOnA + ch)) > 0;
        const bool hasEnvMod   = data.getRaw(PsgParamType(PsgParamType::EnvelopeIsOnA + ch)) > 0;
        const bool hasNoiseMod = data.getRaw(PsgParamType(PsgParamType::NoiseIsOnA + ch)) > 0;
        const bool isAudible   = (rawVolume > 0) || hasEnvMod;

        const auto channelMask = static_cast<uint8_t>(1u << ch);
        if (hasEnvMod && envHearable)
            envChannelMask |= channelMask;

        const PsgParamType periodType(PsgParamType::TonePeriodA + ch);
        const int period = data.getRaw(periodType);

        if (toneIsOn && isAudible && period >= hearableMinTonePeriod) {
            fn(PsgFrameNote {
                periodType.valueToNormalized(period),
                rawVolume,
                channelMask,
                false,
                hasEnvMod,
                hasNoiseMod,
                period
            });
        }
    }

    if (envChannelMask != 0)
        fn(PsgFrameNote { envPitch, 15, envChannelMask, true, true, false, envTonePeriod });
}

}  // namespace MoTool
