#include <JuceHeader.h>

#include "InstrumentPalette.h"
#include "NoteEdits.h"

#include <algorithm>
#include <limits>

namespace MoTool::Tests {

/** The edits of the notes in MIDI clips: what each writes, where a group stops, and what one undo takes back. */
class NoteEditsTests : public juce::UnitTest
{
public:
    NoteEditsTests() : juce::UnitTest("NoteEdits", "MoTool") {}

    using Tree = juce::ValueTree;
    using Trees = std::vector<juce::ValueTree>;

    static tracktion::BeatPosition at(double beat) { return tracktion::BeatPosition::fromBeats(beat); }
    static tracktion::BeatDuration beats(double count) { return tracktion::BeatDuration::fromBeats(count); }

    /** An edit with one track, and on it a MIDI clip of eight beats that starts at beat 4. */
    struct Song
    {
        explicit Song(tracktion::Engine& engine)
            : edit(tracktion::Edit::createSingleTrackEdit(engine)),
              track(*tracktion::getAudioTracks(*edit)[0]),
              undo(edit->getUndoManager()),
              clip(addClip(4.0, 8.0)) {
            ready();
        }

        tracktion::MidiClip::Ptr addClip(double startBeat, double lengthInBeats) {
            const auto& tempo = edit->tempoSequence;
            const auto start = tempo.toTime(at(startBeat)), end = tempo.toTime(at(startBeat + lengthInBeats));
            return track.insertMIDIClip("notes", {start, end}, nullptr);
        }

        /** The clip's content starts this many beats before the clip does. */
        void setOffset(double offsetBeats) {
            const auto start = clip->getPosition().getStart();
            clip->setOffset(start - edit->tempoSequence.toTime(clip->getStartBeat() - beats(offsetBeats)));
        }

        /** A note written as the fixture's own, outside undo. */
        Tree put(tracktion::MidiClip& into, int key, double start, double length) {
            return into.getSequence().addNote(key, at(start), beats(length), 100, 0, nullptr)->state;
        }
        Tree put(int key, double start, double length) { return put(*clip, key, start, length); }

        /** What was set up is not to undo. */
        void ready() { undo.clearUndoHistory(); }

        std::unique_ptr<tracktion::Edit> edit;
        tracktion::AudioTrack& track;
        juce::UndoManager& undo;
        tracktion::MidiClip::Ptr clip;
    };

    void expectNote(tracktion::MidiClip& clip, const Tree& state, int key, double start, double length,
                    const String& what = {}) {
        if (auto* note = clip.getSequence().getNoteFor(state)) {
            expectEquals(note->getNoteNumber(), key, what + ": key");
            expectWithinAbsoluteError(note->getStartBeat().inBeats(), start, 1.0e-9, what + ": start");
            expectWithinAbsoluteError(note->getLengthBeats().inBeats(), length, 1.0e-9, what + ": length");
        } else {
            expect(false, what + ": the note is not in the clip");
        }
    }

    void expectBeats(tracktion::BeatDuration actual, double expected, const String& what = {}) {
        expectWithinAbsoluteError(actual.inBeats(), expected, 1.0e-9, what);
    }

    /** A note with a velocity of its own, written as the fixture's own: middle C, half a beat long. */
    static Tree putAt(tracktion::MidiClip& into, double start, int velocity) {
        return into.getSequence().addNote(60, at(start), beats(0.5), velocity, 0, nullptr)->state;
    }

    /** The velocity of a note of the clip, and -1 for a tree that is no note of it. */
    static int velocityOf(tracktion::MidiClip& clip, const Tree& state) {
        const auto* note = clip.getSequence().getNoteFor(state);
        return note != nullptr ? note->getVelocity() : -1;
    }

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];
        using NoteEdits::NoteMove;
        const auto grid = beats(0.25);

        beginTest("A note is added inside its clip, as part of the caller's undo step");
        {
            Song song(engine);
            auto& clip = *song.clip;
            song.undo.beginNewTransaction("Add Note");
            const auto note = NoteEdits::addNote(clip, 64, at(1.0), beats(0.5), 90, song.undo);
            expect(note.isValid());
            expectEquals(clip.getSequence().getNumNotes(), 1);
            expectNote(clip, note, 64, 1.0, 0.5, "added");
            if (auto* added = clip.getSequence().getNoteFor(note)) {
                expectEquals(added->getVelocity(), 90);
                expectEquals(added->getColour(), 0);
            }
            expectEquals(song.undo.getUndoDescription(), String("Add Note"));

            song.undo.undo();
            expectEquals(clip.getSequence().getNumNotes(), 0);
            expect(! song.undo.canUndo());
            song.undo.redo();
            expectNote(clip, note, 64, 1.0, 0.5, "added again, under the same tree");

            // A key or a velocity out of range is taken into it; velocity 0 would play as a note off
            const auto high = NoteEdits::addNote(clip, 200, at(2.0), beats(0.5), 0, song.undo);
            const auto low = NoteEdits::addNote(clip, -3, at(3.0), beats(0.5), 500, song.undo);
            expectNote(clip, high, 127, 2.0, 0.5, "key above the highest");
            expectNote(clip, low, 0, 3.0, 0.5, "key below the lowest");
            if (auto* quiet = clip.getSequence().getNoteFor(high))
                expectEquals(quiet->getVelocity(), 1);
            if (auto* loud = clip.getSequence().getNoteFor(low))
                expectEquals(loud->getVelocity(), 127);
        }

        beginTest("The part of a new note inside the clip is added, and none when it has no such part");
        {
            Song song(engine);
            auto& clip = *song.clip;
            song.setOffset(2.0);  // the clip is its own beats 2 to 10
            song.ready();
            expectNote(clip, NoteEdits::addNote(clip, 60, at(9.5), beats(2.0), 100, song.undo), 60, 9.5, 0.5,
                       "cut at the clip's end");
            expectNote(clip, NoteEdits::addNote(clip, 61, at(1.5), beats(1.0), 100, song.undo), 61, 2.0, 0.5,
                       "cut at the clip's start");
            expectNote(clip, NoteEdits::addNote(clip, 62, at(0.0), beats(20.0), 100, song.undo), 62, 2.0, 8.0,
                       "cut at both");
            expectEquals(clip.getSequence().getNumNotes(), 3);

            song.ready();
            expect(! NoteEdits::addNote(clip, 60, at(10.0), beats(1.0), 100, song.undo).isValid(), "past the end");
            expect(! NoteEdits::addNote(clip, 60, at(0.5), beats(1.5), 100, song.undo).isValid(), "before the start");
            expect(! NoteEdits::addNote(clip, 60, at(4.0), beats(0.0), 100, song.undo).isValid(), "no length");
            expect(! NoteEdits::addNote(clip, 60, at(4.0), beats(-1.0), 100, song.undo).isValid(), "less than none");
            const double tick = NoteEdits::shortestNote.inBeats();
            expect(! NoteEdits::addNote(clip, 60, at(10.0 - tick / 2), beats(1.0), 100, song.undo).isValid(),
                   "less than a tick inside");
            const auto noNumber = at(std::numeric_limits<double>::quiet_NaN());
            expect(! NoteEdits::addNote(clip, 60, noNumber, beats(1.0), 100, song.undo).isValid(),
                   "a start that is no number");
            expectEquals(clip.getSequence().getNumNotes(), 3);
            expect(! song.undo.canUndo(), "nothing was written");
            expect(NoteEdits::addNote(clip, 60, at(4.0), NoteEdits::shortestNote, 100, song.undo).isValid(),
                   "a tick is enough");
        }

