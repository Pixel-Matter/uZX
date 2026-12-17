#pragma once

#include <JuceHeader.h>

#include "../formats/video/ScenarioRecording.h"

namespace MoTool {

//==============================================================================
/**
    Records what is done in the Player as it plays into a scenario for `--render-scenario`
    (docs/scenario-render.md): a rough cut of a video, played by hand, to render without dropped frames.
    Hidden: on when the Player starts with UZX_RECORD_SCENARIO set to the scenario's file, which it writes
    each second and on quitting. It records one tune, from the first Play.
*/
class ScenarioRecorder : private juce::Timer
{
public:
    /** The recorder UZX_RECORD_SCENARIO asks for; nullptr if none. */
    static std::unique_ptr<ScenarioRecorder> fromEnvironment();

    explicit ScenarioRecorder(juce::File scenario);
    ~ScenarioRecorder() override;

private:
    void timerCallback() override;
    /** Notes the window's size and the tune as the recording starts. */
    void startedWith(tracktion::Edit&);
    void write();

    juce::File file;
    Scenario::Recording recording;
    juce::String tune;
    int windowWidth = 1280, windowHeight = 720;
    double scale = 1.0;
    double lastWrite = 0.0;
    bool done = false;  // another tune opened
};

}  // namespace MoTool
