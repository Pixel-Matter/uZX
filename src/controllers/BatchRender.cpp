#include "BatchRender.h"

#include <algorithm>
#include <iostream>

#include "../formats/psg/TurboSound.h"
#include "../formats/video/VideoExport.h"
#include "../gui/video/VideoRenderJob.h"
#include "../models/Behavior.h"
#include "../util/FileOps.h"
#include "../util/Helpers.h"
#include "EditState.h"
#include "MainController.h"
#include "PlayerController.h"
#include "PropertyStorage.h"

namespace MoTool::BatchRender {

namespace {

const char* const usage =
    "Usage: <app> [--render-wav] [--render-video] [--loops <n>] [--zoom <level>] [--zoom-in <n>] [--zoom-out <n>]\n"
    "             [--turbo-sound] [--out <folder>] <file or folder>...\n"
    "Renders each tune or .uzx project, and those in each folder, beside it or in the --out folder,\n"
    "with the settings Render Video last used.\n"
    "  --loops <n>     plays the loop range n more times where looping is on\n"
    "  --zoom <level>  zooms the video to frames, rows, beats or bars, as View > Zoom does\n"
    "  --zoom-in <n>   then zooms in n steps, as View > Zoom In does\n"
    "  --zoom-out <n>  then zooms out n steps, as View > Zoom Out does\n"
    "  --turbo-sound   renders the chip files of a Turbo Sound tune together, into one file\n";

bool isCount(const juce::String& s) {
    return s.isNotEmpty() && s.containsOnly("0123456789");
}

/** The Zoom a --zoom value names, in View > Zoom order; none for anything else. */
juce::Optional<Video::Settings::Zoom> zoomNamed(const juce::String& name) {
    const int i = juce::StringArray{"frames", "rows", "beats", "bars"}.indexOf(name);
    if (i < 0)
        return juce::nullopt;
    return (Video::Settings::Zoom) (i + 1);
}

/** Prints instead of showing: there is no window. Runs a task on a thread of its own while the message
    thread, which draws the video frames, goes on. */
class ConsoleUI : public tracktion::UIBehaviour
{
public:
    void showWarningMessage(const juce::String& message) override { std::cerr << message << "\n"; }
    void showWarningAlert(const juce::String& title, const juce::String& message) override {
        std::cerr << title << ": " << message << "\n";
    }

