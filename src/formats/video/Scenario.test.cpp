#include "Scenario.h"

#include <JuceHeader.h>

namespace MoTool::Scenario {

class ScenarioTest : public juce::UnitTest
{
public:
    ScenarioTest() : UnitTest("Scenario", "MoTool") {}

    /** The scenario `json` reads as, failing the test if it doesn't. */
    Scenario read(const juce::String& json) {
        Scenario s;
        const auto result = parse(json, s);
        expect(result.wasOk(), result.getErrorMessage());
        return s;
    }

    /** The error `json` fails with, failing the test if it reads. */
    juce::String error(const juce::String& json) {
        Scenario s;
        const auto result = parse(json, s);
        expect(result.failed(), "read: " + json);
        return result.getErrorMessage();
    }

    void runTest() override {
        beginTest("A scenario takes its settings, and keeps the defaults for those missing");
        {
            const auto s = read(R"({"tune": "a.psg", "duration": 10})");
            expect(s.tune == juce::StringArray{"a.psg"});
            expectEquals(s.width, 1280);
            expectEquals(s.height, 720);
            expectEquals(s.scopesWidth, 0.0, "as the tune was left");
            expectEquals(s.fps, 60);
            expectEquals(s.totalFrames(), 600);
            expect(s.events.empty());

            const auto t = read(R"({"tune": ["a.psg", "b.psg"], "duration": 2.5, "start": 30,
                                    "window": {"width": 1280, "height": 800, "scale": 1.5, "scopesWidth": 18.75},
                                    "fps": 50,
                                    "codec": "hevc", "quality": "near-lossless", "audio": "opus", "normalize": false,
                                    "viz": {"layout": "scopes", "scopes": "side-by-side", "colours": "classic",
                                            "decorations": "always"}})");
            expect(t.tune == juce::StringArray{"a.psg", "b.psg"});
            expectEquals(t.frameWidth(), 1920);
            expectEquals(t.frameHeight(), 1200);
            expectEquals(t.scopesWidth, 18.75);
            expectEquals(t.totalFrames(), 125);
            expect(t.viz.layout == VizOptions::Layout::scopes && t.viz.areScopesSideBySide());
            expect(t.viz.colours == VizOptions::Colours::classic);
            expect(t.viz.decorations == VizOptions::Decorations::always);
            const auto v = t.videoSettings();
            expectEquals(v.frameWidth(), 1920);
            expectEquals(v.renderHeight, 1200);
            expectEquals(v.scale, 1, "drawn at the size, not scaled up after");
            expect(v.codec == Video::Settings::Codec::hevc && v.audio == Video::Settings::Audio::opus);
            expect(!v.normalize);
        }

