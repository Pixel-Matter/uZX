#include <JuceHeader.h>

#include <vector>

#include "SoundingNotesTestHelpers.h"

namespace MoTool::Tests {

using namespace SoundingNotes;

//==============================================================================
/** No note of a MIDI clip is silent and none sounds on because of where one of its messages falls in an audio
    block, or where a live message comes in the block's buffer (fitToBlock in MidiEffect.h). Each case is one
    that left a note silent or sounding on: notes on the note editor's grid, played through the devices of
    Add > MIDI Clip in blocks of 512 samples, and edits as the editor writes them. See
    SoundingNotesTestHelpers.h for how a note is found to sound. */
class SilentNotesTests : public juce::UnitTest
{
public:
    SilentNotesTests() : juce::UnitTest("SilentNotes", "MoTool") {}

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];

        beginTest("A note that starts where an audio block ends sounds");
        {
            // 48 kHz, 125 bpm: a beat is 45 blocks, so a note on a beat starts where a block ends, and by the
            // rounding of its time some start a hair before that: in the last half sample of the block before
            {
                Device device(engine, 48000.0);
                expect(device.isAt(48000.0), "the device is at 48 kHz");
                if (! device.isAt(48000.0))
                    return;
                Song song(engine, 125.0);
                for (int i = 0; i < 64; ++i)
                    song.addOnGrid(48 + i % 13, 6 * i, 6);  // sixteenths all along
                const auto report = song.hear();
                expectEquals(report.describeFaults(), String());
                expectEquals(report.describeLate(), String(), "the notes not heard from their first frame");

                // Which of those start a hair before the block's end is the rounding's to say, on this machine.
                // A note on each beat from 0.3 of a sample before it does so on every one
                Song before(engine, 125.0);
                const double samplesInBeat = 45.0 * 512.0;
                for (int beat = 1; beat < 16; ++beat)
                    before.add(48 + beat % 13, beat - 0.3 / samplesInBeat, 0.25);
                const auto reportBefore = before.hear();
                expectEquals(static_cast<int>(reportBefore.notes.size()), 15);
                expectEquals(reportBefore.describeFaults(), String(), "0.3 of a sample before the block's end");
                expectEquals(reportBefore.describeLate(), String(), "and from their first frame");
            }
            expectEquals(engine.getDeviceManager().getSampleRate(), 44100.0, "and at 44.1 kHz again for what follows");
        }

        beginTest("A note that ends where an audio block ends is ended, and the chord after it is whole");
        {
            // 44.1 kHz, 125 bpm. The engine ends a clip's note 0.1 ms before its end: the third sixteenth at
            // sample 15871.59, and a block ends at 15872. A note that sounds on holds a chip channel, and the
            // chord has three notes
            Song song(engine, 125.0, 2);
            song.addOnGrid(48, 0, 6);
            song.addOnGrid(52, 6, 6);
            song.addOnGrid(55, 12, 6);
            for (const int key : {48, 52, 60})
                song.addOnGrid(key, 96, 48);
            expectEquals(song.hear().describeFaults(), String());
        }

        // A write in playback ends the clip's notes that sound by notes-off sent to its track (EndEditedNotes).
        // They reach the instrument as live messages: with the time of the block's start, behind the clip's
        // own messages of that block. Two bars at 120 bpm in a loop; A4 sounds at the write, and B4 starts
        // 464 samples into the block the notes-off come in, the one from sample 34816
        const double blockOfWrite = 34816.0 / 44100.0;
        struct Written
        {
            juce::ValueTree a4, b4;
            Song::Looped looped;
            double time = 0.0;
        };
        const auto checkAfterWrite = [this](Song& song, const Written& written) {
            expect(written.looped.passes.size() >= 4, "playback goes round the loop");
            if (written.looped.passes.size() < 4)
                return;
            const auto& passOfWrite = written.looped.passes[0];
            // A frame of the instrument and two blocks on, the notes-off have reached the chip
            const double ended = written.time + 1.0 / uZX::noteFrameRate + 2.0 * song.getBlockSeconds();
            int soundsOn = 0;
            for (const auto& state : passOfWrite)
                if (state.time > ended && state.plays(song.periodOf(69)))
                    ++soundsOn;
            expectEquals(soundsOn, 0, "the readings of A4 after the write, in the pass of the write");
            expect(song.check(passOfWrite).find(written.b4)->sounds, "the note that starts in the block of the write");
            expectEquals(song.check(passOfWrite, written.time).describeFaults(), String(), "the rest of that pass");
            for (const size_t pass : {size_t(1), size_t(2)})
                expectEquals(song.check(written.looped.passes[pass]).describeFaults(),
                             String(),
                             "pass " + String(static_cast<int>(pass)) + " after the write");
        };

