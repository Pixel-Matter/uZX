#pragma once

#include <JuceHeader.h>

namespace MoTool::BatchRender {

/** Whether the command line asks for a render with no window: --render-wav or --render-video. */
bool isRequested(const juce::StringArray& args);

/**
    Renders each file the command line names, and each tune and project in a folder it names, to a WAV,
    a video, or both, beside it or in the --out folder, with the settings Render Video last used. Prints
    progress and errors; returns the exit code: 0 if every render was written.

    Blocks the message thread, which draws the video frames, until it is done.
*/
int run(const juce::StringArray& args, const juce::String& appName);

}  // namespace MoTool::BatchRender
