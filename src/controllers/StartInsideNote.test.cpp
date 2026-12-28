#include <JuceHeader.h>

#include <tracktion_engine/playback/tracktion_MPEStartTrimmer.h>

#include "SoundingNotesTestHelpers.h"

namespace MoTool::Tests {

using namespace SoundingNotes;

//==============================================================================
/** What a channel's controllers are when playback starts inside a note of an MPE clip: as playback from the top
    has them there. The engine restates them, in our fork of it (MPEStartTrimmer). */
class StartInsideNoteTests : public juce::UnitTest
{
public:
    StartInsideNoteTests() : juce::UnitTest("StartInsideNote", "MoTool") {}

    using Messages = std::vector<std::pair<double, juce::MidiMessage>>;

    /** What is restated on channel 3 at a time of a sequence: "103=5", "bend 8192", "note 62". */
    static String restated(const Messages& messages, double time, bool asChoc) {
        juce::MidiMessageSequence sequence;
        choc::midi::Sequence chocSequence;
        size_t index = 0;
        for (const auto& [when, message] : messages) {
            sequence.addEvent(message.withTimeStamp(when));
            chocSequence.events.push_back({when, {message.getRawData(), static_cast<size_t>(message.getRawDataSize())}});
            index += when < time ? 1 : 0;
        }

        juce::Array<juce::MidiMessage> out;
        if (asChoc)
            tracktion::MPEStartTrimmer::reconstructExpression(out, chocSequence, index, 3);
        else
            tracktion::MPEStartTrimmer::reconstructExpression(out, sequence, static_cast<int>(index), 3);

        StringArray text;
        for (const auto& m : out)
            text.add(m.isController()        ? String(m.getControllerNumber()) + "=" + String(m.getControllerValue())
                     : m.isPitchWheel()      ? "bend " + String(m.getPitchWheelValue())
                     : m.isChannelPressure() ? "pressure " + String(m.getChannelPressureValue())
                                             : "note " + String(m.getNoteNumber()));
        return text.joinIntoString(", ");
    }

    void runTest() override {
        const auto cc = [](int number, int value) { return juce::MidiMessage::controllerEvent(3, number, value); };
        const auto on = [](int key) { return juce::MidiMessage::noteOn(3, key, static_cast<juce::uint8>(100)); };
        const auto off = [](int key) { return juce::MidiMessage::noteOff(3, key); };

        for (const bool asChoc : {false, true}) {
            const String sequence = asChoc ? " (a looping clip's sequence)" : "";

            beginTest("A channel's controllers come before its note, and those that moved since after it" + sequence);
            {
                const Messages messages {
                    {0.0, cc(103, 1)}, {0.0, cc(7, 10)}, {0.0, on(60)}, {0.5, cc(81, 127)}, {1.0, off(60)},
                    {2.0, juce::MidiMessage::controllerEvent(4, 103, 9)},
                    {2.0, cc(103, 5)}, {2.0, cc(74, 20)}, {2.0, on(62)},
                    {2.5, cc(2, 40)}, {2.6, cc(2, 44)}, {2.7, cc(74, 30)}, {4.0, off(62)}, {5.0, cc(103, 6)}};
                expectEquals(restated(messages, 3.0, asChoc),
                             String("7=10, 81=127, 103=5, 74=20, pressure 0, bend 8192, note 62, 2=44, 74=30"));
                expectEquals(restated(messages, 0.2, asChoc), String("103=1, 7=10, 74=64, pressure 0, bend 8192, note 60"));
                expectEquals(restated(messages, 4.5, asChoc), String(), "nothing where no note sounds");
            }

            beginTest("What a reset of all controllers cleared stays cleared, and a channel mode message is not repeated" + sequence);
            {
                const Messages messages {{0.0, cc(80, 0)}, {0.0, cc(121, 0)}, {0.0, cc(123, 0)}, {0.0, cc(2, 9)}, {0.0, on(60)}};
                expectEquals(restated(messages, 1.0, asChoc), String("121=0, 2=9, 74=64, pressure 0, bend 8192, note 60"));
            }
        }

        beginTest("Played from inside its note, a clip's noise sounds as from the top");
        {
            // A song of its own for each: the devices keep the controllers of what they played before
            const auto noiseAt = [this](double from) -> String {
                Song song(*tracktion::Engine::getEngines()[0], 120.0, 2);
                expect(song.isWhole());
                if (! song.isWhole())
                    return {};
                // A clip in MPE mode sends its controllers on the clip's channel, and deals its first note channel 2
                song.clip->setMidiChannel(tracktion::MidiChannel(2));
                auto& sequence = song.clip->getSequence();
                sequence.addControllerEvent(at(0.0), 81, 127 << 7, nullptr);  // the noise on
                sequence.addControllerEvent(at(2.0), 2, 44 << 7, nullptr);    // at period 9
                song.put(60, 0.0, 8.0);
                song.settle();

                std::vector<ChipState> states;
                song.play(from);
                song.playTo(2.5, states);
                const auto registers = song.ay->getChipRegisters();
                return (registers.getNoiseOn(0) ? "noise " : "no noise ") + String(int(registers.getNoisePeriod()));
            };
            expectEquals(noiseAt(0.0), String("noise 9"));
            expectEquals(noiseAt(2.0), String("noise 9"));
        }
    }
};

static StartInsideNoteTests startInsideNoteTests;

}  // namespace MoTool::Tests
