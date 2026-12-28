#include <JuceHeader.h>

#include "FramesView.h"
#include "ChipInstrument.h"
#include "InstrumentLayers.h"

#include "../../../gui/timeline/ComponentTestHelpers.h"
#include "../../../util/TestHelpers.h"

namespace MoTool::Tests {

/** The frames view of an instrument's layer: what it finds the chip gets, and drawing its steps. */
class FramesViewTests : public juce::UnitTest
{
public:
    FramesViewTests() : juce::UnitTest("FramesView", "MoTool") {}

    static size_t laneOf(const String& id) {
        for (size_t i = 0; i < uZX::stepLanes.size(); ++i)
            if (id == uZX::stepLanes[i].id)
                return i;
        jassertfalse;
        return 0;
    }

    /** A new instrument, a tone, and the view of a layer of it. */
    struct Rig
    {
        Rig() {
            view.setSize(uZX::FramesView::getNeededWidth(), 260);
            view.show(instrument, 0);
        }
        void set(const String& lane, const uZX::LaneSteps& steps) {
            uZX::InstrumentSteps::set(instrument, uZX::stepLanes[laneOf(lane)], steps, nullptr);
            TestHelpers::flushMessageQueue();
        }
        uZX::LaneSteps get(const String& lane) const { return uZX::InstrumentSteps::get(instrument, uZX::stepLanes[laneOf(lane)]); }
        /** What is played from a frame on, "-" where nothing sounds. */
        String played(const String& lane, int from, int count) const {
            StringArray values;
            for (int i = from; i < from + count; ++i) {
                const auto value = view.getPlayed(laneOf(lane), i);
                values.add(value.has_value() ? String(roundToInt(*value)) : "-");
            }
            return values.joinIntoString(" ");
        }

        juce::ValueTree instrument {"INSTRUMENT"};
        juce::UndoManager undo;
        uZX::FramesView view {undo};
    };

