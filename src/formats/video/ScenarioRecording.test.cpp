#include "ScenarioRecording.h"

#include <JuceHeader.h>

#include "Scenario.h"

namespace MoTool::Scenario {

class ScenarioRecordingTest : public juce::UnitTest
{
public:
    ScenarioRecordingTest() : UnitTest("ScenarioRecording", "MoTool") {}

    /** The recording as a scenario, failing the test if it doesn't read. */
    Scenario read(const Recording& r) {
        const auto json = r.toJson("tune.uzx", 1280, 720, 2.0);
        Scenario s;
        const auto result = parse(json, s);
        expect(result.wasOk(), result.getErrorMessage() + "\n" + json);
        return s;
    }

    /** The events of an action, in order. */
    static std::vector<Event> of(const Scenario& s, Event::Action action) {
        std::vector<Event> found;
        for (const auto& e : s.events)
            if (e.action == action)
                found.push_back(e);
        return found;
    }

    void runTest() override {
        Snapshot paused;
        paused.position = 10.0;
        paused.chips.resize(2);
        auto playing = paused;
        playing.playing = true;

        beginTest("Nothing is recorded until the tune plays, and pauses are cut out");
        {
            Recording r;
            r.update(paused, 0.0);
            r.update(paused, 5.0);
            expect(!r.hasStarted());

            r.update(playing, 5.0);
            auto s = playing;
            s.position = 12.0;
            r.update(s, 7.0);
            s.playing = false;
            r.update(s, 7.0);
            r.update(s, 30.0);  // paused
            s.playing = true;
            r.update(s, 30.0);
            s.position = 13.0;
            r.update(s, 31.0);
            expectWithinAbsoluteError(r.getDuration(), 3.0, 1.0e-9);

            const auto scenario = read(r);
            expectWithinAbsoluteError(scenario.start, 10.0, 1.0e-9);
            expect(of(scenario, Event::Action::seek).empty(), "no jump");
            expectEquals((int) of(scenario, Event::Action::zoom).size(), 1, "the zoom it starts with");
        }

        beginTest("A jump of the playhead is a seek; a moved playhead at a pause is one on resuming");
        {
            Recording r;
            auto s = playing;
            r.update(s, 0.0);
            s.position = 11.0;
            r.update(s, 1.0);
            s.position = 40.0;  // clicked, or a loop
            r.update(s, 1.5);
            s.position = 40.5;
            r.update(s, 2.0);
            s.playing = false;
            r.update(s, 2.0);
            s.position = 5.0;  // moved at a pause
            r.update(s, 4.0);
            s.playing = true;
            r.update(s, 4.0);
            s.position = 6.0;
            r.update(s, 5.0);

            const auto seeks = of(read(r), Event::Action::seek);
            expectEquals((int) seeks.size(), 2);
            expectWithinAbsoluteError(seeks[0].time, 1.5, 1.0e-9);
            expectWithinAbsoluteError(seeks[0].value, 40.0, 1.0e-9);
            expectWithinAbsoluteError(seeks[1].time, 2.0, 1.0e-9);
            expectWithinAbsoluteError(seeks[1].value, 5.0, 1.0e-9);
        }

        beginTest("A zoom gesture is one event over its time; a window resizing isn't a zoom");
        {
            Recording r;
            auto s = playing;
            r.update(s, 0.0);
            for (int i = 1; i <= 10; ++i) {
                s.timePerPixel = 0.01 * (1.0 + i * 0.1);
                s.position = 10.0 + i * 0.1;
                r.update(s, i * 0.1);
            }
            s.viewWidth = 1800;  // Viz mode's full screen
            s.position = 12.0;
            r.update(s, 2.0);

            const auto zooms = of(read(r), Event::Action::zoom);
            expectEquals((int) zooms.size(), 2);
            expectWithinAbsoluteError(zooms[0].value, 10.0, 1.0e-6, "the zoom it starts with: 0.01 s x 1000 px");
            expectWithinAbsoluteError(zooms[1].time, 0.1, 1.0e-9);
            expectWithinAbsoluteError(zooms[1].duration, 0.9, 1.0e-9);
            expectWithinAbsoluteError(zooms[1].value, 20.0, 1.0e-6);
        }

        beginTest("Switches and Viz changes are events, and what a switch was is set at the start");
        {
            Recording r;
            auto s = playing;
            r.update(s, 0.0);
            s.position = 11.0;
            s.chips[1].solo[0] = true;
            s.chips[1].trackSolo = true;  // follows the channel's solo
            r.update(s, 1.0);
            s.position = 12.0;
            s.chips[1].noise[2] = false;
            s.viz = true;
            s.vizOptions.layout = VizOptions::Layout::notes;
            r.update(s, 2.0);

            const auto scenario = read(r);
            const auto solos = of(scenario, Event::Action::solo);
            expectEquals((int) solos.size(), 2, "the channel's, none for its track");
            expect(solos[0].time == 0.0 && !solos[0].on && solos[0].chip == 1 && solos[0].channel == 0);
            expect(solos[1].on);
            expectWithinAbsoluteError(solos[1].time, 1.0, 1.0e-9);

            const auto mutes = of(scenario, Event::Action::mute);
            expectEquals((int) mutes.size(), 2);
            expect(mutes[0].time == 0.0 && !mutes[0].on);
            expect(mutes[1].on && mutes[1].channel == 2 && mutes[1].part == Event::Part::noise);

            const auto viz = of(scenario, Event::Action::viz);
            expectEquals((int) viz.size(), 2);
            expect(viz[0].time == 0.0 && !viz[0].on && viz[1].on);
            expectEquals((int) of(scenario, Event::Action::layout).size(), 1);
        }
    }
};

static ScenarioRecordingTest scenarioRecordingTest;

}  // namespace MoTool::Scenario
