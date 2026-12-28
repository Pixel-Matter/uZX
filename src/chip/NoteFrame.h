#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <utility>

#include "EnvelopeShape.h"

namespace MoTool::uZX {

/** A voice's chip timbre. */
struct NoteTimbre
{
    bool tone = true;       ///< the square wave sounds
    bool noise = false;     ///< the noise sounds
    bool envelope = false;  ///< the chip's envelope shapes the level
    bool drivesEnvelope = false;  ///< its pitch and its envelopeOffset are the pitch of the chip's envelope
    EnvelopeShapeEnum::Enum envelopeShape{};  ///< the chip's envelope shape, from the voice that drives the envelope
    int noisePeriod = 0;    ///< the chip's noise period, 0..31, from a voice with the noise on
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
    std::optional<float> pan{};  ///< where it asks to sound, 0 left .. 1 right; anywhere without one
    NoteTimbre timbre{};

    VoiceId id() const noexcept { return {channel, key, part}; }
};

/** The voices sounding in one frame, in the order they were added: to the mixer, the later of two is the better. */
class NoteFrame
{
public:
    static constexpr std::size_t maxVoices = 16;

    /** A full frame drops the voice. */
    void add(const NoteVoice& voice) noexcept {
        if (count_ < maxVoices)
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