        beginTest("Whether a note would be added is told beforehand, and asking writes nothing");
        {
            Song song(engine);
            auto& clip = *song.clip;
            song.setOffset(2.0);  // the clip is its own beats 2 to 10
            song.ready();
            const double tick = NoteEdits::shortestNote.inBeats();
            struct Asked
            {
                double start, length;
                bool added;
                String what;
            };
            const Asked all[] {
                {4.0, 1.0, true, "inside the clip"},
                {9.5, 2.0, true, "a part before the clip's end"},
                {1.5, 1.0, true, "a part after its start"},
                {4.0, tick, true, "a tick"},
                {10.0, 1.0, false, "past the end"},
                {0.5, 1.5, false, "before the start"},
                {4.0, 0.0, false, "no length"},
                {10.0 - tick / 2, 1.0, false, "less than a tick inside"},
                {std::numeric_limits<double>::quiet_NaN(), 1.0, false, "a start that is no number"},
                {4.0, std::numeric_limits<double>::infinity(), false, "a length that is no number"},
            };
            for (const auto& each : all) {
                expect(NoteEdits::canAddNote(clip, at(each.start), beats(each.length)) == each.added, each.what);
                expect(! song.undo.canUndo() && clip.getSequence().getNumNotes() == 0, each.what + ": asking wrote something");
                song.undo.beginNewTransaction();
                expect(NoteEdits::addNote(clip, 60, at(each.start), beats(each.length), 100, song.undo).isValid() == each.added,
                       each.what + ": and so it is");
                if (each.added)
                    expect(song.undo.undo());
                song.ready();
            }

            clip.setLoopRangeBeats({at(2.0), at(6.0)});
            song.ready();
            expect(! NoteEdits::canAddNote(clip, at(4.0), beats(1.0)), "none to a looped clip");
            expect(! song.undo.canUndo());
        }

        beginTest("A chord moved past the highest or the lowest key stops together");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            const Trees chord {song.put(118, 1.0, 1.0), song.put(122, 1.0, 1.0), song.put(125, 1.5, 0.5)};
            expectEquals(NoteEdits::limitMove(only, chord, {{}, 5}).keys, 2);
            const auto up = NoteEdits::moveNotes(only, chord, {{}, 5}, song.undo);
            expectEquals(up.keys, 2, "as far as the highest note goes");
            expectBeats(up.beats, 0.0);
            expectNote(clip, chord[0], 120, 1.0, 1.0, "root");
            expectNote(clip, chord[1], 124, 1.0, 1.0, "third");
            expectNote(clip, chord[2], 127, 1.5, 0.5, "top");
            expectEquals(NoteEdits::moveNotes(only, chord, {{}, 1}, song.undo).keys, 0, "at the top already");

            const auto down = NoteEdits::moveNotes(only, chord, {{}, -200}, song.undo);
            expectEquals(down.keys, -120, "as far as the lowest note goes");
            expectNote(clip, chord[0], 0, 1.0, 1.0, "root");
            expectNote(clip, chord[1], 4, 1.0, 1.0, "third");
            expectNote(clip, chord[2], 7, 1.5, 0.5, "top");

