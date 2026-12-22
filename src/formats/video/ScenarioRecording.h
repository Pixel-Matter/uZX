#pragma once

#include <JuceHeader.h>

#include <optional>
#include <vector>

#include "../../controllers/EditState.h"

namespace MoTool::Scenario {

//==============================================================================
/** What the Player shows and plays at a moment, as far as a scenario can replay it. */
struct Snapshot
{
    /** A chip's switches, as the scenario's solo and mute events set them. */
    struct Chip
    {
        bool trackMute = false;
        bool trackSolo = false;
        std::array<bool, 3> solo{};                     // A, B, C
        std::array<bool, 3> channel{true, true, true};  // on while it plays
        std::array<bool, 3> tone{true, true, true};
        std::array<bool, 3> noise{true, true, true};
        std::array<bool, 3> envelope{true, true, true};

        bool operator==(const Chip&) const = default;
    };

    bool playing = false;
    double position = 0.0;  // the playhead, in seconds of the timeline
    bool viz = false;
    VizOptions vizOptions;
    bool follow = true;
    double timePerPixel = 0.01;  // the zoom, in seconds
    int viewWidth = 1000;        // the timeline's width, in pixels
    std::vector<Chip> chips;     // in track order
};

//==============================================================================
/**
    Turns what the Player does while it plays into a scenario (docs/scenario-render.md) that renders it again:
    fed a Snapshot as often as the screen refreshes, it notes the changes as events.

    The video's clock runs only while the tune plays, from the first Play on, so a pause is cut out. A jump of
    the playhead, from a click, a loop or scrubbing, is a seek; a zoom is one event over the time the gesture
    took. What the render starts from, the view's zoom and the switches the recording changes, is set at its
    start, since the render opens the tune with the state it was left in.
*/
class Recording
{
public:
    /** Takes the Player's state at `now`, in seconds on any steady clock. */
    void update(const Snapshot&, double now);

    bool hasStarted() const noexcept { return started; }
    double getDuration() const noexcept { return videoTime; }

    /** The scenario so far, as JSON: the tune, the window's size in its pixels and their scale to the
        screen's, and the events one to a line. */
    juce::String toJson(const juce::String& tune, int windowWidth, int windowHeight, double scale) const;

private:
    struct Event
    {
        double time;
        juce::var json;
        juce::String key;  // what the event sets, for the state at the start: "" for none
    };

    void start(const Snapshot&);
    void add(double time, juce::var json, juce::String key = {});
    void compare(const Snapshot& from, const Snapshot& to);
    void endZoom();

    bool started = false;
    Snapshot initial, last;
    double lastNow = 0.0, videoTime = 0.0;
    double anchorPosition = 0.0, anchorTime = 0.0;  // where the playhead was at a video time, from the last seek

    struct Zoom
    {
        double startTime, lastChangeNow, lastChangeTime;
    };
    std::optional<Zoom> zoom;

    std::vector<Event> events;
    std::vector<Event> startState;  // for each switch the events change, what it was at the start
};

}  // namespace MoTool::Scenario
