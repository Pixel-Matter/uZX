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

    void noteStarted() {}
    void noteStopped(bool) { clearCurrentNote(); }
    void notePressureChanged() { ++changes; }
    void notePitchbendChanged() { ++changes; }
    void noteTimbreChanged() { ++changes; }
    void setCurrentPlayRate(double) {}

    void renderFrame(NoteFrame& frame) {
        level = level > 0.5f ? 0.25f : 0.75f;
        frame.add({.channel = currentlyPlayingNote.midiChannel,
                   .key = currentlyPlayingNote.initialNote,
                   .pitch = currentlyPlayingNote.initialNote + currentlyPlayingNote.totalPitchbendInSemitones,
                   .level = level,
                   .attack = false});
    }

    int changes = 0;
    float level = 0.25f;
};

struct FrameFx : MPEInstrumentFx<FrameVoice, FrameFx>
{
    FrameFx() : MPEInstrumentFx(*this) {}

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
    }
};

static MPEInstrumentFxTests mpeInstrumentFxTests;

}  // namespace MoTool::uZX
