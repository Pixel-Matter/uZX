#include "VideoRenderJob.h"

#include <cmath>
#include <cstring>

#include "../../models/ProjectMetadata.h"
#include "../../plugins/uZX/scope/ScopePluginUI.h"
#include "../main/PlayerDocument.h"

namespace MoTool {

namespace {

/** The Player's Viz mode, on its own copy of the view settings: the view on screen stays where it is. */
class VizScene : public VideoScene
{
public:
    VizScene(tracktion::Edit& edit, const Video::Settings& settings, const VizOptions& options)
        : selection(edit.engine), view(edit, selection, true) {
        const int width = settings.frameWidth();
        view.showAsPlayer(true, options);
        if (settings.scopesSize > 0.0f) {  // as the gap dragged would set it, held to the same limits
            if (options.areScopesSideBySide())
                view.vizScopesShare = juce::roundToInt(settings.scopesSize);
            else
                view.vizScopesWidth = juce::roundToInt((float) width * settings.scopesSize / 100.0f);
        }
        // As thick for the frame's height as in a window 960 high: a video is mostly watched scaled down, where a
        // hairline of a tall frame fades away. 720 made 1440's scope traces too bold
        view.lineScale = (float) settings.renderHeight / 960.0f;
        document = std::make_unique<PlayerDocumentComponent>(edit, view);
        document->setSize(width, settings.renderHeight);
        if (settings.zoom != Video::Settings::Zoom::asOnScreen) {
            using Level = ZoomViewState::ZoomLevel;
            static_assert((int) Video::Settings::Zoom::bars - 1 == (int) Level::bars, "Zoom follows ZoomLevel order");
            view.zoom.showOfflineFrame({});  // the level takes its tempo and meter from the start of the tune
            view.zoom.zoomToLevel((Level) ((int) settings.zoom - 1));
        }
        if (settings.zoomOut != 0)
            view.zoom.zoomHorizontally(-0.2 * settings.zoomOut);  // tracktion::AppFunctions::zoomOut()'s step
    }

