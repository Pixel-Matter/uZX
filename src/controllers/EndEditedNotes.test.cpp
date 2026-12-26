#include <JuceHeader.h>

#include "EndEditedNotes.h"

#include "../models/NoteEdits.h"
#include "../plugins/uZX/aychip/AYPlugin.h"
#include "../plugins/uZX/notes_to_psg/NotesToPsgPlugin.h"
#include "../util/Helpers.h"
#include "../util/TestHelpers.h"
#include "../viewmodels/timeline/NoteAudition.h"

namespace MoTool::Tests {

/** Notes written in playback: what the chip plays of them afterwards, through the devices of a track that
    Add > MIDI Clip made. Played as offline blocks, at 120 bpm: a beat is half a second. */
class EndEditedNotesTests : public juce::UnitTest
{
public:
    EndEditedNotesTests() : juce::UnitTest("EndEditedNotes", "MoTool") {}

    using Trees = std::vector<juce::ValueTree>;
    static tracktion::BeatPosition at(double beat) { return tracktion::BeatPosition::fromBeats(beat); }
    static tracktion::BeatDuration beats(double count) { return tracktion::BeatDuration::fromBeats(count); }
    static constexpr int c4 = 60, e4 = 64, a4 = 69, b4 = 71, c5 = 72;

    /** A track with a MIDI clip in MPE mode over the first four bars and the devices that play it, and the
        thing under test on its edit. */
    struct Song
    {
        explicit Song(tracktion::Engine& e) : engine(e) {
            track = Helpers::addAndSelectAudioTrack(*edit, selection);
            clip = Helpers::addMidiClip(*edit, selection);
            TestHelpers::flushMessageQueue();
            ay = track->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>();
            toPsg = track->pluginList.findFirstPluginOfType<uZX::NotesToPsgPlugin>();
        }
        ~Song() {
            edit->getTransport().stop(false, false);
            TestHelpers::processBlocks(engine, 4);
        }

        bool isWhole() const { return clip != nullptr && ay != nullptr && toPsg != nullptr; }
        juce::ValueTree put(int key, double start, double length) {
            return clip->getSequence().addNote(key, at(start), beats(length), 100, 0, nullptr)->state;
        }
        /** The tone periods the chip plays now, lowest channel first: "252", "252+212", "-" for silence. */
        String sounding() const {
            const auto registers = ay->getChipRegisters();
            StringArray periods;
            for (size_t channel = 0; channel < 3; ++channel)
                if (registers.getVolume(channel) > 0 && registers.getToneOn(channel))
                    periods.add(String(static_cast<int>(registers.getTonePeriod(channel))));
            return periods.isEmpty() ? String("-") : periods.joinIntoString("+");
        }
        String periodOf(int key) const {
            return String(toPsg->getTuningSystem().midiNoteToPeriod(key, TuningSystem::PeriodMode::Tone));
        }
        double position() const { return edit->getTransport().getCurrentPlaybackContext()->getPosition().inSeconds(); }
        /** Plays on to a time, and says what sounds there. */
        String playTo(double seconds) {
            while (position() < seconds)
                TestHelpers::processBlocks(engine, 1);
            return sounding();
        }
        /** Starts playback from the top, with the notes as they are. */
        void play() {
            engine.getDeviceManager().dispatchPendingUpdates();
            edit->dispatchPendingUpdatesSynchronously();
            auto& transport = edit->getTransport();
            transport.setPosition(tracktion::TimePosition());
            transport.play(false);
        }
        /** What the app's message loop does after a write: the queued calls, and the graph built again. */
        void settle() {
            TestHelpers::flushMessageQueue();
            engine.getDeviceManager().dispatchPendingUpdates();
            edit->dispatchPendingUpdatesSynchronously();
        }

