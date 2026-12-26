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
        const auto controller = [](int channel, int number, int value) {
            return MidiMessage::controllerEvent(channel, number, value);
        };
        // Pitch bend sensitivity as a keyboard sends it: the registered parameter 0 is chosen by the controllers
        // 101 and 100, and controller 6 has the semitones
        const auto sendDepth = [&controller](PerformanceBends& bends, int channel, int semitones) {
            return bends.decode(controller(channel, 101, 0)) && bends.decode(controller(channel, 100, 0))
                   && bends.decode(controller(channel, 6, semitones));
        };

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

        beginTest("With every channel an ordinary one, a pitch bend sensitivity message sets the depth of its channel's wheel");
        {
            PerformanceBends bends;
            bends.setMpe(false);
            bends.decode(wheel(5, up));
            bends.decode(wheel(6, up));
            expect(sendDepth(bends, 5, 12), "the controllers are taken");
            expectEquals(bends.getBend(5), 12.0, "at once, the wheel where it is");
            expectEquals(bends.getBend(6), 2.0, "another channel's wheel keeps its two semitones");
            bends.decode(wheel(5, down));
            expectEquals(bends.getBend(5), -12.0);

            expect(bends.decode(controller(5, 38, 50)), "controller 38 has the cents");
            expectEquals(bends.getBend(5), -12.5);
            bends.decode(controller(5, 6, 7));
            expectEquals(bends.getBend(5), -7.0, "new semitones come without the cents of the old");
            bends.decode(controller(5, 38, 25));
            expectEquals(bends.getBend(5), -7.25);
            bends.decode(controller(5, 6, 0));
            expectEquals(bends.getBend(5), 0.0, "a wheel may be told to bend nothing");

            sendDepth(bends, 1, 24);
            bends.decode(wheel(1, up));
            expectEquals(bends.getBend(1), 24.0, "channel 1 is one more channel");
            expectEquals(bends.getBend(6), 2.0);
        }

        beginTest("As MPE, the sensitivity of channel 1 is for the wheel that bends every note, and another channel's is not followed");
        {
            PerformanceBends bends;
            bends.decode(wheel(1, up));
            sendDepth(bends, 1, 12);
            expectEquals(bends.getBend(1), 12.0);
            expectEquals(bends.getBend(9), 12.0);

            // The channels 2 to 16 are a clip's too, whose bends are written for 48 semitones whoever says what
            bends.decode(wheel(1, middle));
            bends.decode(wheel(3, up));
            bends.decode(wheel(5, up));
            bends.decode(wheel(16, down));
            expect(sendDepth(bends, 5, 24), "the controllers are taken all the same");
            expect(bends.decode(controller(5, 38, 50)));
            expectEquals(bends.getBend(5), 48.0, "the wheel of the channel that was told");
            expectEquals(bends.getBend(3), 48.0, "and of the others");
            expectEquals(bends.getBend(16), -48.0);
            bends.decode(wheel(1, up));
            expectEquals(bends.getBend(3), 60.0, "48 of its own and the 12 of channel 1");
            expectEquals(bends.getBend(1), 12.0);
        }

        beginTest("The data of another parameter is taken, and sets no depth");
        {
            PerformanceBends bends;
            bends.setMpe(false);
            bends.decode(wheel(5, up));
            expect(bends.decode(controller(5, 6, 12)), "no parameter was chosen");
            expect(bends.decode(controller(5, 38, 50)));
            expectEquals(bends.getBend(5), 2.0);

            // A non-registered parameter 0, which controllers 99 and 98 choose
            expect(bends.decode(controller(5, 99, 0)) && bends.decode(controller(5, 98, 0)));
            bends.decode(controller(5, 6, 12));
            expectEquals(bends.getBend(5), 2.0);

            // The registered parameter 6, with which an MPE controller says how many channels its zone has
            bends.decode(controller(5, 101, 0));
            bends.decode(controller(5, 100, 6));
            bends.decode(controller(5, 6, 4));
            expectEquals(bends.getBend(5), 2.0);

            // And no parameter, as a sender leaves it when it is done
            sendDepth(bends, 5, 12);
            bends.decode(controller(5, 101, 127));
            bends.decode(controller(5, 100, 127));
            bends.decode(controller(5, 6, 24));
            expectEquals(bends.getBend(5), 12.0);

            // A parameter is chosen a channel at a time
            bends.decode(wheel(6, up));
            bends.decode(controller(5, 101, 0));
            bends.decode(controller(5, 100, 0));
            bends.decode(controller(6, 6, 24));
            expectEquals(bends.getBend(6), 2.0);
        }

        beginTest("Changing the way the channels are read returns the depths to what that way starts with");
        {
            PerformanceBends bends;
            bends.setMpe(false);
            bends.decode(wheel(1, up));
            bends.decode(wheel(5, up));
            sendDepth(bends, 1, 12);
            sendDepth(bends, 5, 12);
            bends.setMpe(true);
            expectEquals(bends.getBend(1), 2.0);
            expectEquals(bends.getBend(5), 50.0, "48 of its own and the 2 of channel 1");
            sendDepth(bends, 1, 12);
            sendDepth(bends, 5, 12);
            bends.setMpe(false);
            expectEquals(bends.getBend(1), 2.0);
            expectEquals(bends.getBend(5), 2.0);
        }

        beginTest("As MPE a note's priority is the same on every channel; with every channel an ordinary one it is the channel's number");
        {
            for (int channel = 1; channel <= 16; ++channel) {
                expectEquals(performancePriority(true, channel), 64, "the middle of what controller 86 can set");
                expectEquals(performancePriority(false, channel), channel);
            }
        }
    }
};

static PerformanceBendsTests performanceBendsTests;

}  // namespace MoTool::uZX
