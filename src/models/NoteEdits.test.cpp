#include <JuceHeader.h>

#include "NoteEdits.h"

#include <limits>

namespace MoTool::Tests {

/** The edits of a MIDI clip's notes: what each writes, where a group stops, and what one undo takes back. */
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

        beginTest("A chord moved past the highest or the lowest key stops together");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const Trees chord {song.put(118, 1.0, 1.0), song.put(122, 1.0, 1.0), song.put(125, 1.5, 0.5)};
            expectEquals(NoteEdits::limitMove(clip, chord, {{}, 5}).keys, 2);
            const auto up = NoteEdits::moveNotes(clip, chord, {{}, 5}, song.undo);
            expectEquals(up.keys, 2, "as far as the highest note goes");
            expectBeats(up.beats, 0.0);
            expectNote(clip, chord[0], 120, 1.0, 1.0, "root");
            expectNote(clip, chord[1], 124, 1.0, 1.0, "third");
            expectNote(clip, chord[2], 127, 1.5, 0.5, "top");
            expectEquals(NoteEdits::moveNotes(clip, chord, {{}, 1}, song.undo).keys, 0, "at the top already");

            const auto down = NoteEdits::moveNotes(clip, chord, {{}, -200}, song.undo);
            expectEquals(down.keys, -120, "as far as the lowest note goes");
            expectNote(clip, chord[0], 0, 1.0, 1.0, "root");
            expectNote(clip, chord[1], 4, 1.0, 1.0, "third");
            expectNote(clip, chord[2], 7, 1.5, 0.5, "top");