    void drawFrame(juce::Image& image, int, tracktion::TimePosition playhead, std::array<float, 2>) override {
        view.zoom.showOfflineFrame(playhead);
        refreshScopes(*document);
        juce::Graphics g(image);
        g.fillAll(document->getLookAndFeel().findColour(juce::ResizableWindow::backgroundColourId));
        document->paintEntireComponent(g, true);
    }

private:
    tracktion::SelectionManager selection;
    EditViewState view;
    std::unique_ptr<PlayerDocumentComponent> document;
};
}  // namespace

void refreshScopes(juce::Component& component) {
    if (auto* scope = dynamic_cast<uZX::WaveformDisplay*>(&component))
        scope->refresh();
    for (auto* child : component.getChildren())
        refreshScopes(*child);
}

VideoRenderJob::VideoRenderJob(tracktion::Edit& e,
                               const Video::Settings& s,
                               const juce::File& program,
                               const juce::File& dest,
                               juce::Optional<VizOptions> viz)
    : VideoRenderJob(e,
                     s,
                     program,
                     dest,
                     playedSections(e, s.loops),
                     std::make_unique<VizScene>(
                         e,
                         s,
                         viz ? *viz : VizOptions::load(e.engine.getPropertyStorage().getPropertiesFile()))) {}

VideoRenderJob::VideoRenderJob(tracktion::Edit& e,
                               const Video::Settings& s,
                               const juce::File& program,
                               const juce::File& dest,
                               const juce::Array<juce::Range<double>>& played,
                               std::unique_ptr<VideoScene> videoScene)
    : ThreadPoolJobWithProgress("Rendering video"), edit(e), settings(s), ffmpeg(program),
      metadata(ProjectMetadata::get(e)), sections(played), width(s.frameWidth()), height(s.renderHeight),
      // less a hair, so a length of whole frames that a double rounds up stays whole
      totalFrames(juce::jmax(1, (int) std::ceil(Video::playedLength(sections) * s.fps - 1.0e-6))), output(dest),
      scene(std::move(videoScene)), renderParams(soundParameters(e)) {
    frame = juce::Image(juce::Image::ARGB, width, height, true);
    pixels.resize((size_t) width * (size_t) height * 4);
    framePeaks.resize((size_t) totalFrames + 1);

    edit.getTransport().stop(false, false);
    renderStatus = std::make_unique<tracktion::Edit::ScopedRenderStatus>(edit, true);

    renderParams.blockSizeForAudio = settings.samplesPerFrame();  // a block a frame: each frame's scopes draw its own sound

    if (!startSection())
        error = "There is nothing to render.";
    else if (!encoder.start(ffmpegCommand(Video::encodeArgs(settings, video.getFile())), log.getFile()))
        error = "Could not start ffmpeg at " + ffmpeg.getFullPathName() + ".";
}

juce::Array<juce::Range<double>> VideoRenderJob::playedSections(tracktion::Edit& e, int loops) {
    const auto loop = e.getTransport().getLoopRange();
    return Video::playedSections(e.getLength().inSeconds(),
                                 {loop.getStart().inSeconds(), loop.getEnd().inSeconds()},
                                 loops);
}

tracktion::Renderer::Parameters VideoRenderJob::soundParameters(tracktion::Edit& e) {
    tracktion::Renderer::Parameters r(e);
    r.tracksToDo = tracktion::toBitSet(tracktion::getAllTracks(e));
    r.audioFormat = e.engine.getAudioFileFormatManager().getWavFormat();
    r.bitDepth = 32;  // floats, which keep what goes over full scale: Video::joinSounds brings it back under
    r.ditheringEnabled = false;
    r.sampleRateForAudio = Video::Settings::sampleRate;
    r.canRenderInMono = false;
    r.checkNodesForAudio = false;  // it doesn't see the chips' sound
    r.useMasterPlugins = false;  // the master volume is the listener's, not part of the tune
    return r;
}

VideoRenderJob::~VideoRenderJob() {
    audioRender.reset();  // its graph goes on the message thread, which this is
    renderStatus.reset();  // playback comes back, and the plugins with it at the device's rate
}

juce::ThreadPoolJob::JobStatus VideoRenderJob::runJob() {
    if (!shouldExit() && error.isEmpty()) {
        switch (stage) {
            case Stage::frames:
                renderFrames();
                break;
            case Stage::encoding:
                finishEncoding();
                break;
            case Stage::muxing:
                finishMuxing();
                break;
            case Stage::done:
                break;
        }
    }

    if (stage != Stage::done && error.isEmpty() && !shouldExit())
        return jobNeedsRunningAgain;

    finished = true;
    return jobHasFinished;
}

float VideoRenderJob::getCurrentTaskProgress() {
    return finished ? 1.0f : 0.95f * (float) framesDone.load() / (float) totalFrames;
}

bool VideoRenderJob::startSection() {
    auto r = renderParams;
    auto played = sections[section];
    if (section + 1 == sections.size())  // on to the end of the last video frame
        played = played.withEnd(played.getEnd() + totalFrames / (double) settings.fps - Video::playedLength(sections));
    r.time = {tracktion::TimePosition::fromSeconds(played.getStart()),
              tracktion::TimePosition::fromSeconds(played.getEnd())};
    r.destFile = sectionSounds.add(new juce::TemporaryFile(".wav"))->getFile();
    audioRender = tracktion::render_utils::createRenderTask(r, getJobName(), nullptr, this);
    return audioRender != nullptr;
}

void VideoRenderJob::renderFrames() {
    // The frame whose sound renders next starts first, so what changes at its moment is heard and seen from it on
    const auto samplesPerFrame = (juce::int64) settings.samplesPerFrame();
    if (const int next = (int) (samplesRendered / samplesPerFrame);
        framesStarted <= next && framesStarted < totalFrames)
        if (!juce::MessageManager::callSync([this, next] {
                for (; framesStarted <= next && framesStarted < totalFrames; ++framesStarted)
                    scene->startFrame(framesStarted);
            })) {
            error = "Rendering was interrupted.";
            return;
        }

    // A frame of the section's sound, or of the warm-up before it
    const bool sectionDone = audioRender->runJob() == jobHasFinished;
    if (sectionDone && audioRender->errorMessage.isNotEmpty()) {
        error = audioRender->errorMessage;
        return;
    }
    const bool soundDone = sectionDone && section + 1 == sections.size();

    // A frame is drawn once its sound is: the playhead at the frame's start, the scopes drawing the sound
    // heard while the frame is shown
    while (framesDone < totalFrames && (soundDone || samplesRendered >= (framesDone + 1) * samplesPerFrame)) {
        const auto played = Video::timelineTimeAt(sections, framesDone / (double) settings.fps);
        if (!drawFrame(tracktion::TimePosition::fromSeconds(played), framePeaks[(size_t) framesDone.load()])) {
            error = "Rendering was interrupted.";
            return;
        }
        if (!encoder.write(pixels.data(), pixels.size())) {
            error = "ffmpeg stopped encoding the video." + ffmpegErrors();
            return;
        }
        ++framesDone;
    }

    if (sectionDone && !soundDone) {
        samplesBeforeSection = samplesRendered;
        ++section;
        // The finished render's graph goes on the message thread, as the next one's comes
        if (!juce::MessageManager::callSync([this] { return startSection(); }).value_or(false))
            error = "There is nothing to render.";
    } else if (soundDone) {
        encoder.closeInput();
        juce::Array<juce::File> parts;
        for (auto* part : sectionSounds)
            parts.add(part->getFile());
        if (!Video::joinSounds(edit.engine.getAudioFileFormatManager().readFormatManager,
                               parts,
                               sound.getFile(),
                               settings.normalize))
            error = "Could not write the sound.";
        else
            setStage(Stage::encoding, "Encoding");
    }
}

void VideoRenderJob::finishEncoding() {
    if (encoder.isRunning()) {
        juce::Thread::sleep(20);
        return;
    }

    if (encoder.getExitCode() != 0)
        error = "ffmpeg could not encode the video." + ffmpegErrors();
    else if (!muxer.start(ffmpegCommand(Video::muxArgs(settings, metadata, video.getFile(), sound.getFile(), output.getFile())),
                          log.getFile()))
        error = "Could not start ffmpeg at " + ffmpeg.getFullPathName() + ".";
    else
        setStage(Stage::muxing, "Adding sound");
}

void VideoRenderJob::finishMuxing() {
    if (muxer.isRunning()) {
        juce::Thread::sleep(20);
        return;
    }

    if (muxer.getExitCode() != 0)
        error = "ffmpeg could not add the sound to the video." + ffmpegErrors();
    else if (!output.overwriteTargetFileWithTemporary())
        error = "Could not write " + output.getTargetFile().getFullPathName() + ".";
    else
        stage = Stage::done;
}

void VideoRenderJob::setStage(Stage next, const juce::String& name) {
    stage = next;
    // On the message thread, where the progress dialog reads the name
    juce::MessageManager::callSync([this, name] { setName(name); });
}

bool VideoRenderJob::drawFrame(tracktion::TimePosition playhead, std::array<float, 2> peak) {
    const int index = framesDone;
    return juce::MessageManager::callSync([this, playhead, peak, index] {
        scene->drawFrame(frame, index, playhead, peak);

        const juce::Image::BitmapData data(frame, juce::Image::BitmapData::readOnly);
        const auto rowBytes = (size_t) width * 4;  // BGRA in memory, as ffmpeg reads it
        for (int y = 0; y < height; ++y)
            std::memcpy(pixels.data() + (size_t) y * rowBytes, data.getLinePointer(y), rowBytes);
    });
}

void VideoRenderJob::addBlock(juce::int64 sampleNumberInSource,
                              const juce::AudioBuffer<float>& buffer,
                              int startInBuffer,
                              int numSamples) {
    // On the render thread, which draws the frames: a block is a frame's sound, or a part of it
    const auto start = samplesBeforeSection + sampleNumberInSource;
    const auto index = (size_t) (start / settings.samplesPerFrame());
    if (index < framePeaks.size())
        for (int ch = 0; ch < juce::jmin(2, buffer.getNumChannels()); ++ch)
            framePeaks[index][(size_t) ch] =
                juce::jmax(framePeaks[index][(size_t) ch], buffer.getMagnitude(ch, startInBuffer, numSamples));
    samplesRendered = start + numSamples;
}

juce::StringArray VideoRenderJob::ffmpegCommand(const juce::StringArray& args) const {
    juce::StringArray command{ffmpeg.getFullPathName()};
    command.addArray(args);
    return command;
}

juce::String VideoRenderJob::ffmpegErrors() const {
    auto lines = juce::StringArray::fromLines(log.getFile().loadFileAsString().trim());
    lines.removeRange(0, lines.size() - 8);  // the last few say what went wrong
    return lines.isEmpty() ? juce::String() : "\n\n" + lines.joinIntoString("\n");
}

}  // namespace MoTool