        beginTest("A note dragged to behind the playhead in a loop: nothing sounds on, and every note sounds after");
        {
            Song song(engine, 120.0, 2);
            Written written;
            song.addOnGrid(60, 0, 5);
            written.a4 = song.addOnGrid(69, 25, 100);  // 0.5 to 2.5 s
            written.b4 = song.addOnGrid(71, 40, 5);    // from 0.8 s
            for (const int key : {60, 74, 76})
                song.addOnGrid(key, 150, 25);
            const auto e4 = song.addOnGrid(64, 190, 5);  // from 3.8 s
            // Played once before the loop: the engine loses the live messages a track's first playback graph
            // has not played when a write replaces it (docs/TODO.md, Tracktion fork), as the end of the click
            expectEquals(song.hear().describeFaults(), String(), "before the drag");
            written.looped = song.playLooped();
            // The press on the note sounds it, and the button is let go where the note is dropped
            song.playToTime(written.looped, blockOfWrite - 8.0 * song.getBlockSeconds() - 1.0e-6);
            song.audition.play(*song.track, NoteAudition::getLiveChannel(), 64, 100);
            song.playToTime(written.looped, blockOfWrite - 1.0e-6);
            song.audition.stop();
            song.move({e4}, -7.0, 0);  // to 0.3 s
            song.settle();
            written.time = written.looped.lastTime;
            song.playToPass(written.looped, 4);
            song.stop();
            checkAfterWrite(song, written);
        }

        beginTest("A note deleted behind the playhead in a loop: nothing sounds on, and every note sounds after");
        {
            Song song(engine, 120.0, 2);
            Written written;
            song.addOnGrid(60, 0, 5);
            const auto e4 = song.addOnGrid(64, 15, 5);  // from 0.3 s
            written.a4 = song.addOnGrid(69, 25, 100);
            written.b4 = song.addOnGrid(71, 40, 5);
            for (const int key : {60, 74, 76})
                song.addOnGrid(key, 150, 25);
            written.looped = song.playLooped();
            song.playToTime(written.looped, blockOfWrite - 1.0e-6);
            song.remove(e4);
            song.settle();
            written.time = written.looped.lastTime;
            song.playToPass(written.looped, 4);
            song.stop();
            checkAfterWrite(song, written);
        }

        beginTest("A click on a note in playback sounds and ends, whatever the clip plays in that block");
        {
            // The key of a click is a live message too, and so is its end. Notes all along the grid, so many
            // blocks have a message of the clip
            Song song(engine);
            for (int i = 0; i < 80; ++i)
                song.addOnGrid(48 + i % 12, 5 * i, 5);
            const int tried = 84;
            int silent = 0, soundingOn = 0;
            std::vector<ChipState> states;
            song.play();
            song.playTo(0.3, states);
            for (int click = 0; click < 40; ++click) {
                song.audition.play(*song.track, NoteAudition::getLiveChannel(), tried, 100);
                for (int block = 0; block < 6; ++block)
                    song.playBlock(states);
                silent += states.back().plays(song.periodOf(tried)) ? 0 : 1;
                song.audition.stop();
                for (int block = 0; block < 6; ++block)
                    song.playBlock(states);
                soundingOn += states.back().plays(song.periodOf(tried)) ? 1 : 0;
            }
            song.stop();
            expectEquals(silent, 0, "of 40 clicks, those that gave no sound");
            expectEquals(soundingOn, 0, "of 40 clicks, those whose note sounded after the button was let go");
        }

        beginTest("Every pass of a loop that is not a whole number of audio blocks plays every note, and no other");
        {
            // Two bars at 120 bpm and 44.1 kHz are 344.53 blocks: the blocks lie elsewhere over the notes on
            // every pass, so each pass has other messages at the end of a block
            Song song(engine, 120.0, 2);
            for (int i = 0; i < 40; ++i)
                song.addOnGrid(48 + i % 13, 5 * i, 5);
            auto looped = song.playLooped();
            song.playToPass(looped, 5);
            song.stop();
            expect(looped.passes.size() >= 5, "playback goes round the loop");
            for (size_t pass = 0; pass < 4 && pass < looped.passes.size(); ++pass)
                expectEquals(song.check(looped.passes[pass]).describeFaults(),
                             String(),
                             "pass " + String(static_cast<int>(pass)));
        }

