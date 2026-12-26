#include <JuceHeader.h>

#include <vector>

#include "SoundingNotesTestHelpers.h"

namespace MoTool::Tests {

using namespace SoundingNotes;

namespace {

/** The audio device at another sample rate while this is there: the tests' device is at 44.1 kHz. */
struct DeviceRate
{
    DeviceRate(tracktion::Engine& e, double rate) : engine(e) { set(rate); }
    ~DeviceRate() { set(44100.0); }

    void set(double rate) {
        engine.getDeviceManager().getHostedAudioDeviceInterface().prepareToPlay(rate, Song::blockSize);
        TestHelpers::flushMessageQueue();
        engine.getDeviceManager().dispatchPendingUpdates();
    }

    tracktion::Engine& engine;
};

}  // namespace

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
            DeviceRate device(engine, 48000.0);
            Song song(engine, 125.0);
            for (int i = 0; i < 64; ++i)
                song.addOnGrid(48 + i % 13, 6 * i, 6);  // sixteenths all along
            expectEquals(song.hear().describeFaults(), String());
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

    Notes all() const {
        Notes notes;
        for (const auto* note : song.clip->getSequence().getNotes())
            notes.push_back(note->state);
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
