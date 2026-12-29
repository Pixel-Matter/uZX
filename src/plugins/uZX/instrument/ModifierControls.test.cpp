#include "ModifierControls.h"

#include <JuceHeader.h>

#include "../../../gui/common/LabeledSlider.h"
#include "../../../gui/common/LookAndFeel.h"
#include "../../../gui/timeline/ComponentTestHelpers.h"
#include "../../../models/Ids.h"
#include "../../../util/TestHelpers.h"
#include "InstrumentLayers.h"

namespace MoTool::Tests {

/** The controls of an instrument's modifiers: the list of them, and what one is sent to. */
class ModifierControlsTests : public juce::UnitTest
{
public:
    ModifierControlsTests() : juce::UnitTest("ModifierControls", "MoTool") {}

    template <typename Type>
    static void collect(Component& in, std::vector<Type*>& found) {
        for (auto* child : in.getChildren()) {
            if (auto* wanted = dynamic_cast<Type*>(child))
                found.push_back(wanted);
            else
                collect(*child, found);
        }
    }
    template <typename Type>
    static std::vector<Type*> all(Component& in) {
        std::vector<Type*> found;
        collect(in, found);
        return found;
    }

    static Button* find(Component& in, const String& text) {
        for (auto* button : all<Button>(in))
            if (button->getButtonText() == text)
                return button;
        return nullptr;
    }
    static void click(Component& in, const String& text) {
        find(in, text)->triggerClick();
        TestHelpers::flushMessageQueue();
    }
    /** Chooses from a box by the text of its item, in a submenu too. */
    void choose(ComboBox& box, const String& text) {
        for (PopupMenu::MenuItemIterator items(*box.getRootMenu(), true); items.next();)
            if (items.getItem().text == text && items.getItem().itemID != 0) {
                box.setSelectedId(items.getItem().itemID, sendNotificationSync);
                TestHelpers::flushMessageQueue();
                return;
            }
        expect(false, "no " + text);
    }

    /** An instrument with an LFO and a mod wheel, and the editor of the LFO. */
    struct Rig
    {
        Rig() { editor.setSize(uZX::ModifierEditor::getNeededWidth(), 240); }

        /** What the rows say: the target, the amount and the scale of each. */
        String rows() {
            StringArray text;
            const auto boxes =
                all<ComboBox>(*findDescendant<Viewport>(editor));  // the one that adds a row, and two of each
            const auto amounts = all<Slider>(*findDescendant<Viewport>(editor));
            for (size_t i = 0; i < amounts.size(); ++i)
                text.add(boxes[2 * i + 1]->getText() + " by " + amounts[i]->getTextFromValue(amounts[i]->getValue())
                         + (boxes[2 * i + 2]->getSelectedId() > 1 ? " x " + boxes[2 * i + 2]->getText() : String()));
            return text.joinIntoString(", ");
        }

        juce::ValueTree instrument{"INSTRUMENT"};
        juce::UndoManager undo;
        juce::ValueTree lfo = uZX::InstrumentModifiers::add(instrument, uZX::modifierKinds[1], undo);
        juce::ValueTree wheel = uZX::InstrumentModifiers::add(instrument, uZX::modifierKinds[6], undo);
        int shown = -1;
        uZX::ModifierEditor editor{lfo, undo, [this](int number) { shown = number; }};
    };