        beginTest("A note that sounds where the loop turns is ended there");
        {
            // The engine ends such a note 0.01 ms before the loop's end: in the last half sample of the block
            // that the loop's end cuts. A4 from 0.5 to 1.5 s, the loop from 0 to 1 s
            Song song(engine, 120.0, 2);
            song.addOnGrid(69, 25, 50);
            auto looped = song.playLooped({tracktion::TimePosition(), tracktion::TimePosition::fromSeconds(1.0)});
            song.playToPass(looped, 4);
            song.stop();
            expect(looped.passes.size() >= 4, "playback goes round the loop");
            const auto playsAt = [&](size_t pass, double time) {
                for (const auto& state : looped.passes[pass])
                    if (state.time >= time)
                        return state.plays(song.periodOf(69));
                return false;
            };
            for (size_t pass = 0; pass < 3 && pass < looped.passes.size(); ++pass) {
                expect(! playsAt(pass, 0.25), "silent before its start, in pass " + String(static_cast<int>(pass)));
                expect(playsAt(pass, 0.75), "and sounding after it");
            }
        }

        beginTest("Playback started inside a note, where another starts: both sound, and on every pass of a loop from there");
        {
            // The engine strikes the notes that sound where playback starts a hair into the first block, behind
            // the note that starts there (tracktion::MidiNodeHelpers, createMessagesForTime), and again where a
            // loop turns. C4 over two bars, E4 from beat 4, which is 2 s
            Song song(engine, 120.0, 2);
            song.add(60, 0.0, 8.0);
            song.add(64, 4.0, 2.0);
            std::vector<ChipState> states;
            song.play(2.0);
            song.playTo(2.6, states);
            song.stop();
            expectEquals(song.check(states, -1.0, 2.0).describeFaults(), String(), "played from beat 4");
            expectEquals(song.keysAt(states, 2.1), String("60 64"), "the chip at 2.1 s, played from beat 4");

            auto looped = song.playLooped({tracktion::TimePosition::fromSeconds(2.0), tracktion::TimePosition::fromSeconds(3.0)});
            song.playToPass(looped, 4);
            song.stop();
            expect(looped.passes.size() >= 4, "playback goes round the loop");
            for (size_t pass = 0; pass < 3 && pass < looped.passes.size(); ++pass)
                expectEquals(song.keysAt(looped.passes[pass], 2.1),
                             String("60 64"),
                             "the chip at 2.1 s, in pass " + String(static_cast<int>(pass)) + " of a loop from beat 4");
        }

        beginTest("Sixteenths at 48 kHz and 125 bpm sound in audio blocks of 256, 1024 and 2048 samples");
        {
            // A sixteenth is 5760 samples: every second one starts where a block of 256 ends, every eighth
            // where one of 1024 does, every sixteenth where one of 2048 does
            for (const int blockSize : {256, 1024, 2048}) {
                Device device(engine, 48000.0, blockSize);
                expect(device.isAt(48000.0, blockSize), "the device has blocks of " + String(blockSize));
                if (! device.isAt(48000.0, blockSize))
                    return;
                Song song(engine, 125.0);
                for (int i = 0; i < 64; ++i)
                    song.addOnGrid(48 + i % 13, 6 * i, 6);
                const auto report = song.hear();
                expectEquals(report.describeFaults(), String(), "blocks of " + String(blockSize));
                expectEquals(report.describeLate(), String(), "late notes in blocks of " + String(blockSize));
            }
            expectEquals(engine.getDeviceManager().getBlockSize(), 512, "and blocks of 512 again for what follows");
            expectEquals(engine.getDeviceManager().getSampleRate(), 44100.0, "at 44.1 kHz");
        }