            // A note alone is not held back by the chord it left
            expectEquals(NoteEdits::moveNotes(clip, {chord[2]}, {{}, 200}, song.undo).keys, 120);
            expectNote(clip, chord[2], 127, 1.5, 0.5, "alone");
            expectNote(clip, chord[0], 0, 1.0, 1.0, "not in the group");
        }

        beginTest("A group moved past its clip's start or end stops together");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const Trees notes {song.put(60, 1.0, 0.5), song.put(64, 1.5, 0.5), song.put(67, 3.0, 2.0)};
            expectBeats(NoteEdits::limitMove(clip, notes, {beats(-2.0), 0}).beats, -1.0);
            const auto earlier = NoteEdits::moveNotes(clip, notes, {beats(-2.0), 3}, song.undo);
            expectBeats(earlier.beats, -1.0, "as far as the earliest note goes");
            expectEquals(earlier.keys, 3, "time and keys are limited apart");
            expectNote(clip, notes[0], 63, 0.0, 0.5, "first");
            expectNote(clip, notes[1], 67, 0.5, 0.5, "second");
            expectNote(clip, notes[2], 70, 2.0, 2.0, "third");

            const auto later = NoteEdits::moveNotes(clip, notes, {beats(100.0), 0}, song.undo);
            expectBeats(later.beats, 4.0, "as far as the note that ends last goes");
            expectNote(clip, notes[0], 63, 4.0, 0.5, "first");
            expectNote(clip, notes[1], 67, 4.5, 0.5, "second");
            expectNote(clip, notes[2], 70, 6.0, 2.0, "third, ending with the clip");

            // Inside the limits a move is the move asked for
            expectBeats(NoteEdits::moveNotes(clip, notes, {beats(-0.75), -1}, song.undo).beats, -0.75);
            expectNote(clip, notes[0], 62, 3.25, 0.5, "first");
        }

        beginTest("A clip with an offset starts at a later beat of its own");
        {
            Song song(engine);
            auto& clip = *song.clip;
            song.setOffset(2.0);
            expectBeats(tracktion::toDuration(clip.getContentBeatAtTime(clip.getPosition().getStart())), 2.0,
                        "the fixture's offset");
            const Trees notes {song.put(60, 3.0, 0.5), song.put(64, 3.5, 1.0)};
            expectBeats(NoteEdits::moveNotes(clip, notes, {beats(-5.0), 0}, song.undo).beats, -1.0);
            expectNote(clip, notes[0], 60, 2.0, 0.5, "at the clip's start, not at its content's");
            expectNote(clip, notes[1], 64, 2.5, 1.0, "second");
            expectBeats(NoteEdits::moveNotes(clip, notes, {beats(50.0), 0}, song.undo).beats, 6.5);
            expectNote(clip, notes[1], 64, 9.0, 1.0, "ending with the clip, at its beat 10");
        }

        beginTest("A note outside its clip comes back in, and goes no further out");
        {
            Song song(engine);
            auto& clip = *song.clip;
            song.setOffset(2.0);
            const auto before = song.put(60, 1.0, 0.5);   // wholly before the clip's start
            const auto over = song.put(62, 9.5, 2.0);     // over the clip's end
            const auto inside = song.put(64, 5.0, 1.0);
            song.ready();

            expectBeats(NoteEdits::moveNotes(clip, {before, inside}, {beats(-0.5), 0}, song.undo).beats, 0.0);
            expectBeats(NoteEdits::moveNotes(clip, {over, inside}, {beats(0.5), 0}, song.undo).beats, 0.0);
            expectBeats(NoteEdits::resizeNotes(clip, {over, inside}, beats(0.5), grid, song.undo), 0.0);
            expect(! song.undo.canUndo(), "none of them wrote");

            expectBeats(NoteEdits::moveNotes(clip, {before}, {beats(1.5), 0}, song.undo).beats, 1.5);
            expectNote(clip, before, 60, 2.5, 0.5, "moved in from before the start");
            expectBeats(NoteEdits::moveNotes(clip, {over}, {beats(-2.0), 0}, song.undo).beats, -2.0);
            expectNote(clip, over, 62, 7.5, 2.0, "moved in from over the end");
            expectBeats(NoteEdits::moveNotes(clip, {over}, {beats(2.0), 0}, song.undo).beats, 0.5,
                        "and stops at it now");
        }

        beginTest("A resize keeps the shortest note at the given length, and the last end in the clip");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const Trees notes {song.put(60, 1.0, 0.5), song.put(64, 2.0, 1.0), song.put(67, 4.0, 2.0)};
            expectBeats(NoteEdits::limitResize(clip, notes, beats(-1.0), grid), -0.25);
            expectBeats(NoteEdits::resizeNotes(clip, notes, beats(-1.0), grid, song.undo), -0.25,
                        "as far as the shortest goes");
            expectNote(clip, notes[0], 60, 1.0, 0.25, "shortest, a grid step now");
            expectNote(clip, notes[1], 64, 2.0, 0.75, "second, its start kept");
            expectNote(clip, notes[2], 67, 4.0, 1.75, "third");
            expectBeats(NoteEdits::resizeNotes(clip, notes, beats(-0.1), grid, song.undo), 0.0, "no shorter than that");

            // A note shorter than the grid's step already is not made shorter, and can grow
            expectBeats(NoteEdits::resizeNotes(clip, notes, beats(-0.1), beats(1.0), song.undo), 0.0);
            expectBeats(NoteEdits::resizeNotes(clip, notes, beats(0.5), beats(1.0), song.undo), 0.5);
            expectNote(clip, notes[0], 60, 1.0, 0.75, "grown");

            expectBeats(NoteEdits::resizeNotes(clip, notes, beats(100.0), grid, song.undo), 1.75,
                        "as far as the last end goes");
            expectNote(clip, notes[0], 60, 1.0, 2.5, "first");
            expectNote(clip, notes[2], 67, 4.0, 4.0, "third, ending with the clip");

            // Whatever length is given, a note stays a tick long
            const double tick = NoteEdits::shortestNote.inBeats();
            expectBeats(NoteEdits::resizeNotes(clip, {notes[1]}, beats(-100.0), beats(0.0), song.undo), tick - 3.0);
            expectNote(clip, notes[1], 64, 2.0, tick, "a tick");
            expectBeats(NoteEdits::resizeNotes(clip, {notes[0]}, beats(-100.0), beats(-5.0), song.undo), tick - 2.5);
        }

        beginTest("Notes are deleted by their trees");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const Trees notes {song.put(60, 1.0, 0.5), song.put(64, 2.0, 1.0), song.put(67, 4.0, 2.0)};
            song.undo.beginNewTransaction("Delete Notes");
            expectEquals(NoteEdits::deleteNotes(clip, {notes[0], notes[2]}, song.undo), 2);
            expectEquals(clip.getSequence().getNumNotes(), 1);
            expect(clip.getSequence().getNoteFor(notes[1]) != nullptr, "the other note stays");
            expectEquals(NoteEdits::deleteNotes(clip, {notes[0]}, song.undo), 0, "a note is deleted once");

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
            const Trees notes {song.put(60, 1.0, 0.5), song.put(64, 2.0, 1.0), song.put(67, 4.0, 2.0)};
            const auto expectAsMade = [&](const String& what) {
                expectNote(clip, notes[0], 60, 1.0, 0.5, what);
                expectNote(clip, notes[1], 64, 2.0, 1.0, what);
                expectNote(clip, notes[2], 67, 4.0, 2.0, what);
            };

            song.undo.beginNewTransaction("Move Notes");
            NoteEdits::moveNotes(clip, notes, {beats(0.5), 2}, song.undo);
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
            NoteEdits::resizeNotes(clip, notes, beats(0.5), grid, song.undo);
            expectNote(clip, notes[0], 60, 1.0, 1.0, "resized");
            song.undo.undo();
            expectAsMade("the resize undone");
            expect(! song.undo.canUndo(), "in one step");
        }

        beginTest("A call begins no transaction: two calls in the caller's are one step");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const Trees notes {song.put(60, 1.0, 0.5), song.put(64, 2.0, 1.0)};
            song.undo.beginNewTransaction("Edit Notes");
            NoteEdits::moveNotes(clip, notes, {beats(1.0), 1}, song.undo);
            NoteEdits::resizeNotes(clip, notes, beats(0.5), grid, song.undo);
            const auto added = NoteEdits::addNote(clip, 72, at(6.0), beats(1.0), 100, song.undo);
            NoteEdits::deleteNotes(clip, {notes[1]}, song.undo);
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
            const Trees notes {song.put(127, 0.0, 0.25), song.put(0, 7.0, 1.0)};
            song.undo.beginNewTransaction("Nothing");

            // No notes: the limit of none is the delta asked for, so that it can be chained over clips
            const auto none = NoteEdits::moveNotes(clip, {}, {beats(1.0), 1}, song.undo);
            expectBeats(none.beats, 1.0);
            expectEquals(none.keys, 1);
            expectBeats(NoteEdits::resizeNotes(clip, {}, beats(1.0), grid, song.undo), 1.0);
            expectEquals(NoteEdits::deleteNotes(clip, {}, song.undo), 0);
            expect(! song.undo.canUndo(), "an empty list");

            // A group that fills its limits, and a delta of nothing
            const auto held = NoteEdits::moveNotes(clip, notes, {beats(-1.0), 1}, song.undo);
            expectBeats(held.beats, 0.0);
            expectEquals(held.keys, 0);
            expectBeats(NoteEdits::moveNotes(clip, notes, {beats(1.0), -1}, song.undo).beats, 0.0);
            expectBeats(NoteEdits::resizeNotes(clip, notes, beats(-1.0), grid, song.undo), 0.0);
            expectBeats(NoteEdits::resizeNotes(clip, notes, beats(1.0), grid, song.undo), 0.0);
            NoteEdits::moveNotes(clip, notes, {}, song.undo);
            NoteEdits::resizeNotes(clip, notes, {}, grid, song.undo);
            expect(! song.undo.canUndo(), "a group that cannot move");
            expectNote(clip, notes[0], 127, 0.0, 0.25, "untouched");
            expectNote(clip, notes[1], 0, 7.0, 1.0, "untouched");
        }

        beginTest("A tree that is no note of the clip is left out of a call");
        {
            Song song(engine);
            auto& clip = *song.clip;
            auto other = song.addClip(12.0, 8.0);
            const Trees mine {song.put(60, 2.0, 1.0), song.put(64, 2.0, 1.0)};
            const auto theirs = song.put(*other, 127, 0.0, 1.0);  // at its clip's start, on the highest key
            const auto gone = song.put(65, 0.0, 1.0);
            clip.getSequence().removeNote(*clip.getSequence().getNoteFor(gone), nullptr);
            song.ready();

            // Neither the other clip's note nor the deleted one limits the group, and neither is written
            const Trees mixed {mine[0], theirs, gone, Tree(), mine[1], mine[0]};
            const auto move = NoteEdits::moveNotes(clip, mixed, {beats(-1.0), 5}, song.undo);
            expectBeats(move.beats, -1.0);
            expectEquals(move.keys, 5);
            expectNote(clip, mine[0], 65, 1.0, 1.0, "the clip's first, moved once though named twice");
            expectNote(clip, mine[1], 69, 1.0, 1.0, "the clip's second");
            expectNote(*other, theirs, 127, 0.0, 1.0, "the other clip's note");

            expectBeats(NoteEdits::resizeNotes(clip, mixed, beats(0.5), grid, song.undo), 0.5);
            expectNote(clip, mine[0], 65, 1.0, 1.5, "resized once");
            expectNote(*other, theirs, 127, 0.0, 1.0, "the other clip's note");

            expectEquals(NoteEdits::deleteNotes(clip, mixed, song.undo), 2);
            expectEquals(clip.getSequence().getNumNotes(), 0);
            expectEquals(other->getSequence().getNumNotes(), 1, "the other clip keeps its note");

            // In its own clip's call the other note is the group
            expectEquals(NoteEdits::moveNotes(*other, mixed, {{}, -7}, song.undo).keys, -7);
            expectNote(*other, theirs, 120, 0.0, 1.0, "moved by its own clip's call");
        }

        beginTest("The limit of one clip, given to the next, is the move the notes of both can make");
        {
            Song song(engine);
            auto& first = *song.clip;
            auto second = song.addClip(12.0, 8.0);
            const Trees inFirst {song.put(60, 1.0, 1.0), song.put(70, 3.0, 1.0)};
            const Trees inSecond {song.put(*second, 62, 0.25, 1.0), song.put(*second, 125, 2.0, 0.5)};
            Trees all = inFirst;
            all.insert(all.end(), inSecond.begin(), inSecond.end());
            song.ready();

            NoteMove move {beats(-2.0), 9};
            move = NoteEdits::limitMove(first, all, move);
            expectBeats(move.beats, -1.0, "the first clip's notes can go a beat");
            expectEquals(move.keys, 9);
            move = NoteEdits::limitMove(*second, all, move);
            expectBeats(move.beats, -0.25, "the second clip's a quarter");
            expectEquals(move.keys, 2);

            song.undo.beginNewTransaction("Move Notes");
            NoteEdits::moveNotes(first, all, move, song.undo);
            NoteEdits::moveNotes(*second, all, move, song.undo);
            expectNote(first, inFirst[0], 62, 0.75, 1.0, "first clip");
            expectNote(first, inFirst[1], 72, 2.75, 1.0, "first clip");
            expectNote(*second, inSecond[0], 64, 0.0, 1.0, "second clip, at its start");
            expectNote(*second, inSecond[1], 127, 1.75, 0.5, "second clip, on the highest key");
            song.undo.undo();
            expectNote(first, inFirst[0], 60, 1.0, 1.0, "undone with the second clip's");
            expectNote(*second, inSecond[1], 125, 2.0, 0.5, "undone with the first clip's");
            expect(! song.undo.canUndo());

            auto change = NoteEdits::limitResize(first, all, beats(10.0), grid);
            expectBeats(change, 4.0);
            change = NoteEdits::limitResize(*second, all, change, grid);
            expectBeats(change, 4.0, "the first clip's limit is the smaller");
        }

        beginTest("A note's expression moves with it, and outlasts a shorter note");
        {
            Song song(engine);
            auto& clip = *song.clip;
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
            NoteEdits::moveNotes(clip, {note}, {beats(3.0), 7}, song.undo);
            expectNote(clip, note, 67, 5.0, 2.0, "moved");
            expectExpression("moved");

            song.undo.beginNewTransaction("Resize Notes");
            NoteEdits::resizeNotes(clip, {note}, beats(-1.0), grid, song.undo);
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
            const Trees notes {song.put(60, 1.0, 0.5), song.put(64, 2.0, 1.0)};
            expect(NoteEdits::canPlaceNotes(clip));
            clip.setLoopRangeBeats({at(0.0), at(4.0)});
            song.ready();
            expect(! NoteEdits::canPlaceNotes(clip));

            expect(! NoteEdits::addNote(clip, 60, at(1.0), beats(1.0), 100, song.undo).isValid());
            const auto move = NoteEdits::moveNotes(clip, notes, {beats(1.0), 1}, song.undo);
            expectBeats(move.beats, 0.0);
            expectEquals(move.keys, 0);
            expectBeats(NoteEdits::limitMove(clip, notes, {beats(1.0), 1}).beats, 0.0);
            expectBeats(NoteEdits::resizeNotes(clip, notes, beats(0.5), grid, song.undo), 0.0);
            expectBeats(NoteEdits::limitResize(clip, notes, beats(0.5), grid), 0.0);
            expect(! song.undo.canUndo(), "nothing was written");
            expectNote(clip, notes[0], 60, 1.0, 0.5, "untouched");
            expectEquals(clip.getSequence().getNumNotes(), 2);

            // With none of its notes in a call it limits nothing, as any clip
            expectEquals(NoteEdits::limitMove(clip, {}, {beats(1.0), 1}).keys, 1);

            expectEquals(NoteEdits::deleteNotes(clip, {notes[0]}, song.undo), 1);
            expectEquals(clip.getSequence().getNumNotes(), 1);
        }

        beginTest("A delta that is no number moves nothing");
        {
            Song song(engine);
            auto& clip = *song.clip;
            const Trees notes {song.put(60, 1.0, 0.5)};
            const auto noNumber = beats(std::numeric_limits<double>::quiet_NaN());
            const auto endless = beats(std::numeric_limits<double>::infinity());
            expectBeats(NoteEdits::moveNotes(clip, notes, {noNumber, 2}, song.undo).beats, 0.0);
            expectNote(clip, notes[0], 62, 1.0, 0.5, "its key moved, its start did not");
            expectBeats(NoteEdits::moveNotes(clip, notes, {endless, 0}, song.undo).beats, 0.0);
            expectBeats(NoteEdits::moveNotes(clip, notes, {-endless, 0}, song.undo).beats, 0.0);
            expectBeats(NoteEdits::resizeNotes(clip, notes, noNumber, grid, song.undo), 0.0);
            expectBeats(NoteEdits::resizeNotes(clip, notes, endless, grid, song.undo), 0.0);
            expectNote(clip, notes[0], 62, 1.0, 0.5, "as it was");
            expect(! NoteEdits::addNote(clip, 60, at(1.0), endless, 100, song.undo).isValid(),
                   "no note without an end");
            expectBeats(NoteEdits::resizeNotes(clip, notes, beats(-1.0), noNumber, song.undo),
                        NoteEdits::shortestNote.inBeats() - 0.5, "a shortest length that is no number is a tick");
        }
    }
};

static NoteEditsTests noteEditsTests;

}  // namespace MoTool::Tests