    void runTest() override {
        namespace Modifiers = uZX::InstrumentModifiers;

        beginTest(
            "The list has a button for each modifier, and + adds the kind that is chosen, which is shown at once");
        {
            juce::ValueTree instrument("INSTRUMENT");
            juce::UndoManager undo;
            uZX::ModifierList list(undo);
            list.setSize(224, 65);
            int chosen = 0;
            list.onChoose = [&](int number) {
                chosen = number;
                list.show(instrument, chosen);
            };
            PopupMenu menu;
            list.showMenu = [&](PopupMenu shown) { menu = std::move(shown); };
            const auto add = [&](const String& kind) {
                click(list, "+");
                for (PopupMenu::MenuItemIterator items(menu); items.next();)
                    if (items.getItem().text == kind) {
                        const bool enabled = items.getItem().isEnabled;
                        if (enabled)
                            items.getItem().action();
                        return enabled;
                    }
                return false;
            };
            list.show(instrument, 0);
            expect(add("LFO") && add("Mod Wheel"));
            expect(!add("Mod Wheel"), "there is one of it");
            expectEquals(chosen, 2);
            expect(!find(list, "LFO 1")->getToggleState() && find(list, "Mod Wheel")->getToggleState());
            click(list, "LFO 1");
            expectEquals(chosen, 1);
            while (Modifiers::get(instrument).size() < 8)
                expect(add("ADSR"));
            expect(!find(list, "+")->isVisible(), "no more fit");
            for (auto* button : all<TextButton>(list)) {
                expect(!button->getWantsKeyboardFocus());
                if (button->isVisible())
                    expect(list.getLocalBounds().contains(button->getBounds()), button->getButtonText());
            }
            expect(!find(list, "LFO 1")->getBounds().intersects(find(list, "ADSR 6")->getBounds()));

            // One that moves nothing is dim
            const auto isDim = [&](const String& name) {
                auto* button = find(list, name);
                return button->findColour(TextButton::textColourOffId) == Colors::Theme::textSecondary
                       && button->getTooltip().contains("nothing yet");
            };
            expect(isDim("LFO 1") && isDim("Mod Wheel"));
            auto route = Modifiers::addRoute(instrument, uZX::routeTargets[0], 1, undo);
            list.show(instrument, 0);
            expect(!isDim("LFO 1") && isDim("Mod Wheel"));
            route.setProperty(MoTool::IDs::scaledBy, 2, nullptr);
            list.show(instrument, 0);
            expect(!isDim("Mod Wheel"), "it scales the other");
        }

        beginTest("A knob's menu sends a modifier to it, one there is or a new one, and shows it");
        {
            Rig rig;
            auto& rate = all<LabeledSlider>(rig.editor)[0]->getBinding();
            /** The items of Modulate by, those that are ticked in brackets. Calls the one that is chosen. */
            const auto open = [&](const String& chosen = {}) {
                PopupMenu menu;
                rate.onMenu(menu);
                StringArray names;
                for (PopupMenu::MenuItemIterator items(menu, true); items.next();) {
                    const auto& item = items.getItem();
                    if (item.subMenu != nullptr || item.isSeparator)
                        continue;
                    names.add(item.isTicked ? "[" + item.text + "]" : item.text);
                    if (item.text == chosen)
                        item.action();
                }
                TestHelpers::flushMessageQueue();
                return names.joinIntoString(", ");
            };
            expectEquals(open("Mod Wheel"), String("Mod Wheel, New ADSR, New LFO, Velocity, Key, Pressure, Timbre"),
                         "not the LFO itself");
            expectEquals(rig.shown, 2);
            expectEquals((int) Modifiers::getRoutes(rig.instrument, 2).size(), 1);
            expect(Modifiers::getRoutes(rig.instrument, 2)[0].getParent() == rig.lfo);
            expect(all<LabeledSlider>(rig.editor)[0] != nullptr
                   && all<Slider>(rig.editor)[0]->getTooltip().endsWith("Moved by Mod Wheel"));
            rig.shown = -1;
            expect(open("Mod Wheel").startsWith("[Mod Wheel]"));
            expectEquals(rig.shown, 2, "it is shown again");
            expectEquals((int) Modifiers::getRoutes(rig.instrument, 2).size(), 1, "and sent there once");

            open("New ADSR");
            expectEquals(rig.shown, 3);
            expect(Modifiers::getName(Modifiers::find(rig.instrument, 3)) == "ADSR 1"
                   && Modifiers::getRoutes(rig.instrument, 3).size() == 1);
            rig.undo.undo();
            expect(!Modifiers::find(rig.instrument, 3).isValid() && Modifiers::getRoutes(rig.instrument, 3).empty(),
                   "one undo step");
            expect(!Modifiers::isUsed(Modifiers::add(rig.instrument, uZX::modifierKinds[0], rig.undo)));
        }

        beginTest("A modifier is sent to a parameter, moved to another, scaled and taken off, a step to undo each");
        {
            Rig rig;
            expectEquals(rig.rows(), String());
            choose(*all<ComboBox>(*findDescendant<Viewport>(rig.editor)).front(), "1: Tone Pitch");
            expectEquals(rig.rows(), String("1: Tone Pitch by 1 st"));
            expectEquals(all<ComboBox>(*findDescendant<Viewport>(rig.editor)).front()->getSelectedId(),
                         0,
                         "ready to add another");
            choose(*all<ComboBox>(*findDescendant<Viewport>(rig.editor))[2], "Mod Wheel");
            choose(*all<ComboBox>(*findDescendant<Viewport>(rig.editor))[1], "1: Noise Pitch");
            expectEquals(rig.rows(), String("1: Noise Pitch by 1 st x Mod Wheel"), "one unit, so the amount stays");
            choose(*all<ComboBox>(*findDescendant<Viewport>(rig.editor))[1], "All Layers: Level");
            expectEquals(rig.rows(), String("All Layers: Level by 50% x Mod Wheel"));
            choose(*all<ComboBox>(*findDescendant<Viewport>(rig.editor)).front(), "1: Pitch Env Attack");
            expectEquals((int) uZX::InstrumentLayers::compilePatch(rig.instrument).numRoutes, 4);
            all<Slider>(*findDescendant<Viewport>(rig.editor))[1]->setValue(-0.5, sendNotificationSync);
            expectEquals(rig.rows(), String("All Layers: Level by 50% x Mod Wheel, 1: Pitch Env Attack by -0.5 s"));
            click(rig.editor, String::fromUTF8("×"));
            expectEquals(rig.rows(), String("1: Pitch Env Attack by -0.5 s"));

            for (const auto* before : {"All Layers: Level by 50% x Mod Wheel, 1: Pitch Env Attack by -0.5 s",
                                       "All Layers: Level by 50% x Mod Wheel",
                                       "1: Noise Pitch by 1 st x Mod Wheel",
                                       "1: Tone Pitch by 1 st x Mod Wheel",
                                       "1: Tone Pitch by 1 st",
                                       ""}) {
                rig.undo.undo();
                TestHelpers::flushMessageQueue();
                expectEquals(rig.rows(), String(before));
            }
        }

        beginTest("The parameters to choose from are the instrument's, its layers' and the other modifiers', and "
                  "follow them");
        {
            Rig rig;
            const auto offered = [&] {
                StringArray names;
                for (PopupMenu::MenuItemIterator items(
                         *all<ComboBox>(*findDescendant<Viewport>(rig.editor)).front()->getRootMenu(), true);
                     items.next();)
                    names.add(items.getItem().text);
                return names;
            };
            expect(offered().contains("Layer 1") && !offered().contains("Layer 2")
                       && !offered().contains("LFO 1: Rate"),
                   offered().joinIntoString(", "));
            uZX::InstrumentLayers::add(rig.instrument, 0, rig.undo);
            const auto second = Modifiers::add(rig.instrument, uZX::modifierKinds[1], rig.undo);
            TestHelpers::flushMessageQueue();
            expect(offered().contains("Layer 2") && offered().contains("2: Amp Decay")
                   && offered().contains("LFO 2: Rate"));
            choose(*all<ComboBox>(*findDescendant<Viewport>(rig.editor)).front(), "LFO 2: Rate");
            expectEquals(rig.rows(), String("LFO 2: Rate by 4 Hz"));
            Modifiers::remove(second, rig.undo);
            TestHelpers::flushMessageQueue();
            expectEquals(rig.rows(), String());
        }

        beginTest("An LFO's shape and trigger are chosen from boxes, and its range and an ADSR's one-shot are buttons");
        {
            Rig rig;
            const auto boxes = all<ComboBox>(rig.editor);  // before those of the targets
            expectEquals(boxes[0]->getNumItems(), 8);
            expectEquals(boxes[1]->getNumItems(), 4);
            expectEquals(boxes[0]->getText() + ", " + boxes[1]->getText(), String("Sine, Note"));
            choose(*boxes[0], "Exp Down");
            choose(*boxes[1], "Hold");
            click(rig.editor, "Bipolar");
            expectEquals(rig.lfo[uZX::IDs::shape].toString() + ", " + rig.lfo[uZX::IDs::trigger].toString(),
                         String("ExpDown, Hold"));
            expect(!(bool) rig.lfo[uZX::IDs::bipolar] && !find(rig.editor, "Bipolar")->getToggleState());
            for (auto* box : {boxes[0], boxes[1]})
                expect(!box->getWantsKeyboardFocus() && box->getTooltip().isNotEmpty());

            auto adsr = Modifiers::add(rig.instrument, uZX::modifierKinds[0], rig.undo);
            uZX::ModifierEditor envelope(adsr, rig.undo, [](int) {});
            envelope.setSize(uZX::ModifierEditor::getNeededWidth(), 240);
            expectEquals((int) all<Slider>(envelope).size(), 5);
            click(envelope, "One-Shot");
            expect((bool) adsr[uZX::IDs::oneShot]);
            for (auto* child : envelope.getChildren())
                expect(envelope.getLocalBounds().contains(child->getBounds()), child->getBounds().toString());
        }

        beginTest(
            "An editor has the knobs of its modifier, whole and in its bounds, and is empty once that is removed");
        {
            Rig rig;
            expectEquals((int) all<Slider>(rig.editor).size(), 2);
            auto* rate = all<Slider>(rig.editor)[0];
            rate->setValue(12.0, sendNotificationSync);
            expectWithinAbsoluteError((float) rig.lfo[uZX::IDs::rate], 12.0f, 1.0e-6f);
            for (int i = 0; i < 9; ++i)
                choose(*all<ComboBox>(*findDescendant<Viewport>(rig.editor)).front(), "1: Tone Pitch");
            for (auto* child : rig.editor.getChildren())
                expect(rig.editor.getLocalBounds().contains(child->getBounds()), child->getBounds().toString());
            auto& scrolled = *findDescendant<Viewport>(rig.editor);
            expect(scrolled.canScrollVertically() && !scrolled.canScrollHorizontally(),
                   "more rows than fit are scrolled to");
            click(rig.editor, "Close Modifier");
            expectEquals(rig.shown, 0);
            expect(Modifiers::find(rig.instrument, 1).isValid(), "it is closed, not removed");
            click(rig.editor, "Remove Modifier");
            expect(Modifiers::getRoutes(rig.instrument, 1).empty() && rig.rows().isEmpty());

            uZX::ModifierEditor played(rig.wheel, rig.undo, [](int) {});
            expect(all<Slider>(played).empty(), "a mod wheel has no settings");
        }
    }
};

static ModifierControlsTests modifierControlsTests;

}  // namespace MoTool::Tests
