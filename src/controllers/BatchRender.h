#pragma once

#include <JuceHeader.h>

#include "../formats/video/VideoExport.h"
#include "EditState.h"

namespace MoTool::BatchRender {

/** Whether the command line asks for a render with no window: --render-wav, --render-video or
    --render-scenario. */
bool isRequested(const juce::StringArray& args);

/**
    Renders each file the command line names, and each tune and project in a folder it names, to a WAV,
    a video, or both, beside it or in the --out folder, with the settings Render Video last used but for
    the options given. Prints progress and errors; returns the exit code: 0 if every render was written,
    1 if any failed, 2 for an unknown option or value, or no files.

    Blocks the message thread, which draws the video frames, until it is done.
*/
int run(const juce::StringArray& args, const juce::String& appName);

/**
    `--render-scenario <scenario.json> [--out <file.mp4>] [--ffmpeg <path>] [<tune file>...]`: renders the
    Player's window as a scenario (Scenario::Scenario, docs/scenario-render.md) plays it, into a video beside
    the scenario or at --out. Tune files given replace the scenario's. A tool for making the Player's own
    videos, left out of the usage. Returns the exit code: 0 if written, 1 if it failed, 2 for a bad scenario
    or option.
*/
int runScenario(const juce::StringArray& args, const juce::String& appName);

/** Sets the Render Video options of a command line, by option name, `--codec` to `av1` and the like, on
    `settings` and `viz`, in an order that doesn't depend on theirs. Returns the first option and value that
    don't fit, and what it takes; empty if all did. */
juce::String applyVideoOptions(const juce::StringPairArray& given, Video::Settings& settings, VizOptions& viz);

}  // namespace MoTool::BatchRender
