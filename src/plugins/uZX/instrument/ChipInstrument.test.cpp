#include "ChipInstrument.h"
#include "InstrumentLayers.h"
#include "InstrumentModifiers.h"
#include "InstrumentSteps.h"
#include "../notes_to_psg/NotesToPsgMapper.h"
#include "../../../models/tuning/TuningRegistry.h"
#include "../../../models/Ids.h"

#include <JuceHeader.h>

#include <utility>
#include <vector>

namespace MoTool::Tests {

using namespace MoTool::uZX;

//==============================================================================
/** The MIDI the chip instrument sends for the notes it is played, each on a channel of its own: a note on
    at the level its envelope starts at, the level after that as its channel's pressure, the pitch as the
    pitch wheel, what changed once a 50 Hz frame. */
class ChipInstrumentFxTests : public juce::UnitTest
{
public:
    ChipInstrumentFxTests() : UnitTest("ChipInstrumentFx", "MoTool") {}

    void runTest() override {
        const auto on = [](int key, int channel = 1) { return MidiMessage::noteOn(channel, key, (uint8) 100); };
        const auto off = [](int key, int channel = 1) { return MidiMessage::noteOff(channel, key); };

        // What a note starts with on its own channel: the channel's controllers reset, then its priority.
        // As MPE, which a new instrument reads its MIDI as, that is the same for every note, whatever channel
        // it was played on
        const auto start = [](int sample, int channel, int priority = 64) {
            const auto controller = String(sample) + " Controller ";
            const auto onChannel = " Channel " + String(channel) + "; ";
            return controller + "All Controllers Off: 0" + onChannel + controller + "86: " + String(priority) + onChannel;
        };

        beginTest("A note starts on a channel of its own with a reset, its priority, the pitch wheel and a note on");
        {
            Rig rig;
            rig.play(2, {{0, on(60)}});
            expectEquals(rig.take(), start(0, 2) + "0 Pitch wheel 8192 Channel 2; 0 Note on C3 Velocity 100 Channel 2");
            rig.play(2, {{100, off(60)}});
            expectEquals(rig.take(), String("2880 Note off C3 Velocity 0 Channel 2"));
        }

        beginTest("The amp envelope goes out as channel pressure, a message a frame while the level changes");
        {
            Rig rig;
            rig.fx.oscParams.ampAttack.setStoredValue(0.04f);
            rig.fx.oscParams.ampDecay.setStoredValue(0.04f);
            rig.fx.oscParams.ampSustain.setStoredValue(50.0f);
            rig.fx.oscParams.ampRelease.setStoredValue(0.04f);
            rig.play(6, {{0, on(60)}});
            expectEquals(rig.take(), start(0, 2) + "0 Pitch wheel 8192 Channel 2; 0 Note on C3 Velocity 50 Channel 2; "
                                                   "960 Channel pressure 100 Channel 2; 1920 Channel pressure 50 Channel 2");
            rig.play(4, {{0, off(60)}});
            expectEquals(rig.take(), String("5760 Note off C3 Velocity 0 Channel 2"), "one note off, in a block of four frames");
        }

        beginTest("The pitch envelope goes out as the pitch wheel");
        {
            Rig rig;
            rig.fx.oscParams.pitchDecay.setStoredValue(0.04f);
            rig.fx.oscParams.pitchDepth.setStoredValue(1.0f);
            rig.play(4, {{0, on(60)}});
            expectEquals(rig.take(), start(0, 2) + "0 Pitch wheel 8277 Channel 2; 0 Note on C3 Velocity 100 Channel 2; "
                                                   "960 Pitch wheel 8192 Channel 2");
        }

        // An LFO of a quarter of the sine a frame, sent to a parameter
        const auto addLfo = [](Rig& rig, const String& target, float amount) {
            juce::UndoManager undo;
            auto lfo = InstrumentModifiers::add(rig.state, modifierKinds[1], undo);
            lfo.setProperty(uZX::IDs::rate, 12.5f, nullptr);
            for (const auto& each : routeTargets)
                if (target == each.id)
                    InstrumentModifiers::addRoute(rig.state, each, InstrumentModifiers::getNumber(lfo), undo)
                        .setProperty(MoTool::IDs::amount, amount, nullptr);
            return lfo;
        };

        beginTest("A vibrato, an LFO on the pitch, waits for its delay, then swings the pitch wheel its amount each way");
        {
            Rig rig;
            addLfo(rig, "instrumentPitch", 1.0f).setProperty(uZX::IDs::delay, 0.04f, nullptr);  // two frames
            rig.play(6, {{0, on(60)}});
            expectEquals(rig.take(),
                         start(0, 2) + "0 Pitch wheel 8192 Channel 2; 0 Note on C3 Velocity 100 Channel 2; "
                                       "2880 Pitch wheel 8362 Channel 2; 3840 Pitch wheel 8192 Channel 2; "
                                       "4800 Pitch wheel 8021 Channel 2",
                         "a semitone up, back, and a semitone down, from the frame after the delay");
        }

        beginTest("A tremolo, an LFO on the level, takes its amount off it at its lowest");
        {
            Rig rig;
            addLfo(rig, "instrumentLevel", 50.0f);
            rig.play(5, {{0, on(60)}});
            expectEquals(rig.take(),
                         start(0, 2) + "0 Pitch wheel 8192 Channel 2; 0 Note on C3 Velocity 75 Channel 2; "
                                       "960 Channel pressure 100 Channel 2; 1920 Channel pressure 75 Channel 2; "
                                       "2880 Channel pressure 50 Channel 2; 3840 Channel pressure 75 Channel 2",
                         "it starts in the middle, three quarters of the level, and swings between all and half");
        }

        beginTest("A note that starts between frames goes out at the next frame");
        {
            Rig rig;
            rig.play(2, {{500, on(60)}});
            expectEquals(rig.take(), start(960, 2) + "960 Pitch wheel 8192 Channel 2; 960 Note on C3 Velocity 100 Channel 2");
        }

        beginTest("The notes of a chord on one channel go out on a channel each, with a pitch wheel each");
        {
            Rig rig;
            rig.fx.oscParams.pitchDecay.setStoredValue(0.04f);
            rig.fx.oscParams.pitchDepth.setStoredValue(1.0f);
            rig.play(1, {{0, on(60)}});
            rig.take();
            rig.play(1, {{0, on(64)}});
            expectEquals(rig.take(), String("960 Pitch wheel 8192 Channel 2; ") + start(960, 3)
                                         + "960 Pitch wheel 8277 Channel 3; 960 Note on E3 Velocity 100 Channel 3",
                         "the first note's pitch settles while the second one's starts");
            rig.play(1, {{0, off(60)}});
            expectEquals(rig.take(), String("1920 Note off C3 Velocity 0 Channel 2; 1920 Pitch wheel 8192 Channel 3"));
        }

        // The voices the instrument sends, read back: "key pitch[/envelope's pitch] TNE noise's-pitch shape [restart]"
        const auto voicesOf = [](NoteDecoder& decoder, Rig& rig) {
            for (const auto& m : rig.takeMessages())
                decoder.decode(m);
            juce::StringArray text;
            for (const auto& v : decoder.takeFrame()) {
                const auto& t = v.timbre;
                text.add(String(v.pitch, 1) + (t.drivesEnvelope ? "/" + String(v.pitch + v.envelopeOffset, 1) : String())
                         + " " + (t.tone ? "T" : "") + (t.noise ? "N" : "") + (t.envelope ? "E" : "") + " "
                         + String(t.noisePitch, 1) + " " + String(std::string(t.envelopeShape == EnvelopeShape::Saw ? "saw" : "-"))
                         + (v.restartEnvelope ? " restart" : ""));
            }
            return text.joinIntoString("; ");
        };

        beginTest("A drum: a tone and a noise that follow no key, with the pitch envelope on the tone");
        {
            Rig rig;
            NoteDecoder decoder;
            auto& p = rig.fx.oscParams;
            p.tonePitch.setStoredValue(-24);
            juce::UndoManager undo;
            const auto key = InstrumentModifiers::add(rig.state, modifierKinds[3], undo);
            InstrumentModifiers::addRoute(rig.state, *InstrumentModifiers::findTarget(rig.state, "tonePitch"),
                                          InstrumentModifiers::getNumber(key), undo)
                .setProperty(MoTool::IDs::amount, -12.0f, nullptr);
            p.noiseOn.setStoredValue(true);
            p.noisePitch.setStoredValue(22.0f);
            p.pitchDepth.setStoredValue(12.0f);
            p.pitchDecay.setStoredValue(0.04f);
            rig.play(1, {{0, on(100)}});
            expectEquals(voicesOf(decoder, rig), String("42.0 TN 22.0 -"));
            rig.play(3);
            expectEquals(voicesOf(decoder, rig), String("36.0 TN 22.0 -"));
        }

        beginTest("A buzzer: an envelope an octave under its tone, moved with it, restarted by each note");
        {
            Rig rig;
            NoteDecoder decoder;
            auto& p = rig.fx.oscParams;
            p.envelopeOn.setStoredValue(true);
            p.envelopePitch.setStoredValue(-12);
            p.envelopeShape.setStoredValue(EnvelopeShape::Saw);
            rig.play(1, {{0, on(48, 2)}});
            expectEquals(voicesOf(decoder, rig), String("48.0/36.0 TE 30.0 saw restart"));
            rig.play(1, {{0, MidiMessage::pitchWheel(2, 16383)}});
            expectEquals(voicesOf(decoder, rig), String("96.0/84.0 TE 30.0 saw"), "bent whole");

            p.toneOn.setStoredValue(false);
            p.envelopeRestart.setStoredValue(false);
            rig.play(1, {{0, MidiMessage::pitchWheel(2, 8192)}, {0, off(48, 2)}, {1, on(50, 2)}});
            rig.play(1);
            expectEquals(voicesOf(decoder, rig), String("50.0/38.0 E 30.0 saw"), "the envelope alone, running on");
        }

        beginTest("Detune adds cents to an oscillator's semitones, in every layer, and neither knob moves the other");
        {
            Rig rig;
            NoteDecoder decoder;
            juce::UndoManager undo;
            auto& p = rig.fx.oscParams;
            p.tonePitch.setStoredValue(7);
            p.toneDetune.setStoredValue(-100);
            p.envelopeOn.setStoredValue(true);
            p.envelopePitch.setStoredValue(-12);
            p.envelopeDetune.setStoredValue(50);
            InstrumentLayers::add(rig.state, 0, undo);
            auto second = InstrumentLayers::getAdded(rig.state)[0];
            second.setProperty(uZX::IDs::toneDetune, 20, nullptr);
            second.setProperty(uZX::IDs::envelopeOn, false, nullptr);
            rig.play(1, {{0, on(60)}});
            expectEquals(voicesOf(decoder, rig), String("67.2 T 30.0 -; 66.0/48.5 TE 30.0 - restart"));
            expectEquals(p.tonePitch.getStoredValue(), 7);
        }

        beginTest("A tone that is detuned leaves the envelope's period as it was, in every tuning");
        {
            for (const auto table : {BuiltinTuningType::EqualTemperament, BuiltinTuningType::Just5Limit, BuiltinTuningType::CustomPT_1_ST}) {
                const auto tuning = makeBuiltinTuning(BuiltinTuningType(table));
                for (const auto shape : {EnvelopeShape::Saw, EnvelopeShape::Triangle})
                    for (const int envelopeDetune : {0, 25}) {
                        juce::StringArray moved;
                        int tonesMoved = 0;
                        for (int key = 36; key <= 72; ++key) {
                            const auto periodsOf = [&](int toneDetune) {
                                Rig rig;
                                NoteDecoder decoder;
                                auto& p = rig.fx.oscParams;
                                p.toneDetune.setStoredValue(toneDetune);
                                p.envelopeOn.setStoredValue(true);
                                p.envelopeShape.setStoredValue(shape);
                                p.envelopePitch.setStoredValue(-12);
                                p.envelopeDetune.setStoredValue(envelopeDetune);
                                rig.play(1, {{0, on(key)}});
                                for (const auto& m : rig.takeMessages())
                                    decoder.decode(m);
                                const auto params = ChipMixer().mix(decoder.takeFrame(), *tuning);
                                return std::pair {(int) params[PsgParamType::TonePeriodA].value_or(0),
                                                  (int) params[PsgParamType::EnvelopePeriod].value_or(0)};
                            };
                            const auto plain = periodsOf(0);
                            for (int detune : {-100, -33, -12, -5, -1, 1, 3, 7, 20, 50}) {
                                const auto [tone, envelope] = periodsOf(detune);
                                tonesMoved += tone != plain.first ? 1 : 0;
                                if (envelope != plain.second)
                                    moved.add(String(key) + " by " + String(detune) + ": " + String(plain.second) + " to " + String(envelope));
                            }
                        }
                        expectEquals(moved.joinIntoString(", "), String());
                        expect(tonesMoved > 280, "nearly every tone moved: " + String(tonesMoved) + " of 370");
                    }
            }
        }

        beginTest("A note of three layers: a falling tone with noise, a fifth above it, and the envelope an octave up");
        {
            Rig rig;
            NoteDecoder decoder;
            juce::UndoManager undo;
            auto& p = rig.fx.oscParams;
            p.noiseOn.setStoredValue(true);
            p.pitchDepth.setStoredValue(12.0f);
            p.pitchDecay.setStoredValue(0.04f);
            addLfo(rig, "instrumentPitch", 1.0f);
            for (int i = 0; i < 2; ++i)
                InstrumentLayers::add(rig.state, 0, undo);
            const auto layers = InstrumentLayers::getAdded(rig.state);
            expectEquals((int) layers.size(), 2);
            const auto set = [](juce::ValueTree layer, std::initializer_list<std::pair<juce::Identifier, juce::var>> values) {
                for (const auto& [id, value] : values)
                    layer.setProperty(id, value, nullptr);
            };
            set(layers[0], {{uZX::IDs::noiseOn, false}, {uZX::IDs::tonePitch, 7.0}, {uZX::IDs::pitchDepth, 0.0},
                            {uZX::IDs::ampRelease, 0.04}});
            set(layers[1], {{uZX::IDs::noiseOn, false}, {uZX::IDs::toneOn, false}, {uZX::IDs::envelopeOn, true},
                            {uZX::IDs::envelopePitch, 12.0}, {uZX::IDs::pitchDepth, 0.0}});
            rig.play(1, {{0, on(60)}});
            expectEquals(voicesOf(decoder, rig), String("60.0/72.0 E 30.0 - restart; 67.0 T 30.0 -; 66.0 TN 30.0 -"),
                         "the first layer last, where the mixer looks first");
            rig.play(1);
            expectEquals(voicesOf(decoder, rig), String("61.0/73.0 E 30.0 -; 68.0 T 30.0 -; 61.0 TN 30.0 -"), "one LFO moves all");
            rig.play(1, {{0, off(60)}});
            expectEquals(voicesOf(decoder, rig), String("67.0 T 30.0 -"), "the layer with a release sounds on");
            rig.play(2);
            expectEquals(voicesOf(decoder, rig), String());

            set(layers[0], {{uZX::IDs::toneOn, false}});
            InstrumentLayers::remove(layers[1], undo);
            rig.play(1, {{0, on(60)}});
            expectEquals(voicesOf(decoder, rig), String("66.0 TN 30.0 -"), "neither a silent layer nor one that is gone is sent");
            expect(undo.undo());
            rig.play(1, {{0, off(60)}, {1, on(62)}});
            rig.play(1);
            expect(voicesOf(decoder, rig).contains(" E "), "and an undo brings it back");

            // Another state in place of this one, as a preset
            rig.fx.restoreStateFromValueTree(juce::ValueTree("instrument"));
            expect(InstrumentLayers::getAdded(rig.state).empty());
            auto preset = juce::ValueTree("instrument");
            for (int i = 0; i < 5; ++i)
                preset.appendChild(juce::ValueTree(MoTool::IDs::LAYER), nullptr);
            rig.fx.restoreStateFromValueTree(preset);
            expectEquals((int) rig.fx.soundFor(1).patch.numLayers, 4, "and no more than there can be");
            expect(! InstrumentLayers::canAdd(rig.state));
        }

        const auto laneOf = [](const String& id) {
            for (const auto& lane : stepLanes)
                if (id == lane.id)
                    return lane;
            jassertfalse;
            return stepLanes[0];
        };

        beginTest("Steps turn a layer's noise off and take the envelope's layer away, which gives up its channel");
        {
            Rig rig;
            NoteDecoder decoder;
            juce::UndoManager undo;
            const auto set = [&](size_t layer, const String& lane, const LaneSteps& steps) {
                InstrumentSteps::set(InstrumentLayers::getLayer(rig.state, layer), laneOf(lane), steps, nullptr);
            };
            rig.fx.oscParams.noiseOn.setStoredValue(true);
            InstrumentLayers::add(rig.state, 0, undo);
            auto envelope = InstrumentLayers::getLayer(rig.state, 1);
            envelope.setProperty(uZX::IDs::toneOn, false, nullptr);
            envelope.setProperty(uZX::IDs::noiseOn, false, nullptr);
            set(0, "noiseOn", {.values = {1, 0}});
            set(0, "pitch", {.values = {0, 7}, .loopEnd = 2});
            set(1, "envelopeOn", {.values = {1, 0, 1}});
            set(1, "envelopeShape", {.values = {2}});
            rig.play(1, {{0, on(60)}});
            expectEquals(voicesOf(decoder, rig), String("60.0/60.0 E 30.0 saw restart; 60.0 TN 30.0 -"));
            rig.play(1);
            expectEquals(voicesOf(decoder, rig), String("67.0 T 30.0 -"));
            rig.play(1);
            expectEquals(voicesOf(decoder, rig), String("60.0 T 30.0 -; 60.0/60.0 E 30.0 saw restart"), "and takes one again");

            // A layer added is a copy with the steps, and so is the instrument for the palette
            InstrumentLayers::add(rig.state, 0, undo);
            expect(InstrumentSteps::get(InstrumentLayers::getLayer(rig.state, 2), laneOf("pitch")).values == std::vector<int> {0, 7});
            const auto copy = rig.fx.copyInstrument();
            expectEquals((int) InstrumentLayers::compilePatch(copy).numRoutes, (int) rig.fx.soundFor(1).patch.numRoutes);
            expectEquals((int) InstrumentLayers::compilePatch(copy).numStepValues, 12);
            rig.fx.restoreStateFromValueTree(juce::ValueTree("instrument"));
            expectEquals((int) rig.fx.soundFor(1).patch.numStepValues, 0, "a state without steps has none");
            rig.fx.restoreStateFromValueTree(copy);
            expectEquals((int) rig.fx.soundFor(1).patch.numStepValues, 12);
        }

        // The pans of the voices the instrument sends, the first layer's last: `-` any, or L, C, R
        const auto pansOf = [](NoteDecoder& decoder, Rig& rig) {
            for (const auto& m : rig.takeMessages())
                decoder.decode(m);
            String pans;
            for (const auto& v : decoder.takeFrame())
                pans << (! v.pan ? "-" : *v.pan < 0.25f ? "L" : *v.pan > 0.75f ? "R" : "C");
            return pans;
        };
        const auto panOf = [](Rig& rig, size_t layer, LayerPan pan) {
            InstrumentLayers::getLayer(rig.state, layer).setProperty(uZX::IDs::pan, juce::VariantConverter<LayerPan>::toVar(pan), nullptr);
        };

        beginTest("A bass drum of two layers, one left and one right, sounds on both sides whatever pan its channel is sent");
        {
            Rig rig;
            juce::UndoManager undo;
            NoteDecoder decoder;
            InstrumentLayers::add(rig.state, 0, undo);
            panOf(rig, 0, LayerPan::Left);
            panOf(rig, 1, LayerPan::Right);
            rig.play(1, {{0, on(36, 3)}});
            const auto sent = rig.sent;
            juce::StringArray pans;
            for (const auto& [sample, message] : sent)
                if (message.isControllerOfType(10))
                    pans.add(String(message.getChannel()) + ": " + String(message.getControllerValue()));
            expectEquals(pans.joinIntoString(", "), String("2: 127, 3: 0"), "each voice has the controller on its own channel");
            for (const auto& m : rig.takeMessages())
                decoder.decode(m);
            const auto params = ChipMixer().mix(decoder.takeFrame(), *makeBuiltinTuning(BuiltinTuningType(BuiltinTuningType::EqualTemperament)));
            const auto volume = [&](PsgParamType type) { return (int) params[type].value_or(0); };
            expect(volume(PsgParamType::VolumeA) > 0 && volume(PsgParamType::VolumeC) > 0, "channels A and C at once");
            expectEquals(volume(PsgParamType::VolumeB), 0, "and the centre is left to others");

            for (const int pan : {64, 0, 127}) {
                rig.play(1, {{0, MidiMessage::controllerEvent(3, 10, pan)}});
                expectEquals(pansOf(decoder, rig), String("RL"));
            }
        }

        beginTest("The pan a note's channel is sent is for the first layer without one, and a layer can give its own up");
        {
            Rig rig;
            juce::UndoManager undo;
            NoteDecoder decoder;
            InstrumentLayers::add(rig.state, 0, undo);
            InstrumentLayers::add(rig.state, 0, undo);
            panOf(rig, 0, LayerPan::Centre);
            const auto rightThenAny = LaneSteps {.values = {LayerPan::Right, LayerPan::Any}};
            InstrumentSteps::set(InstrumentLayers::getLayer(rig.state, 2), laneOf("pan"), rightThenAny, nullptr);
            rig.play(1, {{0, on(60, 3)}});
            expectEquals(pansOf(decoder, rig), String("R-C"));
            rig.play(1);
            expectEquals(pansOf(decoder, rig), String("--C"), "while the note sounds");
            rig.play(1, {{0, MidiMessage::controllerEvent(3, 10, 0)}});
            expectEquals(pansOf(decoder, rig), String("-LC"));
        }

        beginTest("An LFO on a layer's pan sends its voice to and fro");
        {
            Rig rig;
            NoteDecoder decoder;
            addLfo(rig, "pan", 1.0f).setProperty(uZX::IDs::shape, "Square", nullptr);
            juce::StringArray pans;
            for (int i = 0; i < 6; ++i) {
                rig.play(1, i == 0 ? std::vector<std::pair<int, MidiMessage>> {{0, on(60)}} : std::vector<std::pair<int, MidiMessage>> {});
                pans.add(pansOf(decoder, rig));
            }
            expectEquals(pans.joinIntoString(" "), String("R R L L R R"));
        }

        beginTest("A lane's steps are kept as they are set, held to what they can be, and a change is undone");
        {
            juce::ValueTree layer("instrument");
            juce::UndoManager undo;
            const auto lane = laneOf("pitch");
            expect(InstrumentSteps::get(layer, lane) == LaneSteps());
            const LaneSteps steps {.values = {0, -12, 7}, .loopStart = 1, .loopEnd = 3, .framesPerStep = 3, .addUp = true};
            undo.beginNewTransaction();
            InstrumentSteps::set(layer, lane, steps, &undo);
            expect(InstrumentSteps::get(juce::ValueTree::fromXml(layer.toXmlString()), lane) == steps);
            expect(InstrumentSteps::get(layer, laneOf("level")).values.empty(), "of that lane alone");
            undo.beginNewTransaction();
            InstrumentSteps::set(layer, lane, {.values = std::vector<int>(100, 99), .loopStart = 5, .loopEnd = 5, .framesPerStep = 0}, &undo);
            const auto held = InstrumentSteps::get(layer, lane);
            expect(held.values == std::vector<int>((size_t) InstrumentSteps::maxSteps, 48) && held.framesPerStep == 1
                   && held.loopStart == 0 && held.loopEnd == 0);
            undo.beginNewTransaction();
            InstrumentSteps::set(layer, lane, {}, &undo);
            expectEquals(layer.getNumChildren(), 0);
            undo.undo();
            undo.undo();
            expect(InstrumentSteps::get(layer, lane) == steps);
        }

        beginTest("A controller sent on a note's channel overrides its oscillators; a reset of them gives those back");
        {
            Rig rig;
            NoteDecoder decoder;
            rig.fx.oscParams.noiseOn.setStoredValue(true);
            rig.fx.oscParams.noisePitch.setStoredValue(22.0f);
            rig.play(1, {{0, MidiMessage::controllerEvent(3, 81, 0)}, {0, on(60, 3)}, {0, on(64, 4)}});
            expectEquals(voicesOf(decoder, rig), String("60.0 T 22.0 -; 64.0 TN 22.0 -"));
            rig.play(1, {{0, MidiMessage::allControllersOff(3)}, {1, on(62, 3)}});
            rig.play(1);
            expectEquals(voicesOf(decoder, rig), String("64.0 TN 22.0 -; 62.0 TN 22.0 -"));
        }

        beginTest("The controllers of the channel a note is played on go with the note");
        {
            Rig rig;
            rig.play(1, {{0, MidiMessage::controllerEvent(5, 81, 127)}, {0, MidiMessage::controllerEvent(5, 10, 0)},
                         {0, on(60, 5)}, {0, on(64, 1)}});
            expectEquals(rig.take(),
                         String("0 Controller All Controllers Off: 0 Channel 2; "
                                "0 Controller General Purpose Button 2 (on/off): 127 Channel 2; "
                                "0 Controller 86: 64 Channel 2; 0 Controller Pan position (coarse): 0 Channel 2; "
                                "0 Pitch wheel 8192 Channel 2; 0 Note on C3 Velocity 100 Channel 2; ")
                             + start(0, 3) + "0 Pitch wheel 8192 Channel 3; 0 Note on E3 Velocity 100 Channel 3",
                         "the note of channel 5 has the noise on and a pan; the note of channel 1 has neither");
            rig.play(1, {{0, MidiMessage::controllerEvent(5, 80, 0)}, {0, MidiMessage::controllerEvent(5, 83, 127)}});
            expectEquals(rig.take(),
                         String("960 Controller General Purpose Button 1 (on/off): 0 Channel 2; "
                                "960 Controller General Purpose Button 4 (on/off): 127 Channel 2; "
                                "960 Controller General Purpose Button 4 (on/off): 0 Channel 2"),
                         "the tone off and an envelope restart reach the note that sounds, and only it");
        }

        beginTest("A fourth note plays beside the three held ones; a sixteenth takes a voice from one");
        {
            Rig rig;
            rig.play(1, {{0, on(60)}, {0, on(64)}, {0, on(67)}});
            rig.take();
            rig.play(1, {{0, on(72)}});
            expectEquals(rig.take(), start(960, 5) + "960 Pitch wheel 8192 Channel 5; 960 Note on C4 Velocity 100 Channel 5",
                         "which of the four the chip plays is the mixer's to choose");

            std::vector<std::pair<int, MidiMessage>> more;
            for (int key = 80; key < 91; ++key)
                more.push_back({0, on(key)});
            rig.play(1, more);
            rig.take();
            rig.play(1, {{0, on(100)}});
            expectEquals(rig.take(), String("2880 Note off E3 Velocity 0 Channel 3; ") + start(2880, 3)
                                         + "2880 Pitch wheel 8192 Channel 3; 2880 Note on E6 Velocity 100 Channel 3",
                         "the note that lost its voice gets a note off, and the new one its channel");
        }

        beginTest("A key played again while its note is released starts the note again");
        {
            Rig rig;
            rig.fx.oscParams.ampRelease.setStoredValue(0.1f);
            rig.play(1, {{0, on(60)}});
            rig.play(1, {{0, off(60)}});
            rig.take();
            rig.play(1, {{0, on(60)}});
            expectEquals(rig.take(), String("1920 Note off C3 Velocity 0 Channel 2; ") + start(1920, 3)
                                         + "1920 Pitch wheel 8192 Channel 3; 1920 Note on C3 Velocity 100 Channel 3",
                         "a note off between the two note ons");
        }

        beginTest("Notes go out in the order they were struck: a key struck again comes after a note that started before it");
        {
            // The later of two voices is the newer note to MIDI to PSG, which plays the newest of equals
            Rig rig;
            rig.play(1, {{0, on(60)}});
            rig.take();
            rig.play(2, {{5, on(64)}, {9, on(60)}});  // four samples apart, both in the frame at 1920
            expectEquals(rig.take(),
                         String("1920 Note off C3 Velocity 0 Channel 2; ") + start(1920, 3)
                             + "1920 Pitch wheel 8192 Channel 3; 1920 Note on E3 Velocity 100 Channel 3; " + start(1920, 4)
                             + "1920 Pitch wheel 8192 Channel 4; 1920 Note on C3 Velocity 100 Channel 4",
                         "E3 first, though C3 has the voice that started first and the lower key");
        }

        beginTest("Notes struck at one time go out in the order of their keys, whatever order they came in");
        {
            // The order such notes come in is not the player's: a clip's chord comes in the order the engine's
            // sort leaves its notes in, which a note added elsewhere changes. The later of the voices is the
            // newer to MIDI to PSG, so of more than three the lowest keys wait
            using Keys = std::vector<int>;
            const auto noteOns = [](const std::vector<MidiMessage>& sent) {
                Keys keys;
                for (const auto& message : sent)
                    if (message.isNoteOn())
                        keys.push_back(message.getNoteNumber());
                return keys;
            };
            Rig rig;
            rig.play(1, {{0, on(67)}, {0, on(48)}, {0, on(64)}, {0, on(60)}});
            expect(noteOns(rig.takeMessages()) == Keys {48, 60, 64, 67}, "a chord at a block's start");

            // Not the order of the voices either: a key struck again keeps the voice it had, the first here
            rig.play(1, {{0, off(67)}, {0, off(48)}, {0, off(64)}, {0, on(67)}, {0, on(64)}, {0, on(60)}});
            expect(noteOns(rig.takeMessages()) == Keys {60, 64, 67}, "three of them again, the top one first");

            Rig inside;
            inside.play(2, {{7, on(64)}, {7, on(60)}, {7, on(60, 3)}, {7, on(48)}, {300, on(36)}});
            expect(noteOns(inside.takeMessages()) == Keys {48, 60, 60, 64, 36},
                   "a chord inside a block, and a note struck after it comes after it, whatever its key");

            // A block starts a new time, as a key of a keyboard has that of its block's start: struck in one block
            // and in the next, both before one frame, the lower key is the newer here
            Rig acrossBlocks;
            acrossBlocks.play(1);
            acrossBlocks.playBlock(480, {{5, on(72)}});
            acrossBlocks.playBlock(480, {{0, on(60)}});
            acrossBlocks.play(1);
            expect(noteOns(acrossBlocks.takeMessages()) == Keys {72, 60}, "a key struck a block later, and lower");

            // Of one key the lower channel first, and a key struck twice at that time is one note
            Rig again;
            again.state.setProperty(uZX::IDs::mpe, false, nullptr);
            again.play(1, {{0, on(60, 5)}, {0, on(60, 2)}, {0, on(72, 1)}, {0, on(60, 2)}});
            const auto sent = again.takeMessages();
            expect(noteOns(sent) == Keys {60, 60, 72});
            // An ordinary channel's number is its note's priority
            expect(prioritiesIn(sent) == std::vector<int> {2, 5, 1}, "channel 2's C3, channel 5's, then C4");
        }

        beginTest("A note that fades after its key is let go says so with controller 87, a frame after it starts");
        {
            Rig rig;
            rig.fx.oscParams.ampRelease.setStoredValue(0.1f);
            rig.play(1, {{0, on(60)}, {0, on(64)}});
            rig.take();
            rig.play(1, {{0, off(64)}});
            expectEquals(rig.take(), String("960 Controller 87: 127 Channel 3; 960 Channel pressure 80 Channel 3"),
                         "E3 sounds on, and MIDI to PSG has it give way to held notes of its priority");
            rig.play(1);
            expectEquals(rig.take(), String("1920 Channel pressure 60 Channel 3"), "said once");

            // Struck and let go before its first frame: it starts as a held note, so it is heard, fading already
            rig.play(1, {{10, on(67)}, {20, off(67)}});
            rig.take();
            rig.play(1);
            expectEquals(rig.take().fromFirstOccurrenceOf("Channel 3; ", false, false),
                         start(3840, 4) + "3840 Pitch wheel 8192 Channel 4; 3840 Note on G3 Velocity 80 Channel 4");
            rig.play(1);
            expectEquals(rig.take().fromFirstOccurrenceOf("Channel 3; ", false, false),
                         String("4800 Controller 87: 127 Channel 4; 4800 Channel pressure 60 Channel 4"));
        }

        beginTest("All notes off ends the held notes at the next frame");
        {
            Rig rig;
            rig.fx.oscParams.ampRelease.setStoredValue(0.1f);
            rig.play(1, {{0, on(60)}, {0, on(64)}});
            rig.take();
            rig.play(1, {}, true);
            expectEquals(rig.take(), String("960 Note off C3 Velocity 0 Channel 2; 960 Note off E3 Velocity 0 Channel 3"));
            expect(rig.allNotesOffSent, "what comes after the instrument hears the all-notes-off too");
        }

        // Channels 3, 4 and 5 below are three of the channels 2 to 16, where a clip in MPE mode and an MPE
        // controller play a note each, with a pressure and a timbre (controller 74) of its own

        beginTest("The pressure of a note's channel is added to its velocity, as the level it goes out at");
        {
            const auto soft = [](int key, int channel) { return MidiMessage::noteOn(channel, key, (uint8) 50); };
            Rig rig;
            rig.play(1, {{0, soft(60, 3)}, {0, soft(64, 4)}});
            expectEquals(rig.take(),
                         start(0, 2) + "0 Pitch wheel 8192 Channel 2; 0 Note on C3 Velocity 50 Channel 2; "
                             + start(0, 3) + "0 Pitch wheel 8192 Channel 3; 0 Note on E3 Velocity 50 Channel 3");
            rig.play(1, {{0, MidiMessage::channelPressureChange(3, 60)}});
            expectEquals(rig.take(), String("960 Channel pressure 109 Channel 2"),
                         "the note of channel 3, and not the other");
            rig.play(1, {{0, MidiMessage::channelPressureChange(3, 0)}});
            expectEquals(rig.take(), String("1920 Channel pressure 50 Channel 2"), "its velocity again");

            // A clip in MPE mode sends a note's pressure before its note on
            rig.play(1, {{0, MidiMessage::channelPressureChange(5, 60)}, {0, soft(67, 5)}});
            expectEquals(rig.take(),
                         start(2880, 4) + "2880 Pitch wheel 8192 Channel 4; 2880 Note on G3 Velocity 109 Channel 4",
                         "a note starts at its velocity and the pressure its channel has");
        }

        beginTest("The priority and pan controllers of a channel reach the note that sounds on it, and no other");
        {
            Rig rig;
            rig.play(1, {{0, on(60, 3)}, {0, on(64, 4)}});
            rig.take();
            rig.play(1, {{0, MidiMessage::controllerEvent(3, 86, 99)}, {0, MidiMessage::controllerEvent(3, 10, 127)}});
            expectEquals(rig.take(), String("960 Controller 86: 99 Channel 2; "
                                            "960 Controller Pan position (coarse): 127 Channel 2"));
        }

        beginTest("As MPE every note has one priority, whatever channel it is played on, until controller 86 gives its channel one");
        {
            Rig rig;
            rig.play(1, {{0, MidiMessage::controllerEvent(7, 86, 100)}, {0, on(60, 1)}, {0, on(62, 2)}, {0, on(64, 16)},
                         {0, on(65, 7)}});
            expect(prioritiesIn(rig.takeMessages()) == std::vector<int> {64, 64, 64, 100},
                   "the first channel, where a keyboard plays, as the channels a clip's notes land on");
            // A reset of a channel's controllers ends the notes of the channel
            rig.play(1, {{0, MidiMessage::allControllersOff(7)}, {0, on(67, 7)}});
            expect(prioritiesIn(rig.takeMessages()) == std::vector<int> {64}, "a note played after a reset of its channel's controllers");
        }

        beginTest("With every channel an ordinary one, a note's priority is the number of the channel it is played on");
        {
            Rig rig;
            rig.state.setProperty(uZX::IDs::mpe, false, nullptr);
            rig.play(1, {{0, on(60, 1)}, {0, on(62, 5)}, {0, on(64, 16)}});
            expectEquals(rig.take(),
                         start(0, 2, 1) + "0 Pitch wheel 8192 Channel 2; 0 Note on C3 Velocity 100 Channel 2; "
                             + start(0, 3, 5) + "0 Pitch wheel 8192 Channel 3; 0 Note on D3 Velocity 100 Channel 3; "
                             + start(0, 4, 16) + "0 Pitch wheel 8192 Channel 4; 0 Note on E3 Velocity 100 Channel 4");
            rig.play(1, {{0, MidiMessage::controllerEvent(5, 86, 100)}});
            expectEquals(rig.take(), String("960 Controller 86: 100 Channel 3"), "until controller 86 gives the channel one");
        }

        beginTest("The mod wheel of a note's channel scales a vibrato, and as MPE that of channel 1 every note's");
        {
            Rig rig;
            NoteDecoder decoder;
            juce::UndoManager undo;
            addLfo(rig, "pitch", 2.0f);
            const auto wheel = InstrumentModifiers::add(rig.state, modifierKinds[6], undo);
            InstrumentModifiers::getRoutes(rig.state, 1)[0].setProperty(MoTool::IDs::scaledBy, InstrumentModifiers::getNumber(wheel), nullptr);
            rig.play(1, {{0, on(60, 3)}});
            rig.play(1);
            expectEquals(voicesOf(decoder, rig), String("60.0 T 30.0 -"), "a wheel at rest is no vibrato");
            rig.play(2, {{0, MidiMessage::controllerEvent(3, 1, 127)}});
            expectEquals(voicesOf(decoder, rig), String("58.0 T 30.0 -"));
            rig.play(2, {{0, MidiMessage::controllerEvent(3, 1, 0)}});
            expectEquals(voicesOf(decoder, rig), String("60.0 T 30.0 -"));
            rig.play(2, {{0, MidiMessage::controllerEvent(1, 1, 127)}});
            expectEquals(voicesOf(decoder, rig), String("58.0 T 30.0 -"));
            rig.fx.setMpe(false);
            rig.play(1, {{0, on(60, 3)}});
            rig.play(1);
            expectEquals(voicesOf(decoder, rig), String("60.0 T 30.0 -"), "not where every channel is an ordinary one");
        }

        beginTest("A free LFO is in one place for all notes, whenever they start, and goes with the song's time");
        {
            juce::UndoManager undo;
            const auto pitches = [&](int startsAt) {
                Rig rig;
                NoteDecoder decoder;
                auto lfo = addLfo(rig, "instrumentPitch", 4.0f);
                lfo.setProperty(uZX::IDs::shape, "RampUp", nullptr);
                lfo.setProperty(uZX::IDs::trigger, "Free", nullptr);
                lfo.setProperty(uZX::IDs::bipolar, false, nullptr);
                rig.position = startsAt * frame;
                rig.play(1, {{0, on(60, 2)}});
                const auto first = voicesOf(decoder, rig);
                rig.play(1, {{0, on(72, 3)}});
                return first + " | " + voicesOf(decoder, rig);
            };
            expectEquals(pitches(4), String("60.0 T 30.0 - | 61.0 T 30.0 -; 73.0 T 30.0 -"));
            expectEquals(pitches(6), String("62.0 T 30.0 - | 63.0 T 30.0 -; 75.0 T 30.0 -"));
        }

        beginTest("With One-Shot a note plays its amp envelope to the end, however short or long it is");
        {
            for (const int held : {1, 20}) {
                Rig rig;
                NoteDecoder decoder;
                auto& p = rig.fx.oscParams;
                p.ampHold.setStoredValue(0.04f);
                p.ampDecay.setStoredValue(0.1f);
                p.ampSustain.setStoredValue(0.0f);
                p.ampOneShot.setStoredValue(true);
                rig.play(held, {{0, on(60)}});
                int frames = voicesOf(decoder, rig).isEmpty() ? 0 : 1;
                if (held == 1) {
                    rig.play(1, {{0, off(60)}});
                    for (; voicesOf(decoder, rig).isNotEmpty(); ++frames)
                        rig.play(1);
                    expectEquals(frames, 7, "two that are held and five that fall, the last to nothing");
                } else {
                    expect(voicesOf(decoder, rig).isEmpty(), "it has ended under the held key");
                }
            }
        }

        // A frame of what sounds: "pitch level", with "!" where a note starts, and with "~" where it fades
        const auto playFrame = [](Rig& rig, NoteDecoder& decoder, std::vector<std::pair<int, MidiMessage>> events = {}) {
            rig.play(1, std::move(events));
            for (const auto& m : rig.takeMessages())
                decoder.decode(m);
            juce::StringArray text;
            for (const auto& v : decoder.takeFrame())
                text.add(String(v.pitch, 1) + (v.attack ? "! " : v.released ? "~ " : " ") + String(roundToInt(v.level * 127.0f)));
            return text.isEmpty() ? String("-") : text.joinIntoString("; ");
        };
        const auto playFrames = [&](Rig& rig, NoteDecoder& decoder, int frames) {
            juce::StringArray text;
            for (int i = 0; i < frames; ++i)
                text.add(playFrame(rig, decoder));
            return text.joinIntoString(", ");
        };
        const auto softly = [](int key, int channel) { return MidiMessage::noteOn(channel, key, (uint8) 50); };

        beginTest("In Mono a note ends the one before it, held or fading, and starts anew");
        {
            Rig rig;
            NoteDecoder decoder;
            auto& p = rig.fx.oscParams;
            p.voiceMode.setStoredValue(VoiceMode::Mono);
            p.ampDecay.setStoredValue(0.2f);
            p.ampSustain.setStoredValue(50.0f);
            p.ampRelease.setStoredValue(0.1f);
            expectEquals(playFrame(rig, decoder, {{0, on(60, 2)}}), String("60.0! 90"));
            expectEquals(playFrame(rig, decoder, {{0, on(64, 3)}}), String("64.0! 90"));
            expectEquals(playFrame(rig, decoder, {{0, off(64, 3)}}), String("64.0~ 70"));
            expectEquals(playFrame(rig, decoder, {{0, on(67, 3)}}), String("67.0! 90"), "and the one that fades");
            playFrame(rig, decoder, {{0, off(67, 3)}});
            expectEquals(playFrames(rig, decoder, 6), String("67.0~ 50, 67.0~ 30, 67.0~ 10, -, -, -"),
                         "the first key is held all along, and sounds no more");
        }

        beginTest("In Legato a note struck while another key is held goes on with its sound, and gives it back");
        {
            Rig rig;
            NoteDecoder decoder;
            auto& p = rig.fx.oscParams;
            p.voiceMode.setStoredValue(VoiceMode::Legato);
            p.ampDecay.setStoredValue(0.2f);
            p.ampSustain.setStoredValue(50.0f);
            p.ampRelease.setStoredValue(0.1f);
            expectEquals(playFrame(rig, decoder, {{0, on(60, 2)}}), String("60.0! 90"));
            expectEquals(playFrame(rig, decoder, {{0, softly(64, 3)}}), String("64.0 40"), "at its own velocity");
            expectEquals(playFrame(rig, decoder, {{0, MidiMessage::pitchWheel(2, 8192 + 171)}, {0, on(67, 4)}}), String("67.0 70"));
            expectEquals(playFrame(rig, decoder, {{0, off(64, 3)}}), String("67.0 60"), "a key that has no sound is let go");
            expectEquals(playFrame(rig, decoder, {{0, off(67, 4)}}), String("61.0 50"), "back to the first, bent since");
            expectEquals(playFrame(rig, decoder, {{0, off(60, 2)}}), String("61.0~ 30"));
            expectEquals(playFrame(rig, decoder, {{0, on(62, 5)}}), String("62.0! 90"), "no key is held, so it starts anew");
            expectEquals(playFrame(rig, decoder, {{0, off(62, 5)}, {0, on(65, 5)}}), String("65.0! 90"),
                         "as it does at the very end of the one before");
            rig.play(1, {}, true);
            expectEquals(playFrame(rig, decoder), String("-"), "no key is held after an all-notes-off");
            expectEquals(playFrame(rig, decoder, {{0, on(60, 3)}}), String("60.0! 90"));
        }

        beginTest("In Legato a sound that has faded to nothing stays so in a slur, and one that has ended starts anew");
        {
            for (const bool ends : {false, true}) {
                Rig rig;
                NoteDecoder decoder;
                auto& p = rig.fx.oscParams;
                p.voiceMode.setStoredValue(VoiceMode::Legato);
                p.glide.setStoredValue(0.08f);
                p.ampDecay.setStoredValue(0.04f);
                p.ampSustain.setStoredValue(0.0f);
                p.ampOneShot.setStoredValue(ends);
                playFrame(rig, decoder, {{0, on(60, 2)}});
                expectEquals(playFrames(rig, decoder, 2), String(ends ? "-, -" : "60.0 0, 60.0 0"));
                expectEquals(playFrame(rig, decoder, {{0, on(64, 3)}}), String(ends ? "64.0! 50" : "61.0 0"));
            }
        }

        beginTest("A slur starts nothing anew: no modifier, no chip envelope, and all its layers go on");
        {
            Rig rig;
            NoteDecoder decoder;
            juce::UndoManager undo;
            auto& p = rig.fx.oscParams;
            p.voiceMode.setStoredValue(VoiceMode::Legato);
            p.envelopeOn.setStoredValue(true);
            InstrumentLayers::add(rig.state, 0, undo);
            InstrumentLayers::getAdded(rig.state)[0].setProperty("tonePitch", 7.0, nullptr);
            addLfo(rig, "instrumentPitch", 1.0f);
            rig.play(1, {{0, on(60, 2)}});
            expectEquals(voicesOf(decoder, rig), String("67.0/60.0 TE 30.0 - restart; 60.0/60.0 TE 30.0 - restart"));
            rig.play(1, {{0, on(64, 3)}});
            expectEquals(voicesOf(decoder, rig), String("72.0/65.0 TE 30.0 -; 65.0/65.0 TE 30.0 -"), "the LFO is at its top");
            rig.play(1, {{0, MidiMessage::controllerEvent(3, 81, 127)}});
            expectEquals(voicesOf(decoder, rig), String("71.0/64.0 TNE 30.0 -; 64.0/64.0 TNE 30.0 -"),
                         "it has the controllers of its own channel");
        }

        beginTest("Glide takes the pitch from the note before: in Mono of any that sounds, in Legato of one that is held");
        {
            for (const auto mode : {VoiceMode::Poly, VoiceMode::Mono, VoiceMode::Legato}) {
                Rig rig;
                NoteDecoder decoder;
                auto& p = rig.fx.oscParams;
                p.voiceMode.setStoredValue(mode);
                p.glide.setStoredValue(0.08f);  // four frames
                p.ampRelease.setStoredValue(1.0f);
                const auto pitches = [&](std::vector<std::pair<int, MidiMessage>> events) {
                    juce::StringArray text {playFrame(rig, decoder, std::move(events)).fromLastOccurrenceOf("; ", false, false)};
                    for (int i = 0; i < 4; ++i)
                        text.add(playFrame(rig, decoder).fromLastOccurrenceOf("; ", false, false));
                    for (auto& each : text)
                        each = each.upToFirstOccurrenceOf(" ", false, false);
                    return text.joinIntoString(" ");
                };
                expectEquals(pitches({{0, on(60, 2)}}), String("60.0! 60.0 60.0 60.0 60.0"), "from nothing to none");
                const auto held = pitches({{0, on(64, 3)}});
                const auto back = pitches({{0, off(64, 3)}});
                rig.play(1, {{0, off(60, 2)}});
                const auto fading = pitches({{0, on(68, 4)}});
                if (mode == VoiceMode::Poly) {
                    expectEquals(held, String("64.0! 64.0 64.0 64.0 64.0"));
                    expectEquals(fading, String("68.0! 68.0 68.0 68.0 68.0"));
                } else if (mode == VoiceMode::Mono) {
                    expectEquals(held, String("61.0! 62.0 63.0 64.0 64.0"));
                    expectEquals(fading, String("65.0! 66.0 67.0 68.0 68.0"));
                } else {
                    expectEquals(held, String("61.0 62.0 63.0 64.0 64.0"));
                    expectEquals(back, String("63.0 62.0 61.0 60.0 60.0"));
                    expectEquals(fading, String("68.0! 68.0 68.0 68.0 68.0"), "a note that starts anew is there at once");
                    playFrame(rig, decoder, {{0, on(72, 5)}});
                    expectEquals(pitches({{0, on(61, 6)}}), String("67.0 65.0 63.0 61.0 61.0"),
                                 "from where a glide had got to: 69");
                }
            }
        }

        beginTest("Of notes struck at one time the highest plays in Mono and Legato, whatever order they come in");
        {
            for (const auto mode : {VoiceMode::Mono, VoiceMode::Legato})
                for (const auto& keys : {std::array {60, 64, 67}, std::array {67, 60, 64}, std::array {64, 67, 60}}) {
                    Rig rig;
                    NoteDecoder decoder;
                    rig.fx.oscParams.voiceMode.setStoredValue(mode);
                    rig.fx.oscParams.glide.setStoredValue(0.08f);
                    expectEquals(playFrame(rig, decoder, {{0, on(keys[0], 2)}, {0, on(keys[1], 3)}, {0, on(keys[2], 4)}}),
                                 String("67.0! 100"), "with no glide, as none of them sounded before");
                    playFrames(rig, decoder, 4);
                    playFrame(rig, decoder, {{0, off(67, 2)}, {0, off(67, 3)}, {0, off(67, 4)}});
                    playFrames(rig, decoder, 4);
                    expectEquals(playFrame(rig, decoder), String(mode == VoiceMode::Mono ? "-" : "64.0 100"), "then the next of them");
                }
        }

        beginTest("Velocity moves what the knobs of a playing instrument set, and an automated knob stays what it is moved from");
        {
            Rig rig;
            NoteDecoder decoder;
            juce::UndoManager undo;
            rig.fx.oscParams.tonePitch.setStoredValue(12);
            const auto velocity = InstrumentModifiers::add(rig.state, modifierKinds[2], undo);
            for (const auto& target : routeTargets)
                if (String(target.id) == "tonePitch" || String(target.id) == "noiseOn")
                    InstrumentModifiers::addRoute(rig.state, target, InstrumentModifiers::getNumber(velocity), undo);
            rig.play(1, {{0, MidiMessage::noteOn(1, 48, (uint8) 127)}});
            expectEquals(voicesOf(decoder, rig), String("61.0 TN 30.0 -"), "struck hard it is noisy and a semitone up");
            rig.play(1, {{0, off(48)}, {1, MidiMessage::noteOn(1, 48, (uint8) 1)}});
            rig.play(1);
            expectEquals(voicesOf(decoder, rig), String("60.0 T 30.0 -"));
        }

        beginTest("Controller 74 and a program change send nothing, and the note sounds on");
        {
            Rig rig;
            rig.play(1, {{0, on(60, 3)}});
            rig.take();
            rig.play(2, {{0, MidiMessage::controllerEvent(3, 74, 100)}, {0, MidiMessage::programChange(3, 7)}});
            expectEquals(rig.take(), String(), "the instrument has no use for either yet");
            rig.play(1, {{0, off(60, 3)}});
            expectEquals(rig.take(), String("2880 Note off C3 Velocity 0 Channel 2"), "the note was sounding still");
        }

        // How the channels are read: as MPE until the instrument's state says otherwise. What goes out is the
        // pitch wheel of a voice's own channel, of 48 semitones: two semitones up is a wheel at 8533

        beginTest("As MPE, a note of the channels 2 to 16 goes out bent as its channel's wheel says, of 48 semitones");
        {
            // What a clip in MPE mode sends for a note a semitone up: the wheel, then the note on
            const int semitoneUp = MidiMessage::pitchbendToPitchwheelPos(1.0f, 48.0f);
            expectEquals(semitoneUp, 8362);
            Rig rig;
            rig.play(1, {{0, MidiMessage::pitchWheel(3, semitoneUp)}, {0, on(60, 3)}});
            expectEquals(rig.take(), start(0, 2) + "0 Pitch wheel 8362 Channel 2; 0 Note on C3 Velocity 100 Channel 2",
                         "the wheel as it came");
            rig.play(1, {{0, MidiMessage::pitchWheel(3, 16383)}, {0, on(64, 4)}});
            expectEquals(rig.take(), String("960 Pitch wheel 16383 Channel 2; ") + start(960, 3)
                                         + "960 Pitch wheel 8192 Channel 3; 960 Note on E3 Velocity 100 Channel 3",
                         "48 semitones up at full throw, and the note of another channel is not bent");
        }

        beginTest("As MPE, the wheel of channel 1 bends a chord whole, and the notes of the other channels with it");
        {
            Rig rig;
            rig.play(1, {{0, on(60)}, {0, on(64)}, {0, on(67)}, {0, on(72, 5)}});
            rig.take();
            rig.play(1, {{0, MidiMessage::pitchWheel(1, 16383)}});
            expectEquals(rig.take(), String("960 Pitch wheel 8533 Channel 2; 960 Pitch wheel 8533 Channel 3; "
                                            "960 Pitch wheel 8533 Channel 4; 960 Pitch wheel 8533 Channel 5"),
                         "two semitones up, all four");
        }

        beginTest("With every channel an ordinary one, a wheel bends the notes of its channel two semitones, and no other's");
        {
            Rig rig;
            rig.state.setProperty(uZX::IDs::mpe, false, nullptr);
            rig.play(1, {{0, on(60, 5)}, {0, on(64, 5)}, {0, on(67, 6)}, {0, on(72)}});
            rig.take();
            rig.play(1, {{0, MidiMessage::pitchWheel(5, 16383)}});
            expectEquals(rig.take(), String("960 Pitch wheel 8533 Channel 2; 960 Pitch wheel 8533 Channel 3"),
                         "the chord of channel 5");
            rig.play(1, {{0, MidiMessage::pitchWheel(1, 0)}});
            expectEquals(rig.take(), String("1920 Pitch wheel 7850 Channel 5"), "channel 1 is one more channel");
        }

        beginTest("The way the channels are read is in the instrument's state, where none reads as MPE");
        {
            Rig rig;
            expect(rig.fx.isMpe());
            expect(rig.fx.staticParams.mpe.getStoredValue());

            juce::ValueTree saved {"instrument"};
            saved.setProperty(uZX::IDs::mpe, false, nullptr);
            ChipInstrumentFx savedOff {saved};
            expect(! savedOff.isMpe(), "as its state had it when it was made");
            expect(! savedOff.staticParams.mpe.getStoredValue());

            rig.fx.staticParams.mpe.setStoredValue(false);
            expect(! rig.fx.isMpe(), "and as it is written");
            expect(! static_cast<bool>(rig.state[uZX::IDs::mpe]));
            rig.fx.restoreStateFromValueTree(juce::ValueTree {"instrument"});
            expect(rig.fx.isMpe(), "a state restored from one that has none");
        }

        beginTest("A change of the way the channels are read ends the notes that sound, and nothing more is sent for them");
        {
            Rig rig;
            rig.fx.oscParams.ampRelease.setStoredValue(0.1f);  // which a note that is let go takes to end
            rig.play(1, {{0, on(60)}, {0, on(64, 2)}});
            rig.take();
            rig.state.setProperty(uZX::IDs::mpe, false, nullptr);
            rig.play(1);
            expectEquals(rig.take(), String("960 Note off C3 Velocity 0 Channel 2; 960 Note off E3 Velocity 0 Channel 3"),
                         "at the next frame, without their release");
            rig.play(8, {{0, MidiMessage::pitchWheel(1, 16383)}, {0, MidiMessage::channelPressureChange(2, 90)}});
            expectEquals(rig.take(), String());
            expect(! rig.allNotesOffSent, "the notes ended one by one");

            rig.play(1, {{0, on(67)}});
            expectEquals(rig.take(), start(9600, 4, 1) + "9600 Pitch wheel 8533 Channel 4; 9600 Note on G3 Velocity 100 Channel 4",
                         "the next note plays, bent as the wheel was left, at the priority of its channel's number");
            rig.state.setProperty(uZX::IDs::mpe, true, nullptr);
            rig.play(1);
            expectEquals(rig.take(), String("10560 Note off G3 Velocity 0 Channel 4"), "and back");
        }

        beginTest("With every channel an ordinary one, a keyboard's pitch bend sensitivity sets the depth of its channel's wheel");
        {
            // The registered parameter 0: controllers 101 and 100 choose it, 6 has the semitones and 38 the cents
            const auto controller = [](int channel, int number, int value) {
                return MidiMessage::controllerEvent(channel, number, value);
            };
            Rig rig;
            rig.state.setProperty(uZX::IDs::mpe, false, nullptr);
            rig.play(1, {{0, on(60, 5)}, {0, on(67, 6)}});
            rig.take();
            rig.play(1, {{0, controller(5, 101, 0)}, {0, controller(5, 100, 0)}, {0, controller(5, 6, 12)},
                         {0, controller(5, 38, 0)}});
            expectEquals(rig.take(), String(), "the wheel is in the middle, and the message is no other controller");
            // Of the 48 semitones of a voice's wheel, twelve up is 10239 and seven and a half 9471
            rig.play(1, {{0, MidiMessage::pitchWheel(5, 16383)}, {0, MidiMessage::pitchWheel(6, 16383)}});
            expectEquals(rig.take(), String("1920 Pitch wheel 10239 Channel 2; 1920 Pitch wheel 8533 Channel 3"),
                         "twelve semitones up, and the two of a channel that was not told");
            rig.play(1, {{0, controller(5, 6, 7)}, {0, controller(5, 38, 50)}});
            expectEquals(rig.take(), String("2880 Pitch wheel 9471 Channel 2"), "seven and a half, at once");
        }

        beginTest("A depth a keyboard has sent lasts through an all-notes-off and a reset of its channel's controllers");
        {
            const auto controller = [](int channel, int number, int value) {
                return MidiMessage::controllerEvent(channel, number, value);
            };
            Rig rig;
            rig.state.setProperty(uZX::IDs::mpe, false, nullptr);
            rig.play(1, {{0, controller(5, 101, 0)}, {0, controller(5, 100, 0)}, {0, controller(5, 6, 12)}});
            rig.play(1, {}, true);  // what a block has when the transport stops or jumps
            rig.play(1, {{0, MidiMessage::allNotesOff(5)}, {0, MidiMessage::allControllersOff(5)}});
            expectEquals(rig.take(), String());
            rig.play(1, {{0, MidiMessage::pitchWheel(5, 16383)}, {0, on(60, 5)}});
            expectEquals(rig.take(), start(2880, 2, 5) + "2880 Pitch wheel 10239 Channel 2; 2880 Note on C3 Velocity 100 Channel 2",
                         "twelve semitones up still: the keyboard does not send its depth again");
        }

        beginTest("A note that is let go keeps its bend through its release, where a wheel no longer reaches it");
        {
            Rig rig;
            rig.fx.oscParams.ampRelease.setStoredValue(0.1f);  // five frames
            rig.play(1, {{0, MidiMessage::pitchWheel(3, 8362)}, {0, on(60, 3)}});
            expectEquals(rig.take(), start(0, 2) + "0 Pitch wheel 8362 Channel 2; 0 Note on C3 Velocity 100 Channel 2");
            rig.play(2, {{0, off(60, 3)}});
            const auto released = rig.take();
            expect(released.contains("Channel pressure"), "the note fades: " + released);
            expect(! released.contains("Pitch wheel"), "at the pitch it was let go at: " + released);
            rig.play(1, {{0, MidiMessage::pitchWheel(3, 16383)}});
            const auto moved = rig.take();
            expect(moved.contains("Channel pressure"), "it fades still: " + moved);
            expect(! moved.contains("Pitch wheel"), "a wheel bends the notes that are held: " + moved);
        }

        beginTest("As MPE, a note bent by its own wheel and by channel 1's goes out no further than the 48 semitones of a voice's wheel");
        {
            Rig rig;
            rig.play(1, {{0, on(60, 3)}});
            rig.take();
            rig.play(1, {{0, MidiMessage::pitchWheel(3, 16383)}});
            expectEquals(rig.take(), String("960 Pitch wheel 16383 Channel 2"));
            rig.play(1, {{0, MidiMessage::pitchWheel(1, 16383)}});
            expectEquals(rig.take(), String("1920 Pitch wheel 16383 Channel 2"), "50 semitones up goes out as 48");
            rig.play(1, {{0, MidiMessage::pitchWheel(3, 0)}, {0, MidiMessage::pitchWheel(1, 0)}});
            expectEquals(rig.take(), String("2880 Pitch wheel 0 Channel 2"), "and 50 down as 48 down");
        }
    }

private:
    /** The priorities of the notes sent: a voice's goes out as controller 86 on its own channel. */
    static std::vector<int> prioritiesIn(const std::vector<MidiMessage>& sent) {
        std::vector<int> priorities;
        for (const auto& message : sent)
            if (message.isControllerOfType(86))
                priorities.push_back(message.getControllerValue());
        return priorities;
    }

