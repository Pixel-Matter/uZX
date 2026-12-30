#include "chip/ChipAllocator.h"

#include <array>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <string_view>

using namespace MoTool::uZX;

namespace {

[[noreturn]] void fail(std::string_view message) {
    std::cerr << "ChipAllocatorTest: " << message << '\n';
    std::exit(EXIT_FAILURE);
}

void check(bool condition, std::string_view message) {
    if (!condition)
        fail(message);
}

NoteVoice voice(int channel, int key, int priority = 0) {
    return {.channel = channel, .key = key, .pitch = double(key), .level = 1.0f, .priority = priority};
}

NoteFrame frameOf(std::initializer_list<NoteVoice> items) {
    NoteFrame frame;
    for (const auto& item : items)
        frame.add(item);
    return frame;
}

using Ids = std::array<int, ChipAllocator::numToneChannels>;

Ids channelKeys(const ChipAllocator::Voices& voices) {
    Ids keys{};
    for (std::size_t i = 0; i < keys.size(); ++i)
        keys[i] = voices.channels[i] != nullptr ? voices.channels[i]->key : -1;
    return keys;
}

void expectChannels(const ChipAllocator::Voices& voices, Ids expected, std::string_view frame) {
    if (channelKeys(voices) != expected) {
        std::cerr << "ChipAllocatorTest: wrong channel assignment in " << frame << ": got [";
        const auto actual = channelKeys(voices);
        for (std::size_t i = 0; i < actual.size(); ++i)
            std::cerr << (i == 0 ? "" : ", ") << actual[i];
        std::cerr << "]\n";
        std::exit(EXIT_FAILURE);
    }
}

}  // namespace