        beginTest("An automated instrument in audio blocks longer than its frame plays each note in its own frames");
        {
            // The engine plays a plugin with an automated parameter in parts of 128 samples at this rate, and the MIDI out
            // of each part has times from that part's start. A frame of the instrument then reached MIDI to
            // PSG up to a block early, and of two frames in one block of 1024 the second first: a note of one
            // frame ended before it started, and sounded on. Our MIDI effects are played in whole blocks
            // (playMidiEffectsInWholeBlocks)
            {
                Device device(engine, 44100.0, 1024);
                expect(device.isAt(44100.0, 1024), "the device has blocks of 1024");
                if (! device.isAt(44100.0, 1024))
                    return;
                Song song(engine, 120.0, 2);
                auto level = song.instrument->getAutomatableParameterByID("ampLevel");
                expect(level != nullptr, "the instrument's level can be automated");
                if (level == nullptr)
                    return;
                level->getCurve().addPoint(tracktion::TimePosition(), 100.0f, 0.0f, nullptr);
                level->getCurve().addPoint(tracktion::TimePosition::fromSeconds(4.0), 50.0f, 0.0f, nullptr);
                song.settle();
                expect(song.instrument->isAutomationNeeded(), "the instrument follows a curve");

                // Notes of one frame, shorter than a block: told from a recording of the chip's frames
                for (int i = 0; i < 40; ++i)
                    song.addOnGrid(48 + i % 13, 5 * i, 1);
                const auto frames = Song::readFrames(song.recordFromTop());
                expectEquals(song.check(frames).describeFaults(), String());
                expectEquals(song.describeWrongFrames(frames), String());

                // And the notes follow the curve: the last is quieter than the first
                const auto levelIn = [&](size_t frame) {
                    return frame < frames.size() ? *std::ranges::max_element(frames[frame].volume) : -1;
                };
                expect(levelIn(0) > levelIn(195) && levelIn(195) > 0,
                       "levels " + String(levelIn(0)) + " and " + String(levelIn(195)));
            }
            expectEquals(engine.getDeviceManager().getBlockSize(), 512, "and blocks of 512 again for what follows");
        }

        beginTest("Recorded without the instrument, a note that starts where an audio block ends is in its own frame");
        {
            // As Render to PSG records a clip that plays straight into MIDI to PSG. 48 kHz and 125 bpm again: a
            // note that starts in a block's last half sample is put on its last sample, a sample before the
            // frame it starts, and was recorded in the frame before
            {
                Device device(engine, 48000.0);
                expect(device.isAt(48000.0), "the device is at 48 kHz");
                if (! device.isAt(48000.0))
                    return;
                Song song(engine, 125.0);
                song.removeInstrument();
                for (int i = 0; i < 64; ++i)
                    song.addOnGrid(48 + i % 13, 6 * i, 6);
                const auto frames = Song::readFrames(song.recordFromTop());
                expectEquals(song.check(frames).describeFaults(), String());
                // The engine ends a clip's note 0.1 ms early, so the frame before its end already has it silent
                expectEquals(song.describeWrongFrames(frames, 1), String(), "from its own frame to the last but one");
            }
            expectEquals(engine.getDeviceManager().getSampleRate(), 44100.0, "and at 44.1 kHz again for what follows");
        }

