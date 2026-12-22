#include "BatchRender.h"

#include <algorithm>
#include <iostream>

#include "../formats/psg/TurboSound.h"
#include "../formats/video/Scenario.h"
#include "../formats/video/VideoExport.h"
#include "../gui/video/ScenarioScene.h"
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

bool isCount(const juce::String& s) {
    return s.isNotEmpty() && s.containsOnly("0123456789");
}

/** Digits with at most one decimal point. */
bool isNumber(const juce::String& s) {
    return s.containsAnyOf("0123456789") && s.containsOnly("0123456789.")
           && s.indexOfChar('.') == s.lastIndexOfChar('.');
}

/** n if it is a whole number, else -1. */
int whole(double n) {
    return juce::exactlyEqual(n, std::floor(n)) ? (int) n : -1;
}

template <typename Values>
bool isOneOf(const Values& values, int value) {
    return std::find(values.begin(), values.end(), value) != values.end();
}

/** An option for one of Render Video's settings or Viz options. */
struct VideoOption
{
    const char* name;
    juce::StringArray values;  // the names it takes, in its enum's order; none: a number
    const char* help;          // what a number means; a named value's help lists its names
    std::function<bool(Video::Settings&, VizOptions&, double)> set;  // the name's index or the number; false: no fit
};

/** In the order they are set: --output after --render, which keeps the output's size as the dialog does. */
const std::vector<VideoOption>& videoOptions() {
    using S = Video::Settings;
    using V = VizOptions;
    static const std::vector<VideoOption> options{
        {"--show", {"notes-and-scopes", "notes", "scopes"}, "", [](S&, V& v, double i) {
             v.layout = (V::Layout) (int) i;
             return true;
         }},
        {"--scopes", {"stacked", "side-by-side"}, "", [](S&, V& v, double i) {
             v.scopes = (V::Scopes) (int) i;
             return true;
         }},
        {"--scopes-size", {}, "percent, 18.75 too: of the frame's width beside the notes, or a row's height under",
         [](S& s, V&, double percent) {
             s.scopesSize = (float) percent;
             return percent > 0.0 && percent <= 100.0;
         }},
        {"--colours", {"slate", "classic"}, "", [](S&, V& v, double i) {
             v.colours = (V::Colours) (int) i;
             return true;
         }},
        {"--decorations", {"auto", "always"}, "", [](S&, V& v, double i) {
             v.decorations = (V::Decorations) (int) i;
             return true;
         }},
        {"--zoom", {"screen", "frames", "rows", "beats", "bars"}, "", [](S& s, V&, double i) {
             s.zoom = (S::Zoom) (int) i;
             return true;
         }},
        {"--render", {}, "height the frames are drawn at: 720, 1080, 1440 or 2160", [](S& s, V&, double n) {
             const int height = whole(n);
             const auto output = s.outputHeight();
             s.renderHeight = height;
             s.scale = S::nearestScale(height, output);
             return isOneOf(S::renderHeights, height);
         }},
        {"--output", {}, "height: a whole multiple of the render height, up to 4320", [](S& s, V&, double n) {
             const int height = whole(n);
             s.scale = height / s.renderHeight;
             return height > 0 && height % s.renderHeight == 0 && S::scalesFor(s.renderHeight).contains(s.scale);
         }},
        {"--fps", {}, "60, 50, 48, 30, 25 or 24", [](S& s, V&, double n) {
             const int fps = whole(n);
             s.fps = fps;
             return isOneOf(S::frameRates, fps);
         }},
        {"--codec", {"h264", "hevc", "av1"}, "", [](S& s, V&, double i) {
             s.codec = (S::Codec) (int) i;
             return true;
         }},
        {"--quality", {"high", "very-high", "near-lossless"}, "", [](S& s, V&, double i) {
             s.quality = (S::Quality) (int) i;
             return true;
         }},
        {"--audio", {"aac", "opus", "alac"}, "", [](S& s, V&, double i) {
             s.audio = (S::Audio) (int) i;
             return true;
         }},
        {"--normalize", {"off", "on"}, "", [](S& s, V&, double i) {
             s.normalize = (int) i == 1;
             return true;
         }},
    };
    return options;
}

bool isVideoOption(const juce::String& arg) {
    const auto& options = videoOptions();
    return std::any_of(options.begin(), options.end(), [&](const auto& o) { return arg == o.name; });
}

