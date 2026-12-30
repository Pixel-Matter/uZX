#include <JuceHeader.h>

#include "TrackNotes.h"

#include "../../models/InstrumentPalette.h"
#include "../../models/NoteEdits.h"
#include "../../models/PsgClip.h"
#include "../../util/Helpers.h"
#include "../../util/TestHelpers.h"

#include <utility>

namespace MoTool::Tests {

/** A track's notes for the note editor: its rows, its selection, and that the selection outlives no note. */
class TrackNotesTests : public juce::UnitTest
{
public:
    TrackNotesTests() : juce::UnitTest("TrackNotes", "MoTool") {}

    using Tree = juce::ValueTree;
    using Trees = std::vector<juce::ValueTree>;

    static tracktion::BeatPosition at(double beat) { return tracktion::BeatPosition::fromBeats(beat); }
    static tracktion::BeatDuration beats(double count) { return tracktion::BeatDuration::fromBeats(count); }

    /** An edit with one track, and a SelectionManager that knows of no edit, as the app's does. */
    struct Song
    {
        explicit Song(tracktion::Engine& engine)
            : edit(tracktion::Edit::createSingleTrackEdit(engine)),
              track(tracktion::getAudioTracks(*edit)[0]),
              undo(edit->getUndoManager()),
              selection(engine) {
            ready();
        }

        /** The project's time of one of its beats. */
        tracktion::TimePosition time(double beat) const { return edit->tempoSequence.toTime(at(beat)); }
        tracktion::TimeRange time(double fromBeat, double toBeat) const { return {time(fromBeat), time(toBeat)}; }

        tracktion::MidiClip::Ptr addClip(tracktion::AudioTrack& to, double startBeat, double lengthInBeats) {
            return to.insertMIDIClip("notes", time(startBeat, startBeat + lengthInBeats), nullptr);
        }
        tracktion::MidiClip::Ptr addClip(double startBeat, double lengthInBeats) {
            return addClip(*track, startBeat, lengthInBeats);
        }

        void addPsgClip(double startBeat, double lengthInBeats) {
            const uZX::PsgRegsFrame tone {{uZX::PsgRegType::VolumeA, 15}};
            uZX::PsgData data {std::vector<uZX::PsgRegsFrame>(50, tone), {50.0, 1}};
            PsgClip::insertTo(*track, data, {time(startBeat, startBeat + lengthInBeats), {}}, "PSG");
        }

        /** A note at a beat of its clip, written as the fixture's own, outside undo. */
        Tree put(tracktion::MidiClip& clip, int key, double start, double length) {
            return clip.getSequence().addNote(key, at(start), beats(length), 100, 0, nullptr)->state;
        }

        /** What was set up is not to undo. */
        void ready() { undo.clearUndoHistory(); }

        /** The notes the SelectionManager holds, if it holds any. */
        tracktion::SelectedMidiEvents* selectedEvents() const {
            return selection.getFirstItemOfType<tracktion::SelectedMidiEvents>();
        }
        int numSelectedInManager() const {
            const auto* events = selectedEvents();
            return events != nullptr ? events->getNumSelected() : 0;
        }

        std::unique_ptr<tracktion::Edit> edit;
        tracktion::AudioTrack::Ptr track;
        juce::UndoManager& undo;
        tracktion::SelectionManager selection;
    };

    void expectTime(tracktion::TimeRange actual, tracktion::TimeRange expected, const String& what) {
        const double start = expected.getStart().inSeconds(), end = expected.getEnd().inSeconds();
        expectWithinAbsoluteError(actual.getStart().inSeconds(), start, 1.0e-9, what + ": start");
        expectWithinAbsoluteError(actual.getEnd().inSeconds(), end, 1.0e-9, what + ": end");
    }

    void expectBeats(tracktion::BeatRange actual, double start, double end, const String& what) {
        expectWithinAbsoluteError(actual.getStart().inBeats(), start, 1.0e-9, what + ": start beat");
        expectWithinAbsoluteError(actual.getEnd().inBeats(), end, 1.0e-9, what + ": end beat");
    }

    /** The rows a preview gave are the rows of now, whatever their order. */
    void expectSameRows(const std::vector<TrackNotes::Note>& preview, const std::vector<TrackNotes::Note>& now,
                        const String& what) {
        expectEquals((int) preview.size(), (int) now.size(), what + ": as many rows");
        for (const auto& row : preview) {
            const auto found = std::ranges::find(now, row.state, &TrackNotes::Note::state);
            if (found == now.end()) {
                expect(false, what + ": a row of the preview is no row now");
                continue;
            }
            const auto label = what + ", key " + String(found->key);
            expect(row.clip == found->clip && row.selected == found->selected, label);
            expectEquals(row.key, found->key, label);
            expectEquals(row.velocity, found->velocity, label);
            expectBeats(row.beats, found->beats.getStart().inBeats(), found->beats.getEnd().inBeats(), label);
            expectTime(row.time, found->time, label);
        }
    }

    void expectSelected(TrackNotes& notes, const Trees& expected, const String& what) {
        const auto selected = notes.getSelectedNotes();
        expect(selected == expected, what + ": " + String(selected.size()) + " selected");
        int rows = 0;
        for (const auto& note : notes.getNotes())
            if (note.selected)
                ++rows;
        expectEquals(rows, (int) expected.size(), what + ": the rows say the same");
    }

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];

        beginTest("The rows are the notes of every MIDI clip, in the project's time, and of no PSG clip");
        {
            Song song(engine);
            auto first = song.addClip(4.0, 8.0);
            auto second = song.addClip(16.0, 4.0);
            song.addPsgClip(24.0, 4.0);
            const Trees inFirst {song.put(*first, 60, 1.0, 0.5), song.put(*first, 64, 2.0, 1.0)};
            const auto inSecond = song.put(*second, 67, 0.0, 2.0);
            if (auto* loud = second->getSequence().getNoteFor(inSecond))
                loud->setVelocity(31, nullptr);

            TrackNotes notes(*song.track, song.selection);
            expectEquals((int) song.track->getClips().size(), 3, "the track has a PSG clip too");
            expectEquals((int) notes.getClips().size(), 2);
            expect(notes.getClips()[0] == first && notes.getClips()[1] == second, "in the track's order");

            const auto rows = notes.getNotes();
            expectEquals((int) rows.size(), 3);
            if (rows.size() == 3) {
                expect(rows[0].clip == first && rows[0].state == inFirst[0]);
                expectEquals(rows[0].key, 60);
                expectEquals(rows[0].velocity, 100);
                expectTime(rows[0].time, song.time(5.0, 5.5), "a beat into the clip at beat 4");
                expectBeats(rows[0].beats, 5.0, 5.5, "in the project's beats");
                expect(! rows[0].selected);
                expect(rows[1].clip == first && rows[1].state == inFirst[1]);
                expectEquals(rows[1].key, 64);
                expectTime(rows[1].time, song.time(6.0, 7.0), "second");
                expect(rows[2].clip == second && rows[2].state == inSecond);
                expectEquals(rows[2].key, 67);
                expectEquals(rows[2].velocity, 31);
                expectTime(rows[2].time, song.time(16.0, 18.0), "at the start of the clip at beat 16");
                expectBeats(rows[2].beats, 16.0, 18.0, "in the project's beats");
            }
        }

