#include <JuceHeader.h>

#include <vector>

#include "SoundingNotesTestHelpers.h"

namespace MoTool::Tests {

using namespace SoundingNotes;

//==============================================================================
/** Which notes the chip plays when more sound than it has channels, on the track that Add > MIDI Clip makes.
    The instrument reads its MIDI as MPE there, where a note's MIDI channel is only where it landed: the
    engine deals a clip's notes their channels by the keys that came before. So every note has one priority,
    and of more than three the newest play. With MPE off a channel's number is its notes' priority, and
    controller 86 sets a channel's priority either way. Clips of two bars at 120 bpm and 44.1 kHz: a beat is
    half a second. See SoundingNotesTestHelpers.h for how the chip is read. */
class NotePriorityTests : public juce::UnitTest
{
public:
    NotePriorityTests() : juce::UnitTest("NotePriority", "MoTool") {}

    /** A song in playback, played by hand as from a keyboard: each message is a live one into the track, and
        the chip is read six blocks later, past the frame and the block that bring it. */
    struct Played
    {
        explicit Played(Song& s) : song(s) { song.play(); }
        ~Played() { song.stop(); }

        /** The keys the chip plays six blocks on. */
        String playOn() {
            for (int block = 0; block < 6; ++block)
                song.playBlock(states);
            return song.keysAt(states, states.back().time);
        }
        String send(const juce::MidiMessage& message) {
            song.track->injectLiveMidiMessage(message, {});
            return playOn();
        }
        String strike(int channel, int key) {
            return send(juce::MidiMessage::noteOn(channel, key, static_cast<juce::uint8>(100)));
        }
        String letGo(int channel, int key) { return send(juce::MidiMessage::noteOff(channel, key)); }

        Song& song;
        std::vector<ChipState> states;
    };

    // A song played by hand has a note at its clip's end that playback does not reach: in a debug build the
    // engine asserts when playback starts behind the last event of an MPE clip, as in an empty one
    // (tracktion_MPEStartTrimmer.h, reconstructExpression)

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];

        beginTest("A note struck over three that sound plays, and the oldest of them waits for its end");
        {
            Song song(engine, 120.0, 2);
            expect(song.isWhole());
            if (! song.isWhole())
                return;
            // Three short notes first. The engine gives a clip's note the MIDI channel its key had before, so
            // the late C4 gets the lowest channel of all, and the chord under it the highest
            const auto first = song.add(60, 0.0, 0.25);
            song.add(62, 0.5, 0.25);
            song.add(64, 1.0, 0.25);
            song.add(69, 2.0, 2.0);                    // A4 from 1 s, F4 and G4 after it, all to 2 s
            song.add(65, 2.25, 1.75);
            song.add(67, 2.5, 1.5);
            const auto late = song.add(60, 3.0, 0.5);  // C4 from 1.5 to 1.75 s
            // The chip's channels A, B and C in turn: a note that plays on keeps its channel
            const auto expectLateNote = [&](const std::vector<ChipState>& states, const String& when) {
                expectEquals(song.channelsAt(states, 1.45), String("69 65 67"), "the three before it, " + when);
                expectEquals(song.channelsAt(states, 1.65), String("60 65 67"), "C4 for A4, the oldest, " + when);
                expectEquals(song.channelsAt(states, 1.9), String("69 65 67"), "A4 again, where C4 was, " + when);
                const auto report = song.check(states);
                expect(report.find(late) != nullptr && report.find(late)->sounds, "C4 from its start, " + when);
                expectEquals(report.describeFaults(), String(), when);
            };
            expectLateNote(song.playFromTop(), "from the top");
            expectLateNote(song.playFromTop(), "after Stop and Play");
            expectLateNote(song.playReopenedFromTop(), "in the project saved and opened again");

            // A note deleted elsewhere deals the clip's notes other channels
            song.remove(first);
            song.settle();
            expectLateNote(song.playFromTop(), "with the first C4 deleted");
        }

