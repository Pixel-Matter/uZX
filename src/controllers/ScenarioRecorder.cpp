#include "ScenarioRecorder.h"

#include "../plugins/uZX/aychip/AYPlugin.h"
#include "App.h"
#include "PlayerController.h"

namespace MoTool {

namespace {

double secondsNow() {
    return juce::Time::getMillisecondCounterHiRes() / 1000.0;
}

Scenario::Snapshot::Chip chipState(tracktion::AudioTrack& track, uZX::AYChipPlugin& chip) {
    Scenario::Snapshot::Chip s;
    s.trackMute = track.isMuted(false);
    s.trackSolo = track.isSolo(false);
    auto& m = chip.channelMuter;
    const std::array channels{&m.channelA, &m.channelB, &m.channelC};
    const std::array tones{&m.toneA, &m.toneB, &m.toneC};
    const std::array noises{&m.noiseA, &m.noiseB, &m.noiseC};
    const std::array envelopes{&m.envelopeA, &m.envelopeB, &m.envelopeC};
    for (size_t c = 0; c < 3; ++c) {
        s.solo[c] = m.getSoloParam(c).getStoredValue();
        s.channel[c] = channels[c]->getStoredValue();
        s.tone[c] = tones[c]->getStoredValue();
        s.noise[c] = noises[c]->getStoredValue();
        s.envelope[c] = envelopes[c]->getStoredValue();
    }
    return s;
}

}  // namespace

std::unique_ptr<ScenarioRecorder> ScenarioRecorder::fromEnvironment() {
    const auto path = juce::SystemStats::getEnvironmentVariable("UZX_RECORD_SCENARIO", {});
    if (path.isEmpty())
        return nullptr;
    return std::make_unique<ScenarioRecorder>(juce::File::getCurrentWorkingDirectory().getChildFile(path));
}

ScenarioRecorder::ScenarioRecorder(juce::File scenario) : file(std::move(scenario)) {
    startTimerHz(60);
}

ScenarioRecorder::~ScenarioRecorder() {
    write();
}

void ScenarioRecorder::timerCallback() {
    auto& player = MoToolApp::getPlayerController();
    auto* edit = player.getEdit();
    auto* view = player.getEditViewState();
    if (edit == nullptr || view == nullptr)
        return;
    const auto editFile = edit->editFileRetriever().getFullPathName();
    if (recording.hasStarted() && editFile != tune) {
        write();
        stopTimer();
        done = true;
        return;
    }

    Scenario::Snapshot s;
    auto& transport = edit->getTransport();
    s.playing = transport.isPlaying();
    s.position = transport.getPosition().inSeconds();
    s.viz = player.isVizMode();
    s.vizOptions = VizOptions::load(edit->engine.getPropertyStorage().getPropertiesFile());
    s.follow = view->zoom.followsPlayback();
    s.timePerPixel = view->zoom.getTimePerPixel().inSeconds();
    s.viewWidth = view->zoom.getViewWidthPx();
    for (auto* track : tracktion::getAudioTracks(*edit))
        if (auto* chip = track->pluginList.findFirstPluginOfType<uZX::AYChipPlugin>())
            s.chips.push_back(chipState(*track, *chip));

    const bool wasStarted = recording.hasStarted();
    const double now = secondsNow();
    recording.update(s, now);
    if (!wasStarted && recording.hasStarted())
        startedWith(*edit);
    if (recording.hasStarted() && now - lastWrite >= 1.0) {
        write();
        lastWrite = now;
    }
}

void ScenarioRecorder::startedWith(tracktion::Edit& edit) {
    tune = edit.editFileRetriever().getFullPathName();
    if (auto* window = MoToolApp::getPlayerController().getMainWindow()) {
        if (auto* content = window->getContentComponent()) {
            // A multiple of 4, so the frames come out an even number of pixels at a scale of 1.5 too
            windowWidth = content->getWidth() / 4 * 4;
            windowHeight = content->getHeight() / 4 * 4;
        }
        if (auto* display = juce::Desktop::getInstance().getDisplays().getDisplayForRect(window->getScreenBounds()))
            scale = display->scale;
    }
    juce::Logger::writeToLog("Recording the scenario to " + file.getFullPathName());
}

void ScenarioRecorder::write() {
    if (!recording.hasStarted() || done)
        return;
    if (!file.replaceWithText(recording.toJson(tune, windowWidth, windowHeight, scale)))
        juce::Logger::writeToLog("Can't write the scenario to " + file.getFullPathName());
}

}  // namespace MoTool
