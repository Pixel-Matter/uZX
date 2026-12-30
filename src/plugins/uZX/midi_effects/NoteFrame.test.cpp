#include "NoteFrame.h"

#include <JuceHeader.h>

namespace MoTool::Tests {

using namespace MoTool::uZX;
using namespace juce;

//==============================================================================
/** The chip-note stream read back into frames, and frames that make the trip through MIDI. */
class NoteDecoderTests : public UnitTest
{
public:
    NoteDecoderTests() : UnitTest("NoteDecoder", "MoTool") {}

    void runTest() override {
        beginTest("A note sounds from its note on to its note off, and starts once");
        {
            NoteDecoder decoder;
            expect(decoder.decode(MidiMessage::noteOn(3, 60, (uint8) 127)));
            auto frame = decoder.takeFrame();
            expectEquals(describe(frame), String("3:60 60.00 1.0 attack"));
            expectEquals(describe(decoder.takeFrame()), String("3:60 60.00 1.0"), "held, not started again");

            decoder.decode(MidiMessage::noteOff(3, 60));
            expect(decoder.takeFrame().isEmpty());
        }

        beginTest("Aftertouch is a note's level; the wheel bends its channel, 2 semitones on channel 1 and 48 on the others");
        {
            NoteDecoder decoder;
            decoder.decode(MidiMessage::noteOn(1, 60, (uint8) 127));
            decoder.decode(MidiMessage::noteOn(2, 64, (uint8) 127));
            decoder.takeFrame();
            decoder.decode(MidiMessage::aftertouchChange(1, 60, 0));
            decoder.decode(MidiMessage::pitchWheel(1, 16383));
            decoder.decode(MidiMessage::pitchWheel(2, 16383));
            expectEquals(describe(decoder.takeFrame()), String("1:60 62.00 0.0; 2:64 112.00 1.0"));
        }

        beginTest("Channel pressure is the level of the notes on channels 2 to 16, after the frame they start in");
        {
            NoteDecoder decoder;
            decoder.decode(MidiMessage::channelPressureChange(2, 0));  // as an MPE clip sends before each note
            decoder.decode(MidiMessage::noteOn(2, 64, (uint8) 127));
            decoder.decode(MidiMessage::channelPressureChange(2, 0));
            decoder.decode(MidiMessage::noteOn(1, 60, (uint8) 127));
            expectEquals(describe(decoder.takeFrame()), String("2:64 64.00 1.0 attack; 1:60 60.00 1.0 attack"),
                         "a note starts at its velocity, whichever came first");

            decoder.decode(MidiMessage::channelPressureChange(2, 0));
            decoder.decode(MidiMessage::channelPressureChange(1, 0));
            expectEquals(describe(decoder.takeFrame()), String("2:64 64.00 0.0; 1:60 60.00 1.0"),
                         "channel 1 is a keyboard's: its pressure would level every note it holds");
        }

        beginTest("A key played again while it sounds starts again");
        {
            NoteDecoder decoder;
            decoder.decode(MidiMessage::noteOn(1, 60, (uint8) 127));
            decoder.takeFrame();
            decoder.decode(MidiMessage::noteOn(1, 60, (uint8) 127));
            expectEquals(describe(decoder.takeFrame()), String("1:60 60.00 1.0 attack"));
        }

        beginTest("Timbre controllers set the timbre of the notes on their channel, sounding or yet to come");
        {
            NoteDecoder decoder;
            expect(decoder.decode(MidiMessage::controllerEvent(1, 80, 0)));
            decoder.decode(MidiMessage::noteOn(1, 60, (uint8) 127));
            decoder.decode(MidiMessage::noteOn(2, 60, (uint8) 127));
            decoder.decode(MidiMessage::controllerEvent(1, 81, 127));
            decoder.decode(MidiMessage::controllerEvent(1, 82, 64));
            decoder.decode(MidiMessage::controllerEvent(1, 70, 48));
            decoder.decode(MidiMessage::controllerEvent(1, 2, 20));
            decoder.decode(MidiMessage::controllerEvent(1, 85, 127));

            const auto frame = decoder.takeFrame();
            const auto& first = frame.begin()[0].timbre;
            expect(!first.tone && first.noise && first.envelope && first.drivesEnvelope);
            expect(first.envelopeShape == EnvelopeShape::SawDown, "the fourth sixteen of the controller's range");
            expectEquals(first.noisePitch, 10.0f, "two of a controller's values to a semitone of the noise");

            decoder.decode(MidiMessage::controllerEvent(1, 82, 63));
            expect(!decoder.takeFrame().begin()->timbre.envelope, "a switch is on from 64, as a pedal is");
            const auto& second = frame.begin()[1].timbre;
            expect(second.tone && !second.noise && !second.envelope && !second.drivesEnvelope,
                   "another channel keeps the default timbre");

            expect(!decoder.decode(MidiMessage::controllerEvent(1, 64, 127)),
                   "the sustain pedal is no part of the stream");
        }

        beginTest("A voice's priority is its channel's number until controller 86 sets one");
        {
            NoteDecoder decoder;
            decoder.decode(MidiMessage::noteOn(3, 60, (uint8) 127));
            decoder.decode(MidiMessage::noteOn(9, 60, (uint8) 127));
            expectEquals(decoder.takeFrame().begin()[0].priority, 3);
            expectEquals(decoder.takeFrame().begin()[1].priority, 9);

            decoder.decode(MidiMessage::controllerEvent(3, 86, 100));
            expectEquals(decoder.takeFrame().begin()[0].priority, 100, "of a sounding voice too");
            decoder.decode(MidiMessage::controllerEvent(3, 86, 0));
            expectEquals(decoder.takeFrame().begin()[0].priority, 0);
        }

        beginTest("Controller 87 says a channel's notes were let go: they come before the held, each oldest first");
        {
            NoteDecoder decoder;
            for (int channel = 2; channel <= 5; ++channel)
                decoder.decode(MidiMessage::noteOn(channel, 58 + channel, (uint8) 127));
            decoder.takeFrame();
            decoder.decode(MidiMessage::controllerEvent(4, 87, 127));
            auto frame = decoder.takeFrame();
            expectEquals(describe(frame), String("4:62 62.00 1.0; 2:60 60.00 1.0; 3:61 61.00 1.0; 5:63 63.00 1.0"),
                         "the mixer plays the later of equals, so a held note outranks one that fades");
            expect(frame.begin()->released && !frame.begin()[1].released);

            decoder.decode(MidiMessage::controllerEvent(2, 87, 64));
            expectEquals(describe(decoder.takeFrame()),
                         String("2:60 60.00 1.0; 4:62 62.00 1.0; 3:61 61.00 1.0; 5:63 63.00 1.0"));
            decoder.decode(MidiMessage::controllerEvent(4, 87, 63));
            expectEquals(describe(decoder.takeFrame()),
                         String("2:60 60.00 1.0; 3:61 61.00 1.0; 4:62 62.00 1.0; 5:63 63.00 1.0"),
                         "a note is held again in the place its age gives it");
        }

        beginTest("A voice asks for no place until controller 10 pans its channel");
        {
            NoteDecoder decoder;
            decoder.decode(MidiMessage::noteOn(3, 60, (uint8) 127));
            expect(!decoder.takeFrame().begin()->pan.has_value());
            decoder.decode(MidiMessage::controllerEvent(3, 10, 127));
            expectEquals(decoder.takeFrame().begin()->pan.value_or(-1.0f), 1.0f);
            decoder.decode(MidiMessage::controllerEvent(3, 10, 0));
            expectEquals(decoder.takeFrame().begin()->pan.value_or(-1.0f), 0.0f);
        }

        beginTest("The envelope restarts on its controller, not on a note or another shape");
        {
            NoteDecoder decoder;
            const auto restarts = [&] {
                String text;
                for (const auto& v : decoder.takeFrame())
                    text << (v.restartEnvelope ? "R" : "-");
                return text;
            };
            decoder.decode(MidiMessage::noteOn(4, 36, (uint8) 100));
            expectEquals(restarts(), String("-"), "a note starting lets the envelope run");
            decoder.decode(MidiMessage::controllerEvent(4, 83, 127));
            expectEquals(restarts(), String("R"), "inside a lasting note");
            expectEquals(restarts(), String("-"), "once");
            decoder.decode(MidiMessage::controllerEvent(4, 83, 0));
            expectEquals(restarts(), String("-"), "the release does nothing");
            decoder.decode(MidiMessage::controllerEvent(4, 70, 10));
            expectEquals(restarts(), String("-"), "another shape is a value; the chip restarts when it gets one");

            decoder.decode(MidiMessage::noteOff(4, 36));
            decoder.decode(MidiMessage::controllerEvent(4, 83, 64));
            expectEquals(restarts(), String(), "no voice on the channel yet");
            decoder.decode(MidiMessage::noteOn(4, 38, (uint8) 100));
            decoder.decode(MidiMessage::noteOn(5, 38, (uint8) 100));
            expectEquals(restarts(), String("R-"), "it waits for a voice of its channel");
        }

        beginTest("An all-notes-off controller ends its channel's notes; a reset ends all and forgets the controllers");
        {
            NoteDecoder decoder;
            decoder.decode(MidiMessage::controllerEvent(2, 80, 0));
            decoder.decode(MidiMessage::pitchWheel(2, 0));
            decoder.decode(MidiMessage::noteOn(1, 60, (uint8) 127));
            decoder.decode(MidiMessage::noteOn(2, 64, (uint8) 127));
            decoder.decode(MidiMessage::allNotesOff(1));
            expectEquals(describe(decoder.takeFrame()), String("2:64 16.00 1.0 attack"));

            decoder.reset();
            expect(decoder.takeFrame().isEmpty());
            decoder.decode(MidiMessage::noteOn(2, 64, (uint8) 127));
            const auto frame = decoder.takeFrame();
            expectEquals(describe(frame), String("2:64 64.00 1.0 attack"), "the wheel is back in the middle");
            expect(frame.begin()->timbre.tone, "and the tone back on");
        }

        beginTest("A reset of all controllers returns a channel's timbre, pan, priority and wheel");
        {
            NoteDecoder decoder;
            for (const auto& m : {MidiMessage::controllerEvent(3, 81, 127), MidiMessage::controllerEvent(3, 10, 0),
                                  MidiMessage::controllerEvent(3, 86, 100), MidiMessage::controllerEvent(3, 83, 127),
                                  MidiMessage::controllerEvent(3, 87, 127),
                                  MidiMessage::pitchWheel(3, 0), MidiMessage::noteOn(3, 60, (uint8) 127),
                                  MidiMessage::allControllersOff(3)})
                decoder.decode(m);
            const auto frame = decoder.takeFrame();
            const auto& voice = *frame.begin();
            expectEquals(describe(frame), String("3:60 60.00 1.0 attack"), "the note sounds on");
            expect(voice.timbre.tone && !voice.timbre.noise && !voice.pan.has_value() && !voice.restartEnvelope);
            expect(!voice.released, "and is a held one");
            expectEquals(voice.priority, 3);
        }

        beginTest("Frames survive the trip through MIDI, each voice on a channel of its own from 2 up");
        {
            NoteEncoder encoder;
            NoteDecoder decoder;
            const auto trip = [&](const NoteFrame& frame) {
                tracktion::MidiMessageArray midi;
                encoder.encode(frame, midi, 0.0);
                for (const auto& m : midi)
                    decoder.decode(m);
                return decoder.takeFrame();
            };

            NoteFrame frame;
            frame.add({.channel = 1, .key = 60, .pitch = 60.5, .level = 1.0f, .attack = true});
            frame.add({.channel = 1, .key = 48, .pitch = 47.0, .level = 0.0f, .attack = true});
            expectEquals(describe(trip(frame)),
                         String("2:60 60.50 1.0 attack; 3:48 47.00 0.0 attack"),
                         "two notes of one channel bend apart; one that starts at level 0 is still a voice");

            NoteFrame next;
            next.add({.channel = 1, .key = 48, .pitch = 48.25, .level = 1.0f});
            next.add({.channel = 1, .key = 60, .pitch = 60.0, .level = 1.0f, .attack = true});
            expectEquals(describe(trip(next)), String("3:48 48.25 1.0; 4:60 60.00 1.0 attack"),
                         "one voice moves on its channel, the other ends and starts again on the next free one");

            expectEquals(describe(trip({})), String());

            NoteFrame layered;
            layered.add({.channel = 1, .key = 60, .pitch = 60.0, .level = 1.0f, .attack = true});
            layered.add({.channel = 1, .key = 60, .part = 1, .pitch = 67.0, .level = 1.0f, .attack = true});
            const auto both = describe(trip(layered));
            for (auto& voice : layered)
                voice.attack = false;
            layered.begin()->pitch = 61.0;
            expectEquals(both + " | " + describe(trip(layered)),
                         String("5:60 60.00 1.0 attack; 6:60 67.00 1.0 attack | 5:60 61.00 1.0; 6:60 67.00 1.0"),
                         "two voices of one note are two voices, and each moves on its own channel");
        }

        beginTest("A voice that goes on as another note keeps its channel, and one that starts as the note it was has its own");
        {
            NoteEncoder encoder;
            NoteDecoder decoder;
            const auto trip = [&](const NoteFrame& frame) {
                tracktion::MidiMessageArray midi;
                encoder.encode(frame, midi, 0.0);
                for (const auto& m : midi)
                    decoder.decode(m);
                return describe(decoder.takeFrame());
            };
            NoteFrame frame;
            frame.add({.channel = 1, .key = 60, .pitch = 60.0, .level = 1.0f, .attack = true});
            trip(frame);
            NoteFrame slurred;
            slurred.add({.channel = 1, .key = 60, .pitch = 60.0, .level = 0.0f, .attack = true});
            slurred.add({.channel = 5, .key = 64, .pitch = 64.0, .level = 1.0f, .was = {.channel = 1, .key = 60}});
            expectEquals(trip(slurred), String("2:60 64.00 1.0; 3:60 60.00 0.0 attack"));
            NoteFrame next;
            next.add({.channel = 1, .key = 60, .pitch = 61.0, .level = 0.0f});
            next.add({.channel = 5, .key = 64, .pitch = 65.0, .level = 1.0f});
            expectEquals(trip(next), String("2:60 65.00 1.0; 3:60 61.00 0.0"), "and it is known as that from then on");
        }

        beginTest("A voice whose key is let go says so once, and the frame makes the trip with it in front");
        {
            NoteEncoder encoder;
            NoteDecoder decoder;
            StringArray sent;
            const auto trip = [&](const NoteFrame& frame) {
                tracktion::MidiMessageArray midi;
                encoder.encode(frame, midi, 0.0);
                sent.clear();
                for (const auto& m : midi) {
                    sent.add(m.getDescription());
                    decoder.decode(m);
                }
                return decoder.takeFrame();
            };
            const NoteVoice first{.channel = 1, .key = 60, .pitch = 60.0, .level = 1.0f};
            const NoteVoice second{.channel = 1, .key = 64, .pitch = 64.0, .level = 1.0f};
            const auto frameOf = [](std::initializer_list<NoteVoice> voices) {
                NoteFrame frame;
                for (auto voice : voices)
                    frame.add(voice);
                return frame;
            };
            auto firstStarts = first, secondStarts = second;
            firstStarts.attack = secondStarts.attack = true;
            trip(frameOf({firstStarts, secondStarts}));

            auto secondLetGo = second;
            secondLetGo.released = true;
            auto frame = trip(frameOf({secondLetGo, first}));
            expectEquals(sent.joinIntoString("; "), String("Controller 87: 127 Channel 3"), "it sounds on: no off");
            expectEquals(describe(frame), String("3:64 64.00 1.0; 2:60 60.00 1.0"), "the newer note, before the held");
            expect(frame.begin()->released && !frame.begin()[1].released);

            trip(frameOf({secondLetGo, first}));
            expectEquals(sent.joinIntoString("; "), String(), "nothing more while it fades");

            // Its channel's next voice is a held one
            auto third = NoteVoice{.channel = 1, .key = 67, .pitch = 67.0, .level = 1.0f, .attack = true};
            for (int voice = 0; voice < NoteEncoder::maxVoices - 2; ++voice)
                trip(frameOf({first, third}));  // around the channels, a note that starts again each time
            frame = trip(frameOf({first, third}));
            expectEquals(describe(frame), String("2:60 60.00 1.0; 3:67 67.00 1.0 attack"), "on the faded note's place");
            expect(!frame.begin()[1].released);
        }

        beginTest("A voice's timbre, pan, priority and restart make the trip, and change while it sounds");
        {
            NoteEncoder encoder;
            NoteDecoder decoder;
            const auto trip = [&](const NoteFrame& frame) {
                tracktion::MidiMessageArray midi;
                encoder.encode(frame, midi, 0.0);
                for (const auto& m : midi)
                    decoder.decode(m);
                return decoder.takeFrame();
            };
            // "tone noise envelope driver shape noisePitch priority pan restart" of each voice
            const auto controls = [](const NoteFrame& frame) {
                StringArray voices;
                for (const auto& v : frame)
                    voices.add(String(int(v.timbre.tone)) + String(int(v.timbre.noise)) + String(int(v.timbre.envelope))
                               + String(int(v.timbre.drivesEnvelope)) + " " + String(toRegister(v.timbre.envelopeShape)) + " "
                               + String(v.timbre.noisePitch, 1) + " " + String(v.priority) + " "
                               + (v.pan ? String(*v.pan, 1) : String("-")) + (v.restartEnvelope ? " R" : ""));
                return voices.joinIntoString("; ");
            };

            NoteVoice plain{.channel = 7, .key = 60, .pitch = 60.0, .level = 1.0f, .attack = true, .priority = 7};
            NoteVoice buzz{.channel = 7,
                           .key = 36,
                           .pitch = 36.0,
                           .level = 1.0f,
                           .attack = true,
                           .restartEnvelope = true,
                           .priority = 100,
                           .pan = 1.0f,
                           .timbre = {.tone = false, .noise = true, .envelope = true, .drivesEnvelope = true,
                                      .envelopeShape = EnvelopeShape::TriangleDown, .noisePitch = 7.5f}};
            NoteFrame frame;
            frame.add(plain);
            frame.add(buzz);
            expectEquals(controls(trip(frame)), String("1000 14 30.0 7 -; 0111 10 7.5 100 1.0 R"),
                         "the priority a voice had on the channel it came from goes with it");

            plain.attack = buzz.attack = false;
            buzz.restartEnvelope = false;
            buzz.timbre.noise = false;
            buzz.priority = 3;
            plain.pan = 0.0f;
            NoteFrame next;
            next.add(plain);
            next.add(buzz);
            expectEquals(controls(trip(next)), String("1000 14 30.0 7 0.0; 0011 10 7.5 3 1.0"));

            const auto withPan = [&](std::optional<float> pan) {
                plain.pan = pan;
                NoteFrame panned;
                panned.add(plain);
                panned.add(buzz);
                return controls(trip(panned));
            };
            expectEquals(withPan({}), String("1000 14 30.0 7 -; 0011 10 7.5 3 1.0"), "a pan is given up, and only its voice's");
            expectEquals(withPan(0.0f), String("1000 14 30.0 7 0.0; 0011 10 7.5 3 1.0"), "and taken again");
        }

        beginTest("An envelope's offset from its voice makes the trip, and moves while the voice sounds");
        {
            NoteEncoder encoder;
            NoteDecoder decoder;
            const auto trip = [&](NoteVoice voice, double offset) {
                voice.envelopeOffset = offset;
                NoteFrame frame;
                frame.add(voice);
                tracktion::MidiMessageArray midi;
                encoder.encode(frame, midi, 0.0);
                for (const auto& m : midi)
                    decoder.decode(m);
                return decoder.takeFrame().begin()->envelopeOffset;
            };
            const NoteVoice buzz{.channel = 1, .key = 60, .pitch = 60.0, .level = 1.0f,
                                 .timbre = {.envelope = true, .drivesEnvelope = true}};
            expectEquals(trip(buzz, -12.0), -12.0, "whole semitones exactly");
            expectWithinAbsoluteError(trip(buzz, 7.02), 7.02, 1.0 / 256.0);
            expectEquals(trip(buzz, 0.0), 0.0);
            expectEquals(trip(buzz, -90.0), -64.0, "as far as the controllers go");

            decoder.reset();
            decoder.decode(MidiMessage::controllerEvent(3, 22, 52));
            decoder.decode(MidiMessage::noteOn(3, 60, (uint8) 100));
            expectEquals(decoder.takeFrame().begin()->envelopeOffset, -12.0, "a knob's controller is in semitones, 64 none");
        }

        beginTest("A voice that starts far from its key is sent from where it sounds, and keeps its wheel");
        {
            NoteEncoder encoder;
            NoteDecoder decoder;
            const auto trip = [&](double pitch, bool attack) {
                NoteFrame frame;
                frame.add({.channel = 1, .key = 120, .pitch = pitch, .level = 1.0f, .attack = attack});
                tracktion::MidiMessageArray midi;
                encoder.encode(frame, midi, 0.0);
                for (const auto& m : midi)
                    decoder.decode(m);
                return describe(decoder.takeFrame());
            };
            expectEquals(trip(36.0, true), String("2:36 36.00 1.0 attack"));
            expectEquals(trip(60.0, false), String("2:36 60.00 1.0"));
            tracktion::MidiMessageArray midi;
            encoder.encode({}, midi, 0.0);
            for (const auto& m : midi)
                decoder.decode(m);
            expect(decoder.takeFrame().isEmpty(), "and its note off is that note's");
        }

        beginTest("Every noise period and envelope shape has its own part of a controller's range");
        {
            for (int period = 1; period <= 31; ++period)
                expectEquals(noisePeriodAt(controllerToNoisePitch(noisePitchToController(noisePitchOf(period)))), period);
            expectEquals(noisePeriodAt(controllerToNoisePitch(0)), 31, "the lowest noise is at the bottom");
            expectEquals(noisePeriodAt(controllerToNoisePitch(127)), 1);
            const int numShapes = static_cast<int>(EnvelopeShape::size());
            for (int shape = 0; shape < numShapes; ++shape)
                expectEquals(controllerToStep(stepToController(shape, numShapes), numShapes), shape);
            expectEquals(stepToController(numShapes - 1, numShapes), 127, "the last step is the top of the range");
            expectEquals(controllerToStep(127, numShapes), numShapes - 1);

            juce::String registers;
            for (int shape = 0; shape < numShapes; ++shape)
                registers << toRegister(EnvelopeShape(shape)) << " ";
            expectEquals(registers, juce::String("14 10 12 8 13 9 15 11 "),
                         "in pairs, rising first: triangles, sawtooths, then the two pairs that play once");
        }

        beginTest("A channel used again starts from a reset, not with what the voice before left on it");
        {
            NoteEncoder encoder;
            NoteDecoder decoder;
            const auto trip = [&](std::initializer_list<NoteVoice> voices) {
                NoteFrame frame;
                for (const auto& v : voices)
                    frame.add(v);
                tracktion::MidiMessageArray midi;
                encoder.encode(frame, midi, 0.0);
                for (const auto& m : midi)
                    decoder.decode(m);
                return decoder.takeFrame();
            };
            trip({{.channel = 1, .key = 60, .pitch = 61.0, .level = 1.0f, .attack = true, .pan = 1.0f,
                   .timbre = {.noise = true}}});
            // Fourteen more notes, one after another, take the other channels in turn
            for (int key = 1; key < NoteEncoder::maxVoices; ++key)
                trip({{.channel = 1, .key = key, .pitch = double(key), .level = 1.0f, .attack = true}});

            const auto frame = trip({{.channel = 1, .key = 72, .pitch = 72.0, .level = 1.0f, .attack = true}});
            const auto& voice = *frame.begin();
            expectEquals(describe(frame), String("2:72 72.00 1.0 attack"), "back on the first channel, the wheel in the middle");
            expect(!voice.timbre.noise && !voice.pan.has_value());
        }

        beginTest("A sixteenth voice at once is not sent");
        {
            NoteEncoder encoder;
            NoteFrame frame;
            for (int key = 0; key < 16; ++key)
                frame.add({.channel = 1, .key = key, .pitch = double(key), .level = 1.0f, .attack = true});
            tracktion::MidiMessageArray midi;
            encoder.encode(frame, midi, 0.0);
            int notes = 0;
            for (const auto& m : midi)
                notes += m.isNoteOn() ? 1 : 0;
            expectEquals(notes, NoteEncoder::maxVoices);
        }

        beginTest("A full frame drops the worst voice: the lowest priority, then a released one, then the earliest");
        {
            const auto fill = [](int releasedKey, int lowKey) {
                NoteFrame frame;
                for (int key = 0; key < (int) NoteFrame::maxVoices; ++key)
                    frame.add({.channel = 1, .key = key, .released = key == releasedKey, .priority = key == lowKey ? 1 : 64});
                return frame;
            };
            const auto dropped = [this](NoteFrame frame, const NoteVoice& added) {
                frame.add(added);
                expectEquals((int) (frame.end() - frame.begin()), (int) NoteFrame::maxVoices);
                for (int key = 0; key <= (int) NoteFrame::maxVoices; ++key)
                    if (frame.find({1, key}) == nullptr)
                        return key;
                return -1;
            };
            const NoteVoice next {.channel = 1, .key = (int) NoteFrame::maxVoices, .priority = 64};
            expectEquals(dropped(fill(-1, -1), next), 0);
            expectEquals(dropped(fill(5, -1), next), 5);
            expectEquals(dropped(fill(5, 9), next), 9);
            auto worse = next;
            worse.priority = 0;
            expectEquals(dropped(fill(5, 9), worse), next.key, "the new one is the worst");
        }
    }

private:
    /** "channel:key pitch level [attack]; ..." */
    static String describe(const NoteFrame& frame) {
        StringArray voices;
        for (const auto& v : frame)
            voices.add(String(v.channel) + ":" + String(v.key) + " " + String(v.pitch, 2) + " " + String(v.level, 1)
                       + (v.attack ? " attack" : ""));
        return voices.joinIntoString("; ");
    }
};

static NoteDecoderTests noteDecoderTests;

}  // namespace MoTool::Tests