        beginTest("The clip at a time is the last of the track's MIDI clips there, the one whose notes are on top");
        {
            Song song(engine);
            auto under = song.addClip(4.0, 8.0);
            auto over = song.addClip(8.0, 8.0);  // over the second half of the first
            song.addPsgClip(24.0, 4.0);
            TrackNotes notes(*song.track, song.selection);
            expectEquals((int) notes.getClips().size(), 2);
            expect(notes.getClips()[0] == under && notes.getClips()[1] == over);
            const auto at = [&](double beat) { return notes.getClipAt(song.time(beat)); };
            expect(at(4.0) == under && at(7.9) == under, "one clip there: that one");
            expect(at(8.0) == over && at(11.9) == over, "two: the later in the track's order");
            expect(at(12.0) == over && at(15.9) == over, "past the end of the first");
            expect(at(3.9) == nullptr && at(16.0) == nullptr, "none before the first, nor at the end of the last");
            expect(at(25.0) == nullptr, "a PSG clip is none of them");

            // The engine sorts a track's clips by their starts: the clip moved to start later is the last now
            under->setStart(song.time(10.0), false, true);
            TestHelpers::flushMessageQueue();
            expect(notes.getClips().size() == 2 && notes.getClips()[1] == under);
            expect(at(8.0) == over && at(9.9) == over, "before it");
            expect(at(10.0) == under && at(15.9) == under && at(17.9) == under, "the clip that starts later, where both are");
        }

        beginTest("A track without a MIDI clip has no notes, and nothing to select");
        {
            Song song(engine);
            song.addPsgClip(0.0, 4.0);
            TrackNotes notes(*song.track, song.selection);
            expect(notes.getClips().empty());
            expect(notes.getNotes().empty());
            notes.selectOnly(Tree());
            notes.toggle(Tree());
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            notes.deselectAll();
            expect(notes.getSelectedNotes().empty());
            expectEquals(song.selection.getNumObjectsSelected(), 0);
        }

        beginTest("A row is the part of a note inside its clip");
        {
            Song song(engine);
            auto clip = song.addClip(4.0, 8.0);
            // The clip's content starts two beats before the clip: the clip is its own beats 2 to 10
            clip->setOffset(clip->getPosition().getStart() - song.time(2.0));
            song.put(*clip, 60, 1.0, 0.5);    // wholly before the clip's start
            song.put(*clip, 61, 1.5, 1.0);    // over its start
            song.put(*clip, 64, 5.0, 1.0);    // inside
            song.put(*clip, 62, 9.5, 2.0);    // over its end
            song.put(*clip, 63, 10.0, 1.0);   // wholly past its end

            TrackNotes notes(*song.track, song.selection);
            const auto rows = notes.getNotes();
            expectEquals((int) rows.size(), 3);
            if (rows.size() == 3) {
                expectEquals(rows[0].key, 61);
                expectTime(rows[0].time, song.time(4.0, 4.5), "cut at the clip's start");
                expectBeats(rows[0].beats, 3.5, 4.5, "the whole note, from before its clip");
                expectEquals(rows[1].key, 64);
                expectTime(rows[1].time, song.time(7.0, 8.0), "inside, two beats later than in the clip");
                expectBeats(rows[1].beats, 7.0, 8.0, "all of it is shown");
                expectEquals(rows[2].key, 62);
                expectTime(rows[2].time, song.time(11.5, 12.0), "cut at the clip's end");
                expectBeats(rows[2].beats, 11.5, 13.5, "the whole note, to past its clip");
            }

            // A rectangle selects what is shown
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            expectEquals((int) notes.getSelectedNotes().size(), 3);
        }

        beginTest("Selected notes are in the SelectionManager, alone");
        {
            Song song(engine);
            auto clip = song.addClip(4.0, 8.0);
            const Trees made {song.put(*clip, 60, 1.0, 1.0), song.put(*clip, 64, 2.0, 1.0),
                              song.put(*clip, 67, 3.0, 1.0)};
            TrackNotes notes(*song.track, song.selection);
            expectSelected(notes, {}, "at first");
            expectEquals(song.selection.getNumObjectsSelected(), 0);

            song.selection.selectOnly(*clip);
            notes.selectOnly(made[1]);
            expectSelected(notes, {made[1]}, "one note");
            expectEquals(song.selection.getNumObjectsSelected(), 1, "the clip is not selected any more");
            expectEquals(song.numSelectedInManager(), 1);

            notes.selectOnly(made[2]);
            expectSelected(notes, {made[2]}, "another, alone");

            notes.selectOnly(Tree());
            notes.selectOnly(clip->state);
            expectSelected(notes, {made[2]}, "a tree that is no note changes nothing");

            notes.deselectAll();
            expectSelected(notes, {}, "none");
            expectEquals(song.selection.getNumObjectsSelected(), 0);

            // With no note selected, what else is selected stays
            song.selection.selectOnly(*clip);
            notes.deselectAll();
            expect(song.selection.isSelected(*clip));
        }

        beginTest("toggle adds a note to the selected ones, or takes it out");
        {
            Song song(engine);
            auto clip = song.addClip(4.0, 8.0);
            const Trees made {song.put(*clip, 60, 1.0, 1.0), song.put(*clip, 64, 2.0, 1.0),
                              song.put(*clip, 67, 3.0, 1.0)};
            TrackNotes notes(*song.track, song.selection);

            notes.toggle(made[2]);
            expectSelected(notes, {made[2]}, "the first");
            notes.toggle(made[0]);
            expectSelected(notes, {made[0], made[2]}, "a second, in the notes' order");
            notes.toggle(Tree());
            expectSelected(notes, {made[0], made[2]}, "a tree that is no note changes nothing");
            notes.toggle(made[2]);
            expectSelected(notes, {made[0]}, "one taken out");
            expectEquals(song.numSelectedInManager(), 1);
            notes.toggle(made[0]);
            expectSelected(notes, {}, "the last taken out");
            expectEquals(song.selection.getNumObjectsSelected(), 0, "and with it the selection from its manager");
        }

        beginTest("selectInRect selects the notes that sound in a time range on a range of keys");
        {
            Song song(engine);
            auto first = song.addClip(4.0, 8.0);
            auto second = song.addClip(16.0, 4.0);
            const Trees made {song.put(*first, 60, 1.0, 1.0),    // beats 5 to 6
                              song.put(*first, 64, 2.0, 2.0),    // beats 6 to 8
                              song.put(*first, 72, 2.0, 1.0),    // beats 6 to 7, high
                              song.put(*second, 62, 0.0, 1.0),   // beats 16 to 17
                              song.put(*second, 65, 2.0, 1.0)};  // beats 18 to 19
            TrackNotes notes(*song.track, song.selection);

            notes.selectInRect(song.time(5.5, 16.5), 60, 64);
            expectSelected(notes, {made[0], made[1], made[3]}, "in two clips, the high note left out");
            expectEquals(song.numSelectedInManager(), 3);

            notes.selectInRect(song.time(6.0, 7.0), 61, 127);
            expectSelected(notes, {made[1], made[2]}, "anew; a note that ends at the rectangle's start is out");

            notes.selectInRect(song.time(18.5, 30.0), 65, 65);
            expectSelected(notes, {made[4]}, "and none of those before");

            notes.selectInRect(song.time(40.0, 50.0), 0, 127);
            expectSelected(notes, {}, "an empty rectangle selects nothing");
            expectEquals(song.selection.getNumObjectsSelected(), 0);

            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            expectSelected(notes, made, "every note");
        }

        beginTest("A rectangle can add its notes to the selected ones");
        {
            Song song(engine);
            auto first = song.addClip(4.0, 8.0);
            auto second = song.addClip(16.0, 4.0);
            const Trees made {song.put(*first, 60, 1.0, 1.0),    // beats 5 to 6
                              song.put(*first, 64, 2.0, 2.0),    // beats 6 to 8
                              song.put(*first, 72, 2.0, 1.0),    // beats 6 to 7, high
                              song.put(*second, 62, 0.0, 1.0),   // beats 16 to 17
                              song.put(*second, 65, 2.0, 1.0)};  // beats 18 to 19
            TrackNotes notes(*song.track, song.selection);

            notes.selectInRect(song.time(5.0, 5.5), 60, 60);
            expectSelected(notes, {made[0]}, "one");
            notes.selectInRect(song.time(16.0, 20.0), 0, 127, true);
            expectSelected(notes, {made[0], made[3], made[4]}, "added to, in another clip");
            notes.selectInRect(song.time(5.0, 6.5), 0, 127, true);
            expectSelected(notes, made, "a note that was selected already stays so");
            expectEquals(song.numSelectedInManager(), 5, "and is there once");
            notes.selectInRect(song.time(40.0, 50.0), 0, 127, true);
            expectSelected(notes, made, "an empty rectangle adds nothing, and takes nothing out");
            notes.selectInRect(song.time(6.5, 7.0), 72, 72);
            expectSelected(notes, {made[2]}, "without adding, the rectangle's notes alone again");

            notes.deselectAll();
            notes.selectInRect(song.time(18.0, 19.0), 0, 127, true);
            expectSelected(notes, {made[4]}, "added to no selection: the rectangle's");
            // The notes that were selected before something else was are not selected any more
            song.selection.selectOnly(*first);
            notes.selectInRect(song.time(5.0, 5.5), 0, 127, true);
            expectSelected(notes, {made[0]}, "a clip was selected: there is nothing to add to");
            expect(! song.selection.isSelected(*first), "and the notes take its place");
        }

