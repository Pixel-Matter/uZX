#include "PerformanceInput.h"

#include <JuceHeader.h>

namespace MoTool::uZX {

/** The semitones a note is bent by, for the channel it is played on, after the wheels were moved: in each of
    the two ways an instrument reads its channels. */
class PerformanceBendsTests : public UnitTest
{
public:
    PerformanceBendsTests() : UnitTest("PerformanceBends", "MoTool") {}

    void runTest() override {
        // A wheel with full throw up, in the middle, and down
        constexpr int up = 16383, middle = 8192, down = 0;
        const auto wheel = [](int channel, int value) { return MidiMessage::pitchWheel(channel, value); };

        beginTest("As MPE, a wheel of the channels 2 to 16 bends the notes of its own channel, by up to 48 semitones");
        {
            PerformanceBends bends;
            expect(bends.isMpe(), "how the channels are read until it is told otherwise");
            expect(bends.decode(wheel(3, up)));
            expectEquals(bends.getBend(3), 48.0);
            expectEquals(bends.getBend(1), 0.0);
            expectEquals(bends.getBend(2), 0.0);
            expectEquals(bends.getBend(16), 0.0);
            bends.decode(wheel(3, down));
            expectEquals(bends.getBend(3), -48.0);
            bends.decode(wheel(3, middle));
            expectEquals(bends.getBend(3), 0.0);

            // What the engine writes for a note of a clip in MPE mode that is a semitone up
            bends.decode(wheel(16, MidiMessage::pitchbendToPitchwheelPos(1.0f, 48.0f)));
            expectWithinAbsoluteError(bends.getBend(16), 1.0, 0.005);
        }

        beginTest("As MPE, the wheel of channel 1 bends every note by up to two semitones, on top of its own bend");
        {
            PerformanceBends bends;
            bends.decode(wheel(1, up));
            expectEquals(bends.getBend(1), 2.0);
            expectEquals(bends.getBend(2), 2.0);
            expectEquals(bends.getBend(16), 2.0);
            bends.decode(wheel(2, down));
            expectEquals(bends.getBend(2), -46.0);
            expectEquals(bends.getBend(1), 2.0, "the wheels of the other channels do not reach channel 1");
            expectEquals(bends.getBend(3), 2.0);
        }

        beginTest("With every channel an ordinary one, a wheel bends the notes of its own channel alone, by up to two semitones");
        {
            PerformanceBends bends;
            bends.setMpe(false);
            expect(! bends.isMpe());
            bends.decode(wheel(1, up));
            bends.decode(wheel(5, down));
            expectEquals(bends.getBend(1), 2.0);
            expectEquals(bends.getBend(5), -2.0);
            expectEquals(bends.getBend(2), 0.0, "the wheel of channel 1 is the wheel of one more channel");
            expectEquals(bends.getBend(16), 0.0);
        }

        beginTest("Changing the way the channels are read leaves the wheels where they are");
        {
            PerformanceBends bends;
            bends.decode(wheel(5, up));
            bends.setMpe(false);
            expectEquals(bends.getBend(5), 2.0);
            bends.setMpe(true);
            expectEquals(bends.getBend(5), 48.0);
        }

        beginTest("A note, a pressure, a timbre and a pedal are left to whoever keeps the notes");
        {
            PerformanceBends bends;
            expect(! bends.decode(MidiMessage::noteOn(2, 60, (uint8) 100)));
            expect(! bends.decode(MidiMessage::noteOff(2, 60)));
            expect(! bends.decode(MidiMessage::channelPressureChange(2, 90)));
            expect(! bends.decode(MidiMessage::aftertouchChange(2, 60, 90)));
            expect(! bends.decode(MidiMessage::controllerEvent(2, 74, 90)));
            expect(! bends.decode(MidiMessage::controllerEvent(2, 64, 127)));
            expect(! bends.decode(MidiMessage::allNotesOff(2)));
            expect(! bends.decode(MidiMessage::programChange(2, 7)));
            expectEquals(bends.getBend(2), 0.0);
        }
    }
};

static PerformanceBendsTests performanceBendsTests;

}  // namespace MoTool::uZX
