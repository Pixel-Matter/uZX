#include "MPEInstrumentFx.h"

#include <JuceHeader.h>

#include <utility>
#include <vector>

namespace MoTool::uZX {

namespace {

struct FrameFx;

/** A voice that sounds at its note's pitch, at a level that changes every frame, so every frame it renders
    sends a message at the frame's time. It also counts its note changes. */
struct FrameVoice : MPEEffectVoice<FrameVoice, FrameFx>
{
    using MPEEffectVoice::MPEEffectVoice;

    void noteStarted(const ChipPatch&) {}
    void noteStopped(bool) { clearCurrentNote(); }
    void noteChanged() { ++changes; }
    void goOnAs(MPENote, float) {}
    void glideOver(float) {}
    void setCurrentPlayRate(double) {}

    template <typename Direct>
    void renderFrame(NoteFrame& frame, int, float, Direct&& direct) {
        NoteVoice voice {.channel = currentlyPlayingNote.midiChannel,
                         .key = currentlyPlayingNote.initialNote,
                         .pitch = currentlyPlayingNote.initialNote + currentlyPlayingNote.totalPitchbendInSemitones};
        direct(voice);
        voice.level = level = level > 0.5f ? 0.25f : 0.75f;
        frame.add(voice);
    }

    int changes = 0;
    float level = 0.25f;
};

struct FrameFx : MPEInstrumentFx<FrameVoice, FrameFx>
{
    FrameFx() : MPEInstrumentFx(*this) {}
    InstrumentSound soundFor(int) const { return {}; }

    bool isPlaying() { return voices.getVoice(0)->isActive(); }
    int changesOf(int voice) { return voices.getVoice(voice)->changes; }

    /** The notes that sound, as their voices have them, in the order they started in a new instrument:
        "ch3 key 64 pressure 90 timbre 100 bent up". */
    String notes() {
        StringArray text;
        voices.forEachActiveVoice([&text](FrameVoice* voice) {
            const auto note = voice->getCurrentlyPlayingNote();
            const auto bend = note.totalPitchbendInSemitones;
            text.add("ch" + String(note.midiChannel) + " key " + String(note.initialNote) + " pressure "
                     + String(note.pressure.as7BitInt()) + " timbre " + String(note.timbre.as7BitInt())
                     + (bend > 0.0 ? " bent up" : bend < 0.0 ? " bent down" : ""));
        });
        return text.joinIntoString(", ");
    }

    /** The semitones each note that sounds is bent by, in the same order: "ch3 key 64 +48.00". */
    String bends() {
        StringArray text;
        voices.forEachActiveVoice([&text](FrameVoice* voice) {
            const auto note = voice->getCurrentlyPlayingNote();
            const auto bend = note.totalPitchbendInSemitones;
            text.add("ch" + String(note.midiChannel) + " key " + String(note.initialNote) + (bend < 0.0 ? " " : " +")
                     + String(bend, 2));
        });
        return text.joinIntoString(", ");
    }
};

constexpr double sampleRate = 16.0 * noteFrameRate;  // a frame is 16 samples

MidiMessage at(MidiMessage m, int sample) {
    return m.withTimeStamp(sample / sampleRate);
}

/** Processes the range and returns the samples its output messages are at: all of them, or the pitch wheels. */
std::vector<int> process(FrameFx& fx, int start, int length, std::vector<MidiMessage> events, bool pitchWheels = false) {
    te::MidiMessageArray buffer;
    for (auto& m : events)
        buffer.addMidiMessage(m, {});
    MidiBufferContext c{buffer, start, length, {}, sampleRate};
    fx(c);

    std::vector<int> samples;
    for (auto& m : buffer) {
        const int sample = roundToInt(m.getTimeStamp() * sampleRate);
        if ((! pitchWheels || m.isPitchWheel()) && (samples.empty() || samples.back() != sample))
            samples.push_back(sample);
    }
    return samples;
}

}  // namespace

class MPEInstrumentFxTests : public UnitTest
{
public:
    MPEInstrumentFxTests() : UnitTest("MPEInstrumentFx", "MoTool") {}

