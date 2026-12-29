#include "Transport.h"
#include "../../models/PsgFrameRetimer.h"
#include "../../models/tuning/ProjectTuning.h"
#include "../../util/TestHelpers.h"

#include <JuceHeader.h>

namespace MoTool {

class TransportBarTests : public UnitTest
{
public:
    TransportBarTests() : UnitTest("TransportBar", "MoTool") {}

    void runTest() override {
        auto& engine = *tracktion::Engine::getEngines()[0];

        beginTest("The Loop button is square and lit while the transport loops, however looping is turned on");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            auto& transport = edit->getTransport();
            transport.looping = true;
            tracktion::SelectionManager selectionManager(engine);
            EditViewState viewState(*edit, selectionManager);
            TransportBar bar(viewState, {.showRecord = false, .showAutomation = false});
            bar.setSize(1200, TransportBar::height);

            Button* loop = nullptr;
            for (auto* child : bar.getChildren())
                if (child->getName() == "Loop")
                    loop = dynamic_cast<Button*>(child);
            expect(loop != nullptr);
            if (loop == nullptr)
                return;

            expectEquals(loop->getWidth(), TransportBar::buttonSize);
            expectEquals(loop->getHeight(), TransportBar::buttonSize);
            expect(loop->getToggleState(), "looping when the bar is made");
            transport.looping = false;  // as Cmd+L or a double-click on the ruler's loop strip
            expect(!loop->getToggleState());
            transport.looping = true;
            expect(loop->getToggleState());
        }

        beginTest("Without a groove, as at a prime fpb, the groove readout shows the beat as one group");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            PsgTiming::setFramesPerBeat(*edit, 23, false);  // no default groove: 23 splits into no equal groups
            tracktion::SelectionManager selectionManager(engine);
            EditViewState viewState(*edit, selectionManager);
            TransportBar bar(viewState, {.showRecord = false, .showAutomation = false});
            bar.setSize(1200, TransportBar::height);

            // The readout is the box just left of its "groove" label
            Label* unit = nullptr;
            for (auto* child : bar.getChildren())
                if (auto* label = dynamic_cast<Label*>(child); label != nullptr && label->getText() == "groove")
                    unit = label;
            expect(unit != nullptr);
            if (unit == nullptr)
                return;
            Label* groove = nullptr;
            for (auto* child : bar.getChildren())
                if (auto* label = dynamic_cast<Label*>(child); label != nullptr && label->getRight() <= unit->getX()
                    && (groove == nullptr || label->getRight() > groove->getRight()))
                    groove = label;
            expect(groove != nullptr);
            if (groove != nullptr)
                expectEquals(groove->getText(), String("23"));
        }

        beginTest("Each readout's value and unit say in a tooltip how to change it, and a screen reader what it is");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selectionManager(engine);
            EditViewState viewState(*edit, selectionManager);
            TransportBar bar(viewState, {.showRecord = false, .showAutomation = false});