        beginTest("Of a chord of four the lowest note waits, whatever order it was drawn in and whatever is added to the clip");
        {
            // The engine sorts a clip's notes by their start alone, and its sort leaves the notes of one start
            // in another order from 17 notes on. Before the instrument put the notes of one time in the order
            // of their keys, a note added anywhere changed which note of the chord was silent
            Song song(engine, 120.0, 2);
            for (const int key : {67, 48, 64, 60})
                song.add(key, 4.0, 2.0);  // 2 to 3 s
            expectEquals(song.keysAt(song.playFromTop(), 2.5), String("60 64 67"), "the chord alone, drawn top note first");
            for (int extra = 0; extra < 20; ++extra) {
                song.add(36 + extra % 10, 0.25 * (extra % 14), 0.125);  // short notes in the first two seconds
                if (extra < 10)
                    continue;
                expectEquals(song.keysAt(song.playFromTop(), 2.5),
                             String("60 64 67"),
                             "with " + String(5 + extra) + " notes in the clip");
            }
            expectEquals(song.keysAt(song.playReopenedFromTop(), 2.5), String("60 64 67"), "saved and opened again");
        }

        beginTest("Two notes of one pitch on each other are two voices, and a note struck after them plays");
        {
            Song song(engine, 120.0, 2);
            song.add(57, 0.0, 0.25);                     // A3, early in the clip
            song.add(60, 1.0, 3.0);                      // C4 from 0.5 to 2 s
            song.add(64, 1.25, 2.75);                    // E4
            const auto second = song.add(60, 5.0, 3.0);  // another C4, after the first
            const auto a3 = song.add(57, 2.0, 1.0);      // A3 again, from 1 to 1.5 s
            song.move({second}, -4.0, 0);                // onto the first C4, beat for beat: drawn as one note
            song.settle();
            const auto states = song.playFromTop();
            expectEquals(song.keysAt(states, 0.9), String("60 60 64"), "a chip channel for each C4");
            expectEquals(song.keysAt(states, 1.25), String("57 60 64"), "A3 in place of one of them: every key drawn");
            expectEquals(song.keysAt(states, 1.75), String("60 60 64"));
            expect(song.check(states).find(a3)->sounds, "A3 from its start");
        }

        beginTest("With a release time, a note struck where a chord of three is let go plays at once");
        {
            Song song(engine, 120.0, 2);
            song.instrument->instrument.oscParams.ampRelease.setStoredValue(0.5f);
            song.settle();
            song.add(60, 0.0, 0.25);
            for (const int key : {64, 67, 71})
                song.add(key, 1.0, 1.0);                // from 0.5 to 1 s, and half a second of release after
            const auto after = song.add(60, 2.0, 0.5);  // C4 from 1 s
            const auto states = song.playFromTop();
            expect(song.check(states).find(after)->sounds, "C4 from its start");
            const auto keys = StringArray::fromTokens(song.keysAt(states, 1.1), false);
            expect(keys.size() == 3 && keys[0] == "60", "C4 and two of the chord's tails: " + keys.joinIntoString(" "));
        }

        beginTest("With a release time, a held note outranks the notes that were let go and fade");
        {
            Song song(engine, 120.0, 4);
            song.instrument->instrument.oscParams.ampRelease.setStoredValue(1.0f);
            song.settle();
            // A bass held under two notes that fade from 1 s, and a note struck at 1.25 s
            song.add(48, 0.0, 3.0);
            song.add(64, 1.0, 1.0);
            song.add(67, 1.5, 0.5);
            const auto struck = song.add(71, 2.5, 0.5);
            // A chord of four from 4 s, the last of them let go at 5 s
            song.add(60, 8.0, 4.0);
            song.add(64, 8.5, 3.5);
            song.add(67, 9.0, 3.0);
            song.add(72, 9.5, 0.5);
            const auto states = song.playFromTop();
            expectEquals(song.keysAt(states, 1.1), String("48 64 67"));
            expectEquals(song.keysAt(states, 1.35), String("48 67 71"), "the older fading note waits, not the bass");
            expect(song.check(states).find(struck)->sounds, "the note struck is heard from its start");
            expectEquals(song.keysAt(states, 4.9), String("64 67 72"), "the oldest of four held notes waits");
            expectEquals(song.keysAt(states, 5.2), String("60 64 67"), "and plays once the newest is let go and fades");
        }

