#pragma once

#include <JuceHeader.h>

#include <vector>

#include "../../controllers/EditState.h"
#include "VideoExport.h"

namespace MoTool::Scenario {

/** The names a scenario's JSON gives choices, in the order of their enums. */
inline const juce::StringArray layoutNames{"notes-and-scopes", "notes", "scopes"};
inline const juce::StringArray scopesNames{"stacked", "side-by-side"};
inline const juce::StringArray colourNames{"slate", "classic"};
inline const juce::StringArray decorationsNames{"auto", "always"};
inline const juce::StringArray channelNames{"A", "B", "C"};
inline const juce::StringArray partNames{"channel", "tone", "noise", "envelope"};

//==============================================================================
/** How an animated change moves from its start to its end: evenly, or easing in, out or both (cubic). */
enum class Ease
{
    linear,
    in,
    out,
    inOut
};

/** Where an eased change is at `t`, 0 to 1 of its duration: 0 at the start, 1 at the end. */
double ease(Ease, double t);

/** `from` to `to` at `t`, 0 to 1 of the way. */
double interpolate(double from, double to, double t);
/** The same through their logarithms, so each step multiplies by as much: for a zoom. Both above 0. */
double interpolateLog(double from, double to, double t);

//==============================================================================
/** Something a scenario does at a moment of its video. */
struct Event
{
    enum class Action
    {
        viz,      // Viz mode on or off (View > Viz Mode)
        layout,   // what Viz mode shows (View > Viz Options, V)
        scopes,   // Viz mode's scopes stacked or side by side (S)
        colours,  // Viz mode's colours
        zoom,     // the timeline's zoom (View > Zoom)
        scroll,   // where the view starts, with Follow off
        seek,     // the playhead jumps, and the sound with it
        follow,   // Follow on or off (Transport > Follow)
        solo,     // a chip channel's solo, or a chip's track's
        mute      // a chip channel or its tone, noise or envelope off, or a chip's track
    };

    /** What a zoom goes to. */
    enum class ZoomTo
    {
        level,    // `choice`: a ZoomViewState::ZoomLevel
        project,  // the whole tune in view (View > Zoom to Project)
        seconds,  // `value` seconds of the timeline across the view
        steps     // `value` View > Zoom In steps, each halving the time a pixel shows; out if < 0
    };

    /** What of a chip's channel a mute turns off. */
    enum class Part
    {
        channel,
        tone,
        noise,
        envelope
    };

    static constexpr int next = -1;  // `choice`: the layout after the current one, or the other scopes

    double time = 0.0;  // in seconds of the video
    Action action = Action::viz;
    double duration = 0.0;  // a zoom or a scroll: how long it takes; 0 at once
    Ease ease = Ease::inOut;
    bool on = true;       // viz, follow, solo, mute
    bool toggle = false;  // viz, follow: the other way from what it is
    int choice = 0;       // layout, scopes, colours: the VizOptions enum, or `next`; a zoom level
    ZoomTo zoomTo = ZoomTo::level;
    double value = 0.0;  // zoom: seconds or steps; scroll, seek: a time on the timeline, in seconds
    int chip = 0;        // solo, mute: the chip, from 0, in the order of the tracks
    int channel = -1;    // its channel A, B or C (0, 1, 2); -1: the chip's whole track
    Part part = Part::channel;
};

//==============================================================================
/** A video of the Player's window played by a script: what it opens, its size and moment, and what happens
    when. See docs/scenario-render.md for the JSON it is read from. */
struct Scenario
{
    juce::StringArray tune;          // a tune's files, or a .uzx project; relative to the scenario's folder
    int width = 1280, height = 720;  // the window, in its own pixels
    double scale = 1.0;              // the frames' pixels to a window pixel
    double scopesWidth = 0.0;  // % of the window's width for the track devices and Viz mode's scopes; 0: as saved
    int fps = 60;
    double start = 0.0;     // where on the timeline the video starts, in seconds
    double duration = 0.0;  // how long the video is, in seconds
    Video::Settings::Codec codec = Video::Settings::Codec::h264;
    Video::Settings::Quality quality = Video::Settings::Quality::veryHigh;
    Video::Settings::Audio audio = Video::Settings::Audio::aac;
    bool normalize = true;
    VizOptions viz;             // what Viz mode shows at first
    std::vector<Event> events;  // in order of time, those at the same time in the order given

    int frameWidth() const { return juce::roundToInt(width * scale); }
    int frameHeight() const { return juce::roundToInt(height * scale); }
    int totalFrames() const { return juce::roundToInt(duration * fps); }
    /** The frame an event at `time` happens at, the first shown after it: the nearest when within a hair. */
    int frameAt(double time) const;

    /** The stretches of the timeline the video plays one after another, from `start` for `duration`, jumping
        at each seek, whose moments are taken to their frames. */
    juce::Array<juce::Range<double>> playedSections() const;

    /** The video's settings: the frame size, with no scaling up after, the rate, codecs and normalizing. */
    Video::Settings videoSettings() const;
};

/** Reads a scenario from its JSON. Fails on anything it doesn't know or that is out of range, naming it. */
juce::Result parse(const juce::String& json, Scenario& result);

/** The commands a scenario's "command" action takes, by the name of their MainAppCommands::CommandIDs:
    those the Player has that draw something different offline. */
juce::StringArray commandNames();

}  // namespace MoTool::Scenario
