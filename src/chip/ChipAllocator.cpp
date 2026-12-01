#include "ChipAllocator.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace MoTool::uZX {

ChipAllocator::Voices ChipAllocator::allocate(const NoteFrame& frame) noexcept {
    // Best first: the higher priority, then the later voice in the frame
    std::array<const NoteVoice*, NoteFrame::maxVoices> best{};
    std::size_t count = 0;
    for (const auto& voice : frame)
        best[count++] = &voice;
    std::sort(best.begin(), best.begin() + count, [](const NoteVoice* a, const NoteVoice* b) {
        return a->priority != b->priority ? a->priority > b->priority : a > b;
    });

    Voices voices;
    const auto sounds = [](const NoteVoice& voice) {
        return voice.timbre.tone || voice.timbre.noise || voice.timbre.envelope;
    };
    // A voice with a pan plays on the channel nearest to it or not at all: the best one that asks gets it
    std::size_t numFree = numToneChannels;
    for (std::size_t i = 0; i < count; ++i) {
        const auto* voice = best[i];
        if (voices.envelope == nullptr && voice->timbre.drivesEnvelope)
            voices.envelope = voice;
        if (!voice->pan || !sounds(*voice))
            continue;
        const auto nearest = std::min_element(pans_.begin(), pans_.end(), [&](double a, double b) {
            return std::abs(a - double(*voice->pan)) < std::abs(b - double(*voice->pan));
        });
        auto& channel = voices.channels[static_cast<std::size_t>(nearest - pans_.begin())];
        if (channel == nullptr) {
            channel = voice;
            --numFree;
        }
    }

    // The best voices without a pan share the channels left
    std::array<const NoteVoice*, numToneChannels> playing{};
    std::size_t numPlaying = 0;
    for (std::size_t i = 0; i < count && numPlaying < numFree; ++i)
        if (!best[i]->pan && sounds(*best[i]))
            playing[numPlaying++] = best[i];

    const auto idOf = [](const NoteVoice& voice) { return VoiceId{voice.channel, voice.key}; };
    const auto place = [&](std::size_t i, std::size_t n) {
        if (playing[i] != nullptr && voices.channels[n] == nullptr)
            voices.channels[n] = std::exchange(playing[i], nullptr);
    };
    // The channel it had
    for (std::size_t i = 0; i < numPlaying; ++i)
        for (std::size_t n = 0; n < numToneChannels; ++n)
            if (playing[i] != nullptr && held_[n] == idOf(*playing[i]))
                place(i, n);
    // The lowest free one
    for (std::size_t i = 0; i < numPlaying; ++i)
        for (std::size_t n = 0; n < numToneChannels; ++n)
            place(i, n);

    // The best voice with a channel and noise
    for (std::size_t i = 0; i < count && voices.noise == nullptr; ++i)
        if (best[i]->timbre.noise
            && std::find(voices.channels.begin(), voices.channels.end(), best[i]) != voices.channels.end())
            voices.noise = best[i];

    for (std::size_t n = 0; n < numToneChannels; ++n)
        held_[n] = voices.channels[n] != nullptr ? idOf(*voices.channels[n]) : VoiceId{};
    return voices;
}

}  // namespace MoTool::uZX
