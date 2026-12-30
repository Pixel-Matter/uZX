#include <JuceHeader.h>

#include "InstrumentsPanel.h"

#include "ClipEditorPanel.h"
#include "ComponentTestHelpers.h"
#include "NoteLook.h"
#include "../devices/TrackDevicesPanel.h"
#include "../../controllers/EndEditedNotes.h"
#include "../../controllers/SoundingNotesTestHelpers.h"
#include "../../plugins/uZX/instrument/ChipInstrumentUI.h"

namespace MoTool::Tests {

using namespace SoundingNotes;
namespace Palette = InstrumentPalette;

/** The project's instruments beside a MIDI clip's notes and in the track's device, as somebody clicks through them:
    the clip editor and the devices of a song's track, that Add > MIDI Clip made. */
class InstrumentsPanelTests : public juce::UnitTest
{
public:
    InstrumentsPanelTests() : juce::UnitTest("InstrumentsPanel", "MoTool") {}

    static constexpr int c4 = 60, a4 = 69;

    static TextButton* findButton(Component& in, const String& text) {
        for (auto* child : in.getChildren()) {
            if (auto* button = dynamic_cast<TextButton*>(child); button != nullptr && button->getButtonText() == text)
                return button;
            if (auto* button = findButton(*child, text))
                return button;
        }
        return nullptr;
    }
    static void click(Button& button) {
        button.triggerClick();
        TestHelpers::flushMessageQueue();
    }

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];
        beginTest("A MIDI clip opens with the project's instruments beside its notes, and the device has a choice of them");
        Song song(engine);
        expect(song.isWhole());
        if (! song.isWhole())
            return;
        auto& device = *song.instrument;
        const EndEditedNotes restarter(*song.edit);
        const auto first = song.put(a4, 0.0, 2.0), second = song.put(c4, 2.0, 2.0);
        EditViewState view(*song.edit, song.selection);
        ClipEditorPanel editor(view);
        editor.setLeftColumnWidth(60);
        editor.setSize(1000, 300);
        editor.setClip(*song.clip);
        TrackDevicesPanel devices(view, true);
        devices.setSize(1000, 300);
        devices.setCurrentTrack(song.track);
        TestHelpers::flushMessageQueue();

        auto* panel = findChild<InstrumentsPanel>(editor);
        auto* notes = findChild<NoteEditorComponent>(editor);
        auto* list = panel != nullptr ? findChild<ListBox>(*panel) : nullptr;
        auto* add = panel != nullptr ? findButton(*panel, "New Instrument") : nullptr;
        auto* toNotes = panel != nullptr ? findButton(*panel, "To Notes") : nullptr;
        auto* toClip = panel != nullptr ? findButton(*panel, "To Clip") : nullptr;
        auto* deviceUI = findDescendant<uZX::ChipInstrumentUI>(devices);
        auto* choice = deviceUI != nullptr ? findChild<ComboBox>(*deviceUI) : nullptr;
        expect(notes != nullptr && list != nullptr && add != nullptr && toNotes != nullptr && toClip != nullptr && choice != nullptr);
        if (notes == nullptr || list == nullptr || add == nullptr || toNotes == nullptr || toClip == nullptr || choice == nullptr)
            return;
        const auto instrumentOf = [&](const ValueTree& state) {
            return Palette::getInstrument(*song.clip, *song.clip->getSequence().getNoteFor(state));
        };
        const auto centreOf = [&](const ValueTree& state) {
            for (const auto& note : notes->getTrackNotes()->getNotes())
                if (note.state == state)
                    return notes->getNoteBounds(note).getCentre();
            return Point<float>();
        };
        const auto fillOf = [&](const ValueTree& state) {
            const auto at = centreOf(state).toInt();
            return snapshotOf(*notes).getPixelAt(at.x, at.y);
        };
        const auto rowOf = [&] { return list->getSelectedRow(); };

        beginTest("It stands at the right of the notes and their scroll bar, where the time axis ends");
        const int barWidth = editor.getLookAndFeel().getDefaultScrollbarWidth();
        expect(panel->getBounds() == Rectangle<int>(1000 - InstrumentsPanel::width, 0, InstrumentsPanel::width, 300));
        expectEquals(findChild<RulerComponent>(editor)->getRight(), panel->getX() - barWidth);
        expectEquals(notes->getRight(), panel->getX() - barWidth);
        const int enough = 60 + ClipEditorPanel::minNotesWidth + barWidth + InstrumentsPanel::width;
        editor.setSize(enough - 1, 300);
        expect(panel->getBounds().isEmpty() && notes->getWidth() == editor.getWidth() - barWidth,
               "none where the notes would have too little room");
        editor.setSize(enough, 300);
        expectEquals(panel->getWidth(), InstrumentsPanel::width, "a pixel wider, it is there");
        editor.setSize(1000, 300);

