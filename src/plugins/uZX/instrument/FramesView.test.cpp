#include <JuceHeader.h>

#include "FramesView.h"
#include "ChipInstrument.h"
#include "InstrumentLayers.h"

#include "../../../gui/common/LookAndFeel.h"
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
            view.setSize(uZX::FramesView::getNeededWidth(), uZX::FramesView::getNeededHeight());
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

        beginTest("Every lane's name fits left of its frames");
        {
            Rig rig;
            for (size_t lane = 0; lane < uZX::stepLanes.size(); ++lane)
                expectLessOrEqual(GlyphArrangement::getStringWidthInt(Fonts::ui(Fonts::caption), uZX::stepLanes[lane].name),
                                  rig.view.getCell(lane, 0).getX() - Space::tight, uZX::stepLanes[lane].name);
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

        beginTest("The pan's lane has a row for each place and none for any, and shows where the voice is sent");
        {
            Rig rig;
            const Mouse mouse {rig.view};
            expectEquals(rig.played("pan", 0, 2), String("0 0"), "any, as a new instrument is");
            rig.instrument.setProperty(uZX::IDs::pan, "Centre", nullptr);
            TestHelpers::flushMessageQueue();
            expectEquals(rig.played("pan", 0, 2), String("2 2"));
            mouse.click(at(rig, "pan", 1, 0.9f));
            expectEquals(textOf(rig.get("pan")), String("2 3"), "from the layer's own place");
            mouse.dragTo(at(rig, "pan", 2, 0.05f), at(rig, "pan", 4, 0.5f));
            expectEquals(textOf(rig.get("pan")), String("2 3 1 1 2"), "a drag draws at its height, the lowest row is left");
            TestHelpers::flushMessageQueue();
            expectEquals(rig.played("pan", 0, 6), String("2 3 1 1 2 2"));
        }

        beginTest("A press on the place a step has in the pan's lane sets it to any, and a drag the others");
        {
            Rig rig;
            const Mouse mouse {rig.view};
            const auto pan = laneOf("pan");
            const auto isEmpty = [&](int frame) {
                const auto cell = rig.view.getCell(pan, frame).withTrimmedBottom(2);  // under it the step's line
                const auto image = rig.view.createComponentSnapshot(cell);
                for (int y = 0; y < image.getHeight(); ++y)
                    if (image.getPixelAt(2, y) != Colors::Theme::background)
                        return false;
                return true;
            };
            expect(isEmpty(1), "any, as a new instrument is, has no bar");
            rig.set("pan", {.values = {1, 2, 3, 3}});
            expect(! isEmpty(1));
            mouse.click(at(rig, "pan", 1, 0.5f));
            expectEquals(textOf(rig.get("pan")), String("1 0 3 3"));
            TestHelpers::flushMessageQueue();
            expectEquals(rig.played("pan", 0, 4), String("1 0 3 3"));
            expect(isEmpty(1));
            mouse.click(at(rig, "pan", 1, 0.5f));
            expectEquals(textOf(rig.get("pan")), String("1 2 3 3"), "and back");
            mouse.dragTo(at(rig, "pan", 0, 0.1f), at(rig, "pan", 2, 0.9f));
            expectEquals(textOf(rig.get("pan")), String("0 0 0 3"));
            mouse.click(at(rig, "pan", 6, 0.9f));
            expectEquals(textOf(rig.get("pan")), String("0 0 0 3 3 3 3"), "where the last step only stays, one is drawn");
            rig.undo.undo();
            rig.undo.undo();
            expectEquals(textOf(rig.get("pan")), String("1 2 3 3"), "a drag is one undo step");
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
            expectEquals(rig.played("pitch", 0, 6) + ", " + rig.played("pitch", 48, 1), String("0 4 7 4 7 4, -"));
            expect(choose("pitch", 3, "Loop from Here"));
            expect(rig.get("pitch").loopStart == 1, "a repeated step is the one of the loop");
            expect(choose("pitch", 0, "No Loop") && ! choose("pitch", 0, "No Loop"));
            expect(rig.get("pitch").hasRelease() && rig.get("pitch").holds(), "what is after the loop stays the release's");
            expect(choose("pitch", 0, "Clear Release") && ! choose("pitch", 0, "Clear Release"));
            expectEquals(textOf(rig.get("pitch")), String("0 4 7"));
            rig.set("pitch", {.values = {0, 4, 7, 12}});
            expect(choose("pitch", 0, "2"));
            expectEquals(rig.played("pitch", 0, 6), String("0 0 4 4 7 7"));
            expect(choose("pitch", 0, "Steps Add Up"));
            expectEquals(rig.played("pitch", 0, 6), String("0 0 4 4 11 11"));
            expect(choose("pitch", 5, "End Here"));
            expectEquals(textOf(rig.get("pitch")), String("0 4 7"), "the third step is there, at two frames each");
            rig.undo.undo();
            expectEquals(textOf(rig.get("pitch")), String("0 4 7 12"));
            expect(choose("pitch", 0, "Clear Steps") && rig.get("pitch").values.empty());
            expect(! choose("noiseOn", 0, "Steps Add Up"));
        }

        const auto stepsOf = [&](Rig& rig, const String& lane) {
            const auto steps = rig.get(lane);
            StringArray held, release;
            for (int i = 0; i < (int) steps.values.size(); ++i)
                (steps.hasRelease() && i >= steps.loopEnd ? release : held).add(String(steps.values[(size_t) i]));
            return held.joinIntoString(" ") + " | " + release.joinIntoString(" ");
        };

        beginTest("Steps drawn from the frame the key is let go in are the release's, and leave what is held as it was");
        {
            Rig rig;
            rig.instrument.setProperty(uZX::IDs::ampRelease, 1.0f, nullptr);
            rig.view.setKeyUp(8);
            const Mouse mouse {rig.view};
            mouse.click(at(rig, "toneOn", 10, 0.5f));
            expectEquals(stepsOf(rig, "toneOn"), String("1 | 1 1 0"), "a lane without steps is held as its button says");
            expectEquals(rig.played("toneOn", 6, 6), String("1 1 1 1 0 0"));

            rig.set("pitch", {.values = {12, 7, 0}});
            mouse.click(at(rig, "pitch", 8, 0.25f));
            expectEquals(stepsOf(rig, "pitch"), String("12 7 0 | -6"), "the last step is held until then");
            expectEquals(rig.played("pitch", 0, 11), String("12 7 0 0 0 0 0 0 -6 -6 -6"));
            rig.view.setKeyUp(12);
            expectEquals(rig.played("pitch", 6, 8), String("0 0 0 0 0 0 -6 -6"), "whenever that is");
            mouse.click(at(rig, "pitch", 5, 1.0f));
            expectEquals(stepsOf(rig, "pitch"), String("12 7 0 0 0 12 | -6"), "more steps go before the release");
            expectEquals(rig.played("pitch", 4, 9), String("0 12 12 12 12 12 12 12 -6"));
            rig.undo.undo();
            rig.undo.undo();
            expectEquals(stepsOf(rig, "pitch"), String("12 7 0 | "), "a press is one step to undo");
        }

        beginTest("A loop goes on until the key is let go; what is drawn on its repeats is drawn in the loop");
        {
            Rig rig;
            rig.instrument.setProperty(uZX::IDs::ampRelease, 1.0f, nullptr);
            rig.view.setKeyUp(8);
            const Mouse mouse {rig.view};
            rig.set("pitch", {.values = {0, 4, 7}, .loopStart = 0, .loopEnd = 3});
            mouse.click(at(rig, "pitch", 10, 1.0f));
            expectEquals(stepsOf(rig, "pitch"), String("0 4 7 | 7 0 12"), "the release goes on as the loop did up to the pointer");
            mouse.click(at(rig, "pitch", 4, 0.02f));
            expectEquals(stepsOf(rig, "pitch"), String("0 -12 7 | 7 0 12"));
            expectEquals(rig.played("pitch", 0, 12), String("0 -12 7 0 -12 7 0 -12 7 0 12 12"));
        }

        beginTest("Steps that ignore the key stay where they are when one after it is drawn over, and slides stay slides");
        {
            Rig rig;
            rig.instrument.setProperty(uZX::IDs::ampRelease, 1.0f, nullptr);
            rig.view.setKeyUp(4);
            const Mouse mouse {rig.view};
            rig.set("pitch", {.values = {1, 2, 3, 4, 5, 6, 7}});
            expectEquals(rig.played("pitch", 0, 8), String("1 2 3 4 5 6 7 7"));
            mouse.click(at(rig, "pitch", 5, 1.0f));
            expectEquals(stepsOf(rig, "pitch"), String("1 2 3 4 | 5 12 7"));

            rig.set("pitch", {.values = {2, 2}, .addUp = true});
            mouse.click(at(rig, "pitch", 5, 0.25f));
            expectEquals(rig.played("pitch", 0, 8), String("2 4 4 4 4 -2 -2 -2"), "steps that add up are held by one that adds nothing");
            mouse.click(at(rig, "pitch", 3, 1.0f));
            expectEquals(rig.played("pitch", 0, 8), String("2 4 4 16 16 10 10 10"));
            auto steps = rig.get("pitch");
            uZX::InstrumentSteps::setAddUp(steps, false);
            expect(steps.holds() && steps.loopEnd == 4 && steps.values == std::vector<int> {2, 2, 0, 12, 0, -6});
            uZX::InstrumentSteps::clearRelease(steps);
            expect(! steps.loops() && steps.values == std::vector<int> {2, 2, 0, 12});
        }

        beginTest("A loop that is set where there is a release leaves that as it is");
        {
            namespace Steps = uZX::InstrumentSteps;
            uZX::LaneSteps steps {.values = {0, 4, 7, 12, 3}, .loopStart = 3, .loopEnd = 4};
            Steps::loopTo(steps, 1);
            expect(steps.values == std::vector<int> {0, 4, 3} && steps.loopStart == 0 && steps.loopEnd == 2);
            Steps::loopFrom(steps, 1);
            expect(steps.loopStart == 1 && steps.loopEnd == 2);
            steps = {.values = {0, 4, 7, 12, 3}, .loopStart = 1, .loopEnd = 4};
            Steps::endAt(steps, 0);
            expect(steps.values == std::vector<int> {0, 3} && steps.holds() && steps.loopEnd == 1);
            steps = {.values = std::vector<int>(64, 1), .loopStart = 0, .loopEnd = 60};
            expect(! Steps::makeStepAt(steps, 20, 10, 0).has_value() && steps.values.size() == 64, "a full lane takes no more");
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