            const StringArray unitNames {"bpm", "fps", "fpb", "groove", "sig", "pos"};
            int units = 0, editable = 0;
            for (auto* child : bar.getChildren()) {
                auto* label = dynamic_cast<Label*>(child);
                if (label == nullptr)
                    continue;
                if (unitNames.contains(label->getText())) {
                    ++units;
                    expect(label->getTooltip().contains("click to"), label->getText());
                }
                if (label->isEditableOnSingleClick()) {
                    ++editable;
                    expect(label->getTooltip().contains("click to type"), label->getText());
                    expect(label->getDescription().isNotEmpty(), "a screen reader says what the value is");
                }
            }
            expectEquals(units, unitNames.size());
            expectEquals(editable, 5, "bpm, fpb, groove, sig and pos");
            for (auto* child : bar.getChildren())
                if (auto* knob = dynamic_cast<Slider*>(child))
                    expectEquals(knob->getTitle(), String("Master volume"));
        }

        beginTest("A readout being typed into keeps its text while the tune plays on, then shows the new values");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            auto& transport = edit->getTransport();
            tracktion::SelectionManager selectionManager(engine);
            EditViewState viewState(*edit, selectionManager);
            TransportBar bar(viewState, {.showRecord = false, .showAutomation = false});
            bar.setSize(1200, TransportBar::height);

            int edited = 0;
            for (auto* child : bar.getChildren()) {
                auto* label = dynamic_cast<Label*>(child);
                if (label == nullptr || !label->isEditableOnSingleClick())
                    continue;
                ++edited;
                const auto what = label->getDescription();
                const auto before = label->getText();
                label->showEditor();
                label->getCurrentTextEditor()->setText("typed", false);
                transport.setPosition(tracktion::TimePosition::fromSeconds(edited * 10.0));  // as while playing
                expect(label->isBeingEdited(), what + " closed");
                expectEquals(label->getText(true), String("typed"), what);

                label->hideEditor(true);  // as Esc
                TestHelpers::flushMessageQueue();
                expect((label->getText() == before) == (what != "Position"), what + " is as it is now");
            }
            expectEquals(edited, 5, "bpm, fpb, groove, sig and pos");
        }

        beginTest("No button, knob or menu in the bar takes the keys: after a click they still play and step");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selectionManager(engine);
            EditViewState viewState(*edit, selectionManager);
            TransportBar bar(viewState);  // Studio's, with the record and automation buttons
            int controls = 0;
            for (auto* c : bar.getChildren())
                if (dynamic_cast<Button*>(c) != nullptr || dynamic_cast<Slider*>(c) != nullptr
                    || dynamic_cast<MenuReadout*>(c) != nullptr) {
                    ++controls;
                    expect(! c->getWantsKeyboardFocus(), c->getName());
                }
            expect(controls >= 11, "rewind, play, record, loop, follow, read, write, volume, fps, tuning and key");
        }

        beginTest("The Player shows no readouts before a tune is open, only values a tune has given");
        {
            const auto bpmShown = [](TransportBar& bar) {
                for (auto* child : bar.getChildren())
                    if (auto* label = dynamic_cast<Label*>(child); label != nullptr && label->getText() == "bpm")
                        return label->isVisible();
                return false;
            };
            tracktion::SelectionManager selectionManager(engine);

            auto empty = tracktion::Edit::createSingleTrackEdit(engine);
            EditViewState emptyView(*empty, selectionManager);
            TransportBar player(emptyView, {.showRecord = false, .showAutomation = false, .readoutsNeedClips = true});
            expect(! bpmShown(player), "no 120 bpm that no tune gave it");
            TransportBar studio(emptyView, {.showRecord = false, .showAutomation = false});
            expect(bpmShown(studio), "Studio sets a tempo before there are clips");

            auto withTune = tracktion::Edit::createSingleTrackEdit(engine);
            auto* track = tracktion::getAudioTracks(*withTune).getFirst();
            track->insertMIDIClip({tracktion::TimePosition(), tracktion::TimePosition::fromSeconds(1.0)}, nullptr);
            EditViewState tuneView(*withTune, selectionManager);
            TransportBar playing(tuneView, {.showRecord = false, .showAutomation = false, .readoutsNeedClips = true});
            expect(bpmShown(playing));
        }

        beginTest("Studio's bar shows the project's tuning and key, and follows them in the edit");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selectionManager(engine);
            EditViewState viewState(*edit, selectionManager);
            TransportBar bar(viewState);
            bar.setSize(1440, TransportBar::height);

            // The two have no unit label: a screen reader's description tells them apart
            const auto readoutOf = [&](const String& description) -> MenuReadout* {
                for (auto* child : bar.getChildren())
                    if (auto* menu = dynamic_cast<MenuReadout*>(child);
                        menu != nullptr && menu->getDescription() == description)
                        return menu;
                return nullptr;
            };
            auto* tuning = readoutOf("Project tuning");
            auto* key = readoutOf("Project key");
            expect(tuning != nullptr && key != nullptr);
            if (tuning == nullptr || key == nullptr)
                return;

            expectEquals(tuning->getText(), String("12TET"));
            expectEquals(key->getText(), String("C major"));
            for (auto* readout : {tuning, key}) {
                expect(readout->isVisible());
                expect(! readout->isEditable(), "picked from a menu, not typed");
                expect(readout->getTooltip().contains("click to pick"));
                expect(readout->getDescription().isNotEmpty(), "a screen reader says what the value is");
            }
            expectEquals(key->getX() - tuning->getRight(), Space::apart);
            for (auto* child : bar.getChildren())
                if (auto* label = dynamic_cast<Label*>(child))
                    expect(label->getText() != "tuning" && label->getText() != "key", "no captions: the values say it");

            // Each box is as wide as its text, and the bar is laid out again when the text changes
            const auto fits = [&](Label& readout) {
                const int text = GlyphArrangement::getStringWidthInt(readout.getFont(), readout.getText());
                return readout.getWidth() > text && readout.getWidth() <= text + 2 * TransportBar::margin;
            };
            expect(fits(*tuning) && fits(*key));
            const int tuningWidth = tuning->getWidth(), keyWidth = key->getWidth();
            Helpers::setProjectTuning(*edit, {BuiltinTuningType::CustomPT_0_PT33, 440.0, Scale::Tonic::GSharp, Scale::ScaleType::AeolianOrMinor});
            expectEquals(tuning->getText(), String("PT #0 (3.3)"));
            expect(fits(*tuning) && fits(*key), "the longest names");
            expect(tuning->getWidth() > tuningWidth && key->getWidth() > keyWidth);
            expectEquals(key->getX() - tuning->getRight(), Space::apart, "the rest of the bar makes room");
            expect(tuning->getX() >= TransportBar::margin, "still whole in a 1440 px window");
            Helpers::setProjectTuning(*edit, {});
            expectEquals(tuning->getWidth(), tuningWidth);
            expectEquals(key->getWidth(), keyWidth);

            // Changed anywhere: by its menu, by another window, by undo and redo
            auto& undo = edit->getUndoManager();
            undo.beginNewTransaction();
            expect(tuning->getTooltip().contains("A4 at 440.0 Hz"));
            Helpers::setProjectTuning(*edit, {BuiltinTuningType::CustomPT_2_ASM, 440.0, Scale::Tonic::E, Scale::ScaleType::AeolianOrMinor});
            expect(! tuning->getTooltip().contains("A4"), "a tracker table's periods are what they are");
            expectEquals(tuning->getText(), String("PT #2"));
            expectEquals(key->getText(), String("E minor"));
            undo.undo();
            expectEquals(tuning->getText(), String("12TET"));
            expectEquals(key->getText(), String("C major"));
            undo.redo();
            expectEquals(tuning->getText(), String("PT #2"));
            expectEquals(key->getText(), String("E minor"));
        }

        beginTest("Studio's whole bar fits a 1440 px window with a new project's tuning and key");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selectionManager(engine);
            EditViewState viewState(*edit, selectionManager);
            TransportBar bar(viewState);
            bar.setSize(1440, TransportBar::height);
            for (auto* child : bar.getChildren())
                expect(child->getX() >= TransportBar::margin && child->getRight() <= 1440 - TransportBar::margin,
                       child->getName() + " " + child->getBounds().toString());
        }

        beginTest("The automation toggles are square icon buttons that show and set the engine's read and write");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selectionManager(engine);
            EditViewState viewState(*edit, selectionManager);
            auto& arm = edit->getAutomationRecordManager();
            arm.setReadingAutomation(true);
            arm.setWritingAutomation(false);
            TransportBar bar(viewState);
            bar.setSize(1440, TransportBar::height);

            IconButton* read = nullptr;
            IconButton* write = nullptr;
            for (auto* child : bar.getChildren()) {
                if (child->getName() == "Automation Read")
                    read = dynamic_cast<IconButton*>(child);
                if (child->getName() == "Automation Write")
                    write = dynamic_cast<IconButton*>(child);
                if (auto* label = dynamic_cast<Label*>(child))
                    expect(label->getText() != "Automation", "no caption");
            }
            expect(read != nullptr && write != nullptr);
            if (read == nullptr || write == nullptr)
                return;

            for (auto* button : {read, write}) {
                expectEquals(button->getWidth(), TransportBar::buttonSize);
                expectEquals(button->getHeight(), TransportBar::buttonSize);
            }
            expect(read->getTooltip().startsWith("Read automation: "), "no caption, so the tooltip names it");
            expect(write->getTooltip().startsWith("Write automation: "));
            expectEquals(write->getX() - read->getRight(), Space::related, "a pair, as close as the transport buttons");
            expect(write->findColour(TextButton::buttonOnColourId) == Colors::Theme::error, "red while writing");
            expect(read->findColour(TextButton::buttonOnColourId) != Colors::Theme::error);

            expect(read->getToggleState() && ! write->getToggleState(), "as the engine has them when the bar is made");
            arm.setReadingAutomation(false);  // from anywhere: a control surface, another window
            arm.setWritingAutomation(true);
            expect(! read->getToggleState() && write->getToggleState());

            read->triggerClick();
            TestHelpers::flushMessageQueue();
            expect(arm.isReadingAutomation() && read->getToggleState());
            expect(arm.isWritingAutomation() && write->getToggleState(), "each on its own");
            write->triggerClick();
            TestHelpers::flushMessageQueue();
            expect(! arm.isWritingAutomation() && ! write->getToggleState());
            expect(arm.isReadingAutomation() && read->getToggleState());
        }

        beginTest("The Player's bar has no project tuning: its tune's clips have their own");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selectionManager(engine);
            EditViewState viewState(*edit, selectionManager);
            TransportBar player(viewState, {.showRecord = false, .showAutomation = false, .showProjectTuning = false});
            int menus = 0;
            for (auto* child : player.getChildren()) {
                expect(! child->getName().startsWith("Automation"), "nor automation to read or write");
                menus += dynamic_cast<MenuReadout*>(child) != nullptr ? 1 : 0;
            }
            expectEquals(menus, 1, "the frame rate only");
        }

        beginTest("The transport buttons sit in the middle of the bar; in a narrow one, clear of the output section");
        {
            auto edit = tracktion::Edit::createSingleTrackEdit(engine);
            tracktion::SelectionManager selectionManager(engine);
            EditViewState viewState(*edit, selectionManager);
            TransportBar bar(viewState);  // Studio's, the widest

            const auto find = [&](const String& name) -> Component* {
                for (auto* child : bar.getChildren())
                    if (child->getName() == name)
                        return child;
                return nullptr;
            };
            auto* rewind = find("Rewind");
            auto* follow = find("Follow");
            expect(rewind != nullptr && follow != nullptr);
            if (rewind == nullptr || follow == nullptr)
                return;

            bar.setSize(1600, TransportBar::height);
            expectWithinAbsoluteError((rewind->getX() + follow->getRight()) / 2, 800, 1);

            bar.setSize(800, TransportBar::height);  // the narrowest window
            int outputLeft = bar.getWidth();
            for (auto* child : bar.getChildren())
                if (dynamic_cast<CpuLoadMeter*>(child) != nullptr)
                    outputLeft = child->getX();
            for (auto* child : bar.getChildren())
                if (child->isVisible() && child->getX() < outputLeft)
                    expect(child->getRight() <= outputLeft, "nothing runs under the CPU meter");
        }
    }
};

static TransportBarTests transportBarTests;

}  // namespace MoTool