        tracktion::Engine& engine;
        std::unique_ptr<tracktion::Edit> edit = tracktion::Edit::createSingleTrackEdit(engine);
        tracktion::SelectionManager selection {engine};
        tracktion::AudioTrack* track = nullptr;
        tracktion::MidiClip::Ptr clip;
        uZX::AYChipPlugin* ay = nullptr;
        uZX::NotesToPsgPlugin* toPsg = nullptr;
        EndEditedNotes endEditedNotes {*edit};
    };

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];
        const String silence("-");

        beginTest("A note that sounds is ended when it is moved, cut short or deleted in playback");
        {
            // A4 over beats 0 to 4, written at 0.26 s while it sounds; unwritten it ends at 2 s
            struct Case
            {
                String what;
                std::function<void(Song&, const Trees&)> write;
                double laterStart = 0.0, laterEnd = 0.0;  // where the note sounds again, if it does
            };
            const std::vector<Case> cases {
                {"moved up two keys", [](Song& s, const Trees& n) {
                     NoteEdits::moveNotes({s.clip}, n, {beats(0.0), 2}, s.edit->getUndoManager()); }},
                {"moved two beats on, away from the playhead", [](Song& s, const Trees& n) {
                     NoteEdits::moveNotes({s.clip}, n, {beats(2.0), 0}, s.edit->getUndoManager()); }, 1.0, 3.0},
                {"made half a beat long, shorter than what was played of it", [](Song& s, const Trees& n) {
                     NoteEdits::resizeNotes({s.clip}, n, beats(-3.5), beats(0.25), s.edit->getUndoManager()); }},
                {"deleted", [](Song& s, const Trees& n) {
                     NoteEdits::deleteNotes({s.clip}, n, s.edit->getUndoManager()); }},
            };
            for (const auto& test : cases) {
                Song song(engine);
                expect(song.isWhole());
                if (! song.isWhole())
                    return;
                const Trees note {song.put(a4, 0.0, 4.0)};
                song.play();
                expectEquals(song.playTo(0.26), song.periodOf(a4), "the clip's note sounds");
                test.write(song, note);
                song.settle();
                expectEquals(song.playTo(0.5), silence, "ended once it is " + test.what);
                if (test.laterEnd > 0.0) {
                    expectEquals(song.playTo(test.laterStart - 0.05), silence, "silent until its new start");
                    expectEquals(song.playTo(test.laterStart + 0.25), song.periodOf(a4), "where it is struck again");
                    expectEquals(song.playTo(test.laterEnd + 0.1), silence, "and ends: " + test.what);
                } else {
                    expectEquals(song.playTo(2.1), silence, "and silent past its old end: " + test.what);
                    expectEquals(song.playTo(8.5), silence, "and past the clip's");
                }
            }
        }

        beginTest("A note that sounds is ended by a write that left it alone, and the notes ahead play on time");
        {
            // The price of ending notes outside the engine: the clip is silent until its next note starts
            {
                Song song(engine);
                song.put(a4, 0.0, 4.0);
                song.play();
                expectEquals(song.playTo(0.26), song.periodOf(a4));
                NoteEdits::addNote(*song.clip, c5, at(0.0), beats(4.0), 100, song.edit->getUndoManager());
                song.settle();
                expectEquals(song.playTo(0.5), silence, "a note added under the playhead is not struck, and ends the other");
                expectEquals(song.playTo(2.1), silence);
            }
            {
                Song song(engine);
                song.put(a4, 0.0, 4.0);
                song.play();
                expectEquals(song.playTo(0.26), song.periodOf(a4));
                NoteEdits::addNote(*song.clip, c5, at(2.0), beats(1.0), 100, song.edit->getUndoManager());
                song.settle();
                expectEquals(song.playTo(0.9), silence);
                expectEquals(song.playTo(1.25), song.periodOf(c5), "a note added ahead plays at its time");
                expectEquals(song.playTo(1.6), silence, "to its end");
            }
            {
                Song song(engine);
                const Trees note {song.put(a4, 0.0, 4.0)};
                song.put(c5, 3.0, 1.0);
                song.play();
                expectEquals(song.playTo(0.26), song.periodOf(a4));
                NoteEdits::resizeNotes({song.clip}, note, beats(-2.0), beats(0.25), song.edit->getUndoManager());
                song.settle();
                expectEquals(song.playTo(0.5), silence, "made shorter to an end still ahead: ended at the write");
                expectEquals(song.playTo(1.75), song.periodOf(c5), "the next note at its time");
            }
        }

