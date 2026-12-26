#include <JuceHeader.h>

#include "SoundingNotesTestHelpers.h"

namespace MoTool::Tests {

using namespace SoundingNotes;

/** What the chip plays of a MIDI clip's notes, on the track that Add > MIDI Clip makes, and that the harness
    of these tests tells a note that sounds from one that does not. Clips of two bars, played at 120 bpm and
    44.1 kHz: a beat is half a second. */
class SoundingNotesTests : public juce::UnitTest
{
public:
    SoundingNotesTests() : juce::UnitTest("SoundingNotes", "MoTool") {}

    /** A scale up from C4, a note on each beat, half a beat long. */
    static std::vector<juce::ValueTree> addMelody(Song& song) {
        std::vector<juce::ValueTree> notes;
        int beat = 0;
        for (const int key : {60, 62, 64, 65, 67, 69, 71, 72})
            notes.push_back(song.add(key, beat++, 0.5));
        return notes;
    }

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];
        const String none;

        beginTest("A plain melody sounds note for note, each from the audio block its start is in");
        {
            Song song(engine, 120.0, 2);
            expect(song.isWhole());
            if (! song.isWhole())
                return;
            expectEquals(engine.getDeviceManager().getSampleRate(), 44100.0);
            expect(song.clip->getMPEMode(), "as Add > MIDI Clip makes it");
            const auto melody = addMelody(song);

            const auto states = song.playFromTop();
            const auto report = song.check(states);
            expectEquals(static_cast<int>(report.notes.size()), 8);
            expectEquals(report.describeFaults(), none);
            for (size_t i = 1; i < melody.size(); ++i)
                expect(report.find(melody[i])->period != report.find(melody[i - 1])->period, "a period for each key");

            // The harness's clock. E4 starts at 1 s, on a frame of the instrument, in the block that ends at
            // sample 44544: the reading after that block is the first to have it
            const auto& e4 = *report.find(melody[2]);
            expectWithinAbsoluteError(e4.start, 1.0, 1.0e-9);
            expectWithinAbsoluteError(e4.firstHeard, 44544.0 / 44100.0, 1.0e-6);
            expect(std::ranges::none_of(states, [&](const ChipState& state) {
                return state.time < e4.firstHeard - 1.0e-6 && state.plays(e4.period);
            }), "and no reading before it");
        }

        beginTest("A muted track is silent note for note, and a tone that no note explains is a stray");
        {
            Song song(engine, 120.0, 2);
            const auto melody = addMelody(song);
            song.track->setMute(true);
            auto report = song.hear();
            expectEquals(static_cast<int>(report.getSilent().size()), 8, "muted");
            expect(report.find(melody[3])->firstHeard < 0.0, "for all of its length");
            expect(report.strays.empty());
            song.track->setMute(false);
            expectEquals(song.hear().describeFaults(), none, "and back");

            // A key held on a keyboard from 0.3 s, between the first two notes, to the end
            const int held = 84;
            std::vector<ChipState> states;
            song.play();
            song.playTo(0.3, states);
            song.track->injectLiveMidiMessage(juce::MidiMessage::noteOn(1, held, static_cast<juce::uint8>(100)), {});
            song.playTo(song.getClipEnd() + 0.1, states);
            song.track->injectLiveMidiMessage(juce::MidiMessage::noteOff(1, held), {});
            song.stop();
            report = song.check(states);
            expect(report.getSilent().empty(), "the melody sounds beside it");
            expectEquals(static_cast<int>(report.strays.size()), 1);
            if (report.strays.size() == 1) {
                expectEquals(report.strays[0].period, song.periodOf(held));
                expectWithinAbsoluteError(report.strays[0].from, 0.3, 0.05);
                expectWithinAbsoluteError(report.strays[0].to, states.back().time, 1.0e-6);
            }

            // A note taken out of the tune: the others sound, and no tone is left over
            song.remove(melody[3]);
            report = song.hear();
            expectEquals(static_cast<int>(report.notes.size()), 7);
            expectEquals(report.describeFaults(), none);
        }

        beginTest("Notes that ended before playback started excuse no silent note");
        {
            // Four short notes in the first bar and one that sounds at 2 s, where playback starts, against a
            // chip that plays nothing: no more than three sound there, so the one note is a fault
            Song song(engine, 120.0, 2);
            for (int i = 0; i < 4; ++i)
                song.add(60 + i, i, 0.5);
            song.add(72, 3.5, 2.0);
            std::vector<ChipState> silence;
            for (int i = 1; i <= 40; ++i) {
                silence.emplace_back();
                silence.back().time = 2.0 + 0.01 * i;
            }
            const auto report = song.check(silence, -1.0, 2.0);
            expect(report.describeFaults().startsWith("key 72 "), report.describeFaults());
            expectEquals(static_cast<int>(report.getSilent().size()), 1, "and none that ended before is asked");
        }

        beginTest("Of four notes held at once the chip plays three: the one struck last, and two of the chord under it");
        {
            // Which note of the chord gives way, where the three start at once, is the order they reach the
            // mixer in, and not asked here
            Song song(engine, 120.0, 2);
            std::vector<int> chord, four;
            for (const int key : {65, 67, 69}) {
                song.add(key, 2.0, 2.0);  // 1 to 2 s
                chord.push_back(song.periodOf(key));
            }
            song.add(60, 3.0, 0.5);  // 1.5 to 1.75 s, inside the chord
            four = chord;
            four.push_back(song.periodOf(60));
            std::ranges::sort(chord);
            std::ranges::sort(four);

            // A tenth of a second after each change: past the frame and the block that bring it
            int readings[3] {}, wrong = 0;
            const auto take = [&](int part, bool right) {
                ++readings[part];
                wrong += right ? 0 : 1;
            };
            for (const auto& state : song.playFromTop()) {
                auto played = state.getPeriods();
                std::ranges::sort(played);
                if (state.time > 1.1 && state.time <= 1.5)
                    take(0, played == chord);
                else if (state.time > 1.6 && state.time <= 1.75)
                    take(1, played.size() == 3 && std::ranges::includes(four, played) && state.plays(song.periodOf(60)));
                else if (state.time > 1.85 && state.time <= 2.0)
                    take(2, played == chord);
            }
            expect(readings[0] > 10 && readings[1] > 10 && readings[2] > 10, "readings of each part");
            expectEquals(wrong, 0, "readings with other tones than the chord, C4 with two of its notes, and the chord again");
        }
    }
};

static SoundingNotesTests soundingNotesTests;

}  // namespace MoTool::Tests
