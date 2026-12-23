#pragma once

#include <JuceHeader.h>

#include "../formats/video/VideoExport.h"
#include "EditState.h"

namespace MoTool::BatchRender {

/** Whether the command line asks for a render with no window: --render-wav or --render-video. */
bool isRequested(const juce::StringArray& args);

/**
    Renders each file the command line names, and each tune and project in a folder it names, to a WAV,
    a video, or both, beside it or in the --out folder, with the settings Render Video last used but for
    the options given. Prints progress and errors; returns the exit code: 0 if every render was written,
    1 if any failed, 2 for an unknown option or value, or no files.

    Blocks the message thread, which draws the video frames, until it is done.
*/
int run(const juce::StringArray& args, const juce::String& appName);

/** Sets the Render Video options of a command line, by option name, `--codec` to `av1` and the like, on
    `settings` and `viz`, in an order that doesn't depend on theirs. Returns the first option and value that
    don't fit, and what it takes; empty if all did. */
juce::String applyVideoOptions(const juce::StringPairArray& given, Video::Settings& settings, VizOptions& viz);

/** The name, without an extension, a tune called `name` renders to in `folder`: `name (2)` and so on when an
    earlier tune of the run has it. `taken` holds the names of the run so far, and gets this one. */
juce::String takeOutputName(const juce::File& folder, const juce::String& name, juce::StringArray& taken);

}  // namespace MoTool::BatchRender