        beginTest("A note that sounds is ended when its velocity is changed in playback, and the notes ahead play on time");
        {
            // As the velocity lane's drag writes it. A4 over beats 0 to 4, C5 from 1.5 s
            Song song(engine);
            expect(song.isWhole());
            if (! song.isWhole())
                return;
            const Trees note {song.put(a4, 0.0, 4.0)};
            song.put(c5, 3.0, 1.0);
            song.play();
            expectEquals(song.playTo(0.26), song.periodOf(a4), "the clip's note sounds");
            expectEquals(NoteEdits::changeVelocities({song.clip}, note, -40, song.edit->getUndoManager()), 1);
            song.settle();
            expectEquals(song.playTo(0.5), silence, "ended at the write, as by any write to the clip's notes");
            expectEquals(song.playTo(1.4), silence, "and not struck again at its new velocity");
            expectEquals(song.playTo(1.75), song.periodOf(c5), "the next note at its time");
        }

        beginTest("A note the write left alone does not hang where the write gave it another channel");
        {
            // The notes of an MPE clip take channels 2 to 16 in turn. A note added before A4 gives A4 the next
            // channel in the sequence the engine plays from then on: its end would go to a channel it is not on
            Song song(engine);
            song.put(c4, 0.0, 0.25);
            song.put(a4, 1.0, 4.0);  // 0.5 to 2.5 s
            song.play();
            expectEquals(song.playTo(0.76), song.periodOf(a4));
            NoteEdits::addNote(*song.clip, e4, at(0.5), beats(0.25), 100, song.edit->getUndoManager());
            song.settle();
            expectEquals(song.playTo(1.0), silence, "ended at the write");
            expectEquals(song.playTo(2.6), silence, "and silent past its end");
            expectEquals(song.playTo(8.5), silence, "and past the clip's");
        }

        beginTest("An undo and a redo in playback end the clip's notes too");
        {
            Song song(engine);
            auto& undo = song.edit->getUndoManager();
            const Trees note {song.put(a4, 0.0, 4.0)};
            undo.beginNewTransaction();
            NoteEdits::moveNotes({song.clip}, note, {beats(0.0), 2}, undo);
            song.settle();
            song.play();
            expectEquals(song.playTo(0.26), song.periodOf(b4), "the moved note");
            expect(undo.undo());
            song.settle();
            expectEquals(song.playTo(0.5), silence, "undone while it sounds");
            expectEquals(song.playTo(2.1), silence);

            song.edit->getTransport().stop(false, false);
            TestHelpers::processBlocks(engine, 4);
            song.play();
            expectEquals(song.playTo(0.26), song.periodOf(a4), "the note as it was");
            expect(undo.redo());
            song.settle();
            expectEquals(song.playTo(0.5), silence, "redone while it sounds");
            expectEquals(song.playTo(2.1), silence);
        }