        beginTest("The rows a rectangle would select are told before it selects, and nothing is selected by asking");
        {
            Song song(engine);
            auto first = song.addClip(4.0, 8.0);
            auto second = song.addClip(16.0, 4.0);
            first->setOffset(first->getPosition().getStart() - song.time(2.0));  // the clip is its own beats 2 to 10
            const Trees made {song.put(*first, 60, 3.0, 1.0),     // beats 5 to 6
                              song.put(*first, 64, 4.0, 2.0),     // beats 6 to 8
                              song.put(*first, 72, 4.0, 1.0),     // beats 6 to 7, high
                              song.put(*first, 61, 9.5, 2.0),     // beats 11.5 to 13.5, cut at the clip's end, 12
                              song.put(*second, 62, 0.0, 1.0),    // beats 16 to 17
                              song.put(*second, 65, 2.0, 1.0)};   // beats 18 to 19
            song.ready();
            TrackNotes notes(*song.track, song.selection);
            const auto selectedIn = [](const std::vector<TrackNotes::Note>& rows) {
                Trees selected;
                for (const auto& row : rows)
                    if (row.selected)
                        selected.push_back(row.state);
                return selected;
            };

            notes.selectOnly(made[0]);
            auto shown = notes.getNotesSelectedInRect(song.time(6.5, 16.5), 60, 64, false);
            expect(selectedIn(shown) == Trees {made[1], made[3], made[4]}, "in two clips, the high note left out");
            expectSelected(notes, {made[0]}, "the selection is as it was");
            expectEquals(song.numSelectedInManager(), 1);
            {
                // Rows as getNotes() gives them, but for what is selected
                auto now = notes.getNotes();
                expectEquals((int) shown.size(), (int) now.size());
                for (auto& row : now)
                    row.selected = row.state == made[1] || row.state == made[3] || row.state == made[4];
                expectSameRows(shown, now, "a rectangle's rows");
                for (size_t i = 0; i < shown.size() && i < now.size(); ++i)
                    expect(shown[i].state == now[i].state, "in the order of now");
            }
            shown = notes.getNotesSelectedInRect(song.time(6.5, 16.5), 60, 64, true);
            expect(selectedIn(shown) == Trees {made[0], made[1], made[3], made[4]}, "with those selected already");
            shown = notes.getNotesSelectedInRect(song.time(40.0, 50.0), 0, 127, false);
            expect(selectedIn(shown).empty(), "an empty rectangle would leave none selected");
            shown = notes.getNotesSelectedInRect(song.time(40.0, 50.0), 0, 127, true);
            expect(selectedIn(shown) == Trees {made[0]}, "or the ones of before");
            shown = notes.getNotesSelectedInRect(song.time(12.0, 13.0), 0, 127, false);
            expect(selectedIn(shown).empty(), "a note's part outside its clip is in no rectangle");
            expectSelected(notes, {made[0]}, "still");
            expect(! song.undo.canUndo(), "and nothing is written");

            // What is told is what selectInRect then selects
            const std::pair<double, double> times[] {{0.0, 100.0}, {5.5, 6.0}, {6.0, 7.0}, {11.0, 12.0}, {12.0, 16.0},
                                                    {16.5, 18.5}, {7.0, 7.0}};
            const std::pair<int, int> keys[] {{0, 127}, {60, 64}, {61, 62}, {65, 127}, {64, 60}};
            for (const auto& [from, to] : times)
                for (const auto& [lowest, highest] : keys)
                    for (const bool add : {false, true}) {
                        const auto told = selectedIn(notes.getNotesSelectedInRect(song.time(from, to), lowest, highest, add));
                        notes.selectInRect(song.time(from, to), lowest, highest, add);
                        expect(notes.getSelectedNotes() == told,
                               "beats " + String(from) + " to " + String(to) + ", keys " + String(lowest) + " to "
                                   + String(highest) + (add ? ", added" : ""));
                    }
        }

        beginTest("Selecting something else leaves no note selected");
        {
            Song song(engine);
            auto clip = song.addClip(4.0, 8.0);
            const Trees made {song.put(*clip, 60, 1.0, 1.0), song.put(*clip, 64, 2.0, 1.0)};
            TrackNotes notes(*song.track, song.selection);

            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            expectSelected(notes, made, "both");
            song.selection.selectOnly(*song.track);
            expectSelected(notes, {}, "the track is selected");
            expect(song.selectedEvents() == nullptr);

            // The selection is used again, and holds nothing of before
            notes.toggle(made[1]);
            expectSelected(notes, {made[1]}, "one, and not the two of before");
            expect(! song.selection.isSelected(*song.track));

            song.selection.deselectAll();
            expectSelected(notes, {}, "nothing is selected");
        }

        beginTest("A selected note that goes leaves the selection, by a delete or an undo");
        {
            Song song(engine);
            auto clip = song.addClip(4.0, 8.0);
            const auto kept = song.put(*clip, 60, 1.0, 1.0);
            song.ready();
            TrackNotes notes(*song.track, song.selection);

            song.undo.beginNewTransaction("Add Note");
            const auto added = NoteEdits::addNote(*clip, 64, at(2.0), beats(1.0), 100, song.undo);
            notes.toggle(kept);
            notes.toggle(added);
            expectSelected(notes, {kept, added}, "both");

            song.undo.undo();
            expectEquals((int) notes.getNotes().size(), 1);
            expectSelected(notes, {kept}, "the note that was added is no note any more");
            expectEquals(song.numSelectedInManager(), 1, "nor has the manager an entry for it");

            song.undo.redo();
            expectEquals((int) notes.getNotes().size(), 2);
            expectSelected(notes, {kept}, "it is back, and not selected");
            notes.toggle(added);
            expectSelected(notes, {kept, added}, "and can be selected, by the tree it had");

            song.undo.beginNewTransaction("Delete Notes");
            NoteEdits::deleteNotes({clip}, {added}, song.undo);
            expectSelected(notes, {kept}, "deleted");
            NoteEdits::deleteNotes({clip}, {kept}, song.undo);
            expectSelected(notes, {}, "the last one deleted");
            expectEquals(song.selection.getNumObjectsSelected(), 0, "the manager holds no empty selection");

            song.undo.undo();
            expectEquals((int) notes.getNotes().size(), 2);
            expectSelected(notes, {}, "brought back, not selected");
        }

        beginTest("Moved and resized notes stay selected");
        {
            Song song(engine);
            auto clip = song.addClip(4.0, 8.0);
            const Trees made {song.put(*clip, 60, 1.0, 1.0), song.put(*clip, 64, 2.0, 1.0)};
            TrackNotes notes(*song.track, song.selection);
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);