juce::String usage() {
    juce::String text =
        "Usage: <app> [--render-wav] [--render-video] [options] [--out <folder>] <file or folder>...\n"
        "Renders each tune or .uzx project, and those in each folder, beside it or in the --out folder,\n"
        "with the settings Render Video last used, but for the options given.\n"
        "  --loops <n>        plays the loop range n more times where looping is on\n"
        "  --turbo-sound      renders the chip files of a Turbo Sound tune together, into one file\n"
        "  --zoom-in <n>      after --zoom, zooms in n steps, as View > Zoom In does\n"
        "  --zoom-out <n>     after --zoom, zooms out n steps, as View > Zoom Out does\n"
        "  --ffmpeg <path>    the ffmpeg to encode with\n";
    for (const auto& option : videoOptions())
        text << "  " << juce::String(option.name).paddedRight(' ', 19)
             << (option.values.isEmpty() ? juce::String(option.help) : option.values.joinIntoString(" | ")) << "\n";
    return text;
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
                 const VizOptions& viz,
                 const juce::File& ffmpeg,
                 const juce::File& dest) {
    VideoRenderJob job(edit, settings, ffmpeg, dest, viz);
    if (job.getError().isEmpty())
        edit.engine.getUIBehaviour().runTaskWithProgressBar(job);
    if (job.getError().isNotEmpty())
        std::cerr << "  " << job.getError() << "\n";
    return job.hasWritten();
}

}  // namespace

juce::String applyVideoOptions(const juce::StringPairArray& given, Video::Settings& settings, VizOptions& viz) {
    for (const auto& option : videoOptions()) {
        if (!given.containsKey(option.name))
            continue;
        const auto value = given[option.name];
        const double number = option.values.isEmpty() ? (isNumber(value) ? value.getDoubleValue() : -1.0)
                                                      : (double) option.values.indexOf(value);
        if (number < 0.0 || !option.set(settings, viz, number))
            return juce::String(option.name) + " " + value + ": "
                   + (option.values.isEmpty() ? juce::String(option.help) : option.values.joinIntoString(" | "));
    }
    return {};
}

bool isRequested(const juce::StringArray& args) {
    return args.contains("--render-wav") || args.contains("--render-video") || args.contains("--render-scenario");
}