        beginTest("A musician's loop of 112.5 audio blocks, played from where it was saved: every note from its first frame, on every pass");
        {
            // The project that came with "the last note of the loop sounds on one pass and not on the next, and
            // the same after reopening": its 13 notes, tempo, loop, patch and the place playback starts from,
            // as its file has them.
            //
            // 100 bpm and a loop of two beats, 1.2 s: at 48 kHz that is 57600 samples, 112.5 blocks of 512, so
            // the blocks lie half a block elsewhere on every second pass. Playback from 1.086666666666667 s
            // begins at sample 52160, 448 past a block's edge, and on every second pass a block ends at sample
            // 43200, where the last note starts: G4 on beat 1.5, at the double just below 0.9 s. The engine
            // hands its start to the block that ends there, a hair before the block's end. From the loop's
            // start no block ends there.
            //
            // Playback starts behind the clip's last event, where a debug build of the engine asserts, once
            // for each channel it looks for sounding notes on (tracktion_MPEStartTrimmer.h:31; docs/TODO.md,
            // Tracktion fork). The project is played as it is, so the test's output has those lines.
            {
                Device device(engine, 48000.0);
                expect(device.isAt(48000.0), "the device is at 48 kHz");
                if (! device.isAt(48000.0))
                    return;
                Song song(engine, 100.0);
                // Decay to 58.7 % in 0.16 s, and a release of 0.2 s: a note's tone sounds on after its end
                auto& patch = song.instrument->instrument.oscParams;
                patch.ampDecay.setStoredValue(0.1599999964237213f);
                patch.ampSustain.setStoredValue(58.67656326293945f);
                patch.ampRelease.setStoredValue(0.199999988079071f);
                song.settle();

                // A melody of four, and a chord of three after each of the first three
                struct SavedNote
                {
                    int key;
                    double beat, length;
                    int velocity;
                };
                const SavedNote saved[] = {
                    {60, 0.0, 0.1333333333333333, 100},
                    {62, 0.5, 0.1333333333333333, 102},
                    {64, 1.0, 0.1333333333333333, 100},
                    {67, 1.5, 0.1333333333333334, 100},  // the last note in the loop
                    {48, 1.266666666666667, 0.03333333333333321, 65},
                    {52, 1.266666666666667, 0.03333333333333321, 65},
                    {55, 1.266666666666667, 0.03333333333333321, 65},
                    {48, 0.7666666666666667, 0.03333333333333333, 53},
                    {52, 0.7666666666666667, 0.03333333333333333, 52},
                    {55, 0.7666666666666667, 0.03333333333333333, 54},
                    {48, 0.2666666666666667, 0.03333333333333333, 56},
                    {52, 0.2666666666666667, 0.03333333333333333, 54},
                    {55, 0.2666666666666667, 0.03333333333333333, 45},
                };
                for (const auto& note : saved)
                    NoteEdits::addNote(*song.clip, note.key, at(note.beat), beats(note.length), note.velocity, song.undo());
                expectEquals(song.clip->getSequence().getNotes().size(), 13);

                const double savedAt = 1.086666666666667, lastStart = 0.9;
                const size_t wholePasses = 8;
                auto looped = song.playLooped({tracktion::TimePosition(), tracktion::TimePosition::fromSeconds(1.2)}, savedAt);
                song.playToPass(looped, wholePasses + 2);  // the pass playback began in, the whole ones, the start of one more
                song.stop();
                expect(looped.passes.size() >= wholePasses + 2, "playback goes round the loop");
                if (looped.passes.size() < wholePasses + 2)
                    return;

                StringArray edgePasses;
                for (size_t pass = 1; pass <= wholePasses; ++pass) {
                    const auto& states = looped.passes[pass];
                    const String passName = "pass " + String(static_cast<int>(pass));
                    if (std::ranges::any_of(states, [&](const ChipState& s) { return std::abs(s.time - lastStart) < 1.0e-9; }))
                        edgePasses.add(String(static_cast<int>(pass)));

                    // A block is shorter than a frame, so the first reading of the chip after a note's first
                    // frame tells of that frame alone
                    const auto report = song.check(states);
                    expectEquals(report.describeLate(), String(), "the notes not heard from their first frame, in " + passName);
                    expectEquals(report.describeFaults(), String(), "silent notes, and tones that are no note's, in " + passName);
                }
                expectEquals(edgePasses.joinIntoString(" "),
                             String("1 3 5 7"),
                             "the passes in which an audio block ends where the last note starts");
            }
            expectEquals(engine.getDeviceManager().getSampleRate(), 44100.0, "and at 44.1 kHz again for what follows");
        }
    }
};

static SilentNotesTests silentNotesTests;

//==============================================================================
namespace {

/** Counts the writes to a clip's notes, as the engine hears of them. */
struct NoteWrites : juce::ValueTree::Listener
{
    explicit NoteWrites(const tracktion::MidiClip& clip) : state(clip.state) { state.addListener(this); }
    ~NoteWrites() override { state.removeListener(this); }

    void valueTreePropertyChanged(juce::ValueTree& tree, const juce::Identifier&) override {
        if (tree.hasType(tracktion::IDs::NOTE))
            ++count;
    }
    void valueTreeChildAdded(juce::ValueTree&, juce::ValueTree& child) override {
        if (child.hasType(tracktion::IDs::NOTE))
            ++count;
    }
    void valueTreeChildRemoved(juce::ValueTree&, juce::ValueTree& child, int) override {
        if (child.hasType(tracktion::IDs::NOTE))
            ++count;
    }

    juce::ValueTree state;
    int count = 0;
};

/** A seeded walk of the note editor's edits over one clip: add, move in time and key, resize, delete, undo
    and redo, each as its gesture writes it (Song::add, move, resize, remove). Notes are on a grid of
    sixteenths, on the keys C3 to C5, between `minNotes` and `maxNotes` of them. */
struct Walk
{
    using Notes = std::vector<juce::ValueTree>;

