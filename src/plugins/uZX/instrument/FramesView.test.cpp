#include <JuceHeader.h>

#include "FramesView.h"
#include "ChipInstrument.h"
#include "InstrumentLayers.h"

#include "../../../gui/timeline/ComponentTestHelpers.h"
#include "../../../util/TestHelpers.h"

namespace MoTool::Tests {

/** The frames view of an instrument's layer: what it finds the chip gets. */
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
        uZX::FramesView view;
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
    }
};

static FramesViewTests framesViewTests;

}  // namespace MoTool::Tests
