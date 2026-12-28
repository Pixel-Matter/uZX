#include "../../src/chip/PatchPlayer.h"

#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <string_view>
#include <vector>

using namespace MoTool::uZX;

namespace {

[[noreturn]] void fail(std::string_view message) {
    std::cerr << "PatchPlayerTest: " << message << '\n';
    std::exit(EXIT_FAILURE);
}

void check(bool condition, std::string_view message) {
    if (!condition)
        fail(message);
}

constexpr double frameRate = 50.0;  // a frame is 0.02 s

/** A modifier with one route. */
struct Line
{
    PatchTarget target;
    PatchModifier modifier;
    float amount = 1.0f;
};

ChipPatch patchOf(std::initializer_list<Line> lines) {
    ChipPatch patch;
    for (const auto& line : lines)
        patch.addRoute({.source = patch.addModifier(line.modifier), .target = line.target, .amount = line.amount});
    return patch;
}

/** The next frame of a note played at key 60 and full level. */
NoteVoice frame(PatchPlayer& player) {
    NoteVoice voice{.key = 60, .pitch = 60.0, .level = 1.0f};
    player.render(voice);
    return voice;
}

bool levelsAre(PatchPlayer& player, std::initializer_list<float> expected) {
    for (auto level : expected)
        if (std::abs(frame(player).level - level) > 1e-5f)
            return false;
    return true;
}

bool pitchesAre(PatchPlayer& player, std::initializer_list<double> expected) {
    for (auto pitch : expected)
        if (std::abs(frame(player).pitch - pitch) > 1e-5)
            return false;
    return true;
}

}  // namespace

int main() {
    {
        PatchPlayer player;
        player.noteOn({}, frameRate);
        const auto voice = frame(player);
        check(voice.pitch == 60.0 && voice.level == 1.0f, "an empty patch leaves the note as it was played");
        check(!player.isFinished(), "a patch without a level envelope lasts while its gate is open");
        player.noteOff();
        check(player.isFinished(), "a patch without a level envelope ends with its gate");
    }

    {
        // Attack and decay of two frames each, as is the release from a full level
        PatchPlayer player;
        player.noteOn(patchOf({{.target = PatchTarget::LayerLevel, .modifier = Adsr{0.04f, 0.04f, 0.5f, 0.04f}}}),
                      frameRate);
        check(levelsAre(player, {0.5f, 1.0f, 0.5f, 0.5f}), "an ADSR on Level is the level's envelope");
        player.noteOff();
        check(!player.isFinished(), "the release sounds after the gate closes");
        check(levelsAre(player, {0.0f}), "the release falls at the rate of a full level in its time");
        check(player.isFinished(), "the note ends when its level envelope has");
    }

    {
        PatchPlayer player;
        player.noteOn(
            patchOf({{.target = PatchTarget::TonePitch, .modifier = Adsr{0.0f, 0.04f, 0.0f, 0.0f}, .amount = 12.0f}}),
            frameRate);
        check(pitchesAre(player, {66.0, 60.0, 60.0}), "an ADSR on Pitch adds its amount in semitones, scaled");
        check(!player.isFinished(), "an envelope on Pitch does not end the note");
    }

    {
        // 12.5 Hz is a quarter of the sine a frame
        PatchPlayer player;
        player.noteOn(
            patchOf({{.target = PatchTarget::TonePitch, .modifier = Lfo{.rate = 12.5f, .delay = 0.04f}, .amount = 2.0f}}),
            frameRate);
        check(pitchesAre(player, {60.0, 60.0}), "an LFO waits for its delay");
        check(pitchesAre(player, {60.0, 62.0, 60.0, 58.0, 60.0}), "then swings its amount each way, starting at zero");
    }

    {
        PatchPlayer player;
        player.noteOn(patchOf({{.target = PatchTarget::LayerLevel, .modifier = Lfo{.rate = 12.5f}, .amount = 0.5f}}),
                      frameRate);
        check(levelsAre(player, {0.75f, 1.0f, 0.75f, 0.5f}), "an LFO on Level takes its amount away at its lowest");
    }

    {
        PatchPlayer player;
        player.noteOn(patchOf({{.target = PatchTarget::LayerLevel, .modifier = Adsr{0.0f, 0.0f, 0.5f, 0.0f}},
                               {.target = PatchTarget::LayerLevel, .modifier = Lfo{.rate = 12.5f}, .amount = 0.5f},
                               {.target = PatchTarget::TonePitch, .modifier = Adsr{0.0f, 0.0f, 1.0f, 0.0f}, .amount = 7.0f},
                               {.target = PatchTarget::TonePitch, .modifier = Lfo{.rate = 12.5f}, .amount = 1.0f}}),
                      frameRate);
        const auto first = frame(player);
        const auto second = frame(player);
        check(std::abs(first.level - 0.375f) < 1e-5f && std::abs(second.level - 0.5f) < 1e-5f,
              "routes to the level each leave their share");
        check(std::abs(first.pitch - 67.0) < 1e-5 && std::abs(second.pitch - 68.0) < 1e-5, "routes to the pitch add up");
    }

    {
        // An attack and a release of four frames
        PatchPlayer player;
        const auto patch = patchOf({{.target = PatchTarget::LayerLevel, .modifier = Adsr{0.08f, 0.0f, 1.0f, 0.08f}}});
        player.noteOn(patch, frameRate);
        check(levelsAre(player, {0.25f, 0.5f, 0.75f, 1.0f}), "the attack rises to a full level in its time");
        player.noteOff();
        check(levelsAre(player, {0.75f}), "one frame of the release");
        player.noteOn(patch, frameRate);
        check(levelsAre(player, {1.0f}), "a note played again attacks from the level the envelope still has");
        player.reset();
        check(player.isFinished(), "a reset ends the note without its release");
    }

    {
        // An attack of two frames
        ChipPatch patch;
        const auto adsr = patch.addModifier(Adsr{0.04f, 0.0f, 1.0f, 0.0f});
        patch.addRoute({.source = adsr, .target = PatchTarget::LayerLevel});
        patch.addRoute({.source = adsr, .target = PatchTarget::TonePitch, .amount = 12.0f});
        PatchPlayer player;
        player.noteOn(patch, frameRate);
        const auto first = frame(player);
        const auto second = frame(player);
        check(std::abs(first.level - 0.5f) < 1e-5f && std::abs(first.pitch - 66.0) < 1e-5
                  && std::abs(second.level - 1.0f) < 1e-5f && std::abs(second.pitch - 72.0) < 1e-5,
              "one modifier moves two targets, a frame at a time");
    }

    {
        ChipPatch patch;
        for (std::size_t i = 0; i < ChipPatch::maxModifiers; ++i)
            patch.addRoute({.source = patch.addModifier(Lfo{})});
        patch.addRoute({.source = 0});
        check(patch.numRoutes == ChipPatch::maxRoutes, "a full patch drops the route");

        patch.numRoutes = 0;
        patch.addRoute({.source = patch.addModifier(Lfo{})});
        check(patch.numModifiers == ChipPatch::maxModifiers && patch.numRoutes == 0,
              "a full patch drops the modifier, and its route with it");
    }

    std::cout << "PatchPlayerTest: ok\n";
    return EXIT_SUCCESS;
}