            // A note alone is not held back by the chord it left
            expectEquals(NoteEdits::moveNotes(only, {chord[2]}, {{}, 200}, song.undo).keys, 120);
            expectNote(clip, chord[2], 127, 1.5, 0.5, "alone");
            expectNote(clip, chord[0], 0, 1.0, 1.0, "not in the group");
        }

        beginTest("A group moved past its clip's start or end stops together");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            const Trees notes {song.put(60, 1.0, 0.5), song.put(64, 1.5, 0.5), song.put(67, 3.0, 2.0)};
            expectBeats(NoteEdits::limitMove(only, notes, {beats(-2.0), 0}).beats, -1.0);
            const auto earlier = NoteEdits::moveNotes(only, notes, {beats(-2.0), 3}, song.undo);
            expectBeats(earlier.beats, -1.0, "as far as the earliest note goes");
            expectEquals(earlier.keys, 3, "time and keys are limited apart");
            expectNote(clip, notes[0], 63, 0.0, 0.5, "first");
            expectNote(clip, notes[1], 67, 0.5, 0.5, "second");
            expectNote(clip, notes[2], 70, 2.0, 2.0, "third");

            const auto later = NoteEdits::moveNotes(only, notes, {beats(100.0), 0}, song.undo);
            expectBeats(later.beats, 4.0, "as far as the note that ends last goes");
            expectNote(clip, notes[0], 63, 4.0, 0.5, "first");
            expectNote(clip, notes[1], 67, 4.5, 0.5, "second");
            expectNote(clip, notes[2], 70, 6.0, 2.0, "third, ending with the clip");

            // Inside the limits a move is the move asked for
            expectBeats(NoteEdits::moveNotes(only, notes, {beats(-0.75), -1}, song.undo).beats, -0.75);
            expectNote(clip, notes[0], 62, 3.25, 0.5, "first");
        }

        beginTest("A clip with an offset starts at a later beat of its own");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            song.setOffset(2.0);
            expectBeats(tracktion::toDuration(clip.getContentBeatAtTime(clip.getPosition().getStart())), 2.0,
                        "the fixture's offset");
            const Trees notes {song.put(60, 3.0, 0.5), song.put(64, 3.5, 1.0)};
            expectBeats(NoteEdits::moveNotes(only, notes, {beats(-5.0), 0}, song.undo).beats, -1.0);
            expectNote(clip, notes[0], 60, 2.0, 0.5, "at the clip's start, not at its content's");
            expectNote(clip, notes[1], 64, 2.5, 1.0, "second");
            expectBeats(NoteEdits::moveNotes(only, notes, {beats(50.0), 0}, song.undo).beats, 6.5);
            expectNote(clip, notes[1], 64, 9.0, 1.0, "ending with the clip, at its beat 10");
        }

        beginTest("A note outside its clip comes back in, and goes no further out");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            song.setOffset(2.0);
            const auto before = song.put(60, 1.0, 0.5);   // wholly before the clip's start
            const auto over = song.put(62, 9.5, 2.0);     // over the clip's end
            const auto inside = song.put(64, 5.0, 1.0);
            song.ready();

            expectBeats(NoteEdits::moveNotes(only, {before, inside}, {beats(-0.5), 0}, song.undo).beats, 0.0);
            expectBeats(NoteEdits::moveNotes(only, {over, inside}, {beats(0.5), 0}, song.undo).beats, 0.0);
            expectBeats(NoteEdits::resizeNotes(only, {over, inside}, beats(0.5), grid, song.undo), 0.0);
            expect(! song.undo.canUndo(), "none of them wrote");

            expectBeats(NoteEdits::moveNotes(only, {before}, {beats(1.5), 0}, song.undo).beats, 1.5);
            expectNote(clip, before, 60, 2.5, 0.5, "moved in from before the start");
            expectBeats(NoteEdits::moveNotes(only, {over}, {beats(-2.0), 0}, song.undo).beats, -2.0);
            expectNote(clip, over, 62, 7.5, 2.0, "moved in from over the end");
            expectBeats(NoteEdits::moveNotes(only, {over}, {beats(2.0), 0}, song.undo).beats, 0.5,
                        "and stops at it now");
        }

        beginTest("A resize keeps the shortest note at the given length, and the last end in the clip");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            const Trees notes {song.put(60, 1.0, 0.5), song.put(64, 2.0, 1.0), song.put(67, 4.0, 2.0)};
            expectBeats(NoteEdits::limitResize(only, notes, beats(-1.0), grid), -0.25);
            expectBeats(NoteEdits::resizeNotes(only, notes, beats(-1.0), grid, song.undo), -0.25,
                        "as far as the shortest goes");
            expectNote(clip, notes[0], 60, 1.0, 0.25, "shortest, a grid step now");
            expectNote(clip, notes[1], 64, 2.0, 0.75, "second, its start kept");
            expectNote(clip, notes[2], 67, 4.0, 1.75, "third");
            expectBeats(NoteEdits::resizeNotes(only, notes, beats(-0.1), grid, song.undo), 0.0, "no shorter than that");

            // A note shorter than the grid's step already is not made shorter, and can grow
            expectBeats(NoteEdits::resizeNotes(only, notes, beats(-0.1), beats(1.0), song.undo), 0.0);
            expectBeats(NoteEdits::resizeNotes(only, notes, beats(0.5), beats(1.0), song.undo), 0.5);
            expectNote(clip, notes[0], 60, 1.0, 0.75, "grown");

            expectBeats(NoteEdits::resizeNotes(only, notes, beats(100.0), grid, song.undo), 1.75,
                        "as far as the last end goes");
            expectNote(clip, notes[0], 60, 1.0, 2.5, "first");
            expectNote(clip, notes[2], 67, 4.0, 4.0, "third, ending with the clip");

            // Whatever length is given, a note stays a tick long
            const double tick = NoteEdits::shortestNote.inBeats();
            expectBeats(NoteEdits::resizeNotes(only, {notes[1]}, beats(-100.0), beats(0.0), song.undo), tick - 3.0);
            expectNote(clip, notes[1], 64, 2.0, tick, "a tick");
            expectBeats(NoteEdits::resizeNotes(only, {notes[0]}, beats(-100.0), beats(-5.0), song.undo), tick - 2.5);
        }

        beginTest("A resize from the start keeps the ends, the shortest note's length and the first start in the clip");
        {
            constexpr auto start = NoteEdits::NoteEdge::start;
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            song.setOffset(2.0);  // the clip is its content's beats 2 to 10
            const Trees notes {song.put(60, 3.0, 0.5), song.put(64, 3.5, 1.0), song.put(67, 5.0, 2.0)};
            song.ready();
            expectBeats(NoteEdits::limitResize(only, notes, beats(1.0), grid, start), 0.25);
            expectBeats(NoteEdits::resizeNotes(only, notes, beats(1.0), grid, song.undo, start), 0.25,
                        "as far as the shortest goes");
            expectNote(clip, notes[0], 60, 3.25, 0.25, "shortest, a grid step now");
            expectNote(clip, notes[1], 64, 3.75, 0.75, "second, its end kept");
            expectNote(clip, notes[2], 67, 5.25, 1.75, "third");
            expectBeats(NoteEdits::resizeNotes(only, notes, beats(0.1), grid, song.undo, start), 0.0, "no shorter than that");
            expectBeats(NoteEdits::resizeNotes(only, notes, beats(0.1), beats(1.0), song.undo, start), 0.0,
                        "nor is a note that is under the step already");

            expectBeats(NoteEdits::resizeNotes(only, notes, beats(-100.0), grid, song.undo, start), -1.25,
                        "as far as the first start goes");
            expectNote(clip, notes[0], 60, 2.0, 1.5, "first, starting with the clip");
            expectNote(clip, notes[2], 67, 4.0, 3.0, "third");

            // One that starts before its clip can come in, and goes no further out
            const auto before = song.put(62, 1.0, 3.0);
            song.ready();
            expectBeats(NoteEdits::resizeNotes(only, {before}, beats(-0.5), grid, song.undo, start), 0.0);
            expectBeats(NoteEdits::resizeNotes(only, {before}, beats(2.0), grid, song.undo, start), 2.0);
            expectNote(clip, before, 62, 3.0, 1.0, "come in");
        }

        beginTest("Copies of a group are added to its clips, each with all that its note has, as far as they are inside");
        {
            Song song(engine);
            auto& clip = *song.clip;
            auto second = song.addClip(20.0, 4.0);
            const NoteEdits::Clips clips {song.clip, second};
            clip.setMPEMode(true);
            Trees notes {song.put(60, 1.0, 0.5), song.put(64, 5.0, 2.0), song.put(*second, 67, 0.0, 1.0)};
            clip.getSequence().getNoteFor(notes[0])->setVelocity(31, nullptr);
            clip.getSequence().getNoteFor(notes[0])->setColour(5, nullptr);
            tracktion::MidiExpression::createAndAddExpressionToNote(notes[0], tracktion::IDs::PITCHBEND, at(0.25), 0.5f, nullptr);
            song.ready();

            song.undo.beginNewTransaction("Copy");
            auto copies = NoteEdits::copyNotes(clips, notes, {beats(2.0), 1}, song.undo);
            std::ranges::sort(copies, {}, [](const Tree& copy) { return static_cast<int>(copy[tracktion::IDs::p]); });
            expectEquals((int) copies.size(), 3);
            if (copies.size() == 3) {
                expectNote(clip, copies[0], 61, 3.0, 0.5, "first");
                expect(copies[0] != notes[0] && copies[0].getNumChildren() == 1, "with its expression, in a tree of its own");
                expectEquals(clip.getSequence().getNoteFor(copies[0])->getVelocity(), 31);
                expectEquals(clip.getSequence().getNoteFor(copies[0])->getColour(), 5);
                expectNote(clip, copies[1], 65, 7.0, 1.0, "second, cut at the clip's end");
                expectNote(*second, copies[2], 68, 2.0, 1.0, "third, in its own clip");
            }
            expectNote(clip, notes[0], 60, 1.0, 0.5, "the note of the first");
            expectNote(clip, notes[1], 64, 5.0, 2.0, "and of the second");
            expect(song.undo.undo() && ! song.undo.canUndo());
            expectEquals(clip.getSequence().getNumNotes() + second->getSequence().getNumNotes(), 3, "one undo takes them all back");

            // What has no part inside is left out, and where that is all of them it is told beforehand
            expectEquals((int) NoteEdits::copyNotes(clips, notes, {beats(4.0), 0}, song.undo).size(), 1);
            song.undo.undo();
            song.ready();
            expect(NoteEdits::canCopyNotes(clips, notes, {beats(4.0), 0}) && ! NoteEdits::canCopyNotes(clips, notes, {beats(8.0), 0}));
            expect(NoteEdits::copyNotes(clips, notes, {beats(8.0), 0}, song.undo).empty() && ! song.undo.canUndo());
            clip.setLoopRangeBeats({at(0.0), at(4.0)});
            song.ready();
            expect(! NoteEdits::canCopyNotes({song.clip}, notes, {beats(1.0), 0}), "nor is one added to a looped clip");
        }

        beginTest("Notes of no clip are pasted from a beat of one, with the instruments its project has");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const int slot = InstrumentPalette::add(*song.edit, Tree("SOUND"));
            const auto noteOf = [](int key, double start, double length, int colour) {
                using namespace tracktion::IDs;
                return Tree(NOTE, {{p, key}, {tracktion::IDs::b, start}, {l, length}, {v, 100}, {c, colour}});
            };
            const Trees notes {noteOf(60, 0.0, 1.0, slot), noteOf(64, 1.5, 4.0, 99), noteOf(67, 6.0, 1.0, 0)};
            song.ready();
            song.undo.beginNewTransaction("Paste");
            const auto pasted = NoteEdits::pasteNotes(clip, notes, at(3.0), song.undo);
            expectEquals((int) pasted.size(), 2, "the third would start past the clip's end");
            if (pasted.size() == 2) {
                expectNote(clip, pasted[0], 60, 3.0, 1.0, "first");
                expectNote(clip, pasted[1], 64, 4.5, 3.5, "second, cut at the clip's end");
                const auto instrumentOf = [&](const Tree& note) {
                    return InstrumentPalette::getInstrument(clip, *clip.getSequence().getNoteFor(note));
                };
                expectEquals(instrumentOf(pasted[0]), slot);
                expectEquals(instrumentOf(pasted[1]), InstrumentPalette::ownSlot, "a slot this project has nothing in");
            }
            expect(song.undo.undo() && ! song.undo.canUndo());
            expectEquals(clip.getSequence().getNumNotes(), 0);
            expect(NoteEdits::canPasteNotes(clip, notes, at(7.5)) && ! NoteEdits::canPasteNotes(clip, notes, at(8.0))
                   && ! NoteEdits::canPasteNotes(clip, {}, at(0.0)));
        }

        beginTest("Notes are deleted by their trees");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            const Trees notes {song.put(60, 1.0, 0.5), song.put(64, 2.0, 1.0), song.put(67, 4.0, 2.0)};
            song.undo.beginNewTransaction("Delete Notes");
            expectEquals(NoteEdits::deleteNotes(only, {notes[0], notes[2]}, song.undo), 2);
            expectEquals(clip.getSequence().getNumNotes(), 1);
            expect(clip.getSequence().getNoteFor(notes[1]) != nullptr, "the other note stays");
            expectEquals(NoteEdits::deleteNotes(only, {notes[0]}, song.undo), 0, "a note is deleted once");

            song.undo.undo();
            expectEquals(clip.getSequence().getNumNotes(), 3, "one undo brings both back");
            expectNote(clip, notes[0], 60, 1.0, 0.5, "under the same tree");
            expectNote(clip, notes[2], 67, 4.0, 2.0, "under the same tree");
            expect(! song.undo.canUndo());
        }

        beginTest("One undo takes back all that a call wrote, and a redo writes it again");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            const Trees notes {song.put(60, 1.0, 0.5), song.put(64, 2.0, 1.0), song.put(67, 4.0, 2.0)};
            const auto expectAsMade = [&](const String& what) {
                expectNote(clip, notes[0], 60, 1.0, 0.5, what);
                expectNote(clip, notes[1], 64, 2.0, 1.0, what);
                expectNote(clip, notes[2], 67, 4.0, 2.0, what);
            };

            song.undo.beginNewTransaction("Move Notes");
            NoteEdits::moveNotes(only, notes, {beats(0.5), 2}, song.undo);
            expectNote(clip, notes[2], 69, 4.5, 2.0, "moved in time and key");
            expectEquals(song.undo.getUndoDescription(), String("Move Notes"));
            song.undo.undo();
            expectAsMade("the move undone");
            expect(! song.undo.canUndo(), "in one step");
            song.undo.redo();
            expectNote(clip, notes[0], 62, 1.5, 0.5, "moved again");
            expectNote(clip, notes[2], 69, 4.5, 2.0, "moved again");
            song.undo.undo();

            song.undo.beginNewTransaction("Resize Notes");
            NoteEdits::resizeNotes(only, notes, beats(0.5), grid, song.undo);
            expectNote(clip, notes[0], 60, 1.0, 1.0, "resized");
            song.undo.undo();
            expectAsMade("the resize undone");
            expect(! song.undo.canUndo(), "in one step");
        }

        beginTest("A call begins no transaction: two calls in the caller's are one step");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            const Trees notes {song.put(60, 1.0, 0.5), song.put(64, 2.0, 1.0)};
            song.undo.beginNewTransaction("Edit Notes");
            NoteEdits::moveNotes(only, notes, {beats(1.0), 1}, song.undo);
            NoteEdits::resizeNotes(only, notes, beats(0.5), grid, song.undo);
            const auto added = NoteEdits::addNote(clip, 72, at(6.0), beats(1.0), 100, song.undo);
            NoteEdits::deleteNotes(only, {notes[1]}, song.undo);
            expectEquals(song.undo.getUndoDescription(), String("Edit Notes"));
            song.undo.undo();
            expectNote(clip, notes[0], 60, 1.0, 0.5, "first");
            expectNote(clip, notes[1], 64, 2.0, 1.0, "second");
            expect(clip.getSequence().getNoteFor(added) == nullptr, "the added note is gone");
            expect(! song.undo.canUndo(), "one step held all four");
        }

        beginTest("A call that changes nothing writes nothing");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            const Trees notes {song.put(127, 0.0, 0.25), song.put(0, 7.0, 1.0)};
            song.undo.beginNewTransaction("Nothing");

            // No notes, no move: what a call gives is what it did
            const auto none = NoteEdits::moveNotes(only, {}, {beats(1.0), 1}, song.undo);
            expectBeats(none.beats, 0.0);
            expectEquals(none.keys, 0);
            expectBeats(NoteEdits::resizeNotes(only, {}, beats(1.0), grid, song.undo), 0.0);
            expectEquals(NoteEdits::deleteNotes(only, {}, song.undo), 0);
            expectEquals(NoteEdits::moveNotes({}, notes, {beats(1.0), 1}, song.undo).keys, 0, "no clips");
            expect(! song.undo.canUndo(), "an empty list");

            // A group that fills its limits, and a delta of nothing
            const auto held = NoteEdits::moveNotes(only, notes, {beats(-1.0), 1}, song.undo);
            expectBeats(held.beats, 0.0);
            expectEquals(held.keys, 0);
            expectBeats(NoteEdits::moveNotes(only, notes, {beats(1.0), -1}, song.undo).beats, 0.0);
            expectBeats(NoteEdits::resizeNotes(only, notes, beats(-1.0), grid, song.undo), 0.0);
            expectBeats(NoteEdits::resizeNotes(only, notes, beats(1.0), grid, song.undo), 0.0);
            NoteEdits::moveNotes(only, notes, {}, song.undo);
            NoteEdits::resizeNotes(only, notes, {}, grid, song.undo);
            expect(! song.undo.canUndo(), "a group that cannot move");
            expectNote(clip, notes[0], 127, 0.0, 0.25, "untouched");
            expectNote(clip, notes[1], 0, 7.0, 1.0, "untouched");
        }

        beginTest("A group moved to its clip's end or start has no room left, to the last bit");
        // The clip's end less the note's end, added to its start, can leave the note a rounding short of the
        // end: from 0.52 for 0.04 in eight beats it does. With an offset the clip's start is no round beat
        for (const double offset : {0.0, 1.0 / 3.0}) {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            song.setOffset(offset);
            const auto none = tracktion::BeatDuration();
            const int count = 186;  // the last one ends at beat 7.96
            int moved = 0, held = 0;
            for (int i = 0; i < count; ++i) {
                const auto note = song.put(60, 0.52 + 0.04 * i, 0.04);
                for (const double wanted : {100.0, -100.0}) {
                    moved += NoteEdits::moveNotes(only, {note}, {beats(wanted), 0}, song.undo).beats != none ? 1 : 0;
                    song.ready();
                    held += NoteEdits::moveNotes(only, {note}, {beats(wanted), 0}, song.undo).beats == none ? 1 : 0;
                    held += song.undo.canUndo() ? 0 : 1;
                }
                clip.getSequence().removeNote(*clip.getSequence().getNoteFor(note), nullptr);
            }
            expectEquals(moved, 2 * count, "each note went to the end and back to the start");
            expectEquals(held, 4 * count, "and from there no further: no move, and nothing written");

            // A delta too small to count is none, whatever the room
            const auto note = song.put(60, 4.0, 1.0);
            song.ready();
            const auto tiny = NoteEdits::smallestChange * 0.5;
            expect(NoteEdits::moveNotes(only, {note}, {tiny, 0}, song.undo).beats == none);
            expect(NoteEdits::resizeNotes(only, {note}, -tiny, grid, song.undo) == none);
            expect(! song.undo.canUndo());
            expect(NoteEdits::limitMove(only, {note}, {NoteEdits::smallestChange, 0}).beats != none, "this one counts");
        }

        beginTest("A tree that is no note of the given clips is left out of a call");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            auto other = song.addClip(12.0, 8.0);
            const Trees mine {song.put(60, 2.0, 1.0), song.put(64, 2.0, 1.0)};
            const auto theirs = song.put(*other, 127, 0.0, 1.0);  // at its clip's start, on the highest key
            const auto gone = song.put(65, 0.0, 1.0);
            clip.getSequence().removeNote(*clip.getSequence().getNoteFor(gone), nullptr);
            song.ready();

            // Neither the other clip's note nor the deleted one limits the group, and neither is written
            const Trees mixed {mine[0], theirs, gone, Tree(), mine[1], mine[0]};
            const auto move = NoteEdits::moveNotes(only, mixed, {beats(-1.0), 5}, song.undo);
            expectBeats(move.beats, -1.0);
            expectEquals(move.keys, 5);
            expectNote(clip, mine[0], 65, 1.0, 1.0, "the clip's first, moved once though named twice");
            expectNote(clip, mine[1], 69, 1.0, 1.0, "the clip's second");
            expectNote(*other, theirs, 127, 0.0, 1.0, "the other clip's note");

            expectBeats(NoteEdits::resizeNotes(only, mixed, beats(0.5), grid, song.undo), 0.5);
            expectNote(clip, mine[0], 65, 1.0, 1.5, "resized once");
            expectNote(*other, theirs, 127, 0.0, 1.0, "the other clip's note");

            expectEquals(NoteEdits::deleteNotes(only, mixed, song.undo), 2);
            expectEquals(clip.getSequence().getNumNotes(), 0);
            expectEquals(other->getSequence().getNumNotes(), 1, "the other clip keeps its note");

            // In a call with its own clip the other note is the group. A clip named twice is one clip, and a
            // null one is none
            expectEquals(NoteEdits::moveNotes({other, nullptr, other}, mixed, {{}, -7}, song.undo).keys, -7);
            expectNote(*other, theirs, 120, 0.0, 1.0, "moved once by its own clip's call");
            expectBeats(NoteEdits::resizeNotes({other, other}, mixed, beats(0.5), grid, song.undo), 0.5);
            expectNote(*other, theirs, 120, 0.0, 1.5, "resized once");
        }

        beginTest("A group in two clips moves as one: each clip limits it, and one call writes both");
        {
            Song song(engine);
            auto& first = *song.clip;
            auto second = song.addClip(12.0, 8.0);
            const NoteEdits::Clips clips {song.clip, second};
            const Trees inFirst {song.put(60, 1.0, 1.0), song.put(70, 3.0, 1.0)};
            const Trees inSecond {song.put(*second, 62, 0.25, 1.0), song.put(*second, 125, 2.0, 0.5)};
            Trees all = inFirst;
            all.insert(all.end(), inSecond.begin(), inSecond.end());
            song.ready();

            const NoteMove wanted {beats(-2.0), 9};
            const auto limit = NoteEdits::limitMove(clips, all, wanted);
            expectBeats(limit.beats, -0.25, "the first clip's notes can go a beat, the second's a quarter");
            expectEquals(limit.keys, 2, "the second clip's highest note has two keys left");
            expectBeats(NoteEdits::limitMove({second, song.clip}, all, wanted).beats, -0.25, "in any order");
            expectBeats(NoteEdits::limitMove({song.clip}, all, wanted).beats, -1.0, "the first clip alone");
            expectEquals(NoteEdits::limitMove({song.clip}, all, wanted).keys, 9);

            song.undo.beginNewTransaction("Move Notes");
            const auto move = NoteEdits::moveNotes(clips, all, wanted, song.undo);
            expectBeats(move.beats, -0.25);
            expectEquals(move.keys, 2);
            expectNote(first, inFirst[0], 62, 0.75, 1.0, "first clip");
            expectNote(first, inFirst[1], 72, 2.75, 1.0, "first clip");
            expectNote(*second, inSecond[0], 64, 0.0, 1.0, "second clip, at its start");
            expectNote(*second, inSecond[1], 127, 1.75, 0.5, "second clip, on the highest key");
            song.undo.undo();
            expectNote(first, inFirst[0], 60, 1.0, 1.0, "undone with the second clip's");
            expectNote(*second, inSecond[1], 125, 2.0, 0.5, "undone with the first clip's");
            expect(! song.undo.canUndo());

            expectBeats(NoteEdits::limitResize(clips, all, beats(10.0), grid), 4.0, "the first clip's limit");
            expectBeats(NoteEdits::limitResize({second}, all, beats(10.0), grid), 5.5, "the second clip alone");
            expectBeats(NoteEdits::limitResize(clips, all, beats(-10.0), grid), -0.25, "the second's shortest note");
            song.undo.beginNewTransaction("Resize Notes");
            expectBeats(NoteEdits::resizeNotes(clips, all, beats(10.0), grid, song.undo), 4.0);
            expectNote(first, inFirst[1], 70, 3.0, 5.0, "first clip, to its end");
            expectNote(*second, inSecond[1], 125, 2.0, 4.5, "second clip, by as much");
            song.undo.undo();
            expectNote(first, inFirst[1], 70, 3.0, 1.0, "undone");
            expectNote(*second, inSecond[1], 125, 2.0, 0.5, "undone");

            // A looped clip with a note of the group holds the whole group, and none without one
            second->setLoopRangeBeats({at(0.0), at(4.0)});
            song.ready();
            const auto held = NoteEdits::moveNotes(clips, all, {beats(0.25), 1}, song.undo);
            expectBeats(held.beats, 0.0);
            expectEquals(held.keys, 0);
            expectBeats(NoteEdits::resizeNotes(clips, all, beats(0.25), grid, song.undo), 0.0);
            expect(! song.undo.canUndo(), "the first clip's notes stay too: the group keeps its shape");
            expectBeats(NoteEdits::limitMove(clips, inFirst, {beats(0.25), 1}).beats, 0.25);
            expectEquals(NoteEdits::deleteNotes(clips, all, song.undo), 4, "deleted in both");
            expectEquals(first.getSequence().getNumNotes() + second->getSequence().getNumNotes(), 0);
        }

        beginTest("A note's expression moves with it, and outlasts a shorter note");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            clip.setMPEMode(true);
            auto note = song.put(60, 2.0, 2.0);
            note.setProperty(tracktion::IDs::bend, 0.25f, nullptr);
            using Expression = tracktion::MidiExpression;
            Expression::createAndAddExpressionToNote(note, tracktion::IDs::PITCHBEND, at(0.5), 0.5f, nullptr);
            Expression::createAndAddExpressionToNote(note, tracktion::IDs::TIMBRE, at(1.5), 0.75f, nullptr);
            song.ready();
            const auto expectExpression = [&](const String& what) {
                expect(Expression::noteHasExpression(note), what);
                expectEquals(note.getNumChildren(), 2, what);
                expectEquals(static_cast<float>(note[tracktion::IDs::bend]), 0.25f, what);
                const Expression bend(note.getChildWithName(tracktion::IDs::PITCHBEND));
                const Expression timbre(note.getChildWithName(tracktion::IDs::TIMBRE));
                expectEquals(bend.getBeatPosition().inBeats(), 0.5, what + ": bend, from the note's start");
                expectEquals(bend.getValue(), 0.5f, what);
                expectEquals(timbre.getBeatPosition().inBeats(), 1.5, what + ": timbre, from the note's start");
                expectEquals(timbre.getValue(), 0.75f, what);
            };

            song.undo.beginNewTransaction("Move Notes");
            NoteEdits::moveNotes(only, {note}, {beats(3.0), 7}, song.undo);
            expectNote(clip, note, 67, 5.0, 2.0, "moved");
            expectExpression("moved");

            song.undo.beginNewTransaction("Resize Notes");
            NoteEdits::resizeNotes(only, {note}, beats(-1.0), grid, song.undo);
            expectNote(clip, note, 67, 5.0, 1.0, "shorter than its timbre point");
            expectExpression("made shorter");

            song.undo.undo();
            song.undo.undo();
            expectNote(clip, note, 60, 2.0, 2.0, "undone");
            expectExpression("undone");
        }

        beginTest("A looped clip's notes are deleted, and not added, moved or resized");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            const Trees notes {song.put(60, 1.0, 0.5), song.put(64, 2.0, 1.0)};
            expect(NoteEdits::canPlaceNotes(clip));
            clip.setLoopRangeBeats({at(0.0), at(4.0)});
            song.ready();
            expect(! NoteEdits::canPlaceNotes(clip));

            expect(! NoteEdits::addNote(clip, 60, at(1.0), beats(1.0), 100, song.undo).isValid());
            const auto move = NoteEdits::moveNotes(only, notes, {beats(1.0), 1}, song.undo);
            expectBeats(move.beats, 0.0);
            expectEquals(move.keys, 0);
            expectBeats(NoteEdits::limitMove(only, notes, {beats(1.0), 1}).beats, 0.0);
            expectBeats(NoteEdits::resizeNotes(only, notes, beats(0.5), grid, song.undo), 0.0);
            expectBeats(NoteEdits::limitResize(only, notes, beats(0.5), grid), 0.0);
            expect(! song.undo.canUndo(), "nothing was written");
            expectNote(clip, notes[0], 60, 1.0, 0.5, "untouched");
            expectEquals(clip.getSequence().getNumNotes(), 2);

            expectEquals(NoteEdits::deleteNotes(only, {notes[0]}, song.undo), 1);
            expectEquals(clip.getSequence().getNumNotes(), 1);
        }

        beginTest("A delta that is no number moves nothing");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            const Trees notes {song.put(60, 1.0, 0.5)};
            const auto noNumber = beats(std::numeric_limits<double>::quiet_NaN());
            const auto endless = beats(std::numeric_limits<double>::infinity());
            expectBeats(NoteEdits::moveNotes(only, notes, {noNumber, 2}, song.undo).beats, 0.0);
            expectNote(clip, notes[0], 62, 1.0, 0.5, "its key moved, its start did not");
            expectBeats(NoteEdits::moveNotes(only, notes, {endless, 0}, song.undo).beats, 0.0);
            expectBeats(NoteEdits::moveNotes(only, notes, {-endless, 0}, song.undo).beats, 0.0);
            expectBeats(NoteEdits::resizeNotes(only, notes, noNumber, grid, song.undo), 0.0);
            expectBeats(NoteEdits::resizeNotes(only, notes, endless, grid, song.undo), 0.0);
            expectNote(clip, notes[0], 62, 1.0, 0.5, "as it was");
            expect(! NoteEdits::addNote(clip, 60, at(1.0), endless, 100, song.undo).isValid(),
                   "no note without an end");
            expectBeats(NoteEdits::resizeNotes(only, notes, beats(-1.0), noNumber, song.undo),
                        NoteEdits::shortestNote.inBeats() - 0.5, "a shortest length that is no number is a tick");

            // Nor does one come back from a call with no note to move
            const auto none = NoteEdits::limitMove(only, {}, {noNumber, 500});
            expect(none.beats == tracktion::BeatDuration(), "no number in, none out");
            expectEquals(none.keys, 0);
            expect(NoteEdits::limitResize(only, {}, endless, grid) == tracktion::BeatDuration());
            expect(NoteEdits::limitResize({}, notes, noNumber, grid) == tracktion::BeatDuration());
        }

        beginTest("A velocity changes by whole units, as far as its limits and no further");
        {
            using NoteEdits::changedVelocity;
            expectEquals(changedVelocity(100, 10), 110);
            expectEquals(changedVelocity(100, -10), 90);
            expectEquals(changedVelocity(100, 0), 100, "no change");
            expectEquals(changedVelocity(126, 1), 127, "onto the highest");
            expectEquals(changedVelocity(127, 1), 127, "and not past it");
            expectEquals(changedVelocity(120, 10), 127, "across it");
            expectEquals(changedVelocity(2, -1), 1, "onto the lowest");
            expectEquals(changedVelocity(1, -1), 1, "and not past it: 0 is no velocity of a note");
            expectEquals(changedVelocity(5, -10), 1, "across it");
            expectEquals(changedVelocity(1, 126), 127, "from one limit to the other");
            expectEquals(changedVelocity(127, -126), 1, "and back");

            // A change is taken from the velocity of before it: what a limit took of one is there for the next
            expectEquals(changedVelocity(120, 20), 127);
            expectEquals(changedVelocity(120, -5), 115, "from 120, not from the 127 it was shown at");

            // Every velocity a note has, by every change a drag can ask for
            int wrong = 0;
            for (int velocity = NoteEdits::lowestVelocity; velocity <= NoteEdits::highestVelocity; ++velocity)
                for (int change = -200; change <= 200; ++change)
                    wrong += changedVelocity(velocity, change) == jlimit(1, 127, velocity + change) ? 0 : 1;
            expectEquals(wrong, 0, "each is the sum, taken into 1 to 127");

            // Any int is a change
            expectEquals(changedVelocity(64, std::numeric_limits<int>::max()), 127);
            expectEquals(changedVelocity(64, std::numeric_limits<int>::min()), 1);
            expectEquals(changedVelocity(127, std::numeric_limits<int>::max()), 127);
            expectEquals(changedVelocity(1, std::numeric_limits<int>::min()), 1);

            // A velocity outside the limits, as the 0 a file may hold: in by a change towards them, no further out
            expectEquals(changedVelocity(0, 0), 0, "no change is none, there too");
            expectEquals(changedVelocity(0, -5), 0, "not made louder by a change to quieter");
            expectEquals(changedVelocity(0, 1), 1);
            expectEquals(changedVelocity(0, 500), 127);
            expectEquals(changedVelocity(200, 5), 200, "not made quieter by a change to louder");
            expectEquals(changedVelocity(200, -5), 127);
        }

        beginTest("Each note of a group takes of a change of velocity what it can alone");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            const Trees notes {putAt(clip, 1.0, 127), putAt(clip, 2.0, 60)};
            const auto other = putAt(clip, 3.0, 90);
            song.ready();

            expect(NoteEdits::canChangeVelocities(only, notes, 10));
            expect(! song.undo.canUndo(), "asking wrote nothing");
            expectEquals(NoteEdits::changeVelocities(only, notes, 10, song.undo), 1, "one of the two was written");
            expectEquals(velocityOf(clip, notes[0]), 127, "at the highest already");
            expectEquals(velocityOf(clip, notes[1]), 70, "ten louder: the note at the highest does not hold it");
            expectEquals(velocityOf(clip, other), 90, "not in the group");
            expectNote(clip, notes[1], 60, 2.0, 0.5, "and nothing else of the note changed");

            // Twenty quieter from the velocities of before: the limit left nothing in them
            expect(song.undo.undo());
            expectEquals(NoteEdits::changeVelocities(only, notes, -20, song.undo), 2);
            expectEquals(velocityOf(clip, notes[0]), 107);
            expectEquals(velocityOf(clip, notes[1]), 40);

            // At the lowest each stops alone too. Once it is written, what the limit took is gone
            expectEquals(NoteEdits::changeVelocities(only, notes, -100, song.undo), 2);
            expectEquals(velocityOf(clip, notes[0]), 7);
            expectEquals(velocityOf(clip, notes[1]), 1);
            expectEquals(NoteEdits::changeVelocities(only, notes, -6, song.undo), 1, "the one above the lowest");
            expectEquals(NoteEdits::changeVelocities(only, notes, 10, song.undo), 2);
            expectEquals(velocityOf(clip, notes[0]), 11);
            expectEquals(velocityOf(clip, notes[1]), 11);
        }

        beginTest("A change of velocity is in the caller's undo step: one undo takes it back in every clip");
        {
            Song song(engine);
            auto& first = *song.clip;
            auto second = song.addClip(12.0, 8.0);
            const NoteEdits::Clips clips {song.clip, second};
            const Trees notes {putAt(first, 1.0, 100), putAt(first, 2.0, 120), putAt(*second, 0.0, 30),
                               putAt(*second, 1.0, 127)};
            song.ready();
            const auto expectVelocities = [&](int one, int two, int three, int four, const String& what) {
                expectEquals(velocityOf(first, notes[0]), one, what);
                expectEquals(velocityOf(first, notes[1]), two, what);
                expectEquals(velocityOf(*second, notes[2]), three, what);
                expectEquals(velocityOf(*second, notes[3]), four, what);
            };

            song.undo.beginNewTransaction("Change Velocity");
            expectEquals(NoteEdits::changeVelocities(clips, notes, 15, song.undo), 3, "in both clips, by one call");
            expectVelocities(115, 127, 45, 127, "changed");
            expectEquals(song.undo.getUndoDescription(), String("Change Velocity"));

            expect(song.undo.undo());
            expectVelocities(100, 120, 30, 127, "undone");
            expect(! song.undo.canUndo(), "in one step");
            expect(song.undo.redo());
            expectVelocities(115, 127, 45, 127, "written again by the redo");
            expect(! song.undo.canRedo());
            expect(song.undo.undo());

            // A call begins no transaction: with another call in the caller's it is one step
            song.undo.beginNewTransaction("Edit Notes");
            NoteEdits::changeVelocities(clips, notes, -10, song.undo);
            NoteEdits::moveNotes(clips, notes, {{}, 2}, song.undo);
            expectVelocities(90, 110, 20, 117, "quieter");
            expectNote(first, notes[0], 62, 1.0, 0.5, "and two keys up");
            expectEquals(song.undo.getUndoDescription(), String("Edit Notes"));
            expect(song.undo.undo());
            expectVelocities(100, 120, 30, 127, "both undone");
            expectNote(first, notes[0], 60, 1.0, 0.5, "both undone");
            expect(! song.undo.canUndo(), "one step held the two calls");
        }

        beginTest("A change of velocity that changes no note writes nothing");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            const Trees loud {putAt(clip, 1.0, 127), putAt(clip, 2.0, 127)};
            const auto quiet = putAt(clip, 3.0, 1);
            const auto silent = putAt(clip, 4.0, 0);  // as a file may hold it
            const Trees all {loud[0], loud[1], quiet, silent};
            song.ready();

            expect(! NoteEdits::canChangeVelocities(only, all, 0), "no change");
            expectEquals(NoteEdits::changeVelocities(only, all, 0, song.undo), 0, "no change");
            expect(! NoteEdits::canChangeVelocities(only, loud, 5), "every note at the highest");
            expectEquals(NoteEdits::changeVelocities(only, loud, 5, song.undo), 0, "every note at the highest");
            expect(! NoteEdits::canChangeVelocities(only, {quiet, silent}, -5), "none above the lowest");
            expectEquals(NoteEdits::changeVelocities(only, {quiet, silent}, -5, song.undo), 0, "none above the lowest");
            expect(! NoteEdits::canChangeVelocities(only, {}, 5) && ! NoteEdits::canChangeVelocities({}, all, 5));
            expectEquals(NoteEdits::changeVelocities(only, {}, 5, song.undo), 0, "no notes");
            expectEquals(NoteEdits::changeVelocities({}, all, 5, song.undo), 0, "no clips");
            expect(! song.undo.canUndo(), "nothing was written");
            expectEquals(velocityOf(clip, silent), 0, "the note below the lowest is as it was");

            // With one note that can follow there is a change, and only what changes is written
            expect(NoteEdits::canChangeVelocities(only, all, 5));
            expectEquals(NoteEdits::changeVelocities(only, all, 5, song.undo), 2, "the two below the highest");
            expectEquals(velocityOf(clip, loud[0]), 127);
            expectEquals(velocityOf(clip, quiet), 6);
            expectEquals(velocityOf(clip, silent), 5, "in from below the lowest");
        }

        beginTest("A change of velocity leaves out a tree that is no note of the given clips");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            auto other = song.addClip(12.0, 8.0);
            auto left = song.addClip(24.0, 4.0);
            const auto mine = putAt(clip, 2.0, 50);
            const auto theirs = putAt(*other, 0.0, 50);
            const auto gone = putAt(clip, 0.0, 50);
            clip.getSequence().removeNote(*clip.getSequence().getNoteFor(gone), nullptr);
            // A clip that left the track is none of the track's clips any more, and its note none of theirs
            const auto orphan = putAt(*left, 0.0, 50);
            left->removeFromParent();
            song.ready();
            const auto stored = [](const Tree& note) { return static_cast<int>(note[tracktion::IDs::v]); };

            const Trees others {theirs, gone, Tree(), orphan};
            expect(! NoteEdits::canChangeVelocities(only, others, 7), "none of them is the clip's");
            expectEquals(NoteEdits::changeVelocities(only, others, 7, song.undo), 0);
            expect(! song.undo.canUndo(), "none of them was written");

            const Trees mixed {mine, theirs, gone, Tree(), orphan, mine};
            expectEquals(NoteEdits::changeVelocities(only, mixed, 7, song.undo), 1);
            expectEquals(velocityOf(clip, mine), 57, "the clip's own note, changed once though named twice");
            expectEquals(velocityOf(*other, theirs), 50, "another clip's note");
            expectEquals(stored(gone), 50, "a deleted note");
            expectEquals(stored(orphan), 50, "the note of a clip that left the track");

            // With its own clip among the clips the other note is of the group. A clip named twice is one
            // clip, and a null one is none
            expectEquals(NoteEdits::changeVelocities({other, nullptr, other, song.clip}, mixed, -7, song.undo), 2);
            expectEquals(velocityOf(*other, theirs), 43, "changed once by a call with its clip");
            expectEquals(velocityOf(clip, mine), 50);
        }

        beginTest("A looped clip's notes take a change of velocity, which places nothing");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const NoteEdits::Clips only {song.clip};
            const auto note = putAt(clip, 1.0, 64);
            clip.setLoopRangeBeats({at(0.0), at(4.0)});
            song.ready();
            expect(! NoteEdits::canPlaceNotes(clip));
            expect(NoteEdits::canChangeVelocities(only, {note}, 10));
            expectEquals(NoteEdits::changeVelocities(only, {note}, 10, song.undo), 1);
            expectEquals(velocityOf(clip, note), 74);
        }
    }
};

static NoteEditsTests noteEditsTests;

}  // namespace MoTool::Tests