    Walk(Song& s, int64 seed, int minimum, int maximum)
        : song(s), random(seed), minNotes(minimum), maxNotes(maximum), writes(*s.clip) {}

    /** The clip's notes by their start, and those of one start in the order they were added: the same on
        every platform, where the engine's own list has the notes of one start in the order its sort leaves
        them. */
    Notes all() const {
        Notes notes;
        for (const auto& note : song.clip->getSequence().state)
            if (note.hasType(tracktion::IDs::NOTE))
                notes.push_back(note);
        std::ranges::stable_sort(notes, {}, [](const juce::ValueTree& note) {
            return static_cast<double>(note[tracktion::IDs::b]);
        });
        return notes;
    }
    static String name(const juce::ValueTree& note) {
        return note[tracktion::IDs::p].toString() + "@" + note[tracktion::IDs::b].toString() + "+"
               + note[tracktion::IDs::l].toString();
    }
    static String names(const Notes& notes) {
        StringArray all;
        for (const auto& note : notes)
            all.add(name(note));
        return all.joinIntoString(" ");
    }
    juce::ValueTree anyNote() {
        const auto notes = all();
        return notes.empty() ? juce::ValueTree()
                             : notes[static_cast<size_t>(random.nextInt(static_cast<int>(notes.size())))];
    }
    Notes someNotes(int most) {
        Notes some;
        const int count = 1 + random.nextInt(most);
        for (int i = 0; i < count; ++i)
            if (const auto note = anyNote(); note.isValid() && std::ranges::find(some, note) == some.end())
                some.push_back(note);
        return some;
    }
    bool isNoteAt(int key, double beat) const {
        for (const auto* note : song.clip->getSequence().getNotes())
            if (note->getNoteNumber() == key && note->getStartBeat().inBeats() <= beat + 1.0e-9
                && beat < note->getEndBeat().inBeats() - 1.0e-9)
                return true;
        return false;
    }

    /** One edit. Whether it wrote to the clip's notes: a move that the clip's ends leave nothing of, or an
        undo with nothing to undo, writes nothing. */
    bool step() {
        const int before = writes.count;
        const int count = static_cast<int>(all().size());
        const int steps = roundToInt(song.clip->getLengthInBeats().inBeats() / grid);
        int choice = random.nextInt(100);
        if (count < minNotes)
            choice = 0;
        else if (count >= maxNotes)
            choice = 80;

        String what;
        if (choice < 30) {
            // A double-click where no note is: a note one grid step long
            for (int tries = 0; tries < 20 && what.isEmpty(); ++tries) {
                const int key = lowKey + random.nextInt(highKey - lowKey + 1);
                const double start = grid * random.nextInt(steps);
                if (isNoteAt(key, start))
                    continue;
                if (const auto added = song.add(key, start, grid); added.isValid())
                    what = "add " + name(added);
            }
        } else if (choice < 55) {
            const auto notes = someNotes(3);
            const auto was = names(notes);
            const auto moved = song.move(notes, grid * (random.nextInt(17) - 8), random.nextInt(11) - 5);
            what =
                "move " + was + " by " + String(moved.beats.inBeats()) + " beats and " + String(moved.keys) + " keys";
        } else if (choice < 75) {
            const auto notes = someNotes(2);
            const auto was = names(notes);
            what =
                "resize " + was + " by " + String(song.resize(notes, grid * (random.nextInt(13) - 4), grid)) + " beats";
        } else if (choice < 85) {
            if (const auto note = anyNote(); note.isValid()) {
                what = "delete " + name(note);
                song.remove(note);
            }
        } else if (choice < 93) {
            what = song.undo().undo() ? "undo" : "undo, of nothing";
        } else {
            what = song.undo().redo() ? "redo" : "redo, of nothing";
        }
        history.add(what.isEmpty() ? String("nothing") : what);
        return writes.count != before;
    }

    String last() const { return "edit " + String(history.size()) + " (" + history[history.size() - 1] + ")"; }

    Song& song;
    juce::Random random;
    int minNotes, maxNotes;
    double grid = 0.25;  // beats
    int lowKey = 48, highKey = 72;
    NoteWrites writes;
    StringArray history;
};

/** The first fault a walk found, with where. */
struct FirstFault
{
    void add(const String& where, const Report& report) {
        ++checks;
        if (const auto faults = report.describeFaults(); faults.isNotEmpty() && first.isEmpty())
            first = where + ": " + faults;
    }