int main() {
    {
        ChipAllocator allocator;
        auto frame = frameOf({voice(1, 60), voice(1, 62), voice(1, 64)});
        const auto voices = allocator.allocate(frame);
        expectChannels(voices, {64, 62, 60}, "three equal voices");
    }
    {
        ChipAllocator allocator;
        auto frame = frameOf({voice(1, 60), voice(1, 62), voice(1, 64), voice(1, 65)});
        const auto voices = allocator.allocate(frame);
        expectChannels(voices, {65, 64, 62}, "later tie wins");
    }
    {
        ChipAllocator allocator;
        auto frame = frameOf({voice(1, 60, 9), voice(1, 62), voice(1, 64), voice(1, 65)});
        const auto voices = allocator.allocate(frame);
        expectChannels(voices, {60, 65, 64}, "higher priority wins");
    }

    {
        // Whoever makes a frame puts the voices that were let go in front, so a held voice outranks one that
        // fades, a newer one too, and a voice that plays on keeps its chip channel
        const auto released = [](int key, int priority = 0) {
            auto v = voice(1, key, priority);
            v.released = true;
            return v;
        };
        ChipAllocator allocator;
        auto frame = frameOf({voice(1, 60), voice(1, 62), voice(1, 64)});
        auto voices = allocator.allocate(frame);
        expectChannels(voices, {64, 62, 60}, "three held voices");
        frame = frameOf({voice(1, 60), released(62), released(64), voice(1, 65)});
        frame.putReleasedFirst();
        voices = allocator.allocate(frame);
        expectChannels(voices, {64, 65, 60}, "the older of two fading voices gives way to a new one, not the held");
        frame = frameOf({voice(1, 60), released(62), released(64), released(65)});
        frame.putReleasedFirst();
        voices = allocator.allocate(frame);
        expectChannels(voices, {64, 65, 60}, "of the fading voices the later two stay");
        frame = frameOf({voice(1, 60), released(62, 9), voice(1, 64), voice(1, 65)});
        frame.putReleasedFirst();
        voices = allocator.allocate(frame);
        expectChannels(voices, {64, 65, 62}, "a higher priority outranks a held voice, though it fades");

        frame = frameOf({released(60), voice(1, 62), released(64), voice(1, 65), released(67)});
        frame.putReleasedFirst();
        const int order[] = {60, 64, 67, 62, 65};
        int at = 0;
        for (const auto& v : frame)
            check(at < 5 && v.key == order[at++], "the voices let go come first, each kind in the order it had");
    }

    {
        ChipAllocator allocator;
        auto driver = voice(9, 36, 10);
        driver.timbre.tone = false;
        driver.timbre.drivesEnvelope = true;
        auto frame = frameOf({voice(1, 60, 3), voice(2, 62, 2), voice(3, 64, 1), driver});
        const auto voices = allocator.allocate(frame);
        expectChannels(voices, {60, 62, 64}, "envelope driver outside channel pool");
        check(voices.envelope != nullptr && voices.envelope->channel == 9,
              "highest-priority envelope driver should be independent of channels");
    }

    {
        // A buzzer's envelope is for its own channel: without one it leaves the envelope to the next best driver
        ChipAllocator allocator;
        auto buzzer = voice(1, 36);
        buzzer.timbre.envelope = buzzer.timbre.drivesEnvelope = true;
        auto alone = frameOf({buzzer});
        check(allocator.allocate(alone).envelope == alone.begin(), "a buzzer with a channel drives the envelope");
        auto lost = frameOf({buzzer, voice(1, 60, 1), voice(1, 62, 1), voice(1, 64, 1)});
        check(allocator.allocate(lost).envelope == nullptr, "a buzzer without a channel drives nothing");
        auto lower = voice(1, 40, -1);
        lower.timbre.tone = false;
        lower.timbre.drivesEnvelope = true;
        lost.add(lower);
        const auto voices = allocator.allocate(lost);
        check(voices.envelope != nullptr && voices.envelope->key == 40, "the next best driver has the envelope");
    }

    {
        ChipAllocator allocator;
        auto lower = voice(1, 60, 1);
        lower.timbre.noise = true;
        auto better = voice(2, 62, 8);
        better.timbre.noise = true;
        auto frame = frameOf({lower, better, voice(3, 64, 2), voice(4, 65, 3)});
        const auto voices = allocator.allocate(frame);
        expectChannels(voices, {62, 65, 64}, "noise voice selection");
        check(voices.noise != nullptr && voices.noise->channel == 2,
              "best selected voice with noise should drive noise");
    }

    {
        ChipAllocator allocator;
        auto right = voice(1, 60);
        right.pan = 1.0f;
        auto frame = frameOf({right});
        auto voices = allocator.allocate(frame);
        expectChannels(voices, {-1, -1, 60}, "default right pan");
        allocator.setChannelPans({0.0, 1.0, 0.5});
        frame = frameOf({right});
        voices = allocator.allocate(frame);
        expectChannels(voices, {-1, 60, -1}, "configured right pan");
    }

    {
        ChipAllocator allocator;
        auto frame = frameOf({voice(1, 60)});
        auto voices = allocator.allocate(frame);
        expectChannels(voices, {60, -1, -1}, "first frame");
        frame = frameOf({voice(1, 60), voice(2, 62)});
        voices = allocator.allocate(frame);
        expectChannels(voices, {60, 62, -1}, "held placement");

        auto panned = voice(1, 60);
        panned.pan = 1.0f;
        frame = frameOf({panned});
        voices = allocator.allocate(frame);
        expectChannels(voices, {-1, -1, 60}, "pan moves held voice");
        frame = frameOf({voice(1, 60), voice(2, 62)});
        voices = allocator.allocate(frame);
        expectChannels(voices, {62, -1, 60}, "a voice that gives its pan up stays where it is");
        auto other = voice(2, 62);
        other.pan = 1.0f;
        frame = frameOf({voice(1, 60), other});
        voices = allocator.allocate(frame);
        expectChannels(voices, {60, -1, 62}, "until another asks for that channel");
        frame = NoteFrame{};
        voices = allocator.allocate(frame);
        expectChannels(voices, {-1, -1, -1}, "silence");
        frame = frameOf({voice(1, 60)});
        voices = allocator.allocate(frame);
        expectChannels(voices, {60, -1, -1}, "silence releases the previous slot for the same voice");
    }

    {
        // Two voices of one note, told apart by their part
        ChipAllocator allocator;
        auto second = voice(1, 60);
        second.part = 1;
        auto frame = frameOf({second, voice(1, 60)});
        allocator.allocate(frame);
        frame = frameOf({second});
        const auto voices = allocator.allocate(frame);
        expectChannels(voices, {-1, 60, -1}, "the voice left keeps its own slot");
    }

    {
        // Two voices that ask for A and one for B outrank the one that asks for C, which still plays
        ChipAllocator allocator;
        const auto panned = [](int key, int priority, float pan) {
            auto v = voice(key, key, priority);
            v.pan = pan;
            return v;
        };
        auto loser = panned(60, 5, 0.0f);
        loser.timbre.noise = true;
        auto frame = frameOf({loser, panned(62, 5, 0.0f), panned(64, 5, 0.5f), panned(65, 3, 1.0f)});
        auto voices = allocator.allocate(frame);
        expectChannels(voices, {62, 64, 65}, "a pan's loser is silent");
        check(voices.noise == nullptr, "a voice without a channel should not drive noise");

        frame = frameOf({panned(60, 0, 0.5f), voice(1, 62, 9), voice(2, 64, 8), voice(3, 65, 7)});
        voices = allocator.allocate(frame);
        expectChannels(voices, {62, 60, 64}, "voices without a pan take the channels left");
    }

    std::cout << "ChipAllocatorTest: all checks passed\n";
    return EXIT_SUCCESS;
}
