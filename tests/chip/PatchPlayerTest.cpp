#include "../../src/chip/PatchPlayer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <initializer_list>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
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
        player.nextFrame({.key = key});
        player.render(0, voice);
        return voice;
    };

    {
        // A drum: a fixed tone and a fixed noise, whose pitch envelope still moves the tone
        auto patch = patchOf(
            {{.target = PatchTarget::InstrumentPitch, .modifier = Adsr{0.0f, 0.04f, 0.0f, 0.0f}, .amount = 12.0f},
             {.target = PatchTarget::TonePitch, .modifier = PlayedValue::Key, .amount = -12.0f}});
        patch.layers[0].tone = {.on = true, .pitch = -24.0f};
        patch.layers[0].noise = {.on = true, .pitch = 24.0f};
        PatchPlayer player;
        player.noteOn(patch, frameRate);
        const auto first = play(player, 96.0, true);
        const auto second = play(player, 30.0);
        check(first.pitch == 42.0 && second.pitch == 36.0, "a tone the key takes an octave from for each it goes up has its own pitch from C4");
        check(first.timbre.tone && first.timbre.noise && !first.timbre.envelope && !first.timbre.drivesEnvelope,
              "the oscillators that are on are the voice's timbre");
        check(first.timbre.noisePitch == 24.0f && second.timbre.noisePitch == 24.0f, "a noise follows neither the keys nor the pitch envelope");
        check(!first.restartEnvelope, "a patch without an envelope restarts none");
    }

    {
        auto patch = patchOf({{.target = PatchTarget::NoisePitch, .modifier = PlayedValue::Key, .amount = 12.0f}});
        patch.layers[0].noise = {.on = true, .pitch = 24.0f};
        PatchPlayer player;
        player.noteOn(patch, frameRate);
        const auto at = [&](double key) { return noisePeriodAt(play(player, key).timbre.noisePitch); };
        check(at(60.0) == 8 && at(72.0) == 4 && at(48.0) == 16, "noise that the key moves an octave for each of its own halves its period");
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

        patch = patchOf({{.target = PatchTarget::EnvelopePitch, .modifier = PlayedValue::Key, .amount = -12.0f}});
        patch.layers[0].envelope = {.on = true, .restart = false};
        player.noteOn(patch, frameRate);
        const auto fixed = play(player, 67.0, true);
        check(std::abs(fixed.pitch + fixed.envelopeOffset - 60.0) < 1e-4, "an envelope has a fixed pitch as a tone does");
        check(!fixed.restartEnvelope, "a note lets it run on when it is not to restart");
    }

    {
        // A kick's fall on the first layer alone, a fifth above it at half the level, and a vibrato over both
        auto patch = patchOf({{.target = PatchTarget::LayerPitch, .modifier = Adsr{0.0f, 0.04f, 0.0f, 0.0f}, .amount = 12.0f},
                              {.target = PatchTarget::LayerLevel, .modifier = Adsr{0.0f, 0.0f, 1.0f, 0.0f}}});
        const auto second = patch.addLayer({.tone = {.pitch = 7.0f}, .level = 0.5f});
        patch.addRoute({.source = patch.addModifier(Adsr{0.0f, 0.0f, 1.0f, 0.04f}), .target = PatchTarget::LayerLevel,
                        .owner = second});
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
        patch.addRoute({.source = 0, .target = PatchTarget::LayerLevel, .owner = patch.addLayer({})});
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
        const auto two = stepsOn(PatchTarget::NoiseOn, {15, 0}, {.loopEnd = 2, .framesPerStep = 2});
        auto patch = two;
        const auto add = [&](PatchTarget target, std::vector<int> values, Steps steps) {
            patch.addRoute({.source = patch.addSteps(values, steps), .target = target});
        };
        const Steps loopOfTwo{.loopEnd = 2, .framesPerStep = 2};
        add(PatchTarget::EnvelopeOn, {0, 15}, loopOfTwo);
        add(PatchTarget::ToneOn, {15, 0}, loopOfTwo);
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

    // A patch of one layer, to add routes to by the number of their modifier
    const auto patchWith = [](std::initializer_list<PatchModifier> modifiers, std::initializer_list<PatchRoute> routes) {
        ChipPatch patch;
        patch.addLayer({});
        for (const auto& modifier : modifiers)
            patch.addModifier(modifier);
        for (const auto& route : routes)
            patch.addRoute(route);
        return patch;
    };
    // The next frame of a note, by what is played
    const auto playNext = [](PatchPlayer& player, const PatchPlayer::Played& played, bool attack = false) {
        NoteVoice voice{.pitch = played.key, .level = 1.0f, .attack = attack};
        player.nextFrame(played);
        voice.timbre = player.timbre(0);
        player.render(0, voice);
        return voice;
    };
    const auto near = [](double a, double b) { return std::abs(a - b) < 1e-4; };

    {
        PatchPlayer player;
        player.noteOn(patchWith({PlayedValue::Velocity, PlayedValue::Key, PlayedValue::Timbre, PlayedValue::ModWheel},
                                {{.source = 0, .target = PatchTarget::TonePitch, .amount = 12.0f},
                                 {.source = 1, .target = PatchTarget::NoisePitch, .amount = 6.0f},
                                 {.source = 2, .target = PatchTarget::InstrumentLevel, .amount = -0.5f},
                                 {.source = 3, .target = PatchTarget::NoiseOn, .amount = 0.5f},
                                 {.source = 3, .target = PatchTarget::ToneOn, .amount = -0.5f}}),
                      frameRate);
        auto voice = playNext(player, {.key = 72.0, .velocity = 0.5f, .timbre = 1.0f, .modWheel = 0.25f});
        check(near(voice.pitch, 78.0) && near(voice.timbre.noisePitch, 36.0), "velocity adds its part, and a key its octaves");
        check(near(voice.level, 0.5), "a level's amount below 0 takes away at the modifier's top");
        check(voice.timbre.tone && !voice.timbre.noise, "a switch is on from its amount, or below it");
        voice = playNext(player, {.key = 72.0, .velocity = 0.5f, .timbre = 0.0f, .modWheel = 0.5f});
        check(near(voice.level, 1.0) && !voice.timbre.tone && voice.timbre.noise, "in each frame anew");
    }

    {
        PatchPlayer player;
        player.noteOn(patchWith({PlayedValue::Velocity},
                                {{.source = 0, .target = PatchTarget::EnvelopePitch, .amount = -12.0f},
                                 {.source = 0, .target = PatchTarget::EnvelopeOn, .amount = 0.5f},
                                 {.source = 0, .target = PatchTarget::EnvelopeShape, .amount = 3.0f}}),
                      frameRate);
        const auto voice = playNext(player, {.key = 72.0}, true);
        check(near(voice.pitch + voice.envelopeOffset, 60.0) && voice.restartEnvelope
                  && voice.timbre.envelopeShape == EnvelopeShapeEnum::SawDown,
              "the envelope has its own");
        const auto periodOf = [&](float amount) {
            player.noteOn(patchWith({PlayedValue::Velocity}, {{.source = 0, .target = PatchTarget::NoisePeriod, .amount = amount}}),
                          frameRate);
            return noisePeriodAt(playNext(player, {}).timbre.noisePitch);
        };
        check(periodOf(3.0f) == periodOf(0.0f) + 3 && periodOf(31.0f) == 31, "the noise's period moves in steps of the chip's");
    }

    {
        // A vibrato that grows in with an envelope of two frames, and one on the mod wheel
        PatchPlayer player;
        const auto quarter = Lfo{.rate = 12.5f};
        player.noteOn(patchWith({quarter, Adsr{.attack = 0.04f}}, {{.source = 0, .amount = 2.0f, .scale = 1}}), frameRate);
        check(near(playNext(player, {}).pitch, 60.0) && near(playNext(player, {}).pitch, 62.0), "scaled by an envelope");
        player.noteOn(patchWith({quarter, PlayedValue::ModWheel}, {{.source = 0, .amount = 2.0f, .scale = 1}}), frameRate);
        playNext(player, {.modWheel = 1.0f});
        check(near(playNext(player, {.modWheel = 0.5f}).pitch, 61.0), "scaled by the wheel as it is now");
    }

    {
        // Velocity sets the attack of an ADSR that has none, an LFO's rate, and how far an envelope falls. The
        // modifier that is moved comes before the one that moves it
        PatchPlayer player;
        player.noteOn(patchWith({Adsr{}, PlayedValue::Velocity},
                                {{.source = 0, .target = PatchTarget::LayerLevel},
                                 {.source = 1, .target = PatchTarget::AdsrAttack, .amount = 0.08f, .owner = 0}}),
                      frameRate);
        check(near(playNext(player, {}).level, 0.25) && near(playNext(player, {}).level, 0.5), "an attack from its first frame");
        player.noteOn(patchWith({Lfo{.rate = 0.0f}, PlayedValue::Velocity},
                                {{.source = 0}, {.source = 1, .target = PatchTarget::LfoRate, .amount = 12.5f, .owner = 0}}),
                      frameRate);
        playNext(player, {});
        check(near(playNext(player, {}).pitch, 61.0), "an LFO's rate");
        player.noteOn(patchWith({Adsr{}, PlayedValue::Velocity},
                                {{.source = 0, .amount = 2.0f},
                                 {.source = 1, .target = PatchTarget::RouteAmount, .amount = 10.0f, .owner = 0}}),
                      frameRate);
        check(near(playNext(player, {.velocity = 0.5f}).pitch, 67.0), "a route's amount");
    }

    {
        // An LFO that speeds up: its phase runs on
        PatchPlayer player;
        player.noteOn(patchWith({Lfo{.rate = 0.0f}, PlayedValue::ModWheel},
                                {{.source = 0}, {.source = 1, .target = PatchTarget::LfoRate, .amount = 12.5f, .owner = 0}}),
                      frameRate);
        playNext(player, {.modWheel = 1.0f});
        check(near(playNext(player, {}).pitch, 61.0) && near(playNext(player, {}).pitch, 61.0), "it stays where it is at a rate of 0");
        check(near(playNext(player, {.modWheel = 1.0f}).pitch, 61.0) && near(playNext(player, {}).pitch, 60.0), "and goes on from there");
    }

    {
        // Two LFOs that move each other's rate are played, one of them a frame late
        PatchPlayer player;
        player.noteOn(patchWith({Lfo{.rate = 5.0f}, Lfo{.rate = 5.0f}},
                                {{.source = 0},
                                 {.source = 0, .target = PatchTarget::LfoRate, .amount = 5.0f, .owner = 1},
                                 {.source = 1, .target = PatchTarget::LfoRate, .amount = 5.0f, .owner = 0}}),
                      frameRate);
        for (int i = 0; i < 100; ++i)
            check(std::abs(playNext(player, {}).pitch - 60.0) <= 1.0, "a circle has an end");
    }

    {
        // The layer's own envelope ends it, though a longer one is on the level too
        PatchPlayer player;
        player.noteOn(patchWith({Adsr{}, Adsr{.release = 1.0f}},
                                {{.source = 0, .target = PatchTarget::LayerLevel}, {.source = 1, .target = PatchTarget::LayerLevel}}),
                      frameRate);
        playNext(player, {});
        player.noteOff();
        playNext(player, {});
        check(player.isFinished(), "a level that one envelope has brought to 0 stays there");
        player.noteOn(patchWith({Adsr{.release = 1.0f}, Adsr{}},
                                {{.source = 0, .target = PatchTarget::LayerLevel},
                                 {.source = 1, .target = PatchTarget::LayerLevel, .amount = 0.5f}}),
                      frameRate);
        playNext(player, {});
        player.noteOff();
        playNext(player, {});
        check(!player.isFinished(), "one that takes only half of it does not end it");
        player.noteOn(patchWith({Adsr{}}, {{.source = 0, .target = PatchTarget::LayerLevel}}), frameRate);
        player.noteOff();
        playNext(player, {});
        check(player.isFinished(), "a key let go before the first frame is let go");
    }

    // What an LFO on the pitch, or another modifier, gives in each frame
    const auto gives = [&](const PatchModifier& modifier, std::initializer_list<double> expected,
                           const PatchPlayer::Played& played = {}) {
        PatchPlayer player;
        player.noteOn(patchWith({modifier}, {{.source = 0}}), frameRate);
        auto frame = played;
        for (const auto value : expected) {
            if (!near(playNext(player, frame).pitch, played.key + value))
                return false;
            ++frame.frame;
        }
        return true;
    };

    {
        // At 12.5 Hz a cycle is four frames
        using Shape = LfoShapeEnum;
        const auto wave = [](Shape::Enum shape, bool bipolar) { return Lfo{.rate = 12.5f, .shape = shape, .bipolar = bipolar}; };
        check(gives(wave(Shape::Sine, true), {0, 1, 0, -1, 0}) && gives(wave(Shape::Sine, false), {0, 0.5, 1, 0.5, 0}), "a sine");
        check(gives(Lfo{.rate = 6.25f, .shape = Shape::Triangle}, {0, 0.5, 1, 0.5, 0, -0.5, -1, -0.5, 0}), "a triangle");
        check(gives(wave(Shape::Triangle, false), {0, 0.5, 1, 0.5, 0}), "a triangle over zero");
        check(gives(wave(Shape::RampUp, false), {0, 0.25, 0.5, 0.75, 0}) && gives(wave(Shape::RampUp, true), {-1, -0.5, 0, 0.5, -1}),
              "a ramp up");
        check(gives(wave(Shape::RampDown, false), {1, 0.75, 0.5, 0.25, 1}), "a ramp down");
        const double e = std::exp(-1.25);
        check(gives(wave(Shape::ExpDown, false), {1, e, e * e, e * e * e, 1}), "an exponential fall");
        check(gives(wave(Shape::ExpUp, false), {0, 1 - e, 1 - e * e, 1 - e * e * e, 0}), "an exponential rise");
        check(gives(wave(Shape::Square, true), {1, 1, -1, -1, 1}) && gives(wave(Shape::Square, false), {1, 1, 0, 0, 1}), "a square");
        check(gives(Lfo{.rate = 25.0f, .shape = Shape::Square, .bipolar = false}, {1, 0, 1, 0}), "as fast as the frames");
    }

    {
        // A cycle of whole frames is no frame longer or shorter for the sums: five up and five down, two up and one down
        for (const auto [rate, top, cycle] : {std::tuple{5.0f, 5, 10}, std::tuple{50.0f / 3.0f, 2, 3}, std::tuple{50.0f / 7.0f, 4, 7}}) {
            PatchPlayer player;
            player.noteOn(patchWith({Lfo{.rate = rate, .shape = LfoShapeEnum::Square, .bipolar = false}}, {{.source = 0}}), frameRate);
            for (int i = 0; i < 3000; ++i)
                check(near(playNext(player, {}).pitch, i % cycle < top ? 61.0 : 60.0), "a cycle of whole frames stays so");
        }
    }

    {
        using Trigger = LfoTriggerEnum;
        const auto ramp = [](Trigger::Enum trigger, LfoShapeEnum::Enum shape, float delay = 0.0f) {
            return Lfo{.rate = 12.5f, .delay = delay, .shape = shape, .trigger = trigger, .bipolar = false};
        };
        check(gives(ramp(Trigger::Once, LfoShapeEnum::RampDown, 0.04f), {0, 0, 1, 0.75, 0.5, 0.25, 0, 0, 0}), "Once is one cycle");
        check(gives(ramp(Trigger::Hold, LfoShapeEnum::RampUp), {0, 0.25, 0.5, 0.75, 1, 1, 1}), "Hold stays where the cycle ends");
        check(gives(Lfo{.rate = 25.0f, .shape = LfoShapeEnum::Square, .trigger = Trigger::Hold}, {1, -1, -1, -1}), "for a square at the bottom");
        check(gives(ramp(Trigger::Note, LfoShapeEnum::RampUp), {0, 0.25, 0.5}, {.frame = 101}), "a note starts its own");
        check(gives(ramp(Trigger::Free, LfoShapeEnum::RampUp), {0.25, 0.5, 0.75, 0}, {.frame = 101}), "a free one runs on");
        check(gives(ramp(Trigger::Free, LfoShapeEnum::RampUp, 0.04f), {0, 0, 0.75, 0}, {.frame = 101}), "while it waits too");
    }

    {
        // Random: one value a cycle of two frames
        const auto random = [&](LfoTriggerEnum::Enum trigger, const PatchPlayer::Played& played, bool bipolar = false) {
            PatchPlayer player;
            player.noteOn(patchWith({Lfo{.rate = 25.0f, .shape = LfoShapeEnum::Random, .trigger = trigger, .bipolar = bipolar}},
                                    {{.source = 0}}),
                          frameRate);
            std::vector<double> values;
            auto frame = played;
            for (int i = 0; i < 200; ++i, ++frame.frame)
                values.push_back(playNext(player, frame).pitch - played.key);
            return values;
        };
        const auto values = random(LfoTriggerEnum::Note, {});
        double least = 1.0, most = 0.0, sum = 0.0;
        for (std::size_t i = 0; i < values.size(); i += 2) {
            check(near(values[i], values[i + 1]) && (i == 0 || !near(values[i], values[i - 1])), "a new value each cycle");
            least = std::min(least, values[i]), most = std::max(most, values[i]), sum += values[i];
        }
        check(least >= 0.0 && least < 0.1 && most > 0.9 && most <= 1.0 && std::abs(sum / 100.0 - 0.5) < 0.1, "over the whole range");
        check(random(LfoTriggerEnum::Note, {}) == values, "the same each time the song plays");
        check(!near(random(LfoTriggerEnum::Note, {.frame = 8})[0], values[0]) && !near(random(LfoTriggerEnum::Note, {.key = 61})[0], values[0]),
              "another for each note");
        check(near(random(LfoTriggerEnum::Free, {.key = 61, .frame = 8})[0], random(LfoTriggerEnum::Free, {})[8]), "but one for all of a free one");
        const auto early = random(LfoTriggerEnum::Free, {.frame = -8});
        check(near(early[8], random(LfoTriggerEnum::Free, {})[0]) && !near(early[0], early[2]), "before the start of time too");
        check(near(random(LfoTriggerEnum::Hold, {})[199], values[0]), "one that holds is one value a note");
        check(near(random(LfoTriggerEnum::Note, {}, true)[0], 2.0 * values[0] - 1.0), "both ways");
    }

    {
        check(gives(Adsr{.attack = 0.04f, .decay = 0.08f, .sustain = 0.25f, .hold = 0.06f}, {0.5, 1, 1, 1, 1, 0.75, 0.5, 0.25, 0.25}),
              "a hold is between the attack and the decay");
        check(gives(Adsr{.decay = 0.04f, .sustain = 0.0f, .hold = 0.02f}, {1, 0.5, 0, 0}), "or at the start");
        PatchPlayer player;
        player.noteOn(patchWith({Adsr{.sustain = 0.0f}, PlayedValue::Velocity},
                                {{.source = 0}, {.source = 1, .target = PatchTarget::AdsrHold, .amount = 0.08f, .owner = 0}}),
                      frameRate);
        for (const double value : {1, 1, 0})
            check(near(playNext(player, {.velocity = 0.5f}).pitch, 60.0 + value), "its hold can be moved");
    }

    {
        // One-shot: a key let go at once does not end it, and one that is held does not keep it
        for (const bool held : {false, true}) {
            PatchPlayer player;
            player.noteOn(patchWith({Adsr{.decay = 0.08f, .sustain = 0.5f, .release = 0.08f, .oneShot = true}},
                                    {{.source = 0, .target = PatchTarget::LayerLevel}}),
                          frameRate);
            if (!held)
                player.noteOff();
            for (const float level : {0.75f, 0.5f, 0.25f, 0.0f}) {
                check(!player.isFinished(), "it is not over before its end");
                check(near(playNext(player, {}).level, level), "a one-shot goes from its decay to its release");
            }
            check(player.isFinished(), "and then the note is over");
        }
        check(gives(Adsr{.sustain = 1.0f, .oneShot = true}, {1, 0, 0}), "without a time it is one frame");
        check(gives(Adsr{.decay = 0.04f, .sustain = 0.0f, .release = 1.0f, .oneShot = true}, {0.5, 0, 0}), "at 0 it has no release");
    }

    // Where the layers are, frame by frame: `-` any, or L, C, R
    {
        using Pan = LayerPanEnum;
        const auto pansOf = [](const ChipPatch& patch, int frames, std::optional<float> played = {}, double key = keyCentre) {
            PatchPlayer player;
            player.noteOn(patch, frameRate);
            std::string pans;
            for (int i = 0; i < frames; ++i) {
                if (i > 0)
                    pans += ' ';
                player.nextFrame({.key = key});
                for (std::size_t layer = 0; layer < patch.numLayers; ++layer) {
                    NoteVoice voice{.pan = played};
                    player.render(layer, voice);
                    pans += !voice.pan ? '-' : *voice.pan < 0.25f ? 'L' : *voice.pan > 0.75f ? 'R' : 'C';
                }
            }
            return pans;
        };
        const auto layersAt = [](std::initializer_list<Pan::Enum> pans) {
            ChipPatch patch;
            for (const auto pan : pans)
                patch.addLayer({.pan = pan});
            return patch;
        };
        const auto movedBy = [](ChipPatch patch, const PatchModifier& modifier, float amount = 1.0f) {
            patch.addRoute({.source = patch.addModifier(modifier), .target = PatchTarget::LayerPan, .amount = amount});
            return patch;
        };

        const auto bassDrum = layersAt({Pan::Left, Pan::Right});
        check(pansOf(bassDrum, 1) == "LR" && pansOf(bassDrum, 1, 0.5f) == "LR", "a layer's own pan is not the note's to move");
        check(pansOf(layersAt({Pan::Any, Pan::Centre}), 1) == "-C", "any stays any");
        check(pansOf(layersAt({Pan::Left, Pan::Any, Pan::Any}), 1, 1.0f) == "LR-", "the note's is for the first layer without");

        const auto square = Lfo{.rate = 25.0f, .shape = LfoShapeEnum::Square};
        check(pansOf(movedBy(layersAt({Pan::Centre, Pan::Left}), square), 3) == "RL LL RL", "an LFO moves its layer to and fro");
        check(pansOf(movedBy(layersAt({Pan::Any}), square), 2) == "R L", "any is moved from the centre");
        check(pansOf(movedBy(layersAt({Pan::Any}), square), 2, 0.0f) == "C L", "or from where the note is, and not past the side");
        check(pansOf(movedBy(layersAt({Pan::Centre}), square, 0.4f), 2) == "C C", "by whole places");
        const auto byKey = movedBy(layersAt({Pan::Centre}), PlayedValue::Key);
        check(pansOf(byKey, 1, {}, 48.0) == "L" && pansOf(byKey, 1, {}, 60.0) == "C" && pansOf(byKey, 1, {}, 72.0) == "R",
              "low keys left, high ones right");

        auto stepped = layersAt({Pan::Right, Pan::Any});
        const int places[]{Pan::Left, Pan::Any, Pan::Centre};
        stepped.addRoute({.source = stepped.addSteps(places, {}), .target = PatchTarget::LayerPan});
        check(pansOf(stepped, 4) == "L- -- C- C-", "steps say where, in place of the layer's own");
        check(pansOf(stepped, 3, 1.0f) == "LR R- CR", "and may leave it to the note");
        check(pansOf(movedBy(stepped, square), 3) == "C- L- R-", "and others move it from there");
    }

    {
        ChipPatch patch;
        patch.addLayer({});
        const auto lfo = patch.addModifier(Lfo{});
        patch.addRoute({.source = lfo, .target = PatchTarget::LfoRate, .owner = 1});
        patch.addRoute({.source = lfo, .target = PatchTarget::RouteAmount, .owner = 0});
        patch.addRoute({.source = lfo, .scale = 1});
        check(patch.numRoutes == 0, "a route without its target's owner or its scale is dropped");
    }

    std::cout << "PatchPlayerTest: ok\n";
    return EXIT_SUCCESS;
}