        beginTest("With decay and no sustain, a note struck while three held notes have faded plays");
        {
            Song song(engine, 120.0, 2);
            song.instrument->instrument.oscParams.ampDecay.setStoredValue(0.3f);
            song.instrument->instrument.oscParams.ampSustain.setStoredValue(0.0f);
            song.settle();
            song.add(60, 0.0, 0.25);
            song.add(64, 0.5, 7.0);  // held to 3.75 s, and faded by 0.8 s
            song.add(67, 0.75, 6.75);
            song.add(71, 1.0, 6.5);
            song.add(60, 4.0, 1.0);  // C4 from 2 to 2.5 s
            const auto states = song.playFromTop();
            expectEquals(song.keysAt(states, 1.9), String(), "the three have faded");
            expectEquals(song.keysAt(states, 2.1), String("60"));
            expectEquals(song.check(states).describeFaults(), String());
        }

        beginTest("A click on a note and a keyboard's key on channel 1 are heard over three notes of a clip, and end");
        {
            Song song(engine, 120.0, 2);
            song.add(60, 0.0, 8.0);
            song.add(64, 0.25, 7.75);
            song.add(67, 0.5, 7.5);
            Played played(song);
            song.playTo(1.0, played.states);
            expectEquals(played.playOn(), String("60 64 67"));

            song.audition.play(*song.track, NoteAudition::getLiveChannel(), 84, 100);
            expectEquals(played.playOn(), String("64 67 84"), "the click, in the place of the oldest note");
            song.audition.stop();
            expectEquals(played.playOn(), String("60 64 67"), "and the three again when the button is let go");

            expectEquals(played.strike(1, 86), String("64 67 86"), "a key of the keyboard");
            expectEquals(played.letGo(1, 86), String("60 64 67"));
        }

        beginTest("A key struck below the notes that sound is the newest all the same");
        {
            // Only the notes of one time are put in the order of their keys, and each block starts a new time:
            // a key of a keyboard and a click always come at a block's start
            Song song(engine, 120.0, 2);
            song.add(48, 7.5, 0.25);  // not reached
            {
                Played played(song);
                played.strike(1, 72);
                played.strike(1, 67);
                expectEquals(played.strike(1, 64), String("64 67 72"));
                expectEquals(played.strike(1, 60), String("60 64 67"), "four keys downwards: the first and highest waits");
                for (const int key : {60, 64, 67, 72})
                    played.letGo(1, key);
            }
            Song clip(engine, 120.0, 2);
            for (const int key : {60, 64, 67})
                clip.add(key, 0.0, 8.0);
            Played played(clip);
            clip.playTo(1.0, played.states);
            clip.audition.play(*clip.track, NoteAudition::getLiveChannel(), 48, 100);
            expectEquals(played.playOn(), String("48 64 67"), "a click on a note under the clip's chord");
            clip.audition.stop();
            expectEquals(played.playOn(), String("60 64 67"));
        }

