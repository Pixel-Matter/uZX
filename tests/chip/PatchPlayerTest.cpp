#include "../../src/chip/PatchPlayer.h"

#include <array>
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

/** A patch of one layer. */
ChipPatch patchOf(std::initializer_list<Line> lines) {
    ChipPatch patch;
    patch.addLayer({});
    for (const auto& line : lines)
        patch.addRoute({.source = patch.addModifier(line.modifier), .target = line.target, .amount = line.amount});
    return patch;
}

/** The next frame of a note played at key 60 and full level. */
NoteVoice frame(PatchPlayer& player) {
    NoteVoice voice{.key = 60, .pitch = 60.0, .level = 1.0f};
    player.nextFrame();
    player.render(0, voice);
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
        player.noteOn(patchOf({}), frameRate);
        const auto voice = frame(player);
        check(voice.pitch == 60.0 && voice.level == 1.0f, "a layer without routes leaves the note as it was played");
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
            patchOf({{.target = PatchTarget::InstrumentPitch, .modifier = Adsr{0.0f, 0.04f, 0.0f, 0.0f}, .amount = 12.0f}}),
            frameRate);
        check(pitchesAre(player, {66.0, 60.0, 60.0}), "an ADSR on Pitch adds its amount in semitones, scaled");
        check(!player.isFinished(), "an envelope on Pitch does not end the note");
    }

    {
        // 12.5 Hz is a quarter of the sine a frame
        PatchPlayer player;
        player.noteOn(
            patchOf({{.target = PatchTarget::InstrumentPitch, .modifier = Lfo{.rate = 12.5f, .delay = 0.04f}, .amount = 2.0f}}),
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
                               {.target = PatchTarget::InstrumentPitch, .modifier = Adsr{0.0f, 0.0f, 1.0f, 0.0f}, .amount = 7.0f},
                               {.target = PatchTarget::InstrumentPitch, .modifier = Lfo{.rate = 12.5f}, .amount = 1.0f}}),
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
        auto patch = patchOf({});
        const auto adsr = patch.addModifier(Adsr{0.04f, 0.0f, 1.0f, 0.0f});
        patch.addRoute({.source = adsr, .target = PatchTarget::LayerLevel});
        patch.addRoute({.source = adsr, .target = PatchTarget::InstrumentPitch, .amount = 12.0f});
        PatchPlayer player;
        player.noteOn(patch, frameRate);
        const auto first = frame(player);
        const auto second = frame(player);
        check(std::abs(first.level - 0.5f) < 1e-5f && std::abs(first.pitch - 66.0) < 1e-5
                  && std::abs(second.level - 1.0f) < 1e-5f && std::abs(second.pitch - 72.0) < 1e-5,
              "one modifier moves two targets, a frame at a time");
    }

    {
        auto patch = patchOf({});
        for (std::size_t i = 0; i < ChipPatch::maxModifiers; ++i)
            patch.addModifier(Lfo{});
        for (std::size_t i = 0; i < ChipPatch::maxRoutes; ++i)
            patch.addRoute({.source = 0});
        patch.addRoute({.source = 0});
        check(patch.numRoutes == ChipPatch::maxRoutes, "a full patch drops the route");

        patch.numRoutes = 0;
        patch.addRoute({.source = patch.addModifier(Lfo{})});
        check(patch.numModifiers == ChipPatch::maxModifiers && patch.numRoutes == 0,
              "a full patch drops the modifier, and its route with it");
    }

    // The next frame of a key, with the timbre of the patch's oscillators
    const auto play = [](PatchPlayer& player, double key, bool attack = false) {
        NoteVoice voice{.key = static_cast<int>(key), .pitch = key, .level = 1.0f, .attack = attack, .timbre = player.timbre(0)};
        player.nextFrame();
        player.render(0, voice);
        return voice;
    };

    {
        // A drum: a fixed tone and a fixed noise, whose pitch envelope still moves the tone
        auto patch = patchOf(
            {{.target = PatchTarget::InstrumentPitch, .modifier = Adsr{0.0f, 0.04f, 0.0f, 0.0f}, .amount = 12.0f}});
        patch.layers[0].tone = {.on = true, .pitch = -24.0f, .keyFollow = 0.0f};
        patch.layers[0].noise = {.on = true, .pitch = 24.0f};
        PatchPlayer player;
        player.noteOn(patch, frameRate);
        const auto first = play(player, 96.0, true);
        const auto second = play(player, 30.0);
        check(first.pitch == 42.0 && second.pitch == 36.0, "a tone that follows no key has its own pitch from C4");
        check(first.timbre.tone && first.timbre.noise && !first.timbre.envelope && !first.timbre.drivesEnvelope,
              "the oscillators that are on are the voice's timbre");
        check(first.timbre.noisePitch == 24.0f && second.timbre.noisePitch == 24.0f, "a noise that follows no key stays");
        check(!first.restartEnvelope, "a patch without an envelope restarts none");
    }

    {
        auto patch = patchOf({});
        patch.layers[0].noise = {.on = true, .pitch = 24.0f, .keyFollow = 1.0f};
        PatchPlayer player;
        player.noteOn(patch, frameRate);
        const auto at = [&](double key) { return noisePeriodAt(play(player, key).timbre.noisePitch); };
        check(at(60.0) == 8 && at(72.0) == 4 && at(48.0) == 16, "noise that follows the keys halves its period an octave up");
        check(at(120.0) == 1 && at(0.0) == 31, "and stays in the chip's range");

        patch.layers[0].noise.period = 3;
        player.noteOn(patch, frameRate);
        check(at(60.0) == 11 && at(72.0) == 7 && at(0.0) == 31, "its period is added to the pitch's, in the chip's steps");
    }

    {
        // A buzzer an octave under its tone, and one whose envelope stays where it is
        auto patch = patchOf({});
        patch.layers[0].envelope = {.on = true, .pitch = -12.0f, .shape = EnvelopeShapeEnum::Saw};
        PatchPlayer player;
        player.noteOn(patch, frameRate);
        const auto first = play(player, 64.0, true);
        check(first.pitch == 64.0 && first.envelopeOffset == -12.0, "the envelope has a pitch beside the tone's");
        check(first.timbre.envelope && first.timbre.drivesEnvelope && first.timbre.envelopeShape == EnvelopeShapeEnum::Saw,
              "it shapes the level and is driven");
        check(first.restartEnvelope && !play(player, 64.0).restartEnvelope, "a note restarts it once");

        patch.layers[0].envelope = {.on = true, .keyFollow = 0.0f, .restart = false};
        player.noteOn(patch, frameRate);
        const auto fixed = play(player, 67.0, true);
        check(fixed.pitch + fixed.envelopeOffset == 60.0, "an envelope that follows no key has a fixed pitch");
        check(!fixed.restartEnvelope, "a note lets it run on when it is not to restart");
    }

    {
        // A kick's fall on the first layer alone, a fifth above it at half the level, and a vibrato over both
        auto patch = patchOf({{.target = PatchTarget::LayerPitch, .modifier = Adsr{0.0f, 0.04f, 0.0f, 0.0f}, .amount = 12.0f},
                              {.target = PatchTarget::LayerLevel, .modifier = Adsr{0.0f, 0.0f, 1.0f, 0.0f}}});
        const auto second = patch.addLayer({.tone = {.pitch = 7.0f}, .level = 0.5f});
        patch.addRoute({.source = patch.addModifier(Adsr{0.0f, 0.0f, 1.0f, 0.04f}), .target = PatchTarget::LayerLevel,
                        .layer = second});
        patch.addRoute({.source = patch.addModifier(Lfo{.rate = 12.5f}), .target = PatchTarget::InstrumentPitch});

        PatchPlayer player;
        player.noteOn(patch, frameRate);
        const auto layers = [&] {
            std::array<NoteVoice, 2> voices;
            player.nextFrame();
            for (std::size_t layer = 0; layer < voices.size(); ++layer) {
                voices[layer] = {.pitch = 60.0, .level = 1.0f, .timbre = player.timbre(layer)};
                player.render(layer, voices[layer]);
            }
            return voices;
        };
        const auto first = layers(), next = layers();
        check(std::abs(first[0].pitch - 66.0) < 1e-5 && std::abs(next[0].pitch - 61.0) < 1e-5, "its fall and the vibrato");
        check(std::abs(first[1].pitch - 67.0) < 1e-5 && std::abs(next[1].pitch - 68.0) < 1e-5, "the vibrato alone");
        check(first[0].level == 1.0f && first[1].level == 0.5f, "each layer has its level");
        player.noteOff();
        player.nextFrame();
        check(player.isFinished(0) && !player.isFinished(1) && !player.isFinished(), "a note lasts as long as a layer does");
        player.nextFrame();
        check(player.isFinished(), "and no longer");

        while (patch.numLayers < ChipPatch::maxLayers)
            patch.addLayer({});
        const auto numRoutes = patch.numRoutes;
        patch.addRoute({.source = 0, .target = PatchTarget::LayerLevel, .layer = patch.addLayer({})});
        check(patch.numLayers == ChipPatch::maxLayers && patch.numRoutes == numRoutes, "a full patch drops the layer and its route");
    }

    // A patch of one layer with steps on one target
    const auto stepsOn = [](PatchTarget target, std::initializer_list<int> values, Steps steps = {}, ChipLayer layer = {}) {
        ChipPatch patch;
        patch.addLayer(layer);
        patch.addRoute({.source = patch.addSteps(std::vector<int>(values), steps), .target = target});
        return patch;
    };

    {
        PatchPlayer player;
        player.noteOn(stepsOn(PatchTarget::LayerPitch, {0, 4, 7}), frameRate);
        check(pitchesAre(player, {60.0, 64.0, 67.0, 67.0}), "the last step stays");
        player.noteOn(stepsOn(PatchTarget::LayerPitch, {12, 0, 4}, {.loopStart = 1, .loopEnd = 3}), frameRate);
        check(pitchesAre(player, {72.0, 60.0, 64.0, 60.0}), "steps repeat from the loop's start");
        player.noteOff();
        check(pitchesAre(player, {64.0, 60.0}), "and go on when the key is let go, where none come after them");
        player.noteOn(stepsOn(PatchTarget::LayerPitch, {0, 4}, {.framesPerStep = 2}), frameRate);
        check(pitchesAre(player, {60.0, 60.0, 64.0, 64.0, 64.0}), "a step lasts its frames");
        player.noteOn(stepsOn(PatchTarget::LayerPitch, {-1}, {.loopEnd = 1, .addUp = true}), frameRate);
        check(pitchesAre(player, {59.0, 58.0, 57.0}), "steps that add up slide");
        player.noteOn(stepsOn(PatchTarget::LayerPitch, {1, 2}, {.addUp = true}), frameRate);
        check(pitchesAre(player, {61.0, 63.0, 63.0}), "and stay at their sum");
    }

    {
        PatchPlayer player;
        player.noteOn(stepsOn(PatchTarget::LayerLevel, {15, 12, 3, 0}, {.loopStart = 0, .loopEnd = 2}), frameRate);
        check(levelsAre(player, {1.0f, 0.8f, 1.0f}), "a level's steps are the chip's volumes, and repeat while the key is held");
        player.noteOff();
        check(levelsAre(player, {0.2f}), "a key let go takes the steps after the loop at once");
        player.noteOn(stepsOn(PatchTarget::LayerLevel, {15, 9, 0}), frameRate);
        check(levelsAre(player, {1.0f, 0.6f}) && !player.isFinished(), "a drum sounds");
        player.nextFrame();
        check(player.isFinished(), "and ends at its last step of 0, though the key is held");

        // And though an envelope on the level goes on, which an instrument always has
        ChipPatch drum;
        drum.addLayer({});
        drum.addRoute({.source = drum.addModifier(Adsr{.sustain = 1.0f}), .target = PatchTarget::LayerLevel});
        drum.addRoute({.source = drum.addSteps(std::vector<int>{15, 0}, {}), .target = PatchTarget::LayerLevel});
        player.noteOn(drum, frameRate);
        player.nextFrame();
        check(!player.isFinished(), "the envelope and the steps go on");
        player.nextFrame();
        check(player.isFinished(), "the steps end it");
    }

    {
        // Two frames of noise, then a fixed envelope for two that starts anew each time it comes on
        const auto two = stepsOn(PatchTarget::NoiseOn, {1, 0}, {.loopEnd = 2, .framesPerStep = 2});
        auto patch = two;
        const auto add = [&](PatchTarget target, std::vector<int> values, Steps steps) {
            patch.addRoute({.source = patch.addSteps(values, steps), .target = target});
        };
        const Steps loopOfTwo{.loopEnd = 2, .framesPerStep = 2};
        add(PatchTarget::EnvelopeOn, {0, 1}, loopOfTwo);
        add(PatchTarget::ToneOn, {1, 0}, loopOfTwo);
        add(PatchTarget::NoisePitch, {-6, 6}, loopOfTwo);
        add(PatchTarget::EnvelopePitch, {0, 12}, loopOfTwo);
        add(PatchTarget::EnvelopeShape, {0, 3}, loopOfTwo);
        PatchPlayer player;
        player.noteOn(patch, frameRate);
        std::array<NoteVoice, 7> voices;
        for (std::size_t i = 0; i < voices.size(); ++i)
            voices[i] = play(player, 60.0, i == 0);
        check(voices[0].timbre.tone && voices[0].timbre.noise && !voices[0].timbre.envelope && !voices[0].restartEnvelope,
              "steps switch the oscillators");
        check(voices[0].timbre.noisePitch == 24.0f && voices[2].timbre.noisePitch == 36.0f, "and move the noise");
        check(!voices[2].timbre.tone && !voices[2].timbre.noise && voices[2].timbre.envelope && voices[2].timbre.drivesEnvelope,
              "each its own");
        check(voices[2].envelopeOffset == 12.0 && voices[2].timbre.envelopeShape == EnvelopeShapeEnum::SawDown,
              "the envelope has its pitch and its shape");
        check(voices[2].restartEnvelope && !voices[3].restartEnvelope && voices[6].restartEnvelope,
              "it restarts each time steps turn it on");
    }

    {
        ChipPatch patch;
        patch.addLayer({});
        const std::vector<int> values(ChipPatch::maxStepValues, 1);
        check(patch.addSteps(values, {}) == 0 && patch.addSteps(std::vector<int>{1}, {}) == ChipPatch::maxModifiers,
              "a patch without room drops the steps");
    }

    std::cout << "PatchPlayerTest: ok\n";
    return EXIT_SUCCESS;
}