        beginTest("The track is sent an all-notes-off on the clip's channels, once for an edit, and none while stopped");
        {
            Song song(engine);
            auto& undo = song.edit->getUndoManager();
            const Trees notes {song.put(a4, 0.0, 4.0), song.put(c5, 0.0, 4.0)};
            TestHelpers::LiveNotes live(*song.track);
            song.settle();
            NoteEdits::moveNotes({song.clip}, notes, {beats(0.0), 1}, undo);
            song.settle();
            expectEquals(live.take(), String(), "stopped: nothing of the clip sounds");

            song.play();
            song.playTo(0.26);
            NoteEdits::moveNotes({song.clip}, notes, {beats(0.0), 1}, undo);  // two notes, four properties
            song.settle();
            StringArray expected;
            for (int channel = 2; channel <= 16; ++channel)
                expected.add(MidiMessage::allNotesOff(channel).getDescription());
            expectEquals(live.take(), expected.joinIntoString(", "),
                         "channels 2 to 16, where an MPE clip plays its notes: not channel 1");
            song.settle();
            expectEquals(live.take(), String(), "and no more");

            // A write stopped, and playback started before the queue is read: nothing is ended in its first block
            song.edit->getTransport().stop(false, false);
            TestHelpers::processBlocks(engine, 4);
            NoteEdits::moveNotes({song.clip}, notes, {beats(0.0), 1}, undo);
            song.play();
            song.settle();
            expectEquals(live.take(), String());
            song.edit->getTransport().stop(false, false);
            TestHelpers::processBlocks(engine, 4);

            // A clip that is not in MPE mode plays on its own channel
            song.clip->setMPEMode(false);
            song.settle();
            song.play();
            song.playTo(0.26);
            NoteEdits::moveNotes({song.clip}, notes, {beats(0.0), 1}, undo);
            song.settle();
            const int channel = song.clip->getMidiChannel().getChannelNumber();
            expectEquals(live.take(), MidiMessage::allNotesOff(channel).getDescription());
            expectEquals(song.playTo(0.5), silence, "which ends its notes");

            // What is no note leaves the notes alone: the clip's name, its place
            song.clip->setName("Renamed");
            song.settle();
            expectEquals(live.take(), String());
        }

        beginTest("A note tried by hand sounds on through a write to the clip");
        {
            Song song(engine);
            const Trees note {song.put(a4, 0.0, 4.0)};
            NoteAudition audition;
            song.play();
            expectEquals(song.playTo(0.26), song.periodOf(a4));
            audition.play(*song.track, NoteAudition::getLiveChannel(), c5, 100);
            expectEquals(song.playTo(0.4), song.periodOf(a4) + "+" + song.periodOf(c5));
            NoteEdits::deleteNotes({song.clip}, note, song.edit->getUndoManager());
            song.settle();
            expectEquals(song.playTo(0.6), song.periodOf(c5), "the clip's note is ended, the tried one is not");
            audition.stop();
            expectEquals(song.playTo(0.8), silence);
        }

        beginTest("A clip that is deleted in playback has its notes ended");
        {
            Song song(engine);
            auto& undo = song.edit->getUndoManager();
            song.put(a4, 0.0, 4.0);
            TestHelpers::flushMessageQueue();
            undo.beginNewTransaction();
            song.play();
            expectEquals(song.playTo(0.26), song.periodOf(a4));
            TestHelpers::LiveNotes live(*song.track);
            song.clip->removeFromParent();
            song.settle();
            expect(live.take().startsWith(MidiMessage::allNotesOff(1).getDescription()),
                   "every channel: the clip is not there to say which were its own");
            expectEquals(song.playTo(0.5), silence, "its note is ended with it");
            expectEquals(song.playTo(2.1), silence);

            // The clip back by an undo plays from its next note, and its making undone again ends that
            expect(undo.undo());
            song.settle();
            expectEquals((int) song.track->getClips().size(), 1);
            song.edit->getTransport().stop(false, false);
            TestHelpers::processBlocks(engine, 4);
            song.play();
            expectEquals(song.playTo(0.26), song.periodOf(a4), "from the top, its note again");
            expect(undo.redo());
            song.settle();
            expectEquals(song.playTo(0.5), silence, "deleted again by a redo");

            // Stopped, a clip that goes ends nothing
            song.edit->getTransport().stop(false, false);
            TestHelpers::processBlocks(engine, 4);
            expect(undo.undo());
            song.settle();
            live.take();
            expect(undo.redo());
            song.settle();
            expectEquals(live.take(), String());
            // Nor one that went while stopped, with playback started before the queue is read
            expect(undo.undo());
            song.settle();
            live.take();
            expect(undo.redo());
            song.play();
            song.settle();
            expectEquals(live.take(), String());
        }
    }
};

static EndEditedNotesTests endEditedNotesTests;

}  // namespace MoTool::Tests