    static constexpr double sampleRate = 48000.0;
    static constexpr int frame = 960;  // samples in a 50 Hz frame

    struct Rig {
        juce::ValueTree state {"instrument"};
        ChipInstrumentFx fx {state};
        int position = 0;
        std::vector<std::pair<int, MidiMessage>> sent;  // each at its sample
        bool allNotesOffSent = false;  // by the last block played

        /** Plays the next `frames` frames with the events at their sample offsets, and collects what goes out. */
        void play(int frames, std::vector<std::pair<int, MidiMessage>> events = {}, bool allNotesOff = false) {
            playBlock(frames * frame, events, allNotesOff);
        }
        /** The same for a block of that many samples. */
        void playBlock(int samples, const std::vector<std::pair<int, MidiMessage>>& events, bool allNotesOff = false) {
            te::MidiMessageArray buffer;
            buffer.isAllNotesOff = allNotesOff;
            for (auto& [sample, m] : events)
                buffer.addMidiMessage(m.withTimeStamp(sample / sampleRate), {});
            MidiBufferContext c {buffer, 0, samples, te::TimePosition::fromSeconds(position / sampleRate), sampleRate};
            fx(c);
            allNotesOffSent = buffer.isAllNotesOff;
            for (auto& m : buffer)
                sent.emplace_back(position + roundToInt(m.getTimeStamp() * sampleRate), m);
            position += samples;
        }

