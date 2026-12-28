#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <utility>

#include "EnvelopeShape.h"

namespace MoTool::uZX {

/** The chip's noise period at a pitch, in semitones above the lowest noise. An octave halves it, from 32 at 0 to 1
    at 60, held to what the chip has: 1 to 31. */
inline int noisePeriodAt(double pitch) noexcept {
    return static_cast<int>(std::lround(std::clamp(32.0 * std::exp2(-pitch / 12.0), 1.0, 31.0)));
}

/** The pitch of a noise period from 1 to 31. */
inline float noisePitchOf(int period) noexcept { return static_cast<float>(12.0 * std::log2(32.0 / period)); }

/** A voice's chip timbre. */
struct NoteTimbre
{
    bool tone = true;       ///< the square wave sounds
    bool noise = false;     ///< the noise sounds
    bool envelope = false;  ///< the chip's envelope shapes the level
    bool drivesEnvelope = false;  ///< its pitch and its envelopeOffset are the pitch of the chip's envelope
    EnvelopeShapeEnum::Enum envelopeShape{};  ///< the chip's envelope shape, from the voice that drives the envelope
    float noisePitch = 30.0f;  ///< semitones above the lowest noise, 0..60, from a voice with the noise on: noisePeriodAt()
};

/** Which voice one is, from frame to frame. */
struct VoiceId
{
    int channel = 0;  ///< 0 for none
    int key = 0;
    int part = 0;
    bool operator==(const VoiceId&) const = default;
};

/** One voice sounding in a frame. */
struct NoteVoice
{
    int channel = 1;      ///< the MIDI channel it was played or read on
    int key = 0;          ///< the MIDI note it started as
    int part = 0;         ///< which of its note's voices it is, when an instrument plays a note with several
    double pitch = 0.0;   ///< what sounds, in semitones on the MIDI note scale
    double envelopeOffset = 0.0;  ///< semitones from its pitch to the pitch of the chip's envelope, if it drives it
    float level = 0.0f;   ///< 0..1
    bool attack = false;  ///< starts in this frame, even if the same voice sounded in the frame before
    bool released = false;  ///< its key was let go and it sounds on, fading
    bool restartEnvelope = false;  ///< restarts the chip's envelope in this frame, if it drives the envelope
    int priority = 0;  ///< who plays when the chip has too few channels: the higher, then the later in the frame
    VoiceId was{};  ///< the voice it was in the frame before, if it goes on from another note: a slur
    std::optional<float> pan{};  ///< where it asks to sound, 0 left .. 1 right; anywhere without one
    NoteTimbre timbre{};

    VoiceId id() const noexcept { return {channel, key, part}; }
};

/** The voices sounding in one frame, in the order they were added: to the mixer, the later of two is the better. */
class NoteFrame
{
public:
    static constexpr std::size_t maxVoices = 15;  // as many as the note wire carries (NoteEncoder)

    /** A full frame drops the worst of its voices and this one: the lowest priority, then one let go, then the
        earliest. */
    void add(const NoteVoice& voice) noexcept {
        const auto isWorse = [](const NoteVoice& a, const NoteVoice& b) {
            return a.priority != b.priority ? a.priority < b.priority : a.released && !b.released;
        };
        if (count_ == maxVoices) {
            auto* worst = std::min_element(begin(), end(), isWorse);
            if (isWorse(voice, *worst))
                return;
            std::copy(worst + 1, end(), worst);
            --count_;
        }
        voices_[count_++] = voice;
    }

    template <typename Predicate>
    void removeIf(Predicate&& matches) noexcept {
        count_ = static_cast<std::size_t>(std::remove_if(begin(), end(), matches) - begin());
    }

    void remove(const VoiceId& id) noexcept {
        removeIf([&](const NoteVoice& v) { return v.id() == id; });
    }

    const NoteVoice* find(const VoiceId& id) const noexcept {
        for (const auto& v : *this)
            if (v.id() == id)
                return &v;
        return nullptr;
    }

    NoteVoice* find(const VoiceId& id) noexcept { return const_cast<NoteVoice*>(std::as_const(*this).find(id)); }

    /** Puts the voices that were let go in front of the others, each kind in the order it had. Where the later
        voice of a frame is the better one, a held note then outranks one that fades, and of two alike the
        later stays the better. */
    void putReleasedFirst() noexcept {
        auto* firstHeld = begin();
        for (auto* voice = begin(); voice != end(); ++voice)
            if (voice->released) {
                std::rotate(firstHeld, voice, voice + 1);
                ++firstHeld;
            }
    }

    bool isEmpty() const noexcept { return count_ == 0; }

    const NoteVoice* begin() const noexcept { return voices_.data(); }
    const NoteVoice* end() const noexcept { return voices_.data() + count_; }
    NoteVoice* begin() noexcept { return voices_.data(); }
    NoteVoice* end() noexcept { return voices_.data() + count_; }

private:
    std::array<NoteVoice, maxVoices> voices_{};
    std::size_t count_ = 0;
};

}  // namespace MoTool::uZX