        beginTest("Events read into actions, sorted by time, those at one time in the order given");
        {
            const auto s = read(R"({"tune": "a.psg", "duration": 20, "events": [
                {"time": 5, "action": "solo", "chip": 2, "channel": "B"},
                {"time": 0, "action": "viz", "on": true},
                {"time": 0, "action": "zoom", "level": "beats"},
                {"time": 1, "action": "zoom", "seconds": 4, "duration": 2, "ease": "linear"},
                {"time": 2, "action": "zoom", "steps": -1.5},
                {"time": 3, "action": "zoom", "project": true},
                {"time": 6, "action": "mute", "chip": 1, "channel": "C", "part": "noise", "on": false},
                {"time": 7, "action": "mute", "chip": 1},
                {"time": 8, "action": "layout", "layout": "next"},
                {"time": 9, "action": "scopes", "scopes": "side-by-side"},
                {"time": 10, "action": "follow", "on": false},
                {"time": 11, "action": "scroll", "to": 12.5, "duration": 1},
                {"time": 12, "action": "seek", "to": 60},
                {"time": 13, "action": "command", "name": "viewZoomOut"},
                {"time": 14, "action": "command", "name": "viewVizMode"},
                {"time": 15, "action": "colours", "colours": "classic"}]})");
            using A = Event::Action;
            expectEquals((int) s.events.size(), 16);
            expect(s.events[0].action == A::viz && s.events[0].on && !s.events[0].toggle);
            const auto& level = s.events[1];
            expect(level.action == A::zoom && level.zoomTo == Event::ZoomTo::level);
            expectEquals(level.choice, (int) ZoomViewState::ZoomLevel::beats);
            expectEquals(level.duration, 0.0, "at once");
            const auto& seconds = s.events[2];
            expect(seconds.zoomTo == Event::ZoomTo::seconds && seconds.ease == Ease::linear);
            expectEquals(seconds.value, 4.0);
            expectEquals(seconds.duration, 2.0);
            expect(s.events[3].zoomTo == Event::ZoomTo::steps && s.events[3].ease == Ease::inOut);
            expectEquals(s.events[3].value, -1.5);
            expect(s.events[4].zoomTo == Event::ZoomTo::project);
            const auto& solo = s.events[5];
            expect(solo.action == A::solo && solo.on);
            expectEquals(solo.chip, 1, "chips count from 1 in the file, from 0 here");
            expectEquals(solo.channel, 1);
            const auto& noise = s.events[6];
            expect(noise.action == A::mute && noise.part == Event::Part::noise && !noise.on);
            expectEquals(noise.channel, 2);
            expectEquals(s.events[7].channel, -1, "no channel: the chip's track");
            expectEquals(s.events[8].choice, Event::next);
            expectEquals(s.events[9].choice, (int) VizOptions::Scopes::sideBySide);
            expect(s.events[10].action == A::follow && !s.events[10].on);
            expectEquals(s.events[11].value, 12.5);
            expect(s.events[12].action == A::seek);
            expect(s.events[13].action == A::zoom && s.events[13].zoomTo == Event::ZoomTo::steps,
                   "a command reads as its action");
            expectEquals(s.events[13].value, -1.0);
            expect(s.events[14].action == A::viz && s.events[14].toggle, "F turns Viz mode on or off");
            expectEquals(s.events[15].choice, (int) VizOptions::Colours::classic);
        }

        beginTest("A bad scenario fails, naming what is wrong");
        {
            expect(error("{").contains("not valid JSON"));
            expect(error(R"({"duration": 5})").contains("\"tune\""));
            expect(error(R"({"tune": "a.psg"})").contains("\"duration\""));
            expect(error(R"({"tune": "a.psg", "duration": 5, "colour": 1})").contains("\"colour\""), "a typo");
            expect(error(R"({"tune": "a.psg", "duration": 5, "fps": 29})").contains("\"fps\""));
            expect(error(R"({"tune": "a.psg", "duration": 5, "window": {"width": 1281}})").contains("even"));
            expect(error(R"({"tune": "a.psg", "duration": 5, "window": {"scopesWidth": 0}})").contains("scopesWidth"));
            expect(error(R"({"tune": "a.psg", "duration": 5, "codec": "vp9"})").contains("h264, hevc, av1"));
            const auto event = [](const juce::String& e) {
                return R"({"tune": "a.psg", "duration": 5, "events": [{"time": 1, "action": "seek", "to": 0}, )" + e
                       + "]}";
            };
            expect(error(event(R"({"time": 1, "action": "dance"})")).startsWith("Event 2"), "named by their place");
            expect(error(event(R"({"time": 5, "action": "viz"})")).contains("\"time\""), "after the end");
            expect(error(event(R"({"time": 1, "action": "zoom"})")).contains("\"level\""));
            expect(error(event(R"({"time": 1, "action": "zoom", "level": "beats", "seconds": 2})")).contains("one of"));
            expect(error(event(R"({"time": 1, "action": "zoom", "level": "pixels"})")).contains("frames, rows"));
            expect(error(event(R"({"time": 1, "action": "solo", "chip": 0})")).contains("\"chip\""));
            expect(error(event(R"({"time": 1, "action": "solo", "channel": "D"})")).contains("\"channel\""));
            expect(error(event(R"({"time": 1, "action": "mute", "part": "tone"})")).contains("\"part\""),
                   "a part needs its channel");
            expect(error(event(R"({"time": 1, "action": "viz", "on": "yes"})")).contains("true or false"));
            expect(error(event(R"({"time": 1, "action": "command", "name": "fileOpen"})")).contains("viewZoomIn"),
                   "lists the commands it takes");
        }

        beginTest("Seeks split the video into the stretches of the timeline it plays, at whole frames");
        {
            using R = juce::Range<double>;
            const auto none = read(R"({"tune": "a.psg", "duration": 10, "start": 30})");
            expect(none.playedSections() == juce::Array<R>{R(30.0, 40.0)});

            const auto s = read(R"({"tune": "a.psg", "duration": 10, "fps": 50, "start": 30, "events": [
                {"time": 4.005, "action": "seek", "to": 100},
                {"time": 6, "action": "command", "name": "transportToStart"}]})");
            const auto sections = s.playedSections();
            const juce::Array<R> expected{R(30.0, 34.02), R(100.0, 101.98), R(0.0, 4.0)};
            expectEquals(sections.size(), expected.size());
            for (int i = 0; i < juce::jmin(sections.size(), expected.size()); ++i) {
                expectWithinAbsoluteError(sections[i].getStart(), expected[i].getStart(), 1.0e-9);
                expectWithinAbsoluteError(
                    sections[i].getEnd(), expected[i].getEnd(), 1.0e-9, "a seek between frames waits for the next one");
            }
            expectWithinAbsoluteError(Video::playedLength(sections), 10.0, 1.0e-9);

            const auto atStart = read(R"({"tune": "a.psg", "duration": 2, "events": [
                {"time": 0, "action": "seek", "to": 50}]})");
            expect(atStart.playedSections() == juce::Array<R>{R(50.0, 52.0)}, "a seek at 0 moves the start");
        }

        beginTest("Events happen on the first frame at or after their time");
        {
            const auto s = read(R"({"tune": "a.psg", "duration": 10, "fps": 25})");
            expectEquals(s.frameAt(0.0), 0);
            expectEquals(s.frameAt(1.0), 25);
            expectEquals(s.frameAt(1.01), 26);
            expectEquals(s.frameAt(0.12 * 3), 9, "within a hair of a frame, that frame");
        }

        beginTest("Eases start at 0 and end at 1; zooms move evenly in their logarithm");
        {
            for (auto e : {Ease::linear, Ease::in, Ease::out, Ease::inOut}) {
                expectEquals(ease(e, 0.0), 0.0);
                expectEquals(ease(e, 1.0), 1.0);
                expectEquals(ease(e, 2.0), 1.0, "held at the end");
            }
            expectEquals(ease(Ease::inOut, 0.5), 0.5);
            expect(ease(Ease::in, 0.25) < 0.25 && ease(Ease::out, 0.25) > 0.25);
            expectEquals(interpolate(2.0, 4.0, 0.5), 3.0);
            expectWithinAbsoluteError(interpolateLog(1.0, 4.0, 0.5), 2.0, 1.0e-12);
        }
    }
};

static ScenarioTest scenarioTest;

}  // namespace MoTool::Scenario