            song.undo.beginNewTransaction("Move Notes");
            NoteEdits::moveNotes(notes.getClips(), notes.getSelectedNotes(), {beats(1.0), 2}, song.undo);
            NoteEdits::resizeNotes(notes.getClips(), notes.getSelectedNotes(), beats(0.5), beats(0.25), song.undo);
            expectSelected(notes, made, "after the edits");
            const auto rows = notes.getNotes();
            expectEquals((int) rows.size(), 2);
            if (rows.size() == 2) {
                expectEquals(rows[0].key, 62);
                expectTime(rows[0].time, song.time(6.0, 7.5), "moved a beat and made longer");
            }
            song.undo.undo();
            expectSelected(notes, made, "after their undo");
        }

        beginTest("A clip added to the track or taken from it starts the selection anew, empty");
        {
            Song song(engine);
            auto first = song.addClip(4.0, 8.0);
            const auto inFirst = song.put(*first, 60, 1.0, 1.0);
            song.ready();
            TrackNotes notes(*song.track, song.selection);
            notes.selectOnly(inFirst);
            expectEquals(song.numSelectedInManager(), 1);

            song.undo.beginNewTransaction("Add Clip");
            auto second = song.addClip(16.0, 4.0);
            expect(song.selectedEvents() == nullptr, "the manager lost the selection with the clip's arrival");
            expectSelected(notes, {}, "after a clip was added");
            expectEquals((int) notes.getClips().size(), 2);

            const auto inSecond = song.put(*second, 62, 0.0, 1.0);
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            expectSelected(notes, {inFirst, inSecond}, "the new selection knows both clips");

            song.undo.beginNewTransaction("Delete Clip");
            second->removeFromParent();
            expect(song.selectedEvents() == nullptr, "the manager lost the selection with the clip");
            expectSelected(notes, {}, "after a clip was deleted");
            expectEquals((int) notes.getClips().size(), 1);
            expectEquals((int) notes.getNotes().size(), 1, "the deleted clip's notes are no rows");
            notes.selectOnly(inSecond);
            expectSelected(notes, {}, "nor to select");
            notes.selectOnly(inFirst);
            expectSelected(notes, {inFirst}, "the other clip's are");

            song.undo.undo();
            expectSelected(notes, {}, "after the delete was undone");
            expectEquals((int) notes.getClips().size(), 2);
            expectEquals((int) notes.getNotes().size(), 2);
            notes.selectOnly(inSecond);
            expectSelected(notes, {inSecond}, "the clip's notes are its own again");

            // A PSG clip is none of the selection's clips
            song.addPsgClip(24.0, 4.0);
            expectSelected(notes, {inSecond}, "after a PSG clip was added");
            expectEquals((int) notes.getClips().size(), 2);
        }

        beginTest("Clips that change places start the selection anew too");
        {
            Song song(engine);
            auto first = song.addClip(4.0, 8.0);
            auto second = song.addClip(16.0, 4.0);
            const auto inFirst = song.put(*first, 60, 1.0, 1.0);
            const auto inSecond = song.put(*second, 62, 0.0, 1.0);
            TestHelpers::flushMessageQueue();
            TrackNotes notes(*song.track, song.selection);
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            expectSelected(notes, {inFirst, inSecond}, "both");

            // The engine sorts a track's clips by their starts, a moment after one moved
            first->setStart(song.time(32.0), false, true);
            TestHelpers::flushMessageQueue();
            const auto clips = notes.getClips();
            expect(clips.size() == 2 && clips[0] == second && clips[1] == first, "in the track's new order");
            expectSelected(notes, {}, "after the clips changed places");
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            expectSelected(notes, {inSecond, inFirst}, "both, in the new order");
        }

        beginTest("A clip that loses its sequence takes the selection with it, at once");
        {
            Song song(engine);
            auto clip = song.addClip(4.0, 8.0);
            const Trees made {song.put(*clip, 60, 1.0, 1.0), song.put(*clip, 64, 2.0, 1.0)};
            song.ready();
            TrackNotes notes(*song.track, song.selection);
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            expectEquals(song.numSelectedInManager(), 2);

            // The sequence frees its notes and tells no selection: one left in the manager would point at freed
            // notes. Nothing in μZX takes a sequence from a clip on its track: the undo of a clip's making takes
            // the clip first, as the test of it below says
            song.undo.beginNewTransaction("Remove Sequence");
            clip->state.removeChild(clip->state.getChildWithName(tracktion::IDs::SEQUENCE), &song.undo);
            expect(song.selectedEvents() == nullptr, "before TrackNotes is asked anything");
            expectEquals(song.selection.getNumObjectsSelected(), 0);
            song.selection.deleteSelected();
            expect(notes.getClips().empty(), "a clip without a sequence has no notes to edit");
            expect(notes.getNotes().empty());
            notes.selectOnly(made[0]);
            expectSelected(notes, {}, "nothing to select");

            song.undo.undo();
            expectEquals((int) notes.getNotes().size(), 2, "the sequence is back, with its notes");
            expectSelected(notes, {}, "not selected");
            notes.selectOnly(made[1]);
            expectSelected(notes, {made[1]}, "and selected again");
        }

        beginTest("Delete removes the selected notes of every clip, as one undo step named Delete Notes");
        {
            Song song(engine);
            auto first = song.addClip(4.0, 8.0);
            auto second = song.addClip(16.0, 4.0);
            const Trees made {song.put(*first, 60, 1.0, 1.0), song.put(*first, 64, 2.0, 2.0),
                              song.put(*second, 62, 0.0, 1.0), song.put(*second, 65, 2.0, 1.0)};
            song.ready();
            TrackNotes notes(*song.track, song.selection);
            notes.selectInRect(song.time(5.5, 16.5), 0, 127);
            expectSelected(notes, {made[0], made[1], made[2]}, "three of the four, in two clips");

            song.selection.deleteSelected();
            expectEquals(first->getSequence().getNumNotes(), 0);
            expectEquals(second->getSequence().getNumNotes(), 1);
            expect(second->getSequence().getNoteFor(made[3]) != nullptr, "the note that was not selected stays");
            expectSelected(notes, {}, "after the delete");
            expectEquals(song.selection.getNumObjectsSelected(), 0);
            expectEquals(song.undo.getUndoDescription(), String("Delete Notes"));

            song.undo.undo();
            expectEquals(first->getSequence().getNumNotes(), 2, "one undo brings the notes of both clips back");
            expectEquals(second->getSequence().getNumNotes(), 2);
            expect(! song.undo.canUndo(), "it was one step");
            expectEquals((int) notes.getNotes().size(), 4);
            expectSelected(notes, {}, "the notes that are back are not selected");

            song.undo.redo();
            expectEquals(first->getSequence().getNumNotes(), 0);
            expectEquals(second->getSequence().getNumNotes(), 1);

            // Without selected notes Delete is the selected thing's, and the notes stay
            song.undo.undo();
            song.ready();
            song.selection.deselectAll();
            song.selection.deleteSelected();
            expectEquals((int) notes.getNotes().size(), 4);
            expect(! song.undo.canUndo());

            // A selection of no notes begins no step. No manager keeps one, so its class is asked itself
            tracktion::SelectedMidiEvents none({first.get(), second.get()});
            song.undo.beginNewTransaction("Before");
            if (auto* deleter = tracktion::SelectableClass::findClassFor(none))
                deleter->deleteSelected({&song.selection, {&none}, false});
            else
                expect(false, "no class for the selection of notes");
            expectEquals(song.undo.getCurrentTransactionName(), String("Before"));
            expectEquals((int) notes.getNotes().size(), 4);
        }

        beginTest("The rows of a move or a resize not yet made are the rows it leaves, and nothing is written");
        {
            Song song(engine);
            auto first = song.addClip(4.0, 8.0);
            auto second = song.addClip(16.0, 4.0);
            // The first clip's content starts two beats before it: the clip is its own beats 2 to 10
            first->setOffset(first->getPosition().getStart() - song.time(2.0));
            const auto overStart = song.put(*first, 61, 1.5, 1.0);
            const auto inFirst = song.put(*first, 64, 5.0, 1.0);    // beats 7 to 8 of the project
            const auto overEnd = song.put(*first, 62, 9.5, 2.0);    // beats 11.5 to 13.5, cut at 12
            const auto inSecond = song.put(*second, 67, 1.0, 0.5);  // beats 17 to 17.5
            const auto unselected = song.put(*second, 72, 2.0, 1.0);
            song.ready();
            TrackNotes notes(*song.track, song.selection);
            const auto rowOf = [](const std::vector<TrackNotes::Note>& rows, const Tree& state) {
                const auto found = std::ranges::find(rows, state, &TrackNotes::Note::state);
                return found != rows.end() ? *found : TrackNotes::Note();
            };
            const auto grid = beats(0.25);

            // A group in two clips: the second clip's end stops it after two and a half beats
            notes.toggle(inFirst);
            notes.toggle(inSecond);
            const auto before = notes.getNotes();
            const NoteEdits::NoteMove wanted {beats(3.0), 2};
            const auto moved = notes.getNotesMovedBy(wanted);
            expectSameRows(before, notes.getNotes(), "the rows of now");
            expect(! song.undo.canUndo(), "a preview writes nothing");
            expectBeats(rowOf(moved, inFirst).beats, 9.5, 10.5, "the first clip's note, as far as the second's can go");
            expectEquals(rowOf(moved, inFirst).key, 66);
            expectBeats(rowOf(moved, inSecond).beats, 19.5, 20.0, "the second clip's, at its clip's end");
            expectTime(rowOf(moved, inSecond).time, song.time(19.5, 20.0), "its time follows");
            expectBeats(rowOf(moved, unselected).beats, 18.0, 19.0, "a note that is not selected stays");
            expect(rowOf(moved, inFirst).selected && ! rowOf(moved, unselected).selected);

            song.undo.beginNewTransaction("Move Notes");
            NoteEdits::moveNotes(notes.getClips(), notes.getSelectedNotes(), wanted, song.undo);
            expectSameRows(moved, notes.getNotes(), "after the move");
            song.undo.undo();
            expectSameRows(before, notes.getNotes(), "undone");

            // A note cut at its clip's end gets shorter at its hidden end first: its row shows no change yet
            notes.toggle(overEnd);
            const auto resized = notes.getNotesResizedBy(beats(-1.0), grid);
            expectBeats(rowOf(resized, overEnd).beats, 11.5, 13.25, "a quarter shorter, as the shortest note allows");
            expectTime(rowOf(resized, overEnd).time, song.time(11.5, 12.0), "cut at the clip's end as before");
            expectBeats(rowOf(resized, inSecond).beats, 17.0, 17.25, "the shortest of the group, a grid step long");
            expectSameRows(notes.getNotesResizedBy(beats(1.0), grid), notes.getNotes(), "no longer than now");
            song.undo.beginNewTransaction("Resize Notes");
            NoteEdits::resizeNotes(notes.getClips(), notes.getSelectedNotes(), beats(-1.0), grid, song.undo);
            expectSameRows(resized, notes.getNotes(), "after the resize");
            song.undo.undo();

            // From the start: one that its clip cuts there gets shorter at its hidden start first
            notes.selectOnly(overStart);
            constexpr auto start = NoteEdits::NoteEdge::start;
            const auto fromStart = notes.getNotesResizedBy(beats(0.25), grid, start);
            expectBeats(rowOf(fromStart, overStart).beats, 3.75, 4.5, "its end stays");
            expectTime(rowOf(fromStart, overStart).time, song.time(4.0, 4.5), "cut at the clip's start as before");
            expectSameRows(notes.getNotesResizedBy(beats(-1.0), grid, start), notes.getNotes(), "no earlier than now");
            notes.resizeSelectedNotes(beats(0.25), grid, start);
            expectSameRows(fromStart, notes.getNotes(), "after the resize from the start");
            expectEquals(song.undo.getUndoDescription(), String("Resize Notes"));
            song.undo.undo();

            // Notes that are outside their clip come back in, and their rows grow to the whole note
            notes.selectOnly(overEnd);
            notes.toggle(overStart);
            expectSameRows(notes.getNotesMovedBy({beats(1.0), 0}), notes.getNotes(), "no later");
            expectSameRows(notes.getNotesMovedBy({beats(-1.0), 0}), notes.getNotes(), "and no earlier");
            notes.selectOnly(overEnd);
            const auto back = notes.getNotesMovedBy({beats(-2.0), -100});
            expectBeats(rowOf(back, overEnd).beats, 9.5, 11.5, "two beats earlier");
            expectTime(rowOf(back, overEnd).time, song.time(9.5, 11.5), "all of it inside the clip now");
            expectEquals(rowOf(back, overEnd).key, 0, "down to the lowest key");
            song.undo.beginNewTransaction("Move Notes");
            NoteEdits::moveNotes(notes.getClips(), notes.getSelectedNotes(), {beats(-2.0), -100}, song.undo);
            expectSameRows(back, notes.getNotes(), "after the move back");

            // With no note selected a preview is the rows of now
            notes.deselectAll();
            expectSameRows(notes.getNotesMovedBy(wanted), notes.getNotes(), "nothing to move");
            expectSameRows(notes.getNotesResizedBy(beats(1.0), grid), notes.getNotes(), "nothing to resize");
        }

        beginTest("A note that is added is selected alone, in one named undo step, and none where the clip takes no note");
        {
            Song song(engine);
            auto clip = song.addClip(0.0, 4.0);
            const auto there = song.put(*clip, 60, 0.0, 1.0);
            song.ready();
            TrackNotes notes(*song.track, song.selection);
            notes.selectOnly(there);

            expect(! notes.addNote(*clip, 64, at(5.0), beats(1.0), 90).isValid(), "past the clip's end");
            expectSelected(notes, {there}, "nothing added: the selection stays");
            expect(! song.undo.canUndo(), "and there is no step");

            const auto added = notes.addNote(*clip, 64, at(2.0), beats(1.0), 90);
            expect(added.isValid());
            expectSelected(notes, {added}, "the new note alone");
            expectEquals(notes.getNotes().back().velocity, 90);
            expectEquals(song.undo.getUndoDescription(), String("Add Note"));
            expect(song.undo.undo() && ! song.undo.canUndo(), "one step");
            expectEquals((int) notes.getNotes().size(), 1);
        }

        beginTest("A move and a resize of the selected notes are each one named undo step, and none for nothing");
        {
            Song song(engine);
            auto first = song.addClip(4.0, 8.0);
            auto second = song.addClip(16.0, 4.0);
            const auto inFirst = song.put(*first, 64, 5.0, 1.0);    // beats 9 to 10 of the project
            const auto inSecond = song.put(*second, 67, 1.0, 0.5);  // beats 17 to 17.5
            song.put(*second, 72, 2.0, 1.0);
            TestHelpers::flushMessageQueue();
            song.ready();
            TrackNotes notes(*song.track, song.selection);
            notes.toggle(inFirst);
            notes.toggle(inSecond);
            const auto before = notes.getNotes();
            const auto grid = beats(0.25);

            // The second clip's end stops the group after two and a half beats
            const NoteEdits::NoteMove wanted {beats(3.0), 2};
            const auto moved = notes.getNotesMovedBy(wanted);
            notes.moveSelectedNotes(wanted);
            expectSameRows(moved, notes.getNotes(), "moved as the preview told");
            expect(! moved.empty() && moved[0].key == 66, "which is a move");
            expectEquals(song.undo.getUndoDescription(), String("Move Notes"));
            expectSelected(notes, {inFirst, inSecond}, "moved, and still selected");
            expect(song.undo.undo());
            expectSameRows(before, notes.getNotes(), "one undo takes the notes of both clips back");
            expect(! song.undo.canUndo(), "the move was one step");
            expect(song.undo.redo());
            expectSameRows(moved, notes.getNotes(), "moved again");
            expect(song.undo.undo());

            const auto resized = notes.getNotesResizedBy(beats(-1.0), grid);
            notes.resizeSelectedNotes(beats(-1.0), grid);
            expectSameRows(resized, notes.getNotes(), "resized as the preview told");
            if (! resized.empty())
                expectBeats(resized[0].beats, 9.0, 9.75, "a quarter shorter, as the shortest note allows");
            expectEquals(song.undo.getUndoDescription(), String("Resize Notes"));
            expectSelected(notes, {inFirst, inSecond}, "resized, and still selected");
            expect(song.undo.undo());
            expectSameRows(before, notes.getNotes(), "one undo takes both lengths back");
            expect(! song.undo.canUndo(), "the resize was one step");

            // No step is begun for nothing: a change of nothing, and one the group can't make
            song.ready();
            song.undo.beginNewTransaction("Before");
            notes.moveSelectedNotes({});
            notes.resizeSelectedNotes({}, grid);
            notes.resizeSelectedNotes(beats(-1.0), beats(0.5));  // the shortest note is that short already
            expect(! song.undo.canUndo(), "nothing was written");
            expectEquals(song.undo.getCurrentTransactionName(), String("Before"), "and no step begun");

            // Nor for a note at its clip's end, and for no note at all
            notes.selectOnly(inSecond);
            notes.moveSelectedNotes({beats(2.5), 0});
            song.ready();
            song.undo.beginNewTransaction("Before");
            notes.moveSelectedNotes({beats(1.0), 0});
            notes.deselectAll();
            notes.moveSelectedNotes(wanted);
            notes.resizeSelectedNotes(beats(1.0), grid);
            expect(! song.undo.canUndo(), "nothing was written at the clip's end, or with no note selected");
            expectEquals(song.undo.getCurrentTransactionName(), String("Before"), "and no step begun there");
        }

        beginTest("Copies of the selected notes are selected in their place, in one named step, and are drawn beforehand");
        {
            Song song(engine);
            auto first = song.addClip(4.0, 8.0);
            auto second = song.addClip(16.0, 4.0);
            const auto a = song.put(*first, 60, 0.0, 1.0), b = song.put(*second, 67, 1.0, 1.0);
            const auto other = song.put(*first, 72, 2.0, 1.0);
            song.ready();
            TrackNotes notes(*song.track, song.selection);
            notes.toggle(a);
            notes.toggle(b);
            // Of each row its key, its beats and whether it is selected: a copy's tree is not its own beforehand
            const auto describe = [](const std::vector<TrackNotes::Note>& rows) {
                StringArray lines;
                for (const auto& row : rows)
                    lines.add(String(row.key) + (row.selected ? "* " : " ") + String(row.beats.getStart().inBeats(), 3) + "-"
                              + String(row.beats.getEnd().inBeats(), 3));
                lines.sort(false);
                return lines.joinIntoString(", ");
            };

            // As a move of them would go: the second clip's end stops both after two beats
            const NoteEdits::NoteMove wanted {beats(3.0), 1};
            const auto shown = describe(notes.getNotesCopiedBy(wanted));
            expectEquals(shown, String("60 4.000-5.000, 61* 6.000-7.000, 67 17.000-18.000, 68* 19.000-20.000, 72 6.000-7.000"));
            expect(! song.undo.canUndo() && notes.getSelectedNotes() == Trees {a, b}, "nothing is written, nor selected");
            notes.copySelectedNotesBy(wanted);
            expectEquals(describe(notes.getNotes()), shown, "what was shown");
            expectEquals(song.undo.getUndoDescription(), String("Copy Notes"));
            expect(song.undo.undo() && ! song.undo.canUndo(), "one step");
            expectEquals((int) notes.getNotes().size(), 3);

            // A copy that would lie on its note is none
            notes.selectOnly(a);
            const auto before = describe(notes.getNotes());
            expectEquals(describe(notes.getNotesCopiedBy({beats(-1.0), 0})), before, "it is at its clip's start");
            notes.copySelectedNotesBy({beats(-1.0), 0});
            expect(! song.undo.canUndo());

            // Duplicated, each goes as late as is asked, or not at all
            notes.toggle(b);
            notes.duplicateSelectedNotes(beats(4.0));
            expectEquals(describe(notes.getNotes()), String("60 4.000-5.000, 60* 8.000-9.000, 67 17.000-18.000, 72 6.000-7.000"));
            expectEquals(song.undo.getUndoDescription(), String("Duplicate Notes"));
            notes.duplicateSelectedNotes(beats(4.0));
            expectEquals((int) notes.getNotes().size(), 4, "no room for another");
            expect(song.undo.undo() && ! song.undo.canUndo());
            juce::ignoreUnused(other);
        }

        beginTest("Copied or cut notes are pasted from the first one's start, with the instruments they played");
        {
            Song song(engine);
            auto first = song.addClip(4.0, 8.0);
            auto second = song.addClip(16.0, 8.0);
            const int slot = InstrumentPalette::add(*song.edit, Tree("SOUND"));
            InstrumentPalette::setClipInstrument(*first, slot);
            const auto a = song.put(*first, 60, 3.0, 1.0), b = song.put(*second, 67, 0.0, 1.0);  // beats 7 and 16
            song.ready();
            TrackNotes notes(*song.track, song.selection);
            tracktion::Clipboard::getInstance()->clear();
            notes.copySelectedNotes();
            expect(tracktion::Clipboard::getInstance()->isEmpty() && ! notes.canPasteNotes(*second, at(0.0)), "with none selected");

            notes.toggle(a);
            notes.toggle(b);
            notes.copySelectedNotes();
            expect(! song.undo.canUndo(), "a copy writes nothing");
            notes.deselectAll();
            notes.copySelectedNotes();
            expect(notes.canPasteNotes(*second, at(2.0)), "and a copy of nothing leaves what is there");
            notes.pasteNotes(*second, at(2.0));
            expectEquals(song.undo.getUndoDescription(), String("Paste Notes"));
            auto pasted = notes.getSelectedNotes();
            expectEquals((int) pasted.size(), 1, "the second, nine beats after the first, is past the clip's end");
            for (const auto& row : notes.getNotes())
                if (row.selected) {
                    expect(row.clip == second && row.key == 60);
                    expectBeats(row.beats, 18.0, 19.0, "at its beat of the clip");
                    expectEquals(row.instrument, slot, "it had its clip's instrument, and has that one of its own here");
                }
            expect(song.undo.undo() && ! song.undo.canUndo());

            notes.selectOnly(b);
            notes.cutSelectedNotes();
            expectEquals(song.undo.getUndoDescription(), String("Cut Notes"));
            expectEquals((int) notes.getNotes().size(), 1);
            notes.pasteNotes(*first, at(5.0));
            expectEquals((int) notes.getNotes().size(), 2);
            pasted = notes.getSelectedNotes();
            expect(pasted.size() == 1 && pasted[0].getParent() == first->getSequence().state, "in the other clip");
            expect(song.undo.undo() && song.undo.undo() && ! song.undo.canUndo(), "two steps");
            tracktion::Clipboard::getInstance()->clear();
        }

        beginTest("The rows of a change of velocity not yet made are the rows it leaves, each note changed alone");
        {
            Song song(engine);
            auto first = song.addClip(4.0, 8.0);
            auto second = song.addClip(16.0, 4.0);
            const auto putAt = [&](tracktion::MidiClip& clip, double start, int velocity) {
                return clip.getSequence().addNote(60, at(start), beats(0.5), velocity, 0, nullptr)->state;
            };
            const auto loud = putAt(*first, 1.0, 127);
            const auto soft = putAt(*second, 1.0, 60);
            const auto unselected = putAt(*second, 2.0, 90);
            TestHelpers::flushMessageQueue();
            song.ready();
            TrackNotes notes(*song.track, song.selection);
            const auto rowOf = [](const std::vector<TrackNotes::Note>& rows, const Tree& state) {
                const auto found = std::ranges::find(rows, state, &TrackNotes::Note::state);
                return found != rows.end() ? *found : TrackNotes::Note();
            };
            /** The rows of now with other velocities for the two selected notes: all that a change may differ in. */
            const auto withVelocities = [&](int ofLoud, int ofSoft) {
                auto rows = notes.getNotes();
                for (auto& row : rows)
                    row.velocity = row.state == loud ? ofLoud : row.state == soft ? ofSoft : row.velocity;
                return rows;
            };

            // A group in two clips, one of its notes at the highest velocity: the other is not held by it
            notes.toggle(loud);
            notes.toggle(soft);
            const auto before = notes.getNotes();
            const auto louder = notes.getNotesWithVelocityChangedBy(10);
            expectEquals(rowOf(louder, loud).velocity, 127, "at the highest already");
            expectEquals(rowOf(louder, soft).velocity, 70, "ten louder");
            expectEquals(rowOf(louder, unselected).velocity, 90, "a note that is not selected stays");
            expectSameRows(louder, withVelocities(127, 70), "nothing but the velocities differs");
            for (size_t i = 0; i < louder.size() && i < before.size(); ++i)
                expect(louder[i].state == before[i].state, "in the order of now");

            // From the velocities of before again, twenty quieter: nothing was written in between
            const auto quieter = notes.getNotesWithVelocityChangedBy(-20);
            expectEquals(rowOf(quieter, loud).velocity, 107, "from the 127 it has");
            expectEquals(rowOf(quieter, soft).velocity, 40, "from the 60 it has, not from the 70 shown before");
            expectSameRows(quieter, withVelocities(107, 40), "nothing but the velocities differs");
            expectSameRows(notes.getNotesWithVelocityChangedBy(0), before, "no change");
            expectSameRows(before, notes.getNotes(), "the rows of now are as they were");
            expect(! song.undo.canUndo(), "a preview writes nothing");

            // The write leaves what the preview told, note for note, in one step that keeps the selection
            notes.changeSelectedVelocities(10);
            expectSameRows(louder, notes.getNotes(), "after the write");
            expectEquals(song.undo.getUndoDescription(), String("Change Velocity"));
            expectSelected(notes, {loud, soft}, "after the write");
            expect(song.undo.undo());
            expectSameRows(before, notes.getNotes(), "one undo takes the notes of both clips back");
            expect(! song.undo.canUndo(), "the change was one step");
            expectSelected(notes, {loud, soft}, "after its undo");
            expect(song.undo.redo());
            expectSameRows(louder, notes.getNotes(), "after the redo");
            expect(song.undo.undo());

            // Whatever the change, across both limits
            for (const int change : {-200, -126, -60, -59, -20, -1, 1, 66, 67, 68, 126, 200}) {
                const auto told = notes.getNotesWithVelocityChangedBy(change);
                notes.changeSelectedVelocities(change);
                expectSameRows(told, notes.getNotes(), "changed by " + String(change));
                expect(song.undo.undo(), "changed by " + String(change) + ": a step to undo");
                expect(! song.undo.canUndo(), "changed by " + String(change) + ": one step");
            }
            expectSameRows(before, notes.getNotes(), "all undone");

            // With no note selected a preview is the rows of now
            notes.deselectAll();
            expectSameRows(notes.getNotesWithVelocityChangedBy(10), notes.getNotes(), "nothing to change");
        }

        beginTest("A change of velocity that gives no selected note another one is no undo step");
        {
            Song song(engine);
            auto first = song.addClip(4.0, 8.0);
            auto second = song.addClip(16.0, 4.0);
            const auto putAt = [&](tracktion::MidiClip& clip, double start, int velocity) {
                return clip.getSequence().addNote(60, at(start), beats(0.5), velocity, 0, nullptr)->state;
            };
            const Trees loud {putAt(*first, 1.0, 127), putAt(*second, 1.0, 127)};
            const auto soft = putAt(*second, 2.0, 60);
            TestHelpers::flushMessageQueue();
            TrackNotes notes(*song.track, song.selection);
            notes.toggle(loud[0]);
            notes.toggle(loud[1]);
            auto before = notes.getNotes();
            const auto expectNoStep = [&](const String& what) {
                expectSameRows(before, notes.getNotes(), what + ": the rows are as they were");
                expect(! song.undo.canUndo(), what + ": nothing was written");
                expectEquals(song.undo.getCurrentTransactionName(), String("Before"), what + ": and no step begun");
            };

            song.ready();
            song.undo.beginNewTransaction("Before");
            notes.changeSelectedVelocities(0);
            expectNoStep("no change");
            expectSameRows(notes.getNotesWithVelocityChangedBy(5), before, "louder than the highest is as now");
            notes.changeSelectedVelocities(5);
            expectNoStep("every selected note at the highest");
            notes.deselectAll();
            before = notes.getNotes();
            notes.changeSelectedVelocities(-5);
            expectNoStep("no note selected");

            // A clip that left the track took its notes out of the selection: none of them is written
            notes.selectOnly(soft);
            expectSelected(notes, {soft}, "a note of the second clip");
            second->removeFromParent();
            expectSelected(notes, {}, "its clip has left the track");
            song.ready();
            song.undo.beginNewTransaction("Before");
            notes.changeSelectedVelocities(-5);
            expect(! song.undo.canUndo(), "nothing was written for the clip that left");
            expectEquals(song.undo.getCurrentTransactionName(), String("Before"), "and no step begun for it");
            expectEquals(static_cast<int>(soft[tracktion::IDs::v]), 60, "its note is as it was");
        }

        beginTest("onChange tells once of a change of the selected notes' velocities");
        {
            Song song(engine);
            auto first = song.addClip(4.0, 8.0);
            auto second = song.addClip(16.0, 4.0);
            const Trees made {song.put(*first, 60, 1.0, 1.0), song.put(*first, 64, 2.0, 1.0),
                              song.put(*second, 67, 1.0, 1.0)};
            TrackNotes notes(*song.track, song.selection);
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            expectSelected(notes, made, "three, in two clips");
            int changes = 0;
            notes.onChange = [&changes] { ++changes; };
            const auto told = [&] {
                TestHelpers::flushMessageQueue();
                return std::exchange(changes, 0);
            };
            told();  // of the clips that were added, and of the selection

            notes.getNotesWithVelocityChangedBy(-10);
            expectEquals(told(), 0, "a preview is no change");
            notes.changeSelectedVelocities(-10);
            expectEquals(told(), 1, "three notes written: one change to draw");
            expectEquals(notes.getNotes()[0].velocity, 90);
            notes.changeSelectedVelocities(0);
            expectEquals(told(), 0, "nothing written: no change");
            song.undo.undo();
            expectEquals(told(), 1, "the undo is one change too");
        }

        beginTest("The selection does not outlive a clip whose making is undone");
        {
            Song song(engine);
            auto kept = song.addClip(4.0, 8.0);
            const auto inKept = song.put(*kept, 60, 1.0, 1.0);
            song.ready();
            TrackNotes notes(*song.track, song.selection);

            // The undo takes the clip off the track first: that is when the selection goes. The clip's sequence
            // goes after it and frees its notes, which no listener on the track hears
            song.undo.beginNewTransaction("Add Clip");
            auto made = song.addClip(16.0, 4.0);
            const Trees inMade {song.put(*made, 62, 0.0, 1.0), song.put(*made, 65, 2.0, 1.0)};
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            expectSelected(notes, {inKept, inMade[0], inMade[1]}, "three, in two clips");

            song.undo.undo();
            expect(song.selectedEvents() == nullptr, "the manager holds no selection");
            expectEquals((int) notes.getClips().size(), 1);
            expectEquals((int) notes.getNotes().size(), 1);
            expectSelected(notes, {}, "after the undo");
            notes.selectOnly(inMade[0]);
            notes.toggle(inMade[1]);
            expectSelected(notes, {}, "the trees of the clip that is gone select nothing");
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            expectSelected(notes, {inKept}, "what is left is selected as ever");

            song.undo.redo();
            expectEquals((int) notes.getClips().size(), 2);
            expectEquals((int) notes.getNotes().size(), 3, "the clip is back with its notes");
            expectSelected(notes, {}, "after the redo");
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            expectSelected(notes, {inKept, inMade[0], inMade[1]}, "and they are selected again");

            // Once more with them selected, and a delete for the same clip
            song.undo.undo();
            expectSelected(notes, {}, "undone again");
            song.undo.redo();
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            made->removeFromParent();
            expectSelected(notes, {}, "deleted");
            expectEquals((int) notes.getNotes().size(), 1);
        }

        beginTest("The selection does not outlive its track");
        for (const bool managerKnowsEdit : {false, true}) {
            Song song(engine);
            if (managerKnowsEdit)
                song.selection.edit = song.edit.get();  // Edit::deleteTrack then deselects for itself
            const String what = managerKnowsEdit ? "known to the edit" : "as in the app";

            song.undo.beginNewTransaction("Add Track");
            tracktion::AudioTrack::Ptr added = Helpers::addAudioTrackAfter(*song.edit, song.track.get());
            auto clip = song.addClip(*added, 4.0, 8.0);
            const Trees made {song.put(*clip, 60, 1.0, 1.0), song.put(*clip, 64, 2.0, 1.0)};
            TrackNotes notes(*added, song.selection);
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            expectSelected(notes, made, what + ": both");

            // The undo takes the clip out of the track, and the track's tree out of the edit's
            song.undo.undo();
            expect(song.selectedEvents() == nullptr, what + ": the manager holds no selection");
            expect(notes.getClips().empty(), what + ": a track out of the project has no clips to edit");
            expect(notes.getNotes().empty());
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            notes.selectOnly(made[0]);
            notes.toggle(made[1]);
            expectSelected(notes, {}, what + ": nor notes to select");
            expectEquals(song.selection.getNumObjectsSelected(), 0);

            song.undo.redo();
            expectEquals((int) notes.getClips().size(), 1, what + ": the track is back");
            expectEquals((int) notes.getNotes().size(), 2);
            expectSelected(notes, {}, what + ": with nothing selected");
            notes.selectInRect(song.time(0.0, 100.0), 0, 127);
            expectSelected(notes, made, what + ": both again");

            song.undo.beginNewTransaction("Delete Track");
            song.edit->deleteTrack(added.get());
            expect(song.selectedEvents() == nullptr, what + ": deleted with its notes selected");
            expect(notes.getClips().empty());
            expectSelected(notes, {}, what + ": deleted");

            song.undo.undo();
            expectEquals((int) notes.getNotes().size(), 2, what + ": the delete undone");
            notes.selectOnly(made[1]);
            expectSelected(notes, {made[1]}, what + ": and a note selected");
        }

        beginTest("The selection goes with its TrackNotes");
        {
            Song song(engine);
            auto clip = song.addClip(4.0, 8.0);
            const auto made = song.put(*clip, 60, 1.0, 1.0);
            {
                TrackNotes notes(*song.track, song.selection);
                notes.selectOnly(made);
                expectEquals(song.selection.getNumObjectsSelected(), 1);
            }
            expectEquals(song.selection.getNumObjectsSelected(), 0);

            // Two on one track, as while a panel is made anew: each selects for itself
            TrackNotes one(*song.track, song.selection), other(*song.track, song.selection);
            one.selectOnly(made);
            expectSelected(one, {made}, "the one that selected");
            expectSelected(other, {}, "the other");
            other.selectOnly(made);
            expectSelected(one, {}, "the one, after the other selected");
            expectSelected(other, {made}, "the other");
        }

        beginTest("A weak reference to a TrackNotes is empty once its owner has let it go");
        {
            Song song(engine);
            auto clip = song.addClip(4.0, 8.0);
            const auto made = song.put(*clip, 60, 1.0, 1.0);
            auto owned = std::make_unique<TrackNotes>(*song.track, song.selection);
            const juce::WeakReference<TrackNotes> held(owned.get());
            owned->selectOnly(made);
            expect(held.get() == owned.get() && held->getSelectedNotes() == Trees {made}, "the same notes, and their selection");
            owned.reset();
            expect(held.get() == nullptr, "let go: there is nothing to draw, and nothing to read");
        }

        beginTest("onChange tells of the clips, the notes and the selection, and of nothing else on the track");
        {
            Song song(engine);
            auto clip = song.addClip(4.0, 8.0);
            const auto made = song.put(*clip, 60, 1.0, 1.0);
            TrackNotes notes(*song.track, song.selection);
            int changes = 0;
            notes.onChange = [&changes] { ++changes; };
            const auto changed = [&] {
                TestHelpers::flushMessageQueue();
                return std::exchange(changes, 0) > 0;
            };
            changed();  // the engine sorts the track's children, and tells of it, a moment after a clip is added
            expect(! changed(), "nothing happened yet");

            const auto added = song.put(*clip, 64, 2.0, 1.0);
            expect(changed(), "a note was added");
            NoteEdits::moveNotes({clip}, {added}, {beats(1.0), 1}, song.undo);
            expect(changed(), "a note moved");
            notes.selectOnly(made);
            expect(changed(), "a note was selected");
            song.selection.selectOnly(*song.track);
            expect(changed(), "something else was selected");
            NoteEdits::deleteNotes({clip}, {added}, song.undo);
            expect(changed(), "a note was deleted");
            clip->setStart(song.time(5.0), false, true);
            expect(changed(), "the clip moved");
            auto second = song.addClip(16.0, 4.0);
            expect(changed(), "a clip was added");
            second->removeFromParent();
            expect(changed(), "a clip was deleted");

            song.track->setName("Lead");
            song.addPsgClip(24.0, 4.0);
            song.track->pluginList.insertPlugin(tracktion::VolumeAndPanPlugin::create(), 0);
            expect(! changed(), "the track's name, a PSG clip and a device are not its notes");
        }

        beginTest("onChange tells of a change of tempo, which moves the rows in time: the engine tells each MIDI clip");
        {
            Song song(engine);
            auto clip = song.addClip(4.0, 8.0);
            song.put(*clip, 60, 1.0, 1.0);
            TrackNotes notes(*song.track, song.selection);
            int changes = 0;
            notes.onChange = [&changes] { ++changes; };
            const auto changed = [&] {
                TestHelpers::flushMessageQueue();
                return std::exchange(changes, 0) > 0;
            };
            changed();
            const auto clipTime = clip->getEditTimeRange();
            const auto before = notes.getNotes();
            expectEquals((int) before.size(), 1);

            // Twice as fast, and no clip moved to follow: as the transport bar does with Preserve PSG Timing on
            auto& tempos = song.edit->tempoSequence;
            auto* tempo = tempos.getTempo(0);
            const double beatsPerSecond = tempo->getBpm() / 30.0;
            tempo->set(tempo->getStartBeat(), tempo->getBpm() * 2.0, tempo->getCurve(), false);
            expect(changed(), "the tempo changed");
            expectTime(clip->getEditTimeRange(), clipTime, "the clip stayed where it was in time");

            const auto after = notes.getNotes();
            expectEquals((int) after.size(), 1);
            if (before.size() == 1 && after.size() == 1) {
                const auto start = clipTime.getStart() + tracktion::TimeDuration::fromSeconds(1.0 / beatsPerSecond);
                const auto length = tracktion::TimeDuration::fromSeconds(1.0 / beatsPerSecond);
                expectTime(after[0].time, {start, start + length}, "a beat into the clip, at the new length of a beat");
                expectBeats(after[0].beats, 9.0, 10.0, "the clip's start is the project's beat 8 now");
                expect(after[0].time.getLength() < before[0].time.getLength(), "half as long as before");
            }

            tempos.insertTempo(song.time(1.0));
            expect(changed(), "a tempo was added");
            tempos.getTimeSig(0)->setStringTimeSig("3/4");
            expect(changed(), "the time signature changed");
        }
    }
};

static TrackNotesTests trackNotesTests;

}  // namespace MoTool::Tests