    void runTaskWithProgressBar(tracktion::ThreadPoolJobWithProgress& job) override {
        struct Runner : juce::Thread
        {
            explicit Runner(tracktion::ThreadPoolJobWithProgress& j) : Thread("Batch render"), job(j) {}
            void run() override {
                while (!threadShouldExit() && job.runJob() == juce::ThreadPoolJob::jobNeedsRunningAgain) {}
            }
            tracktion::ThreadPoolJobWithProgress& job;
        } runner(job);

        runner.startThread();
        juce::String shown;
        while (runner.isThreadRunning()) {
            juce::MessageManager::getInstance()->runDispatchLoopUntil(100);
            const auto progress =
                job.getJobName() + " " + juce::String(juce::roundToInt(job.getCurrentTaskProgress() * 100)) + "%";
            if (progress != shown)
                std::cout << "\r  " << (shown = progress) << "      " << std::flush;
        }
        std::cout << "\r" << juce::String::repeatedString(" ", 40) << "\r" << std::flush;
    }
};

juce::File argFile(const juce::String& arg) {
    return juce::File::isAbsolutePath(arg) ? juce::File(arg)
                                           : juce::File::getCurrentWorkingDirectory().getChildFile(arg);
}

bool canOpen(const juce::File& file) {
    return Helpers::isTuneFile(file) || file.hasFileExtension("uzx");
}

/** The edit the Player plays for the files, a project or a tune of one or more chip files: a tune as last
    opened there, if it hasn't changed since, with its stereo and mutes, the whole tune in view, as the Player
    opens it. Nothing is saved. */
std::unique_ptr<tracktion::Edit>
open(tracktion::Engine& engine, const juce::Array<juce::File>& files, juce::String& error) {
    const bool project = files[0].hasFileExtension("uzx");
    std::unique_ptr<tracktion::Edit> edit;
    if (project) {
        if (EditFileOps::readEditFormatVersion(files[0]) > EditFileOps::editFormatVersion) {
            error = "saved by a newer " + juce::String::fromUTF8("μZX");
            return nullptr;
        }
        edit = tracktion::loadEditFromFile(engine, files[0]);
    } else {
        const auto tuneEdit = EditFileOps::getTuneEditFile(engine.getPropertyStorage(), files, uZX::getSetName(files));
        edit = EditFileOps::isTuneEditCurrent(tuneEdit, files)
                   ? tracktion::loadEditFromFile(engine, tuneEdit)
                   : PlayerController::createTuneEdit(engine, files, tuneEdit);
    }
    if (edit == nullptr) {
        error = "can't be opened";
        return nullptr;
    }

    prepareOpenedEdit(*edit);
    if (!project) {
        tracktion::SelectionManager selection(engine);
        EditViewState view(*edit, selection);
        if (const auto range = Helpers::getEffectiveClipsTimeRange(*edit); !range.isEmpty())
            view.zoom.setRange(range);
    }
    return edit;
}

/** The video's sound on its own: the sections it plays, rendered one by one and joined, normalized as
    the video is. */
bool renderWav(tracktion::Edit& edit, const Video::Settings& settings, const juce::File& dest) {
    const auto sections = VideoRenderJob::playedSections(edit, settings.loops);
    const tracktion::Edit::ScopedRenderStatus status(edit, true);
    juce::OwnedArray<juce::TemporaryFile> parts;
    juce::Array<juce::File> files;
    for (int i = 0; i < sections.size(); ++i) {
        auto r = VideoRenderJob::soundParameters(edit);
        r.time = {tracktion::TimePosition::fromSeconds(sections[i].getStart()),
                  tracktion::TimePosition::fromSeconds(sections[i].getEnd())};
        r.destFile = parts.add(new juce::TemporaryFile(".wav"))->getFile();
        files.add(r.destFile);
        const auto name = sections.size() == 1
                              ? juce::String("Rendering")
                              : "Rendering " + juce::String(i + 1) + "/" + juce::String(sections.size());
        auto task = tracktion::render_utils::createRenderTask(r, name, nullptr, nullptr);
        if (task == nullptr)
            return false;
        edit.engine.getUIBehaviour().runTaskWithProgressBar(*task);
        if (task->errorMessage.isNotEmpty()) {
            std::cerr << "  " << task->errorMessage << "\n";
            return false;
        }
    }

    juce::TemporaryFile output(dest);  // replaces dest only once complete
    return Video::joinSounds(
               edit.engine.getAudioFileFormatManager().readFormatManager, files, output.getFile(), settings.normalize)
           && output.overwriteTargetFileWithTemporary();
}

bool renderVideo(tracktion::Edit& edit,
                 const Video::Settings& settings,
                 const juce::File& ffmpeg,
                 const juce::File& dest) {
    VideoRenderJob job(edit, settings, ffmpeg, dest);
    if (job.getError().isEmpty())
        edit.engine.getUIBehaviour().runTaskWithProgressBar(job);
    if (job.getError().isNotEmpty())
        std::cerr << "  " << job.getError() << "\n";
    return job.hasWritten();
}

}  // namespace

bool isRequested(const juce::StringArray& args) {
    return args.contains("--render-wav") || args.contains("--render-video");
}

int run(const juce::StringArray& args, const juce::String& appName) {
    bool wav = false, video = false, turboSound = false;
    int loops = 0, zoomOut = 0;
    juce::Optional<Video::Settings::Zoom> zoom;
    juce::File out;
    juce::Array<juce::File> files;
    for (int i = 0; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (arg == "--render-wav")
            wav = true;
        else if (arg == "--render-video")
            video = true;
        else if (arg == "--turbo-sound")
            turboSound = true;
        else if (arg == "--loops" && i + 1 < args.size() && isCount(args[i + 1]))
            loops = args[++i].getIntValue();
        else if (arg == "--zoom" && i + 1 < args.size() && zoomNamed(args[i + 1]))
            zoom = zoomNamed(args[++i]);
        else if ((arg == "--zoom-in" || arg == "--zoom-out") && i + 1 < args.size() && isCount(args[i + 1]))
            zoomOut += (arg == "--zoom-in" ? -1 : 1) * args[++i].getIntValue();
        else if (arg == "--out" && i + 1 < args.size())
            out = argFile(args[++i]);
        else if (arg.startsWith("-psn"))  // what macOS adds to an app opened from the Finder
            continue;
        else if (arg.startsWithChar('-')) {
            std::cerr << "Unknown option, or one without its value: " << arg << "\n" << usage;
            return 2;
        } else if (const auto file = argFile(arg); file.isDirectory()) {
            auto inFolder = file.findChildFiles(juce::File::findFiles, false);
            inFolder.sort();
            for (const auto& f : inFolder)
                if (canOpen(f))
                    files.add(f);
        } else
            files.add(file);
    }
    if (files.isEmpty()) {
        std::cerr << usage;
        return 2;
    }
    if (out != juce::File() && !out.createDirectory()) {
        std::cerr << "Can't make the folder " << out.getFullPathName() << "\n";
        return 1;
    }

    tracktion::Engine engine{std::make_unique<PropertyStorage>(appName),
                             std::make_unique<ConsoleUI>(),
                             std::make_unique<ExtEngineBehaviour>()};
    registerPlugins(engine);

    Video::Settings settings;
    settings.load(engine.getPropertyStorage().getPropertiesFile());
    if (zoom)
        settings.zoom = *zoom;
    settings.zoomOut = zoomOut;
    juce::File ffmpeg;
    if (video) {
        const auto found = Video::findFfmpeg(settings.ffmpeg);
        if (!found || !found->has(Video::encoderFor(settings.codec))
            || !found->has(Video::encoderFor(settings.audio))) {
            std::cerr << (found ? "ffmpeg at " + found->program.getFullPathName()
                                      + " can't encode the codecs Render Video last used"
                                : juce::String("ffmpeg not found: install it, or choose it in Render Video"))
                      << "\n";
            return 1;
        }
        ffmpeg = found->program;
    }

    // What renders to one file each: a file, or with --turbo-sound, the chip files of a Turbo Sound tune together
    juce::Array<juce::Array<juce::File>> tunes;
    for (const auto& file : files) {
        auto set = turboSound && Helpers::isTuneFile(file) && file.existsAsFile() ? uZX::findTurboSoundSet(file)
                                                                                  : juce::Array<juce::File>();
        if (set.isEmpty())
            set.add(file);
        if (std::none_of(tunes.begin(), tunes.end(), [&set](const auto& t) { return t[0] == set[0]; }))
            tunes.add(set);
    }

    int failed = 0;
    for (const auto& tune : tunes) {
        juce::StringArray paths;
        juce::String error;
        for (const auto& file : tune) {
            paths.add(file.getFullPathName());
            if (!file.existsAsFile())
                error = "not found";
            else if (!canOpen(file))
                error = "not a tune or a .uzx project";
        }
        std::cout << paths.joinIntoString(" + ") << "\n";
        auto edit = error.isEmpty() ? open(engine, tune, error) : nullptr;
        if (edit == nullptr) {
            std::cerr << "  " << error << "\n";
            ++failed;
            continue;
        }

        auto played = settings;
        played.loops = edit->getTransport().looping ? loops : 0;  // only what loops in the Player
        const auto name = uZX::getSetName(tune);
        const auto folder = out != juce::File() ? out : tune[0].getParentDirectory();
        auto report = [&failed](bool written, const juce::File& dest) {
            std::cout << "  " << (written ? "-> " : "failed: ") << dest.getFullPathName() << "\n";
            failed += written ? 0 : 1;
        };
        if (wav) {
            const auto dest = folder.getChildFile(name + ".wav");
            report(renderWav(*edit, played, dest), dest);
        }
        if (video) {
            const auto dest = folder.getChildFile(name + ".mp4");
            report(renderVideo(*edit, played, ffmpeg, dest), dest);
        }
    }
    return failed == 0 ? 0 : 1;
}

}  // namespace MoTool::BatchRender