    int checks = 0;
    String first;
};

}  // namespace

//==============================================================================
/** The search for what no case above names: seeded walks of the editor's edits, with every note checked
    after. At 125 bpm, where a sixteenth is six frames, a step of the editor's grid. A walk passes when every
    note is heard at its start, however many sound there, and no tone sounds that no note explains; only of
    more than three notes that start at once is one not asked. These are the seeds that found a silent or a
    hanging note. */
class SilentNotesWalkTests : public juce::UnitTest
{
public:
    SilentNotesWalkTests() : juce::UnitTest("SilentNotesWalk", "MoTool") {}

    static constexpr double bpm = 125.0;
    static constexpr int bars = 2;

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];

        beginTest("Edits made while stopped: every note sounds in playback from the top");
        {
            Song song(engine, bpm, bars);
            Walk walk(song, 2, 8, 40);
            FirstFault faults;
            for (int i = 0; i < stoppedEdits; ++i) {
                walk.step();
                song.settle();
                if (i >= 8 && i % 2 == 0)
                    faults.add("after " + walk.last(), song.hear());
            }
            expectEquals(faults.first, String(), String(faults.checks) + " playbacks");
        }

        beginTest("Edits made in playback: nothing sounds on after them, and every note sounds after Stop and Play");
        {
            Song song(engine, bpm, bars);
            Walk walk(song, 12, 8, 40);
            FirstFault during, after;
            for (int i = 0; i < 10; ++i) {  // filled while stopped
                walk.step();
                song.settle();
            }
            for (int round = 0; round < playbackRounds; ++round) {
                std::vector<ChipState> states;
                song.stop();
                song.play();
                double written = -1.0;
                const int edits = 1 + walk.random.nextInt(3);
                for (int edit = 0; edit < edits; ++edit) {
                    const int wait = 1 + walk.random.nextInt(120);
                    for (int block = 0; block < wait && song.position() < song.getClipEnd() - 0.5; ++block)
                        song.playBlock(states);
                    if (walk.step())
                        written = states.empty() ? 0.0 : states.back().time;
                    song.settle();
                }
                song.playTo(song.getClipEnd() + 0.1, states);
                const String where = "round " + String(round) + ", after " + walk.last();
                during.add(where + ", in the playback it was made in, the last write at " + String(written, 4) + " s",
                           song.check(states, written));
                after.add(where + ", after Stop and Play", song.hear());
            }
            expectEquals(during.first, String(), String(during.checks) + " playbacks with edits");
            expectEquals(after.first, String(), String(after.checks) + " playbacks from the top");
        }

        beginTest("Edits made in a loop: nothing sounds on in the pass of a write, and every note sounds in the next");
        {
            Song song(engine, bpm, bars);
            Walk walk(song, 23, 8, 40);
            FirstFault passOfWrite, next;
            for (int i = 0; i < 10; ++i) {
                walk.step();
                song.settle();
            }
            auto looped = song.playLooped();
            for (int round = 0; round < loopRounds; ++round) {
                const int wait = 1 + walk.random.nextInt(250);
                for (int block = 0; block < wait; ++block)
                    song.playBlock(looped);
                const size_t pass = looped.passes.size() - 1;
                const double written = walk.step() ? looped.lastTime : -1.0;
                song.settle();
                song.playToPass(looped, pass + 3);
                expect(looped.passes.size() >= pass + 3, "playback goes round the loop");
                if (looped.passes.size() < pass + 3)
                    break;
                const String where = "round " + String(round) + ", after " + walk.last();
                if (written >= 0.0)
                    passOfWrite.add(where + ", pass " + String(static_cast<int>(pass)) + ", written at "
                                        + String(written, 4) + " s",
                                    song.check(looped.passes[pass], written));
                next.add(where + ", pass " + String(static_cast<int>(pass) + 1), song.check(looped.passes[pass + 1]));
            }
            song.stop();
            expectEquals(passOfWrite.first, String(), String(passOfWrite.checks) + " passes with a write");
            expectEquals(next.first, String(), String(next.checks) + " passes after an edit");
        }
    }

private:
    // As far as each walk went to its first fault, and a little further: three playbacks take a second
    static constexpr int stoppedEdits = 20, playbackRounds = 5, loopRounds = 4;
};

static SilentNotesWalkTests silentNotesWalkTests;

}  // namespace MoTool::Tests