    void runTest() override {
        using Samples = std::vector<int>;
        const auto noteOn = at(MidiMessage::noteOn(1, 60, (uint8) 100), 0);

        // Each case holds a note started in an earlier block, so its voice renders every frame of the range
        auto framesOf = [&](int start, int length) {
            FrameFx fx;
            process(fx, 0, 1, {noteOn});
            return process(fx, start, length, {});
        };
        auto bendsOf = [&](int start, int length, int bendSample) {
            FrameFx fx;
            process(fx, 0, 1, {noteOn});
            return process(fx, start, length, {at(MidiMessage::pitchWheel(1, 9000), bendSample)}, true);
        };

        beginTest("A range renders the frames that start in it");
        {
            expect(framesOf(0, 64) == Samples{0, 16, 32, 48});
            expect(framesOf(64, 64) == Samples{64, 80, 96, 112});
            expect(framesOf(60, 8) == Samples{64});
            expect(framesOf(65, 15) == Samples{});
        }

        beginTest("An event is heard from the first frame at or after it");
        {
            expect(bendsOf(64, 64, 96) == Samples{96});
            expect(bendsOf(64, 64, 97) == Samples{112});
            expect(bendsOf(64, 64, 64) == Samples{64}, "an event at the start of the range");
        }

        beginTest("Events from the end of the range are left out");
        {
            FrameFx fx;
            process(fx, 0, 1, {noteOn});
            process(fx, 64, 64, {at(MidiMessage::noteOff(1, 60), 128)});
            expect(fx.isPlaying(), "a note off at the end belongs to the next range");

            process(fx, 64, 64, {at(MidiMessage::noteOff(1, 60), 127)});
            expect(!fx.isPlaying(), "a note off on the last sample is in the range");
        }

        beginTest("Pitchbend, pressure and timbre reach only the voice playing the note");
        {
            FrameFx fx;
            process(fx,
                    0,
                    64,
                    {at(MidiMessage::noteOn(1, 60, (uint8) 100), 0),
                     at(MidiMessage::pitchWheel(1, 9000), 1),
                     at(MidiMessage::channelPressureChange(1, 90), 2),
                     at(MidiMessage::controllerEvent(1, 74, 90), 3)});
            expectEquals(fx.changesOf(0), 3);
            expectEquals(fx.changesOf(1), 0, "an idle voice is not told");
            expectEquals(fx.changesOf(2), 0, "an idle voice is not told");
        }

        // What a clip in MPE mode and an MPE controller send: a note on a channel of its own, 2 to 16, with
        // that channel's wheel, pressure and timbre (controller 74)
        const auto on = [](int channel, int key) { return at(MidiMessage::noteOn(channel, key, (uint8) 100), 0); };

        beginTest("A note plays on any channel, the first one too");
        {
            FrameFx fx;
            process(fx, 0, 16, {on(1, 60), on(2, 64), on(16, 67)});
            expectEquals(fx.notes(), String("ch1 key 60 pressure 0 timbre 64, ch2 key 64 pressure 0 timbre 64, "
                                            "ch16 key 67 pressure 0 timbre 64"));
        }

        beginTest("On channels 2 to 16 a channel's pressure and timbre reach its note and no other");
        {
            FrameFx fx;
            process(fx, 0, 16, {on(2, 60), on(3, 64)});
            process(fx, 16, 16, {at(MidiMessage::channelPressureChange(3, 90), 16)});
            expectEquals(fx.notes(), String("ch2 key 60 pressure 0 timbre 64, ch3 key 64 pressure 90 timbre 64"));
            process(fx, 32, 16, {at(MidiMessage::controllerEvent(3, 74, 100), 32)});
            expectEquals(fx.notes(), String("ch2 key 60 pressure 0 timbre 64, ch3 key 64 pressure 90 timbre 100"));
            expectEquals(fx.changesOf(0), 0, "the note of another channel is not told");
            expectEquals(fx.changesOf(1), 2);

            // A clip in MPE mode sends the three before each note on, at the note's time
            process(fx, 48, 16,
                    {at(MidiMessage::pitchWheel(4, 8192), 48), at(MidiMessage::channelPressureChange(4, 50), 48),
                     at(MidiMessage::controllerEvent(4, 74, 30), 48), at(MidiMessage::noteOn(4, 67, (uint8) 100), 48)});
            expectEquals(fx.notes(), String("ch2 key 60 pressure 0 timbre 64, ch3 key 64 pressure 90 timbre 100, "
                                            "ch4 key 67 pressure 50 timbre 30"),
                         "a note starts with what its channel was sent before it");
        }

        beginTest("The envelope shape's controller 70 is no pressure, nor is 102 its fine part, as JUCE has them");
        {
            FrameFx fx;
            process(fx, 0, 16, {on(2, 60)});
            process(fx, 16, 16, {at(MidiMessage::controllerEvent(2, 102, 5), 16),
                                 at(MidiMessage::controllerEvent(2, 70, 100), 16)});
            expectEquals(fx.notes(), String("ch2 key 60 pressure 0 timbre 64"));
            process(fx, 32, 16, {at(MidiMessage::channelPressureChange(2, 90), 32)});
            expectEquals(fx.notes(), String("ch2 key 60 pressure 90 timbre 64"));
            process(fx, 48, 16, {at(MidiMessage::allControllersOff(2), 48)});
            expectEquals(fx.notes(), String(), "a reset of all controllers still ends its channel's notes");
        }

        beginTest("On channels 2 to 16 a channel's pitch wheel bends its note and no other");
        {
            FrameFx fx;
            process(fx, 0, 16, {on(2, 60), on(3, 64), at(MidiMessage::pitchWheel(3, 9000), 1)});
            expectEquals(fx.notes(),
                         String("ch2 key 60 pressure 0 timbre 64, ch3 key 64 pressure 0 timbre 64 bent up"));
            process(fx, 16, 16, {at(MidiMessage::pitchWheel(2, 7000), 16)});
            expectEquals(fx.notes(),
                         String("ch2 key 60 pressure 0 timbre 64 bent down, ch3 key 64 pressure 0 timbre 64 bent up"));
        }

        beginTest("An all-notes-off controller on one of the channels 2 to 16 ends its notes and no other channel's");
        {
            // What a clip whose notes are written in playback has its track sent, a channel at a time (EndEditedNotes)
            FrameFx fx;
            process(fx, 0, 16, {on(1, 60), on(2, 64), on(3, 67)});
            process(fx, 16, 16, {at(MidiMessage::allNotesOff(3), 16)});
            expectEquals(fx.notes(), String("ch1 key 60 pressure 0 timbre 64, ch2 key 64 pressure 0 timbre 64"));
            process(fx, 32, 16, {at(MidiMessage::allNotesOff(2), 32)});
            expectEquals(fx.notes(), String("ch1 key 60 pressure 0 timbre 64"), "the note of channel 1 plays on");
        }

        beginTest("A program change is taken and changes no note");
        {
            FrameFx fx;
            process(fx, 0, 16, {on(2, 60)});
            process(fx, 16, 16, {at(MidiMessage::programChange(2, 7), 16)});
            expectEquals(fx.notes(), String("ch2 key 60 pressure 0 timbre 64"));
            expectEquals(fx.changesOf(0), 0);
        }

        // The two ways the channels are read, by what reaches the voices; PerformanceBends has the rule. A wheel
        // is at 16383 with full throw up, at 0 down
        const auto onAt = [](int sample, int channel, int key) {
            return at(MidiMessage::noteOn(channel, key, (uint8) 100), sample);
        };
        const auto wheel = [](int sample, int channel, int value) { return at(MidiMessage::pitchWheel(channel, value), sample); };

        beginTest("As MPE, the wheel of channel 1 bends every note that sounds two semitones, a chord whole");
        {
            FrameFx fx;
            expect(fx.isMpe(), "the way an instrument reads its channels until it is told otherwise");
            process(fx, 0, 16, {on(1, 60), on(1, 64), on(1, 67), on(2, 72)});
            process(fx, 16, 16, {wheel(16, 1, 16383)});
            expectEquals(fx.bends(), String("ch1 key 60 +2.00, ch1 key 64 +2.00, ch1 key 67 +2.00, ch2 key 72 +2.00"));
            process(fx, 32, 16, {wheel(32, 1, 0)});
            expectEquals(fx.bends(), String("ch1 key 60 -2.00, ch1 key 64 -2.00, ch1 key 67 -2.00, ch2 key 72 -2.00"));

            // The wheel is held while the keys are let go and others played
            process(fx, 48, 16, {at(MidiMessage::noteOff(1, 60), 48), at(MidiMessage::noteOff(1, 64), 48),
                                 at(MidiMessage::noteOff(1, 67), 48), at(MidiMessage::noteOff(2, 72), 48)});
            expectEquals(fx.bends(), String());
            process(fx, 64, 16, {onAt(64, 1, 62), onAt(64, 3, 65)});
            expectEquals(fx.bends(), String("ch1 key 62 -2.00, ch3 key 65 -2.00"), "a note starts as the wheel stands");
        }

        beginTest("As MPE, a wheel of the channels 2 to 16 bends the notes of its own channel, by up to 48 semitones");
        {
            FrameFx fx;
            process(fx, 0, 16, {on(2, 60), on(3, 64), on(3, 67)});
            process(fx, 16, 16, {wheel(16, 3, 16383)});
            expectEquals(fx.bends(), String("ch2 key 60 +0.00, ch3 key 64 +48.00, ch3 key 67 +48.00"),
                         "both notes of the channel, should it have two");
            expectEquals(fx.changesOf(0), 0, "a note the wheel does not reach is not told");
            expectEquals(fx.changesOf(1), 1);
            expectEquals(fx.changesOf(2), 1);

            process(fx, 32, 16, {wheel(32, 1, 16383)});
            expectEquals(fx.bends(), String("ch2 key 60 +2.00, ch3 key 64 +50.00, ch3 key 67 +50.00"),
                         "the wheel of channel 1 is added to a note's own");

            // A clip in MPE mode sends a note's bend before its note on, as a wheel of 48 semitones
            FrameFx clip;
            process(clip, 0, 16, {wheel(0, 2, MidiMessage::pitchbendToPitchwheelPos(1.0f, 48.0f)), on(2, 69)});
            expectEquals(clip.bends(), String("ch2 key 69 +1.00"), "a semitone up");
        }

        beginTest("With every channel an ordinary one, a wheel bends all the notes of its channel two semitones, and no other's");
        {
            FrameFx fx;
            fx.setMpe(false);
            process(fx, 0, 16, {on(5, 60), on(5, 64), on(6, 67), on(1, 72)});
            process(fx, 16, 16, {wheel(16, 5, 16383)});
            expectEquals(fx.bends(), String("ch5 key 60 +2.00, ch5 key 64 +2.00, ch6 key 67 +0.00, ch1 key 72 +0.00"));
            process(fx, 32, 16, {wheel(32, 1, 0)});
            expectEquals(fx.bends(), String("ch5 key 60 +2.00, ch5 key 64 +2.00, ch6 key 67 +0.00, ch1 key 72 -2.00"),
                         "channel 1 is one more channel");
        }

        beginTest("Changing the way the channels are read ends the notes that sound, at the next block");
        {
            FrameFx fx;
            process(fx, 0, 16, {on(1, 60), on(2, 64)});
            fx.setMpe(false);
            expect(! fx.isMpe());
            expectEquals(fx.notes(), String("ch1 key 60 pressure 0 timbre 64, ch2 key 64 pressure 0 timbre 64"),
                         "whoever changes it need not be the one who plays the blocks");
            process(fx, 16, 16, {});
            expectEquals(fx.notes(), String());

            process(fx, 32, 16, {onAt(32, 2, 64), wheel(32, 2, 16383)});
            expectEquals(fx.bends(), String("ch2 key 64 +2.00"), "what is played from then on is read the new way");
            fx.setMpe(false);
            process(fx, 48, 16, {});
            expectEquals(fx.bends(), String("ch2 key 64 +2.00"), "told the same again, it ends nothing");
        }

        // Pitch bend sensitivity, the registered parameter 0: controllers 101 and 100 choose it, controller 6
        // has the semitones and controller 38 the cents
        const auto cc = [](int sample, int channel, int number, int value) {
            return at(MidiMessage::controllerEvent(channel, number, value), sample);
        };

        beginTest("With every channel an ordinary one, a pitch bend sensitivity message sets the depth of its channel's wheel");
        {
            FrameFx fx;
            fx.setMpe(false);
            process(fx, 0, 16, {on(5, 60), on(5, 64), on(6, 67), wheel(0, 5, 16383), wheel(0, 6, 16383)});
            expectEquals(fx.bends(), String("ch5 key 60 +2.00, ch5 key 64 +2.00, ch6 key 67 +2.00"),
                         "two semitones until a channel is told otherwise");
            const int toldBefore = fx.changesOf(2);
            process(fx, 16, 16, {cc(16, 5, 101, 0), cc(16, 5, 100, 0), cc(16, 5, 6, 12), cc(16, 5, 38, 0)});
            expectEquals(fx.bends(), String("ch5 key 60 +12.00, ch5 key 64 +12.00, ch6 key 67 +2.00"),
                         "the notes that are held move with it");
            expectEquals(fx.changesOf(2), toldBefore, "and no other is told");

            process(fx, 32, 16, {cc(32, 5, 6, 7), cc(32, 5, 38, 50), wheel(32, 5, 0)});
            expectEquals(fx.bends(), String("ch5 key 60 -7.50, ch5 key 64 -7.50, ch6 key 67 +2.00"), "with its cents");
            expectEquals(fx.notes(), String("ch5 key 60 pressure 0 timbre 64 bent down, ch5 key 64 pressure 0 timbre 64 "
                                            "bent down, ch6 key 67 pressure 0 timbre 64 bent up"),
                         "the controllers of a parameter are nothing else to a note");

            process(fx, 48, 16, {at(MidiMessage::noteOff(5, 60), 48), at(MidiMessage::noteOff(5, 64), 48),
                                 at(MidiMessage::noteOff(6, 67), 48)});
            process(fx, 64, 16, {onAt(64, 5, 72)});
            expectEquals(fx.bends(), String("ch5 key 72 -7.50"), "a depth lasts past the notes it was sent for");
        }

        beginTest("As MPE, a pitch bend sensitivity message on channel 1 sets the depth of the wheel that bends every note");
        {
            FrameFx fx;
            process(fx, 0, 16, {on(1, 60), on(1, 64), on(2, 67)});
            process(fx, 16, 16, {cc(16, 1, 101, 0), cc(16, 1, 100, 0), cc(16, 1, 6, 12), wheel(16, 1, 16383)});
            expectEquals(fx.bends(), String("ch1 key 60 +12.00, ch1 key 64 +12.00, ch2 key 67 +12.00"));

        }

        beginTest("As MPE, a pitch bend sensitivity message on one of the channels 2 to 16 is not followed");
        {
            // A clip's bends are written for 48 semitones, and its notes share those channels with whoever sends this
            FrameFx fx;
            process(fx, 0, 16, {on(2, 67), on(3, 72), wheel(0, 2, 16383), wheel(0, 3, 0)});
            expectEquals(fx.bends(), String("ch2 key 67 +48.00, ch3 key 72 -48.00"));
            const int told = fx.changesOf(0), toldOther = fx.changesOf(1);
            process(fx, 16, 16, {cc(16, 2, 101, 0), cc(16, 2, 100, 0), cc(16, 2, 6, 24), cc(16, 2, 38, 0)});
            expectEquals(fx.bends(), String("ch2 key 67 +48.00, ch3 key 72 -48.00"), "the notes that are held stay");
            expectEquals(fx.changesOf(0), told, "and no voice is told");
            expectEquals(fx.changesOf(1), toldOther);
            expectEquals(fx.notes(), String("ch2 key 67 pressure 0 timbre 64 bent up, ch3 key 72 pressure 0 timbre 64 bent down"),
                         "the controllers of the parameter are nothing else to a note");

            process(fx, 32, 16, {wheel(32, 4, MidiMessage::pitchbendToPitchwheelPos(1.0f, 48.0f)), onAt(32, 4, 69)});
            expectEquals(fx.bends(), String("ch2 key 67 +48.00, ch3 key 72 -48.00, ch4 key 69 +1.00"),
                         "the next note of a clip is a semitone up, as it is written");
        }

        beginTest("A note keeps its bend when its pressure or its timbre changes");
        {
            // JUCE, which says the pressure and the timbre, was told of no wheel
            for (const bool mpe : {true, false}) {
                FrameFx fx;
                fx.setMpe(mpe);
                const String bend = mpe ? "ch3 key 64 +48.00" : "ch3 key 64 +2.00";
                process(fx, 0, 16, {on(3, 64), wheel(0, 3, 16383)});
                expectEquals(fx.bends(), bend);
                process(fx, 16, 16, {at(MidiMessage::channelPressureChange(3, 90), 16)});
                expectEquals(fx.bends(), bend, "after a pressure");
                process(fx, 32, 16, {cc(32, 3, 74, 100)});
                expectEquals(fx.bends(), bend, "after a timbre");
                expectEquals(fx.notes(), String("ch3 key 64 pressure 90 timbre 100 bent up"), "which both reached it");
            }
        }

        beginTest("As MPE, a pitch bend sensitivity message on channel 1 moves the notes that are held, with no wheel message");
        {
            FrameFx fx;
            process(fx, 0, 16, {on(1, 60), on(2, 67), wheel(0, 1, 16383)});
            expectEquals(fx.bends(), String("ch1 key 60 +2.00, ch2 key 67 +2.00"));
            const int told = fx.changesOf(0), toldOther = fx.changesOf(1);
            process(fx, 16, 16, {cc(16, 1, 101, 0), cc(16, 1, 100, 0), cc(16, 1, 6, 12)});
            expectEquals(fx.bends(), String("ch1 key 60 +12.00, ch2 key 67 +12.00"));
            expectEquals(fx.changesOf(0), told + 1, "each voice is told once");
            expectEquals(fx.changesOf(1), toldOther + 1);
        }

        beginTest("A change of the way the channels are read returns the wheels to the depths that way starts with");
        {
            FrameFx fx;
            fx.setMpe(false);
            process(fx, 0, 16, {cc(0, 5, 101, 0), cc(0, 5, 100, 0), cc(0, 5, 6, 12), wheel(0, 5, 16383)});
            fx.setMpe(true);
            process(fx, 16, 16, {onAt(16, 5, 60)});
            expectEquals(fx.bends(), String("ch5 key 60 +48.00"));
            fx.setMpe(false);
            process(fx, 32, 16, {onAt(32, 5, 60)});
            expectEquals(fx.bends(), String("ch5 key 60 +2.00"), "until the controller sends its depth again");
        }
    }
};

static MPEInstrumentFxTests mpeInstrumentFxTests;

}  // namespace MoTool::uZX