        /** What went out since the last call, as "sample message; ...". */
        String take() {
            juce::StringArray all;
            for (const auto& [sample, message] : std::exchange(sent, {}))
                all.add(String(sample) + " " + message.getDescription());
            return all.joinIntoString("; ");
        }
        /** The same as messages. */
        std::vector<MidiMessage> takeMessages() {
            std::vector<MidiMessage> all;
            for (const auto& [sample, message] : std::exchange(sent, {}))
                all.push_back(message);
            return all;
        }
    };
};

static ChipInstrumentFxTests chipInstrumentFxTests;

//==============================================================================
/** LinearAdsr gives, frame for frame, the values of tracktion::LinEnvelope, which the instrument used before. */
class LinearAdsrTests : public juce::UnitTest
{
public:
    LinearAdsrTests() : UnitTest("LinearAdsr", "MoTool") {}

    void runTest() override {
        beginTest("A note held, released and played again equals tracktion::LinEnvelope in every frame");

        const float times[] = {0.0f, 0.02f, 0.04f, 0.06f, 0.1f, 0.14f, 0.98f, 1.3f};
        const float sustains[] = {0.0f, 0.3f, 0.5f, 1.0f};
        String firstMismatch;

        for (auto attack : times)
            for (auto decay : times)
                for (auto sustain : sustains)
                    for (auto release : times)
                        for (int held : {0, 1, 3, 40, 200})
                            if (firstMismatch.isEmpty())
                                firstMismatch = mismatch({attack, decay, sustain, release}, held);

        expect(firstMismatch.isEmpty(), firstMismatch);
    }

private:
    /** Where the two first differ over a note of `heldFrames`, its release, the note again and its end. */
    static String mismatch(const Adsr& adsr, int heldFrames) {
        tracktion::LinEnvelope theirs;
        theirs.setSampleRate(noteFrameRate);
        theirs.setParameters({adsr.attack, adsr.decay, adsr.sustain, adsr.release});
        LinearAdsr ours;
        ours.setParameters(adsr, noteFrameRate);

        String result;
        int frame = 0;
        const auto play = [&](int frames) {
            for (int i = 0; i < frames; ++i, ++frame) {
                theirs.getNextSample();
                ours.advance();
                if (result.isEmpty()
                    && (!exactlyEqual(theirs.getEnvelopeValue(), ours.value())
                        || static_cast<int>(theirs.getState()) != static_cast<int>(ours.state())))
                    result = "A " + String(adsr.attack) + " D " + String(adsr.decay) + " S " + String(adsr.sustain)
                             + " R " + String(adsr.release) + ", held " + String(heldFrames) + ", frame "
                             + String(frame) + ": " + String(theirs.getEnvelopeValue()) + " and " + String(ours.value());
            }
        };

        theirs.noteOn();
        ours.noteOn();
        play(heldFrames);
        theirs.noteOff();
        ours.noteOff();
        play(10);  // into the release
        theirs.noteOn();  // again, while it may still have a level
        ours.noteOn();
        play(heldFrames);
        theirs.noteOff();
        ours.noteOff();
        play(120);  // to its end
        return result;
    }
};

static LinearAdsrTests linearAdsrTests;

}  // namespace MoTool::Tests