        beginTest("A project starts with the device's own; + adds the instrument that is shown once more, and shows that");
        expectEquals(list->getListBoxModel()->getNumRows(), 1);
        expect(! toNotes->isEnabled() && toClip->isEnabled());
        device.instrument.oscParams.tonePitch.setStoredValue(7);
        TestHelpers::flushMessageQueue();
        click(*add);
        click(*add);
        expectEquals(list->getListBoxModel()->getNumRows(), 3);
        expectEquals(device.getShownSlot(), 2);
        expectEquals(rowOf(), 2);
        expectEquals(choice->getText(), String("2  Instrument 2"));
        expectWithinAbsoluteError((float) Palette::find(*song.edit, 2)["tonePitch"], 7.0f, 1.0e-6f);

        beginTest("The device's knobs set the instrument that is shown, and no other");
        {
            auto* controls = findChild<uZX::ChipOscillatorControls>(*deviceUI);
            auto* noiseOn = controls != nullptr ? dynamic_cast<ToggleButton*>(controls->getChildComponent(4)) : nullptr;
            expect(noiseOn != nullptr);
            if (noiseOn == nullptr)
                return;
            click(*noiseOn);
            expect((bool) Palette::find(*song.edit, 2)["noiseOn"]);
            expect(! (bool) Palette::find(*song.edit, 1)["noiseOn"] && ! device.instrument.oscParams.noiseOn.getStoredValue());
            choice->setSelectedId(2, sendNotificationSync);
            TestHelpers::flushMessageQueue();
            expectEquals(rowOf(), 1, "the list follows the device's choice");
        }

        beginTest("To Notes gives the chosen one to the selected notes, which get its colour; an undo takes it back");
        {
            Mouse {*notes}.click(centreOf(first));
            TestHelpers::flushMessageQueue();
            expectEquals(rowOf(), 0, "a clicked note shows the instrument it plays");
            list->selectRow(2);
            expect(toNotes->isEnabled());
            click(*toNotes);
            expectEquals(instrumentOf(first), 2);
            expectEquals(instrumentOf(second), 0);
            notes->getTrackNotes()->deselectAll();
            TestHelpers::flushMessageQueue();
            expect(fillOf(first) == Palette::getColour(2), fillOf(first).toString());
            expect(fillOf(second) == Colors::Theme::light);
            expect(! toNotes->isEnabled());
            song.undo().undo();
            TestHelpers::flushMessageQueue();
            expectEquals(instrumentOf(first), 0);
            song.undo().redo();
        }

        beginTest("To Clip gives it to the clip: its notes without one of their own play it");
        list->selectRow(1);
        click(*toClip);
        expectEquals(instrumentOf(second), 1);
        expectEquals(instrumentOf(first), 2);
        expect(fillOf(second) == Palette::getColour(1));

        beginTest("A new note plays the chosen one");
        {
            list->selectRow(2);
            const auto empty = centreOf(second) + Point<float>(notes->getNoteBounds(notes->getTrackNotes()->getNotes()[1]).getWidth() * 1.5f, 0.0f);
            Mouse {*notes}.doubleClick(empty);
            TestHelpers::flushMessageQueue();
            const auto added = notes->getTrackNotes()->getSelectedNotes();
            expectEquals((int) added.size(), 1);
            if (added.size() == 1)
                expectEquals(instrumentOf(added.front()), 2);
        }

        beginTest("A right click has Rename and Delete, but not for the device's own");
        {
            PopupMenu shown;
            panel->showMenu = [&](PopupMenu menu) { shown = std::move(menu); };
            const auto choose = [&](int row, const String& text) {
                list->getListBoxModel()->listBoxItemClicked(row, mouseEventFor(*list, {5.0f, 5.0f}, {5.0f, 5.0f},
                                                                               ModifierKeys::rightButtonModifier));
                for (PopupMenu::MenuItemIterator item(shown); item.next();)
                    if (item.getItem().text == text && item.getItem().isEnabled) {
                        item.getItem().action();
                        TestHelpers::flushMessageQueue();
                        return true;
                    }
                return false;
            };
            expect(! choose(0, "Rename") && ! choose(0, "Delete"));
            expect(choose(1, "Rename"));
            auto* name = findChild<Label>(*panel);
            expect(name != nullptr && name->isBeingEdited());
            if (name == nullptr || name->getCurrentTextEditor() == nullptr)
                return;
            name->getCurrentTextEditor()->setText("Bass");
            name->hideEditor(false);
            TestHelpers::flushMessageQueue();
            expect(! name->isVisible());
            expectEquals(choice->getItemText(1), String("1  Bass"));
            expect(choose(2, "Delete"));
            expectEquals(list->getListBoxModel()->getNumRows(), 2);
            expectEquals(instrumentOf(first), 1, "its note plays the clip's");
            expectEquals(device.getShownSlot(), 0, "and the device its own");
            expectEquals(rowOf(), 0);
        }

        beginTest("Without the device there is nothing to choose");
        song.removeInstrument();
        TestHelpers::flushMessageQueue();
        expectEquals(list->getListBoxModel()->getNumRows(), 0);
        expect(! add->isEnabled() && ! toNotes->isEnabled() && ! toClip->isEnabled());
    }
};

static InstrumentsPanelTests instrumentsPanelTests;

}  // namespace MoTool::Tests