int run(const juce::StringArray& args, const juce::String& appName) {
    if (args.contains("--render-scenario"))
        return runScenario(args, appName);

    bool wav = false, video = false, turboSound = false;
    int loops = 0, zoomOut = 0;
    juce::StringPairArray given;  // the Render Video options, by name
    juce::File out, ffmpegPath;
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
        else if (isVideoOption(arg) && i + 1 < args.size())
            given.set(arg, args[++i]);
        else if ((arg == "--zoom-in" || arg == "--zoom-out") && i + 1 < args.size() && isCount(args[i + 1]))
            zoomOut += (arg == "--zoom-in" ? -1 : 1) * args[++i].getIntValue();
        else if (arg == "--out" && i + 1 < args.size())
            out = argFile(args[++i]);
        else if (arg == "--ffmpeg" && i + 1 < args.size())
            ffmpegPath = argFile(args[++i]);
        else if (arg.startsWith("-psn"))  // what macOS adds to an app opened from the Finder
            continue;
        else if (arg.startsWithChar('-')) {
            std::cerr << "Unknown option, or one without its value: " << arg << "\n" << usage();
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
        std::cerr << usage();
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

    // Render Video's settings and Viz options as last used, but for those given; none of them saved
    auto& appSettings = engine.getPropertyStorage().getPropertiesFile();
    Video::Settings settings;
    settings.load(appSettings);
    auto viz = VizOptions::load(appSettings);
    if (const auto error = applyVideoOptions(given, settings, viz); error.isNotEmpty()) {
        std::cerr << "Not a value it takes: " << error << "\n";
        return 2;
    }
    settings.zoomOut = zoomOut;
    if (ffmpegPath != juce::File())
        settings.ffmpeg = ffmpegPath;
    juce::File ffmpeg;
    if (video) {
        const auto found = Video::findFfmpeg(settings.ffmpeg);
        if (!found || !found->has(Video::encoderFor(settings.codec))
            || !found->has(Video::encoderFor(settings.audio))) {
            std::cerr << (found ? "ffmpeg at " + found->program.getFullPathName()
                                      + " can't encode the video or audio codec"
                                : juce::String("ffmpeg not found: install it, or give it with --ffmpeg"))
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
            report(renderVideo(*edit, played, viz, ffmpeg, dest), dest);
        }
    }
    return failed == 0 ? 0 : 1;
}

int runScenario(const juce::StringArray& args, const juce::String& appName) {
    juce::File scenarioFile, out, ffmpegPath;
    juce::Array<juce::File> tuneFiles;
    for (int i = 0; i < args.size(); ++i) {
        const auto& arg = args[i];
        if (arg == "--render-scenario" && i + 1 < args.size())
            scenarioFile = argFile(args[++i]);
        else if (arg == "--out" && i + 1 < args.size())
            out = argFile(args[++i]);
        else if (arg == "--ffmpeg" && i + 1 < args.size())
            ffmpegPath = argFile(args[++i]);
        else if (arg.startsWith("-psn"))
            continue;
        else if (arg.startsWithChar('-')) {
            std::cerr << "Unknown option, or one without its value: " << arg << "\n"
                      << "Usage: <app> --render-scenario <scenario.json> [--out <file.mp4>] [--ffmpeg <path>] "
                         "[<tune file>...]\n";
            return 2;
        } else
            tuneFiles.add(argFile(arg));
    }
    if (!scenarioFile.existsAsFile()) {
        std::cerr << "Scenario not found: " << scenarioFile.getFullPathName() << "\n";
        return 2;
    }

    Scenario::Scenario scenario;
    if (const auto parsed = Scenario::parse(scenarioFile.loadFileAsString(), scenario); parsed.failed()) {
        std::cerr << scenarioFile.getFullPathName() << ": " << parsed.getErrorMessage() << "\n";
        return 2;
    }
    if (tuneFiles.isEmpty())
        for (const auto& path : scenario.tune)
            tuneFiles.add(scenarioFile.getParentDirectory().getChildFile(path));
    for (const auto& file : tuneFiles) {
        if (!file.existsAsFile() || !canOpen(file)) {
            std::cerr << file.getFullPathName() << ": not found, or not a tune or a .uzx project\n";
            return 2;
        }
    }
    if (out == juce::File())
        out = scenarioFile.withFileExtension("mp4");

    tracktion::Engine engine{std::make_unique<PropertyStorage>(appName),
                             std::make_unique<ConsoleUI>(),
                             std::make_unique<ExtEngineBehaviour>()};
    registerPlugins(engine);

    const auto settings = scenario.videoSettings();
    const auto found = Video::findFfmpeg(ffmpegPath);
    if (!found || !found->has(Video::encoderFor(settings.codec)) || !found->has(Video::encoderFor(settings.audio))) {
        std::cerr << (found ? "ffmpeg at " + found->program.getFullPathName() + " can't encode the video or audio codec"
                            : juce::String("ffmpeg not found: install it, or give it with --ffmpeg"))
                  << "\n";
        return 1;
    }

    juce::StringArray paths;
    for (const auto& file : tuneFiles)
        paths.add(file.getFullPathName());
    std::cout << paths.joinIntoString(" + ") << "\n";
    juce::String error;
    auto edit = open(engine, tuneFiles, error);
    if (edit == nullptr) {
        std::cerr << "  " << error << "\n";
        return 1;
    }

    auto scene = std::make_unique<ScenarioScene>(*edit, scenario);
    if (const auto problem = scene->check(); problem.isNotEmpty()) {
        std::cerr << scenarioFile.getFullPathName() << ": " << problem << "\n";
        return 2;
    }
    bool written = false;
    {
        VideoRenderJob job(*edit, settings, found->program, out, scenario.playedSections(), std::move(scene));
        if (job.getError().isEmpty())
            engine.getUIBehaviour().runTaskWithProgressBar(job);
        if (job.getError().isNotEmpty())
            std::cerr << "  " << job.getError() << "\n";
        written = job.hasWritten();
    }
    std::cout << "  " << (written ? "-> " : "failed: ") << out.getFullPathName() << "\n";
    return written ? 0 : 1;
}

}  // namespace MoTool::BatchRender