        beginTest("Where playback starts or a loop turns inside more than three notes, the highest play");
        {
            // What the engine leaves of the rule there: it strikes the notes that sound at that place at one
            // time, a hair after a note that starts right there. With the fix in its fork (docs/TODO.md,
            // Tracktion fork) both clips play as from the top, and the expectations change to that.
            // C4 is the newest of four, but the lowest
            Song four(engine, 120.0, 2);
            four.add(69, 2.0, 4.0);
            four.add(65, 2.25, 3.75);
            four.add(67, 2.5, 3.5);
            four.add(60, 3.0, 3.0);
            expectEquals(four.keysAt(four.playFromTop(), 2.2), String("60 65 67"), "from the top, the newest");
            std::vector<ChipState> states;
            four.play(2.0);
            four.playTo(2.3, states);
            four.stop();
            expectEquals(four.keysAt(states, 2.2), String("65 67 69"), "from beat 4, the highest");
            const tracktion::TimeRange loop {tracktion::TimePosition::fromSeconds(2.0), tracktion::TimePosition::fromSeconds(3.0)};
            auto looped = four.playLooped(loop, 1.0);
            four.playToPass(looped, 3);
            four.stop();
            expect(looped.passes.size() >= 3, "playback goes round the loop");
            if (looped.passes.size() < 3)
                return;
            expectEquals(four.keysAt(looped.passes[0], 2.2), String("60 65 67"), "rolling in from before the loop");
            expectEquals(four.keysAt(looped.passes[1], 2.2), String("65 67 69"), "and once the loop has turned");

            // C5 starts right where playback does, on a frame of the instrument, over three that sound: it is
            // heard for that frame, and then waits
            Song over(engine, 120.0, 2);
            for (const int key : {52, 55, 59})
                over.add(key, 0.0, 8.0);
            over.add(72, 4.0, 1.0);
            expectEquals(over.keysAt(over.playFromTop(), 2.2), String("55 59 72"), "from the top, C5 and two others");
            states.clear();
            over.play(2.0);
            over.playTo(2.3, states);
            over.stop();
            expectEquals(over.keysAt(states, 2.0001), String("72"), "from beat 4, C5 in its first frame");
            expectEquals(over.keysAt(states, 2.04), String("52 55 59"), "and the three older in the next");
            expectEquals(over.keysAt(states, 2.2), String("52 55 59"));
        }

        beginTest("Controller 86 on a channel still sets its notes' priority, over and under the others'");
        {
            Song song(engine, 120.0, 2);
            song.add(48, 7.5, 0.25);  // not reached: the notes are played by hand, a channel each
            Played played(song);
            played.send(juce::MidiMessage::controllerEvent(5, 86, 127));
            played.strike(5, 60);
            played.strike(6, 64);
            played.strike(7, 67);
            expectEquals(played.strike(8, 72), String("60 67 72"), "the note of priority 127 stays, though the oldest");
            played.send(juce::MidiMessage::controllerEvent(9, 86, 20));
            expectEquals(played.strike(9, 76), String("60 67 72"), "and one of priority 20 waits, though the newest");
            expectEquals(played.letGo(8, 72), String("60 64 67"), "for the notes without a priority of their own");
            expectEquals(played.letGo(7, 67), String("60 64 76"), "until the chip has a channel free");
        }

        beginTest("With MPE off, the higher channel plays first, and of one channel's notes the newest");
        {
            Song song(engine, 120.0, 2);
            song.instrument->instrument.staticParams.mpe.setStoredValue(false);
            song.add(48, 7.5, 0.25);  // not reached
            song.settle();
            Played played(song);
            played.strike(1, 60);
            played.strike(1, 64);
            played.strike(1, 67);
            expectEquals(played.strike(1, 72), String("64 67 72"), "of four notes on one channel, the newest three");
            for (const int key : {60, 64, 67})
                played.letGo(1, key);
            expectEquals(played.letGo(1, 72), String());

            played.strike(3, 60);
            played.strike(3, 64);
            played.strike(3, 67);
            expectEquals(played.strike(5, 72), String("64 67 72"), "a note of channel 5 over three of channel 3");
            expectEquals(played.strike(3, 76), String("67 72 76"), "it stays under a newer note of channel 3");
            played.strike(5, 79);
            expectEquals(played.strike(5, 81), String("72 79 81"), "three of channel 5");
            expectEquals(played.strike(3, 84), String("72 79 81"), "and a note of channel 3 waits, though the newest");
        }
    }
};

static NotePriorityTests notePriorityTests;

}  // namespace MoTool::Tests
