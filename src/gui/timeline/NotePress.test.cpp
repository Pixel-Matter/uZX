#include <JuceHeader.h>

#include "NotePress.h"
#include "../../util/TestHelpers.h"

namespace MoTool::Tests {

using namespace tracktion::literals;

//==============================================================================
/** A press of the mouse on a note, as the clip editor has it wherever it shows a note: what is selected after
    it, by the keys held, and which clip is the open one.

    The track has the MIDI clips Verse, with C4, E4 and G4, and Chorus, with A4. */
class NotePressTests : public juce::UnitTest
{
public:
    NotePressTests() : UnitTest("NotePress", "MoTool") {}

    static ValueTree put(tracktion::MidiClip& clip, int key, double start) {
        return clip.getSequence()
            .addNote(key, tracktion::BeatPosition::fromBeats(start), tracktion::BeatDuration::fromBeats(1.0), 100, 0, nullptr)
            ->state;
    }

    void runTest() override {
        using Trees = std::vector<ValueTree>;
        using Outcome = NotePress::Outcome;
        auto& engine = *tracktion::Engine::getEngines()[0];
        auto edit = tracktion::Edit::createSingleTrackEdit(engine);
        auto* track = tracktion::getAudioTracks(*edit)[0];
        tracktion::MidiClip::Ptr verse = track->insertMIDIClip("Verse", {0_tp, 4_tp}, nullptr);
        tracktion::MidiClip::Ptr chorus = track->insertMIDIClip("Chorus", {6_tp, 8_tp}, nullptr);
        const auto c4 = put(*verse, 60, 0.0), e4 = put(*verse, 64, 2.0), g4 = put(*verse, 67, 4.0);
        const auto a4 = put(*chorus, 69, 1.0);
        tracktion::SelectionManager selection(engine);
        TestHelpers::flushMessageQueue();
        auto& undo = edit->getUndoManager();
        undo.clearUndoHistory();

        EditViewState view(*edit, selection);
        TrackNotes notes(*track, selection);
        const ModifierKeys left {ModifierKeys::leftButtonModifier};
        const ModifierKeys withCmd {ModifierKeys::leftButtonModifier | ModifierKeys::commandModifier};
        const ModifierKeys withShift {ModifierKeys::leftButtonModifier | ModifierKeys::shiftModifier};
        const auto rowOf = [&](const ValueTree& state) {
            for (const auto& note : notes.getNotes())
                if (note.state == state)
                    return note;
            return TrackNotes::Note {};
        };
        // A press on a note of Verse, shown as the open clip
        const auto press = [&](const ValueTree& state, ModifierKeys mods) {
            return NotePress::begin(view, notes, rowOf(state), verse.get(), mods);
        };
        const auto selected = [&] { return notes.getSelectedNotes(); };

        beginTest("The left button presses notes, and the menu's click does not");
        {
            expect(NotePress::isForNotes(left) && NotePress::isForNotes(withCmd) && NotePress::isForNotes(withShift));
            expect(! NotePress::isForNotes(ModifierKeys(ModifierKeys::rightButtonModifier)), "the right button is the menu's");
            expect(! NotePress::isForNotes(ModifierKeys(ModifierKeys::middleButtonModifier)) && ! NotePress::isForNotes({}));
            expect(NotePress::addsToSelection(withCmd) && NotePress::addsToSelection(withShift));
            expect(! NotePress::addsToSelection(left), "without Shift or Cmd a press adds nothing to what is selected");
        }

        beginTest("Without Shift or Cmd a press has hold of the note, and selects it alone if it was not selected");
        {
            expect(press(e4, left) == Outcome::held);
            expect(selected() == Trees {e4});
            expect(press(c4, left) == Outcome::held);
            expect(selected() == Trees {c4}, "another note: that one alone");
            NotePress::endAsClick(notes, c4);
            expect(selected() == Trees {c4}, "let go as a click, it stays the selected one");
        }

        beginTest("A selected note keeps the others selected through the press, and a click selects it alone");
        {
            notes.selectOnly(c4);
            notes.toggle(e4);
            notes.toggle(a4);
            expect(press(e4, left) == Outcome::held);
            expect(selected() == Trees {c4, e4, a4}, "pressed: a drag is for all of them");
            NotePress::endAsClick(notes, e4);
            expect(selected() == Trees {e4}, "a click: that note alone");

            // A note that has gone before the click ends
            notes.toggle(c4);
            NotePress::endAsClick(notes, ValueTree());
            NotePress::endAsClick(notes, ValueTree(tracktion::IDs::NOTE));
            expect(selected() == Trees {c4, e4}, "a click on no note of the track selects nothing");
        }

        beginTest("With Cmd a press adds the note to the selected ones or takes it out, and holds none");
        {
            notes.selectOnly(c4);
            expect(press(e4, withCmd) == Outcome::selected);
            expect(selected() == Trees {c4, e4}, "added");
            expect(press(a4, withCmd) == Outcome::selected);
            expect(selected() == Trees {c4, e4, a4}, "one of another clip too");
            expect(press(e4, withCmd) == Outcome::deselected);
            expect(selected() == Trees {c4, a4}, "taken out, the others staying");
            expect(press(c4, withCmd) == Outcome::deselected && press(a4, withCmd) == Outcome::deselected);
            expect(selected().empty(), "the last taken out");
        }

        beginTest("With Shift a press adds the note and never takes it out, and holds none");
        {
            notes.selectOnly(c4);
            expect(press(g4, withShift) == Outcome::selected);
            expect(selected() == Trees {c4, g4}, "added");
            expect(press(g4, withShift) == Outcome::selected);
            expect(selected() == Trees {c4, g4}, "a selected note stays selected");
            const ModifierKeys withBoth {ModifierKeys::leftButtonModifier | ModifierKeys::commandModifier
                                         | ModifierKeys::shiftModifier};
            expect(press(g4, withBoth) == Outcome::deselected, "Cmd held too: Cmd's press");
            expect(selected() == Trees {c4});
            notes.deselectAll();
        }

        beginTest("The clip of a pressed note becomes the open one, and the notes stay selected");
        {
            view.clipEditorClip = tracktion::EditItemID();  // the presses on Chorus's note above opened Chorus
            press(c4, left);
            expect(! view.clipEditorClip.get().isValid(), "a note of the clip shown as the open one: nothing to open");
            press(a4, withCmd);
            expect(view.clipEditorClip.get() == chorus->itemID, "Chorus's note: Chorus is the view's open clip");
            expect(selected() == Trees {c4, a4}, "with the notes selected still");
            expect(! selection.isSelected(chorus.get()), "and no clip selected");
            // Shown around Chorus now, a press on Verse's note opens Verse
            expect(NotePress::begin(view, notes, rowOf(c4), chorus.get(), left) == Outcome::held);
            expect(view.clipEditorClip.get() == verse->itemID);
            expect(selected() == Trees {c4, a4});
            view.clipEditorClip = tracktion::EditItemID();
            notes.deselectAll();
            expect(! undo.canUndo(), "selecting, and opening, is no edit to undo");
        }
    }
};

static NotePressTests notePressTests;

}  // namespace MoTool::Tests