    void runTest() override {
        beginTest("The lanes show what the chip gets of a test note, whatever it comes from, until the note is over");
        {
            Rig rig;
            expectEquals(rig.played("level", 46, 4), String("15 15 - -"), "a new instrument is a tone while its key is held");
            expectEquals(rig.played("toneOn", 0, 2) + " " + rig.played("noiseOn", 0, 2), String("1 1 0 0"));
            rig.set("level", {.values = {15, 12, 9, 6, 3, 0}, .loopStart = 1, .loopEnd = 3});
            rig.instrument.setProperty(uZX::IDs::ampRelease, 1.0f, nullptr);
            TestHelpers::flushMessageQueue();
            expectEquals(rig.played("level", 0, 6), String("15 12 9 12 9 12"), "the steps' loop is played");
            rig.view.setKeyUp(4);
            expectEquals(rig.played("level", 0, 8), String("15 12 9 12 6 3 - -"), "and those after it once the key is let go");
            rig.set("pitch", {.values = {12, 0, 4}, .framesPerStep = 2});
            rig.instrument.setProperty(uZX::IDs::tonePitch, 7.0f, nullptr);
            TestHelpers::flushMessageQueue();
            expectEquals(rig.played("pitch", 0, 6), String("12 12 0 0 4 4"), "from the pitch its knob gives");
        }

        beginTest("The layer shown is the chosen one, and its envelope and noise move from their own pitch");
        {
            Rig rig;
            rig.instrument.setProperty(uZX::IDs::envelopePitch, -12.0f, nullptr);
            rig.instrument.setProperty(uZX::IDs::noisePeriod, 5, nullptr);
            uZX::InstrumentLayers::add(rig.instrument, 0, rig.undo);
            rig.set("pitch", {.values = {3}});
            rig.view.show(rig.instrument, 1);
            expectEquals(rig.played("pitch", 0, 2), String("0 0"));
            auto layer = uZX::InstrumentLayers::getLayer(rig.instrument, 1);
            const auto set = [&](const String& lane, const uZX::LaneSteps& steps) {
                uZX::InstrumentSteps::set(layer, uZX::stepLanes[laneOf(lane)], steps, nullptr);
            };
            set("envelopeOn", {.values = {0, 1}});
            set("envelopePitch", {.values = {5, 7}});
            set("noisePitch", {.values = {0, 0}});
            set("envelopeShape", {.values = {2}});
            TestHelpers::flushMessageQueue();
            expectEquals(rig.played("envelopeOn", 0, 3), String("0 1 1"));
            expectEquals(rig.played("envelopePitch", 0, 3), String("0 7 7"));
            expectEquals(rig.played("noisePitch", 0, 2), String("0 0"));
            expectEquals(rig.played("envelopeShape", 0, 2), String("2 2"));
            uZX::InstrumentLayers::remove(layer, rig.undo);
            TestHelpers::flushMessageQueue();
            expectEquals(rig.played("level", 0, 2), String("- -"), "nothing of a layer that is gone");
        }

        const auto at = [](Rig& rig, const String& lane, int frame, float up) {
            const auto cell = rig.view.getCell(laneOf(lane), frame).toFloat();
            return Point<float>(cell.getCentreX(), cell.getBottom() - up * cell.getHeight());
        };
        const auto textOf = [](const uZX::LaneSteps& steps) {
            StringArray values;
            for (int value : steps.values)
                values.add(String(value));
            return values.joinIntoString(" ");
        };

        beginTest("A drag draws a lane's steps from the note's start, each on the way at its height, as one undo step");
        {
            Rig rig;
            const Mouse mouse {rig.view};
            mouse.press(at(rig, "level", 2, 1.0f));
            mouse.drag(at(rig, "level", 2, 1.0f), at(rig, "level", 7, 0.0f));
            TestHelpers::flushMessageQueue();
            expectEquals(textOf(rig.get("level")), String("15 15 15 12 9 6 3 0"));
            expectEquals(rig.played("level", 0, 8), String("15 15 15 12 9 6 3 -"), "and is heard to end at 0");
            mouse.drag(at(rig, "level", 2, 1.0f), at(rig, "level", 7, 0.2f));
            mouse.release(at(rig, "level", 2, 1.0f), at(rig, "level", 7, 0.2f));
            expectEquals(textOf(rig.get("level")), String("15 15 15 12 9 6 3 3"));
            mouse.click(at(rig, "level", 1, 0.4f));
            expectEquals(textOf(rig.get("level")), String("15 6 15 12 9 6 3 3"));
            rig.undo.undo();
            expectEquals(textOf(rig.get("level")), String("15 15 15 12 9 6 3 3"));
            rig.undo.undo();
            expect(rig.get("level").values.empty() && ! rig.undo.canUndo(), "a whole drag at once");
        }

        beginTest("A pitch goes on past the lane's edge, whose scale widens once the pointer is up");
        {
            Rig rig;
            const Mouse mouse {rig.view};
            const auto from = at(rig, "pitch", 0, 1.0f), beyond = at(rig, "pitch", 0, 1.5f);
            mouse.press(from);
            expectEquals(textOf(rig.get("pitch")), String("12"));
            mouse.drag(from, beyond);
            TestHelpers::flushMessageQueue();
            mouse.drag(from, beyond);
            expectEquals(textOf(rig.get("pitch")), String("24"), "the scale is the one it was pressed on");
            mouse.release(from, beyond);
            mouse.click(at(rig, "pitch", 1, 0.005f));
            expectEquals(textOf(rig.get("pitch")), String("24 -24"));
        }

        beginTest("A press on a switch's lane turns the step over, and a drag gives the others the same");
        {
            Rig rig;
            const Mouse mouse {rig.view};
            mouse.dragTo(at(rig, "noiseOn", 0, 0.5f), at(rig, "noiseOn", 2, 0.5f));
            mouse.click(at(rig, "noiseOn", 4, 0.5f));
            expectEquals(textOf(rig.get("noiseOn")), String("1 1 1 1 0"), "the last step is what goes on");
            mouse.click(at(rig, "toneOn", 1, 0.5f));
            expectEquals(textOf(rig.get("toneOn")), String("1 0"), "from what the layer's own switch says");
            mouse.click(at(rig, "envelopeShape", 1, 0.99f));
            expectEquals(textOf(rig.get("envelopeShape")), String("0 7"));
        }

        beginTest("A lane's menu sets its loop, its speed, how it adds up and where it ends");
        {
            Rig rig;
            const Mouse mouse {rig.view};
            PopupMenu shown;
            rig.view.showMenu = [&](PopupMenu menu) { shown = std::move(menu); };
            const auto choose = [&](const String& lane, int frame, const String& text) {
                mouse.press(at(rig, lane, frame, 0.5f), ModifierKeys::rightButtonModifier);
                for (PopupMenu::MenuItemIterator item(shown, true); item.next();)
                    if (item.getItem().text == text && item.getItem().isEnabled && item.getItem().action != nullptr) {
                        item.getItem().action();
                        TestHelpers::flushMessageQueue();
                        return true;
                    }
                return false;
            };
            expect(! choose("pitch", 0, "Loop from Here") && ! choose("pitch", 0, "Clear Steps"), "without steps it has nothing to do");
            rig.set("pitch", {.values = {0, 4, 7, 12}});
            expect(choose("pitch", 1, "Loop from Here"));
            expect(rig.get("pitch").loopStart == 1 && rig.get("pitch").loopEnd == 4, "to the last step");
            expect(choose("pitch", 2, "Loop to Here"));
            expect(rig.get("pitch").loopStart == 1 && rig.get("pitch").loopEnd == 3);
            expect(choose("pitch", 3, "Loop from Here"));
            expect(rig.get("pitch").loopStart == 3 && rig.get("pitch").loopEnd == 4, "past the end there was");
            expect(choose("pitch", 0, "2"));
            expectEquals(rig.played("pitch", 0, 6), String("0 0 4 4 7 7"));
            expect(choose("pitch", 0, "Steps Add Up"));
            expectEquals(rig.played("pitch", 0, 6), String("0 0 4 4 11 11"));
            expect(choose("pitch", 0, "No Loop") && ! choose("pitch", 0, "No Loop"));
            expect(choose("pitch", 5, "End Here"));
            expectEquals(textOf(rig.get("pitch")), String("0 4 7"), "the third step is there, at two frames each");
            rig.undo.undo();
            expectEquals(textOf(rig.get("pitch")), String("0 4 7 12"));
            expect(choose("pitch", 0, "Clear Steps") && rig.get("pitch").values.empty());
            expect(! choose("noiseOn", 0, "Steps Add Up"));
        }

        beginTest("A drag on the ruler moves the frame the key is let go in, and draws nothing");
        {
            Rig rig;
            const Mouse mouse {rig.view};
            const auto over = [&](int frame) { return Point<float>(at(rig, "level", frame, 0.5f).x, 3.0f); };
            mouse.dragTo(over(48), over(20));
            expectEquals(rig.view.getKeyUp(), 20);
            expectEquals(rig.played("level", 19, 2), String("15 -"));
            expect(! rig.undo.canUndo() && rig.instrument.getNumChildren() == 0);
        }
    }
};

static FramesViewTests framesViewTests;

}  // namespace MoTool::Tests
